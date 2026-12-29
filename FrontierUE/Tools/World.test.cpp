// Compile as standalone C++17 with assertions enabled. No engine or saves.
#include "../Source/Frontier/FrontierWorldRules.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace FrontierWeather;

int main()
{
    const int expected[]={0,4,0,2,4,1,0,0,3,0,4,0,0,2,1,0};
    int decks=0;
    for(int id=1;id<=16;id++)
    {
        assert(int(Climate(id))==expected[id-1]);
        for(int seed=1;seed<=64;++seed)
        {
            FClock clock;
            clock.Init(id,seed);
            int mask=0;
            for(auto event:clock.Deck)mask|=1<<int(event);
            assert(mask==7);
            decks|=1<<(int(clock.Deck[0])*3+int(clock.Deck[1]));
            assert(clock.Start>=13 && clock.Start<=24 && clock.Duration>=17 && clock.Duration<=28);
            assert(clock.Tick(0,0)==0 && clock.Time==0);
            float hp=0,shield=0;
            bool outage=false,weather=false;
            int kills=0;
            for(int step=0;step<180*32;step++)
            {
                if(clock.Deadline>0 && seed%2 && kills<3)++kills;
                const double drive=clock.Motor;
                hp+=clock.Tick(1/32.f,kills);
                if(clock.Shield>0)shield+=1/32.f;
                assert(clock.Dip>=0 && clock.Dip<=1 && clock.Fog>=0 && clock.Fog<=1);
                if(clock.Dip==1)assert(clock.Motor==drive);
                if(clock.Dip==0)assert(clock.Motor>drive);
                outage|=clock.Dip==1;
                weather|=clock.Fog==1;
            }
            assert(clock.Index==3 && weather && outage==(Climate(id)==EClimate::Filters));
            assert(hp==40 && shield==8);
            assert(clock.Won==bool(seed%2) && clock.Lost!=clock.Won);
        }
        FVault vault;
        assert(!vault.Tick(.5f,-333,0,0) && vault.Scan==.5f);
        assert(!vault.Tick(.1f,-333,180,0) && vault.Scan==0);
        assert(!vault.Tick(1,-333,0,81) && vault.Scan==0);
        assert(!vault.Tick(.5f,0,0,0));
        assert(!vault.Tick(1,-333,0,0));
        assert(!vault.Tick(.8f,0,0,0) && vault.Door==1);
        assert(!vault.Tick(.1f,0,0,95));
        assert(vault.Tick(.1f,0,0,0));
        assert(vault.Award(id)==8+id*2);
        assert(!vault.Tick(2,0,0,0) && vault.Loot==1);
    }
    assert(decks==((1<<1)|(1<<2)|(1<<3)|(1<<5)|(1<<6)|(1<<7)));
    FPad field;
    assert(!field.Tick(2,0,0,0) && field.Phase==FPad::EPhase::Charge);
    int hits=0;
    for(int i=0;i<600;++i)hits+=field.Tick(.025f,0,0,0);
    assert(hits==1);
    field.Tick(.025f,900,0,0);
    for(int i=0;i<140;++i)hits+=field.Tick(.025f,0,0,120);
    assert(hits==1);
    for(int i=0;i<250;++i)hits+=field.Tick(.025f,0,0,0);
    assert(hits==2);
    for (int kind=0;kind<5;++kind)
    {
        const auto& spec=Specs[kind];
        if (kind>=2)
        {
            assert(spec.Radius==0 && !spec.Reaches(0.) && spec.BlastPower==0.f);
            continue;
        }
        const double r=kind==0?770.:920.;
        assert(spec.Health==50 && spec.Radius==r && spec.BlastPower==500.f);
        assert(spec.Reaches(0.) && spec.Reaches(r*r*.5) && spec.Reaches(r*r));
        assert(!spec.Reaches((r+1.)*(r+1.)) && !spec.Reaches(r*r+1.));
        assert(!spec.Reaches(-1.) && !spec.Reaches(NAN));
    }
    std::puts("OK: 1024 sorties, six deck orders, 16 vaults, surge cooldown, jump and 770/920 cm blasts");
}
