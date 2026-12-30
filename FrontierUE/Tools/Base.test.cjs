// Optional comparison against the original Unity assets, never writes game data.
// FRONTIER_UNITY_ASSETS must point to Assets if Unity is outside the project folder.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const test = require('node:test');
const assets = process.env.FRONTIER_UNITY_ASSETS || path.resolve(__dirname, '../../Project Frontier/Assets');
const original = path.join(assets, 'Campaign/Hangar');
const unity = name => fs.readFileSync(path.join(original, name + '.cs'), 'utf8');
const read = name => fs.readFileSync(path.resolve(__dirname, '../Source/Frontier/Frontier' + name), 'utf8');
const rules = read('BaseRules.h');
const view = read('BaseView.inl');
const optional = {skip: !fs.existsSync(path.join(original,'Outpost.cs')) && !process.env.FRONTIER_UNITY_ASSETS};
const compact = input => input.replace(/\s+/g,'');
const ints = (input, marker) => input.split(marker)[1].split('}')[0].split(',').map(Number);

test('Unity settlement costs, warehouse capacity, and milestones', optional, () => {
    const outpost = compact(unity('Outpost'));
    const storage = compact(unity('../Scripts/Storage'));
    const formula = compact(rules);
    const capacity = ints(outpost, 'capacities={');
    capacity[0] = Number(storage.match(/Backpack=(\d+);/)[1]);
    assert.deepEqual(ints(formula,'Slots[]={'), capacity);
    assert.deepEqual(ints(formula,'Cost[]={'), ints(outpost,'startingCosts={'));
    const milestones = [...outpost.matchAll(/if\(next>=(\d+)\)Materials\[(\d+)\]=(.+?);/g)];
    assert.equal(milestones.length, 5);
    for (const [,level,grade,expression] of milestones) {
        const bill = expression.replace('Math.Max', 'Higher').replace('Total', 'Bill.Total');
        assert.ok(formula.includes('if(Next>='+level+')Bill.Units['+grade+']='+bill+';'));
    }
    assert.ok(outpost.includes('Credits=8*startingCosts[(int)site]+n*(50+9*n);'));
    assert.ok(formula.includes('Bill.Credits=8*Cost[Site]+Current*(50+9*Current);'));
    assert.ok(compact(unity('BastionGuns')).includes('4+2*Mathf.Min(level/5,4)'));
    assert.ok(formula.includes('4+2*Lower(Walls/5,4)'));
});

test('All 30 Unity talent identities, localized titles and effect multipliers', optional, () => {
    const originalNodes = [...unity('PilotTalents').matchAll(/new\("([^"]+)","([^"]+)",Effect\.(\w+),(\d+)\)/g)];
    assert.equal(originalNodes.length,30);
    const nodes = [...rules.matchAll(/\{EBenefit::(\w+),(\d+)\}/g)].map(([,stat,step])=>[stat,step]);
    assert.deepEqual(nodes.slice(0,30), originalNodes.map(m=>m.slice(3)));
    assert.deepEqual(nodes.slice(30), [['Speed','3'],['Armor','2'],['Duration','1'],['Damage','4'],['Reload','5'],['Cooldown','1']]);
    for (const [,pl,en] of originalNodes) assert.ok(view.includes('L(TEXT("'+pl+'"),TEXT("'+en+'"))'));
    const research = compact(unity('ResearchTree'));
    assert.ok(research.includes('3+3*(slot%3)+4*rank*rank;'));
    assert.ok(research.includes('0=>1,1=>4,_=>8})+6*(rank-1);'));
    assert.ok(compact(rules).includes('3+3*(Slot%3)+4*Target*Target;'));
    assert.ok(compact(rules).includes('Slot%3==0?1:Slot%3==1?4:8)+6*(Target-1);'));
});

test('The three Unity raid lanes, waves, abilities and reward progression', optional, () => {
    const assault = compact(unity('AresRaid'));
    const port = compact(rules);
    for (const [source, target] of [
        ['Boost=220;', 'Boost=220;'], ['Shield=200;', 'Shield=200;'], ['Rest=40;', 'Rest=40;'],
        ['Boost>140;', 'Boost>140;'], ['Shield>150;', 'Shield>150;'],
        ['Lanes=3,Waves=3;', 'Destroyed==9'], ['Delta=.05f;', 'GunTimer-=.05f;'],
        ['Credits=70+7*Command+5*Walls;', 'return70+7*HQ+5*Walls;'],
        ['Scrap=3+Walls/4;', 'return3+Walls/4;'], ['Alloys=1+Walls/6;', 'return1+Walls/6;'],
        ['Circuits=Walls>=10?1:0;', 'returnint(Walls>=10);'],
        ['i==1?84:i==2?48:60', 'I==1?84:I==2?48:60'], ['i==1?32:i==2?26:28','I==1?32:I==2?26:28']
    ]) {
        assert.ok(assault.includes(source), source);
        assert.ok(port.includes(target), target);
    }
});

test('New and imported careers record the reconstruction epoch and the UTC order', () => {
    const header=read('Career.h'), stash=read('Stash.cpp'), base=read('Base.cpp');
    for (const field of ['SiteEpoch','WorkSite','WorkDueUtc']) {
        assert.match(header,new RegExp('UPROPERTY\\(SaveGame\\)[^;]+\\b'+field+'\\b'));
        assert.match(stash,new RegExp(field+'\\s*=\\s*Draft->'+field));
    }
    assert.match(stash,/!Draft->RestoreBase\(Body\) \|\| !Draft->PrepareBase\(\)/);
    assert.match(base,/if \(!SiteEpoch\)[^}]*SiteLevels\.Init\(0,6\)[^}]*SiteEpoch=1/s);
    assert.match(base,/FrontierBase::Build\(State,Site,Expected,FDateTime::UtcNow\(\)\.ToUnixTimestamp\(\)\)/);
    assert.match(read('Deck.cpp'),/Career->AdvanceConstruction\(\)/);
    assert.match(read('AresView.inl'),/Colony\.Duration-Colony\.Remaining/);
    assert.match(read('DeckProbe.cpp'),/FRONTIER_ARES PASS upgrades=120 .*clock=1/);
});

test('Settlement persistence, raid clock, combat effects and deck actions are connected', () => {
    const header = read('Career.h');
    for (const field of ['SiteLevels','Studies','RaidWins']) {
        assert.match(header,new RegExp('UPROPERTY\\(SaveGame\\)[^;]+\\b'+field+'\\b'));
        assert.match(read('Stash.cpp'),new RegExp('Draft->'+field));
    }
    assert.match(read('DeckView.cpp'),/#include "FrontierBaseView.inl"/);
    assert.match(read('Deck.cpp'),/#include "FrontierBaseActions.inl"/);
    assert.match(read('Deck.cpp'),/Deck\.Raid\.Advance\(/);
    assert.match(read('Stash.cpp'),/FrontierBase::Apply\(/);
    assert.match(read('Powers.cpp'),/FrontierBase::Rush\(/);
    for (const [,action] of view.matchAll(/A::(Base\w+|Raid\w+|Develop|Research)\b/g)) {
        assert.ok(read('BaseActions.inl').includes('case A::'+action+':'), action);
    }
});
