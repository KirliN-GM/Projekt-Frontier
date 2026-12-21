namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Reuse the same grip, arm solver and class gestures as the field model. Only
// copied bones are passed in. No controller, cooldown or inventory is needed.
public sealed partial class ScoutMotion
{
    internal static void Demonstrate(FrontierRole role, Transform body, Transform spine, Transform head,
        Transform[] arms, Transform[] elbows, Transform[] hands, float time, float active,bool inspect=false)
    {
        bool titan=role==FrontierRole.Heavy;
        float phase=Mathf.Clamp01((time-.09f)/1.16f);
        var pose=SampleCue(titan?Gesture.Orb:Gesture.Special,role,phase,0);
        float w=inspect?0:pose.weight;
        var frame=body.rotation;
        bool firing=titan || role==FrontierRole.Assault;
        float ready=firing?active:0;
        float kick=titan?active*(.5f+.5f*Mathf.Cos(time*48)):0;
        spine.localRotation*=Quaternion.Euler(w*pose.pitch+ready*7,w*pose.yaw-ready*6,0);
        head.localRotation*=Quaternion.Euler(-.33f*w*pose.pitch-ready*6,-.42f*w*pose.yaw-ready*7,0);
        // Keep the gun aligned with both wrists when the pilot settles into aim.
        var grip=titan?new Vector3(.455f,-.347f,.365f):new Vector3(.121f,-.211f,.348f);
        var raised=titan?new Vector3(.49f,-.18f,.398f):new Vector3(.145f,-.133f,.386f);
        grip=Vector3.Lerp(grip,raised,ready)-Vector3.forward*(.031f*kick);
        var angle=Quaternion.Slerp(titan?Quaternion.Euler(7,9,-4):Quaternion.Euler(12,-13,-6),
            Quaternion.Euler(-2*kick,-6,0),ready);
        if(inspect)
        {
            // Present the profile across the waist, leaving the face shield
            // and upper cuirass readable even on the smaller class card.
            grip=titan?new Vector3(.35f,-.27f,.365f):new Vector3(.176f,-.292f,.302f);
            angle=titan?Quaternion.Euler(10,-32,-5):Quaternion.Euler(18,-50,-6);
        }
        AlignGrip(role,false,-1,0,ref grip,ref angle,out var contact,out var palm);
        var right=angle*ScoutGear.PalmRotation;
        var left=angle*palm;
        var support=angle*contact-left*ScoutGear.Socket;
        var trigger=-(right*ScoutGear.Socket);
        var shoulder=Quaternion.Inverse(frame)*(arms[1].position-arms[0].position)*.5f;
        float Span(int i)=>elbows[i].localPosition.magnitude+hands[i].localPosition.magnitude-.013f;
        grip=FitGrip(grip,-support-shoulder,Span(0),shoulder-trigger,Span(1));
        var point=Vector3.Lerp(grip+support+shoulder,pose.hand*Span(0),w);
        var hand=Quaternion.LookRotation(pose.hand)*Quaternion.AngleAxis(pose.roll,Vector3.forward)*Quaternion.Euler(-90,0,0);
        SolveArm(0,frame*point,frame*Quaternion.Slerp(left,hand,w),frame,spine,arms,elbows,hands,0);
        SolveArm(1,frame*(grip+trigger-shoulder),frame*right,frame,spine,arms,elbows,hands,0);
    }
}

internal sealed partial class ScoutGear
{
    internal static Mesh PortraitWeapon(FrontierRole role,GearBag bag,out Mesh wheel)
    {
        var b=new Builder();
        wheel=null;
        BuildWeapon(b,role,bag);
        if(role==FrontierRole.Heavy)
        {
            BuildYoke(b);
            bool laser=bag?.Definition.category==GearKind.Laser;
            if(laser)Arc(b,-.234f,Axis-.031f,-.075f,.114f,.001f,.063f,Glow);
            else b.Plate(-.234f,Axis-.04f,.019f,.122f,.137f,.18f,.016f,Graphite);
            var barrels=new Builder();
            BuildRotor(barrels,laser);
            wheel=barrels.ToMesh("Preview / barrel cluster");
        }
        else
        {
            b.Plate(0,-.041f,.084f,.052f,.13f,.069f,.006f,Gunmetal);
        }
        return b.ToMesh("Preview / "+(bag?.Current.id??GearLibrary.Starter(role)));
    }

