// Rebuild the live models and cards without Unity, UE, external libraries or downloads.
// The optional --legacy flag only rebuilds the historical Unity import.
if (process.argv[2] !== '--legacy') {
    require('./FaunaBake.cjs').bake();
    return;
}
const fs=require('node:fs'),path=require('node:path');
const root=path.resolve(__dirname,'..'),assets=process.argv[3]||process.env.FRONTIER_UNITY_ASSETS||path.resolve(root,'../Project Frontier/Assets');
const cache=path.join(root,'Saved/CreatureParts');
fs.mkdirSync(cache,{recursive:true});
function take(folder,n){return fs.readFileSync(path.join(assets,folder,n+'.cs'),'utf8').replace(/\r/g,'')}
const h=n=>take('Campaign/Hangar',n),g=n=>take('FrontierGear',n);
const put=(n,s)=>fs.writeFileSync(path.join(cache,n+'.cs'),s);
const from=(s,a,b)=>{const i=s.indexOf(a), j=b?s.indexOf(b,i):s.length;if(i<0||j<=i)throw Error('Missing source boundary '+a+' / '+b);return s.slice(i,j)};
put('Math',fs.readFileSync(path.join(__dirname,'ColonyMath.cs'),'utf8')
  .replace('public V N=>','public static Vector3 left=>-right; public static Vector3 Scale(Vector3 a,Vector3 b)=>From(a.N*b.N); public V N=>')
  .replace('public Q q=value;', 'public static Quaternion Slerp(Quaternion a,Quaternion b,float f)=>new(Q.Slerp(a.q,b.q,f)); public static Quaternion Euler(Vector3 v)=>Euler(v.x,v.y,v.z); public Q q=value;'));
for(const n of ['FoeChitin','FoeBeasts','FoeRobots','FrostWarden','SirenKeeper','ArsenalCommandant'])put(n,g(n));
const r=g('FoeRig');
put('FoeRig',r.slice(0,r.indexOf('    static readonly Dictionary')).replace('[DisallowMultipleComponent]','').replace(' : MonoBehaviour','')+
  '    void Pose(int species,bool flying,Hinge[] hinges,Transform[] joints,float clock,float cycle,float stride,float attack,float fall,float hit,float dodge=0){\n'+
  from(r,'        float dead=Clamp01(fall);','        float accel=')+
  from(r,'        float walk=stride*life;','        clock+=')+
  from(r,'        dodge=Clamp(','        block.SetVector(Pulse,').replace('cycle*48','cycle*Rad2Deg')+'}\n'+from(r,'    sealed partial class Sculpt'));
for(const n of ['DuneBeastModel','DuneTitan','ColonyBeastModel','ColonyBeastOuter','ColonySpecies','BossSilhouettes','BossStormEngine'])put(n,h(n).replace('attack.GraftRate>1','wind>.5f').replace('6.3f*Time.deltaTime','1'));
const camp='namespace Frontier.Campaign { using UnityEngine; using static UnityEngine.Mathf; using System.Collections.Generic;\n';
const c=h('ColonyBeast'),d=h('DuneBeast');
put('ColonyBeast',camp+'public sealed partial class ColonyBeast { Transform[] joint;'+from(c,'    int map, kind','    public Vector3 EyeWorld')+
   from(c,'    void Bone(','    void Animate(').replace('Abs(d.y)>.92f?Vector3.forward:Vector3.up','poles.For(n,d)')+' void Mark(Vector3 a,Vector3 b,float r,float s){}\n'+from(c,'    void Crawl(','    void Predator(')+from(c,'    void Apex('));
put('DuneBeast',camp+'public sealed partial class DuneBeast { Transform[] joints;'+from(d,'    Vector3 previous','    public Vector3 EyeWorld')+
  from(d,'    void Joint(','    void Animate(').replace('Abs(d.normalized.y)>.985f ? Vector3.forward : Vector3.up','poles.For(bone,d.normalized)')+from(d,'    void Step(','    void Scorpion(')+from(d,'    void Queen(').replace(/throat=MoveTowards.*?;/,''));
put('Carapace',camp+from(h('RegentVisual'),'class Carapace').trim().slice(0,-1));
const dotnet=(...args)=>require('node:child_process').execFileSync('dotnet',args,{cwd:root,stdio:'inherit',
 env:{...process.env,DOTNET_CLI_HOME:path.join(root,'Saved/ToolHome'),DOTNET_CLI_TELEMETRY_OPTOUT:'1',DOTNET_GENERATE_ASPNET_CERTIFICATE:'false',DOTNET_ADD_GLOBAL_TOOLS_TO_PATH:'0',DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE:'1'}});
dotnet('build','Tools/CreatureBake.csproj','--artifacts-path','Saved/CreatureBin','-c','Release','--disable-build-servers','--nologo','-v:q');
dotnet('Saved/CreatureBin/bin/CreatureBake/release/CreatureBake.dll');
