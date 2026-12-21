namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

// Two independent clocks. Backup power serves the emergency lamps and PA,
// while the production line coasts to a halt and resumes at its original phase.
[DisallowMultipleComponent]
public sealed class IndustrialPower : MonoBehaviour
{
    static readonly int Circuit=Shader.PropertyToID("_FrontierCircuit"),
        Drive=Shader.PropertyToID("_FrontierDrive"), Beam=Shader.PropertyToID("_FrontierBeam"),
        LampA=Shader.PropertyToID("_FrontierLampA"),LampB=Shader.PropertyToID("_FrontierLampB");
    const float Period=3.4f,Contact=.23f,FailureLength=8.5f;
    static IndustrialPower current;
    internal static float Outage=>current?current.outage:0;
    internal static float MotorTime=>current?current.motor:Time.time;
    float clock,motor,outage,nextTrip,scan,nextAlarm;
    Transform scout;
    ColonyWorks works;
    List<Vector3> lamps;
    Vector3 nearest,second;
    int cycle;

    void OnDisable()
    {
        if(current!=this)return;
        current=null;
        Shader.SetGlobalVector(Circuit,Vector4.zero);
        Shader.SetGlobalVector(Drive,new Vector4(0,0,1,0));
    }

    internal void Begin(PlayerHealth pilot,int map)
    {
        current=this;
        scout=pilot.transform;
        nextTrip=9+map%3;
        if(map==1)
        {
            // Existing hangar lights and transfer arches point along world X.
            lamps=new List<Vector3>{new(-6,3,-14),new(6,3,-14),new(-6,3,14),new(6,3,14)};
            for(int i=1;i<=4;i++)lamps.Add(ShipMission.East(0,ShipMission.GateDepth(i))+Vector3.up*3.4f);
        }
        else
        {
            works=FindAnyObjectByType<ColonyWorks>();
            lamps=works.powerLamps;
            // The final arena has its own ring of embedded lights.
            for(int i=-1;i<=1;i+=2)lamps.Add(ColonyPath.Point(ColonyPath.Final+25,i*14)-Vector3.up);
        }
        Locate();
        Upload(0);
    }

    void Locate()
    {
        var eye=scout.position;
        float a=float.MaxValue,b=a;
        foreach(var p in lamps)
        {
            float d=(eye-p).sqrMagnitude;
            if(d<a){b=a;second=nearest;a=d;nearest=p;}
            else if(d<b){b=d;second=p;}
        }
        Shader.SetGlobalVector(LampA,nearest);
        Shader.SetGlobalVector(LampB,second);
    }

    static float Trip(float age) => SmoothStep(0,1,Clamp01(Min(age/.96f,(FailureLength-age)/1.8f)));
    static float Speed(float dip)=>SmoothStep(1,0,dip);

    internal void Tick(float dt,FieldJobs jobs)
    {
        if(dt<=0)return;
        clock+=dt;
        if(clock>=scan){Locate();scan=clock+.14f;}
        float age=clock-nextTrip;
        if(age>=0 && age<dt && jobs.RadioFree)
            jobs.Broadcast(LocalGameSettings.Text("Zanik zasilania   •   Światła awaryjne","Power failure   •   Emergency lighting"));
        outage=Trip(age);
        if(outage>.6f && clock>=nextAlarm)
        {
            FieldAudio.Machine(nearest,FieldAudio.Noise.Alarm);
            nextAlarm=clock+2.55f;
        }
        if(age>=FailureLength)nextTrip=clock+52+7*((++cycle)%4);
        float last=motor;
        motor+=dt*Speed(outage);
        if(works && motor>last)Machinery(last);
        Upload(outage);
    }

    void Upload(float dip)
    {
        // A slow red sweep, never a full-screen flash. Lower tiers omit
        // the second spill light and the directional beam calculations.
        float signal=dip*(.63f+.37f*Cos((clock-nextTrip-.86f)*2*PI/1.275f));
        float sweep=clock*2.15f;
        Shader.SetGlobalVector(Circuit,new Vector4(dip,signal,.96f+.04f*Sin(clock*1.72f),1+FrontierQuality.Level));
        Shader.SetGlobalVector(Beam,new Vector4(Cos(sweep),Sin(sweep),0,0));
        Shader.SetGlobalVector(Drive,new Vector4(Repeat(motor/Period,1),Repeat(motor*1.5f,36),
            Cos(4.2f*motor),Sin(4.2f*motor)));
    }

    void Machinery(float before)
    {
        Vector3 p=scout.position;
        foreach(var unit in works.millSources)
        {
            Vector3 at=unit.center;
            if(unit.kind==8)at.z+=Clamp(p.z-at.z,-17.8f,17.8f);
            if((at-p).sqrMagnitude>32*32)continue;
            float interval=unit.kind==4?Period:unit.kind==8?2.4f:3.7f;
            float offset=unit.kind==4?unit.offset-Contact:unit.offset;
            if(FloorToInt(before/interval+offset)==FloorToInt(motor/interval+offset))continue;
            FieldAudio.Machine(at,unit.kind==4?FieldAudio.Noise.Press:
                unit.kind==8?FieldAudio.Noise.Conveyor:FieldAudio.Noise.Furnace);
        }
    }

#if UNITY_EDITOR
    internal static void Verify(IndustrialPower c,int map)
    {
        if(!CampaignRules.Indoor(map))
        {
            if(c || current || Shader.GetGlobalVector(Circuit).w!=0)
                throw new System.InvalidOperationException("Power failure leaked to outdoor map "+map);
            return;
        }
        if(!c || c!=current || c.lamps.Count<2 || c.nearest==c.second ||
           Trip(-1)!=0 || Trip(2)!=1 || Speed(Trip(2))!=0 || Speed(Trip(9))!=1)
            throw new System.InvalidOperationException("Emergency circuit "+map);
        float saved=c.motor;
        try
        {
            c.motor=Period*Contact;
            c.Upload(1);
            var motion=Shader.GetGlobalVector(Drive);
            if(Shader.GetGlobalVector(Circuit).x!=1 || Abs(motion.x-Contact)>.0001f ||
               motion.y<=0 || Abs(motion.z*motion.z+motion.w*motion.w-1)>.0001f)
                throw new System.InvalidOperationException("Machine clock "+map);
        }
        finally{c.motor=saved;c.Upload(c.outage);}
        Debug.Log($"Frontier / Power / OK / map {map} / {c.lamps.Count} light points, outage, motor stop and recovery");
    }
#endif
}
}