    internal static Mesh PortraitDrone()
    {
        var b=new Builder();
        b.Loft(Gunmetal,new Ring(0,0,-.142f,.072f,.035f),new Ring(0,0,-.086f,.11f,.058f),
            new Ring(0,0,.066f,.11f,.062f),new Ring(0,0,.106f,.064f,.046f));
        b.Plate(0,.038f,0,.168f,.056f,.204f,.023f,Ceramic);
        b.Plate(0,-.024f,.103f,.066f,.047f,.036f,.013f,Graphite);
        b.Plate(0,-.022f,.122f,.041f,.022f,.004f,.007f,Glow);
        for(int s=-1;s<=1;s+=2)
        {
            b.Plate(s*.123f,0,0,.118f,.024f,.068f,.006f,Graphite);
            b.Plate(s*.18f,.002f,0,.082f,.064f,.194f,.021f,Ceramic);
            b.Plate(s*.18f,-.028f,0,.068f,.016f,.173f,.006f,Glow);
            for(int i=-1;i<=1;i++)b.Plate(s*.18f,.035f,.04f*i,.057f,.005f,.017f,.004f,Gunmetal);
        }
        return b.ToMesh("Preview / Guardian");
    }
}

public sealed partial class PilotPreview
{
    const float Period=4.2f;
    readonly Transform[] elbows=new Transform[2],hands=new Transform[2];
    SkinnedMeshRenderer skin;
    Transform weapon,rotor,guardian;
    MeshRenderer weaponSkin;
    SkinnedMeshRenderer armor;
    MeshRenderer spare;
    Material equipment,normal,veil;
    Mesh weaponMesh,rotorMesh,droneMesh,signals;
    float height;
    bool hidden;
    readonly List<Vector3> corners=new(),uvs=new();
    readonly List<Color> tints=new();
    readonly List<int> indices=new();

    Transform Part(Transform parent,Mesh mesh,Material mat)
    {
        var t=Child(parent,mesh.name);
        t.gameObject.AddComponent<MeshFilter>().sharedMesh=mesh;
        var r=t.gameObject.AddComponent<MeshRenderer>();
        r.sharedMaterial=mat;
        r.shadowCastingMode=ShadowCastingMode.Off;
        r.receiveShadows=false;
        r.lightProbeUsage=LightProbeUsage.Off;
        r.reflectionProbeUsage=ReflectionProbeUsage.Off;
        return t;
    }

    void Dress(GearBag bag,bool ability)
    {
        equipment=new Material(Resources.Load<Shader>("FrontierScout")){name="Preview / weapon"};
        ScoutGear.SetCatalog(equipment,bag);
        normal=skin.sharedMaterial;
        var source=Resources.Load<GameObject>("FrontierRig").GetComponent<global::ScoutMotion>();
        var worn=HeavySculpt.Armor(source,bag);
        if(worn)armor=HeavySculpt.Wear(skin,worn,equipment);
        var secondary=ScoutGear.Reserve(bag);
        if(secondary)
        {
            var mount=Part(spine,secondary,equipment);
            ScoutGear.Holster(mount,pilotRole);
            spare=mount.GetComponent<MeshRenderer>();
        }
        weaponMesh=ScoutGear.PortraitWeapon(pilotRole,bag,out rotorMesh);
        weapon=Part(hands[1],weaponMesh,equipment);
        weaponSkin=weapon.GetComponent<MeshRenderer>();
        weapon.SetLocalPositionAndRotation(ScoutGear.Socket,Quaternion.Inverse(ScoutGear.PalmRotation));
        if(rotorMesh)rotor=Part(weapon,rotorMesh,equipment);
        if(!ability){Pose();return;}
        // Space for the drone, the shield edge and long barrels when rotated.
        lens.fieldOfView=25f;
        if(pilotRole==FrontierRole.Technician)guardian=Part(studio,droneMesh=ScoutGear.PortraitDrone(),equipment);
        if(pilotRole==FrontierRole.Scout)
        {
            var shader=Resources.Load<Shader>("PilotVeil");
            if(shader && shader.isSupported)veil=new Material(shader){name="Preview / camouflage"};
        }
        if(glow)
        {
            signals=new Mesh{name="Preview / projection"};
            signals.MarkDynamic();
            Part(studio,signals,glow).localScale=Vector3.one*height;
        }
        Pose();
    }

