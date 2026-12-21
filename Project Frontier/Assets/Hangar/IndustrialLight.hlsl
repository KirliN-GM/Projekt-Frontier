#ifndef FRONTIER_INDUSTRIAL_LIGHT
#define FRONTIER_INDUSTRIAL_LIGHT
// Scene-local clocks uploaded by IndustrialPower. These custom, unlit URP
// surfaces would otherwise ignore realtime lights and their shadow maps.
float4 _FrontierCircuit; // outage, warning pulse, supply, budget (0 = off)
float4 _FrontierLampA, _FrontierLampB, _FrontierBeam;
float4 _FrontierDrive; // ram phase, belt displacement, rotor cosine and sine

half3 serviceSpill(float3 delta)
{
    float d2=dot(delta,delta);
    half falloff=saturate(1.0-d2*.0064);
    falloff*=falloff;
    half cone=1;
    if(_FrontierCircuit.w>=3.0 && _FrontierCircuit.x>0)
    {
        half facing=dot(delta.xz,_FrontierBeam.xy)*rsqrt(dot(delta.xz,delta.xz)+.001);
        cone=.34h+.99h*smoothstep(.57h,.94h,facing);
    }
    return falloff*lerp(half3(.021h,.042h,.051h)*_FrontierCircuit.z,
        half3(.39h,.033h,.007h)*cone*(.26h+_FrontierCircuit.y),_FrontierCircuit.x);
}

half3 industrialLight(half3 color,float3 world,half fixture)
{
    if(_FrontierCircuit.w<.5)return color;
    half outage=_FrontierCircuit.x;
    // Keep silhouettes visible on a dim phone. The HUD, character, enemy
    // telegraphs and critical hazard markings do not pass through this code.
    color*=lerp(1,half3(.43h,.39h,.44h),outage);
    if(fixture>.5)
        return lerp(color*_FrontierCircuit.z,half3(1,.031h,.006h)*(.4h+1.6h*_FrontierCircuit.y),outage);
    if(_FrontierCircuit.w>1.5)
    {
        color+=serviceSpill(world-_FrontierLampA.xyz);
        if(_FrontierCircuit.w>3.5)color+=serviceSpill(world-_FrontierLampB.xyz);
    }
    else color+=half3(.033h,.004h,.001h)*_FrontierCircuit.y;
    return color;
}

// Only negative UV0.y values are motor commands. Leave any ordinary UVs
// and default vertex streams alone. The turbine pivot is encoded below -10.
void millMotion(inout float3 p,inout float3 n,float2 command)
{
    if(command.y>=0 || _FrontierCircuit.w<.5)return;
    if(command.y==-2)
    {
        float travel=command.x+_FrontierDrive.y;
        p.z+=_FrontierDrive.y-(travel>=36 ? 36.0:0.0);
    }
    else if(command.y==-1)
    {
        float t=frac(_FrontierDrive.x+command.x);
        // 405 mm stroke, short dwell at contact, slower hydraulic return.
        p.y-=.405*smoothstep(.02,.23,t)*(1-smoothstep(.34,.66,t));
    }
    else if(command.y<-10)
    {
        float2 r=_FrontierDrive.zw;
        float2 pivot=float2(command.x,-10-command.y);
        float2 d=p.xy-pivot;
        p.xy=pivot+d*r.x+float2(-d.y,d.x)*r.y;
        n.xy=n.xy*r.x+float2(-n.y,n.x)*r.y;
    }
}
#endif
