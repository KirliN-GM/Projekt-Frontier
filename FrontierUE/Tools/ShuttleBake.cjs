// Bake only the procedural lander and platform builders. No Unity runtime, no external packages.
// node Tools/ShuttleBake.cjs "C:\UNITY GRY\Project Frontier\Project Frontier\Assets"
const fs = require('node:fs'), path = require('node:path');
const root = path.resolve(__dirname, '..');
const assets = process.argv[2] || process.env.FRONTIER_UNITY_ASSETS || path.resolve(root, '../Project Frontier/Assets');
const cache = path.join(root,'Saved/ShuttleParts');
fs.mkdirSync(cache, {recursive:true});
function take(name) {return fs.readFileSync(path.join(assets,'Campaign/Hangar',name+'.cs'),'utf8').replace(/\r/g,'');}
function between(s,a,b) {
    const i=s.indexOf(a), j=b ? s.indexOf(b,i) : s.length;
    if(i<0||j<=i) throw Error('Shuttle source changed near '+a);
    return s.slice(i,j);
}
const hull=take('FrontierShuttle'), dock=take('OrbitalDock'), cabin=take('KestrelCabin');
const code = 'using UnityEngine;\nusing static UnityEngine.Mathf;\nusing System.Collections.Generic;\n' +
    'partial class ShuttleBake {\n'+
    between(hull,'    const float RampLength','    static readonly int Power').replace('public float GroundY;','')+
    between(hull,'    static readonly Vector3 RamSeat','    static readonly float GateAngle')+
    between(hull,'    sealed partial class Builder','        public Builder(').replace('readonly FrontierShuttle ship;','')+
    'public void Finish(string name){ Save(name,v,t,c,null); v.Clear();t.Clear();c.Clear();}\n'+
    between(hull,'        void Face(','    // One blended mesh')+
    between(cabin,'    sealed partial class Builder').trim().slice(0,-1).trim().slice(0,-1)+
    between(dock,'    sealed class Yard','        Mesh Bake(')
       .replace(/internal Mesh/g,'internal void').replace(/return Bake/g,'Bake')
       .replace('Block(Vector3.zero,240*X,240*Y,240*Z,Sky);','')+
    'void Bake(string name){ Save(name,pos,tris,color,normal); pos.Clear();normal.Clear();color.Clear();tris.Clear(); }\n} }\n';
fs.writeFileSync(path.join(cache,'Geometry.cs'),code);
const dotnet=(...args)=>require('node:child_process').execFileSync('dotnet',args,{cwd:root,stdio:'inherit',
 env:{...process.env,DOTNET_CLI_HOME:path.join(root,'Saved/ToolHome'),DOTNET_CLI_TELEMETRY_OPTOUT:'1',DOTNET_GENERATE_ASPNET_CERTIFICATE:'false',DOTNET_ADD_GLOBAL_TOOLS_TO_PATH:'0',DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE:'1'}});
dotnet('build','Tools/ShuttleBake.csproj','--artifacts-path','Saved/ShuttleBin','-c','Release','--disable-build-servers','--nologo','-v:q');
dotnet('Saved/ShuttleBin/bin/ShuttleBake/release/ShuttleBake.dll');