    static float Ramp(float t,float a,float b)=>Mathf.SmoothStep(0,1,Mathf.InverseLerp(a,b,t));
    Vector3 Local(Vector3 p)=>studio.InverseTransformPoint(p)/height;

    void AnimateShowcase()
    {
        if(!signals)
        {
            ScoutMotion.Demonstrate(pilotRole,actor,spine,head,shoulders,elbows,hands,0,0,true);
            return;
        }
        float t=Mathf.Repeat(clock,Period);
        float active=Ramp(t,.45f,.97f)*(1-Ramp(t,3.21f,3.84f));
        ScoutMotion.Demonstrate(pilotRole,actor,spine,head,shoulders,elbows,hands,t,active);
        corners.Clear();uvs.Clear();tints.Clear();indices.Clear();
        var hand=Local(hands[0].TransformPoint(ScoutGear.Socket));
        switch(pilotRole)
        {
            case FrontierRole.Scout:Cloak(t,active);break;
            case FrontierRole.Assault:Surge(t,active);break;
            case FrontierRole.Medic:Heal(t,active);break;
            case FrontierRole.Technician:LaunchDrone(t,active,hand);break;
            case FrontierRole.Heavy:Overdrive(t,active);break;
        }
        signals.Clear();
        signals.SetVertices(corners);
        signals.SetUVs(0,uvs);
        signals.SetColors(tints);
        signals.SetTriangles(indices,0,false);
        signals.bounds=new Bounds(Vector3.zero,Vector3.one*3);
    }

    // One dynamic batch. Mode 0 is a soft light, 2 a halo, 3 a solid mark.
    void Quad(Vector3 p,Vector3 x,Vector3 y,Color color,float mode=3)
    {
        int start=corners.Count;
        corners.Add(p-x-y);corners.Add(p+x-y);corners.Add(p+x+y);corners.Add(p-x+y);
        color.a=0;
        for(int i=0;i<4;i++)
        {
            uvs.Add(mode==3 ? new Vector3(0,0,3) : new Vector3(i==0||i==3?-1:1,i<2?-1:1,mode));
            tints.Add(color);
        }
        indices.Add(start);indices.Add(start+1);indices.Add(start+2);
        indices.Add(start);indices.Add(start+2);indices.Add(start+3);
    }

    void Flash(Vector3 p,float r,Color color)=>Quad(p,Vector3.right*r,Vector3.up*r,color,0);
    void Halo(Vector3 p,float r,Color color)=>Quad(p,Vector3.right*r,Vector3.forward*r,color,2);
    void Beam(Vector3 a,Vector3 b,float w,Color color)
    {
        var delta=(b-a)*.5f;
        Quad(a+delta,delta,Vector3.Cross(delta,Vector3.back).normalized*w,color);
    }

