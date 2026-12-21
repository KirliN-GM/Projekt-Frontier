namespace Frontier.Campaign
{
using UnityEngine;

// The third power shares one readiness timer per life of the mission.
// Swapping suits clears the old effect but cannot reset the timer.
internal sealed class PilotSkill
{
    readonly WeaponShooting gun;
    readonly PlayerMovement motor;
    readonly PlayerHealth hp;
    float expires,readyAt;
    Vector3 anchor;
    Material light;
    GameObject field;
    Transform drone;

    public PilotSkill(WeaponShooting source,PlayerMovement mover)
    {
        gun=source;motor=mover;
        hp=motor.GetComponent<PlayerHealth>();
    }

    bool Live => hp && !hp.IsDead && motor && motor.isActiveAndEnabled && gun &&
        gun.isActiveAndEnabled && !MissionTravel.Busy && !ShuttleFlight.Active;
    public bool Active => field && Live && Time.time<expires;
    public float Remaining => Mathf.Max(0,(Active?expires:readyAt)-Time.time);
    public bool Ready => Live && !HeavyPilot.Selected && !motor.IsDodging &&
        Time.timeScale>0 && Time.time>=readyAt;

    public void Activate()
    {
        if(!Ready)return;
        Stop();
        var role=HeavyPilot.Role;
        var spec=HeavyPilot.Spec(role);
        expires=Time.time+spec.duration;
        readyAt=Time.time+spec.cooldown;
        ScoutMotion.PlayGesture(motor, ScoutMotion.Gesture.Special);
        anchor=motor.transform.position;
        field=new GameObject(spec.Name);
        field.transform.position=anchor;
        if(role!=FrontierRole.Medic)field.transform.SetParent(motor.transform,true);
        HangarSignals.Emit(HangarSignals.Cue.OrbCast);

        var source=Resources.Load<Material>("Medic");
        if(!source)return;
        Color tint=role switch
        {
            FrontierRole.Scout=>new Color(.12f,.85f,1),
            FrontierRole.Assault=>new Color(1,.34f,.09f),
            FrontierRole.Medic=>new Color(.18f,1,.48f),
            _=>new Color(.26f,.58f,1)
        };
        light=new Material(source){name="Class aura"};
        light.SetTexture("_BaseMap",Texture2D.whiteTexture);
        light.SetColor("_BaseColor",tint);
        light.EnableKeyword("_EMISSION");
        light.SetColor("_EmissionColor",tint*2f);
        var ring=field.AddComponent<LineRenderer>();
        ring.sharedMaterial=light;
        ring.useWorldSpace=false;
        ring.loop=true;
        ring.positionCount=64;
        ring.widthMultiplier=.053f;
        ring.shadowCastingMode=UnityEngine.Rendering.ShadowCastingMode.Off;
        ring.receiveShadows=false;
        float radius=role==FrontierRole.Medic ? 3.5f : .78f;
        for(int i=0;i<ring.positionCount;i++)
        {
            float angle=i*Mathf.PI/32f;
            ring.SetPosition(i,new Vector3(radius*Mathf.Cos(angle),.09f-motor.groundHeight,radius*Mathf.Sin(angle)));
        }
        if(role!=FrontierRole.Technician)return;
        drone=new GameObject("Guardian").transform;
        drone.SetParent(field.transform,false);
        var frame=Resources.Load<Material>("Technician");
        void Part(Vector3 p,Vector3 scale,bool lit)
        {
            var obj=GameObject.CreatePrimitive(PrimitiveType.Sphere);
            var col=obj.GetComponent<Collider>();
            col.enabled=false;
            Object.Destroy(col);
            obj.transform.SetParent(drone,false);
            obj.transform.localPosition=p;
            obj.transform.localScale=scale;
            obj.GetComponent<MeshRenderer>().sharedMaterial=lit || !frame ? light : frame;
        }
        Part(Vector3.zero,new Vector3(.66f,.38f,.51f),false);
        Part(Vector3.forward*.22f,Vector3.one*.16f,true);
        for(int side=-1;side<=1;side+=2)
        {
            Part(Vector3.right*(.43f*side),new Vector3(.43f,.09f,.47f),true);
            Part(Vector3.right*(.43f*side),new Vector3(.39f,.17f,.42f),false);
        }
        MoveDrone();
    }

    void MoveDrone() => drone.localPosition=new Vector3(1.05f,1.42f+.14f*Mathf.Sin(Time.time*4f),-.48f);

    public void Tick()
    {
        if(!field)return;
        if(!Active){Stop();return;}
        if(Time.timeScale<=0)return;
        if(HeavyPilot.Role==FrontierRole.Medic && (motor.transform.position-anchor).sqrMagnitude<=12.25f)
            hp.FieldAid(hp.MaxHealth*.06f*Time.deltaTime);
        if(drone)MoveDrone();
    }

    public void Stop()
    {
        if(field){field.SetActive(false);Object.Destroy(field);}
        if(light)Object.Destroy(light);
        light=null;
        field=null;
        drone=null;
        expires=0;
    }
}
}