    void Cloak(float t,float active)
    {
        var cyan=new Color(.025f,.78f,1);
        bool showVeil=active>.48f;
        if(veil && showVeil!=hidden)
        {
            hidden=showVeil;
            skin.sharedMaterial=hidden?veil:normal;
            weaponSkin.sharedMaterial=hidden?veil:equipment;
            if(armor)armor.sharedMaterial=hidden?veil:equipment;
            if(spare)spare.sharedMaterial=hidden?veil:equipment;
        }
        if(hidden)veil.SetVector("_Carrier",new Vector4(studio.position.y,1f/height,t,active));
        float surge=4*active*(1-active);
        float y=.52f-1.05f*active;
        Halo(Vector3.up*y,.32f,cyan*surge);
        Flash(new Vector3(0,.03f,-.3f),.65f,cyan*(.32f*surge));
        for(int i=0;i<17;i++)
        {
            float k=Mathf.Repeat(i*.618f+t*.47f,1);
            float a=2.4f*i+.5f*t;
            var p=new Vector3(.24f*Mathf.Sin(a),k-.45f,.24f*Mathf.Cos(a));
            Quad(p,Vector3.right*.013f,Vector3.up*.002f,cyan*(active*.7f*Mathf.Sin(Mathf.PI*k)));
        }
    }

    void Surge(float t,float active)
    {
        var fire=new Color(1,.21f,.028f);
        // Three travelling bands of chevrons wind up around the suit.
        for(int i=0;i<6;i++)
        {
            float a=i*Mathf.PI/3+t*1.6f;
            var axis=new Vector3(Mathf.Cos(a),0,Mathf.Sin(a));
            for(int j=0;j<3;j++)
            {
                float k=Mathf.Repeat(t*.84f-j*.085f+i*.29f,1);
                var p=axis*.29f+Vector3.up*(k*.88f-.42f);
                var edge=Vector3.Cross(axis,Vector3.up)*.046f;
                var tint=fire*(active*(1-j*.3f)*Mathf.Sin(k*Mathf.PI));
                Beam(p-edge,p+Vector3.up*.032f,.005f,tint);
                Beam(p+edge,p+Vector3.up*.032f,.005f,tint);
            }
        }
        float beat=Mathf.Repeat(t*1.6f,1);
        Halo(Vector3.down*.46f,.28f+.24f*beat,fire*(active*(1-beat)));
        Flash(Local(spine.position+spine.forward*.17f+spine.up*.17f),.14f,fire*(active*(1-beat)));
    }

    void Heal(float t,float active)
    {
        var green=new Color(.038f,1,.43f);
        var floor=Vector3.down*.462f;
        Halo(floor,.52f,green*active);
        float pulse=Mathf.Repeat(t-.59f,1);
        Halo(floor,.51f*pulse,green*((1-pulse)*active));
        Quad(floor,Vector3.right*.56f,Vector3.forward*.56f,green*(active*.36f),0);
        for(int i=0;i<10;i++)
        {
            float k=Mathf.Repeat(.57f*t+.61f*i,1);
            float angle=2.4f*i+.47f*t;
            float radius=.36f-.13f*k;
            var p=new Vector3(radius*Mathf.Cos(angle),.83f*k-.41f,radius*Mathf.Sin(angle));
            var c=green*(active*Mathf.Sin(Mathf.PI*k));
            Quad(p,Vector3.right*.023f,Vector3.up*.007f,c);
            Quad(p,Vector3.right*.007f,Vector3.up*.023f,c);
            Flash(p,.053f,c*.41f);
        }
    }

    void LaunchDrone(float t,float active,Vector3 hand)
    {
        var blue=new Color(.065f,.44f,1);
        var hover=new Vector3(.336f+.056f*Mathf.Cos(t*3),.28f+.026f*Mathf.Sin(t*5),-.11f);
        var dest=Vector3.Lerp(hand+Vector3.up*.055f,hover,Ramp(t,.48f,1.34f));
        guardian.SetLocalPositionAndRotation(dest*height,Quaternion.Euler(9,203+Mathf.Sin(t*3)*14,6*Mathf.Cos(t*4)));
        guardian.localScale=Vector3.one*active;
        Flash(dest,.21f,blue*(.36f*active));
        for(int i=-1;i<=1;i+=2)
            Flash(Local(guardian.TransformPoint(i*.18f,-.044f,0)),.065f,blue*active);
        // The beam catches incoming fire at the shield perimeter.
        float shield=active*Ramp(t,.88f,1.32f);
        if(shield<=0)return;
        var center=new Vector3(0,.026f,.06f);
        Quad(center,Vector3.right*.52f,Vector3.up*.52f,blue*(.3f*shield),2);
        float k=Mathf.Repeat((t-1.42f)*1.58f,1);
        var end=new Vector3(-.413f,.18f,-.08f);
        var from=Vector3.Lerp(new Vector3(-.72f,.31f,-.06f),end,Ramp(k,0,.49f));
        if(k<.49f)Beam(from,from+new Vector3(-.091f,.035f,0),.005f,new Color(1,.31f,.06f)*shield);
        float pulse=shield*Ramp(k,.29f,.49f)*(1-Ramp(k,.48f,.94f));
        Beam(dest,end,.002f,blue*pulse);
        Flash(end,.17f,blue*pulse);
    }

    void Overdrive(float t,float active)
    {
        var hot=new Color(1,.30f,.032f);
        var axis=Vector3.down*.18f;
        // Spin up, hold and coast to a complete number of revolutions.
        float rotation=Ramp(t,.55f,3.8f)*360*10;
        var spin=Quaternion.AngleAxis(rotation,Vector3.forward);
        rotor.SetLocalPositionAndRotation(axis-spin*axis,spin);
        equipment.SetFloat("_Vitality",1-.91f*active);
        if(fabric && fabric.HasProperty("_RescueState"))
            fabric.SetVector("_RescueState",new Vector4(active,0,0,t));
        float burst=Ramp(t,1.05f,1.28f)*(1-Ramp(t,2.88f,3.23f));
        float angle=(Mathf.Repeat(rotation+30,60)-30)*Mathf.Deg2Rad;
        var p=Local(weapon.TransformPoint(-.091f*Mathf.Sin(angle),-.18f+.091f*Mathf.Cos(angle),.789f));
        Flash(p,.139f,hot*burst);
        for(int i=0;i<2;i++)
        {
            float k=Mathf.Repeat(t*4+i*.5f,1);
            var shot=p+weapon.forward*(k*.73f);
            Beam(shot,shot+weapon.forward*.13f,.006f,hot*(burst*(1-k)));
        }
        Halo(Vector3.down*.46f,.43f,hot*(active*.7f));
    }

    void ReleaseShowcase()
    {
        if(armor)Destroy(armor.sharedMesh);
        if(spare)Destroy(spare.GetComponent<MeshFilter>().sharedMesh);
        if(weaponMesh)Destroy(weaponMesh);
        if(rotorMesh)Destroy(rotorMesh);
        if(droneMesh)Destroy(droneMesh);
        if(equipment)Destroy(equipment);
        if(veil)Destroy(veil);
        if(signals)Destroy(signals);
    }

#if UNITY_EDITOR
    [UnityEditor.MenuItem("Frontier/Test pokazów umiejętności")]
    public static void CheckAbilities()
    {
        if(!Application.isPlaying)throw new System.InvalidOperationException("Run the ability preview check in Play mode.");
        var selected=HeavyPilot.Role;
        float speed=Time.timeScale;
        int frames=0,models=0;
        var catalog=Resources.Load<GearLibrary>("GearLibrary");
        foreach(FrontierRole role in System.Enum.GetValues(typeof(FrontierRole)))
        {
            var bag=new GearBag{role=role,library=catalog,stock=new BaseStock()};
            var starter=bag.Add(GearLibrary.Starter(role),Grade.Common);
            bag.Restore(100);
            foreach(var def in catalog.entries)
            {
                if(!GearLibrary.CanWield(role,def.category) || def.id==starter.id)continue;
                var gun=bag.Add(def.id,Grade.Rare);
                bag.Assign(gun,false,100);
                var mesh=ScoutGear.PortraitWeapon(role,bag,out var barrels);
                try
                {
                    if(!mesh.HasVertexAttribute(VertexAttribute.TexCoord0) || !mesh.name.EndsWith(gun.id) ||
                        mesh.bounds.size.z<.3f || mesh.bounds.size.z>1.3f)
                        throw new System.InvalidOperationException("Missing weapon profile: "+gun.id);
                    models++;
                }
                finally{Destroy(mesh);if(barrels)Destroy(barrels);}
            }
            bag.Assign(starter,true,100);
            for(int i=0;i<6;i++)
            {
                var piece=new ArmorCopy(i,5-i,GearLibrary.ArmorClass(role));
                bag.stock.AddPiece(piece);
                bag.Wear(piece,100);
            }
            var host=new GameObject("Preview check",typeof(RectTransform));
            try
            {
                var rect=(RectTransform)host.transform;
                rect.sizeDelta=new Vector2(700,560);
                ShowAbility(rect,role,bag);
                var view=host.GetComponentInChildren<PilotPreview>();
                if(!view.armor || !view.spare || !view.equipment.GetTexture("_Catalog") ||
                    view.spare.transform.parent!=view.spine || view.weapon.parent!=view.hands[1])
                    throw new System.InvalidOperationException("Missing fitted gear: "+role);
                var joints=new HashSet<int>();
                foreach(var weight in view.armor.sharedMesh.boneWeights)
                    joints.Add(weight.boneIndex0);
                if(joints.Count<14 || !joints.Contains(System.Array.IndexOf(view.skin.bones,view.head)))
                    throw new System.InvalidOperationException("Incomplete skinned armor: "+role);
                if(!view.signals || !view.weapon || !view.skin.sharedMesh ||
                    view.studio.GetComponentInChildren<Collider>() || view.studio.GetComponentInChildren<PlayerHealth>() ||
                    view.studio.GetComponentInChildren<ScoutMotion>() || view.studio.GetComponentInChildren<WeaponShooting>())
                    throw new System.InvalidOperationException("Invalid ability preview: "+role);
                var start=view.actor.InverseTransformPoint(view.hands[0].position);
                float motion=0;
                for(int i=0;i<=84;i++)
                {
                    view.clock=i*.05f;
                    view.Pose();
                    motion=Mathf.Max(motion,Vector3.Distance(start,view.actor.InverseTransformPoint(view.hands[0].position)));
                    if(!float.IsFinite(motion) || !float.IsFinite(view.weapon.position.y))
                        throw new System.InvalidOperationException("Invalid wrist position: "+role);
                    if(i==40 && (view.signals.vertexCount<4 || (role==FrontierRole.Scout && !view.hidden) ||
                        (role==FrontierRole.Technician && view.guardian.localScale.x<.9f) ||
                        (role==FrontierRole.Heavy && !view.rotor)))
                        throw new System.InvalidOperationException("Missing class ability: "+role);
                    frames++;
                }
                if(motion<.066f || view.hidden || HeavyPilot.Role!=selected || Time.timeScale!=speed)
                    throw new System.InvalidOperationException("Preview motion or class isolation failed: "+role);
                host.SetActive(false);
                if(view.studio.gameObject.activeSelf)throw new System.InvalidOperationException("Studio camera still active.");
            }
            finally{host.SetActive(false);Destroy(host);}
        }
        Debug.Log($"Frontier / ability previews / OK / 5 classes, {frames} frames, isolation, looping, cleanup");
        Debug.Log($"Frontier / 3D loadouts / OK / {models} alternative weapon mounts, 5 classes, 6 armor slots, active and reserve");
    }
#endif
}
}
