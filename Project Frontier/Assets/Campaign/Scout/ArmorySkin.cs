namespace Frontier.Campaign
{
using UnityEngine;
using System.Collections.Generic;

internal sealed partial class ScoutGear
{
    [SerializeField] List<MeshRenderer> plates=new();
    [SerializeField] int primaryFinish,cycloneFinish,gloveFinish,fistFinish;
    [SerializeField] FrontierRole emitterRole;
    [System.NonSerialized] PlayerProgression pilot;
    [System.NonSerialized] GearBag dressedBag;
    [System.NonSerialized] int revision;
    [System.NonSerialized] bool dressedHeavy;
    [System.NonSerialized] int handFinish;

    // Check revision rather than scanning hundreds of armor copies each frame.
    // Always use the actual primary weapon, also after swapping with the sidearm.
    void ApplyWorkshop(PlayerHealth health)
    {
        if(!pilot && !health.TryGetComponent(out pilot))return;
        var bag=pilot.Gear;
        if(bag==null || (uint)bag.active>=bag.items.Count)return;
        if(dressedBag!=bag || revision!=bag.outfitRevision || dressedHeavy!=heavy)
        {
            dressedBag=bag;
            revision=bag.outfitRevision;
            dressedHeavy=heavy;
            if(heavy && laserHousing!=(bag.Definition.category==GearKind.Laser))
            {
                laserHousing=bag.Definition.category==GearKind.Laser;
                cycloneFinish=-1;
            }
            RemovePlates();
            var rig=body.GetComponent<ScoutMotion>();
            for(int slot=0;slot<6;slot++)
            {
                int finish=bag.Worn(slot)?.work.livery??0;
                if(slot==3)handFinish=finish;
                if(finish!=0 && rig)BuildPlates(rig,slot,finish);
            }
            ShowPlates();
        }
        int paint=bag.Current.work.livery;
        if(heavy)
        {
            if(cycloneFinish!=paint)Refinish(cyclone,ref cycloneFinish,paint,BuildHousing);
            if(fist && fistFinish!=handFinish)Refinish(fist,ref fistFinish,handFinish,BuildProsthetic);
        }
        else
        {
            if(emitterRole!=HeavyPilot.Role)
            {
                emitterRole=HeavyPilot.Role;
                primaryFinish=-1;
            }
            if(primaryFinish!=paint)Refinish(aurora,ref primaryFinish,paint,BuildEmitter);
            if(glove && gloveFinish!=handFinish)
                Refinish(glove.GetComponent<MeshRenderer>(),ref gloveFinish,handFinish,BuildGlove);
        }
    }

    void Refinish(MeshRenderer renderer,ref int previous,int finish,System.Action<Builder> build)
    {
        if(!renderer || previous==finish)return;
        var shape=new Builder();
        build(shape);
        if(renderer==fist)shape.Translate(Vector3.up*Axis);
        shape.PaintShell(finish);
        var filter=renderer.GetComponent<MeshFilter>();
        var old=filter.sharedMesh;
        filter.sharedMesh=shape.ToMesh(renderer.name);
        owned.Add(filter.sharedMesh);
        if(owned.Remove(old))Object.Destroy(old);
        previous=finish;
    }

    void ShowPlates()
    {
        foreach(var plate in plates)if(plate)plate.enabled=!view && !cloaked;
    }

    void RemovePlates()
    {
        foreach(var plate in plates)
        {
            if(!plate)continue;
            plate.enabled=false;
            var mesh=plate.GetComponent<MeshFilter>().sharedMesh;
            if(owned.Remove(mesh))Object.Destroy(mesh);
            Object.Destroy(plate.gameObject);
        }
        plates.Clear();
    }

    // Socket-local shells follow the existing animated joints. A colored face,
    // a dark bevel and a signal strip sit on top of the pilot's existing suit.
    void BuildPlates(ScoutMotion rig,int slot,int paint)
    {
        void Shell(Transform bone,Vector3 position,Vector3 dimensions,float turn=0)
        {
            if(!bone)return;
            var b=new Builder();
            float w=dimensions.x,h=dimensions.y,d=dimensions.z;
            float cut=Mathf.Min(w,h)*.18f;
            b.Plate(0,0,0,w,h,d,cut,Black);
            b.Plate(0,0,d*.46f,w*.94f,h*.90f,.018f,cut,Enamel);
            b.Plate(0,h*.13f,d*.46f+.010f,w*.76f,h*.115f,.004f,.003f,Graphite);
            b.Plate(-w*.24f,h*.13f,d*.46f+.013f,w*.18f,h*.058f,.003f,.001f,Glow);
            b.PaintShell(paint);
            var plate=Attach(b,"Armory "+slot,bone);
            plate.transform.localPosition=position;
            plate.transform.localRotation=Quaternion.Euler(0,turn,0);
            plates.Add(plate);
        }
        switch(slot)
        {
            case 0:
                for(int s=-1;s<=1;s+=2)
                    Shell(rig.head,new Vector3(s*.112f,.116f,-.015f),new Vector3(.116f,.128f,.063f),90*s);
                break;
            case 1:
                for(int s=-1;s<=1;s+=2)
                    Shell(rig.chest,new Vector3(s*(heavy?.135f:.088f),.211f,heavy?.17f:.123f),
                        new Vector3(heavy?.228f:.164f,.158f,.085f),s*13);
                break;
            case 5:
                Shell(rig.chest,new Vector3(0,.224f,heavy?-.247f:-.25f),new Vector3(.214f,.211f,.047f),180);
                break;
            default:
                for(int i=0;i<2;i++)
                {
                    float s=i==0?-1:1;
                    if(slot==2)Shell(rig.feet[i],new Vector3(0,-.045f,heavy?.214f:.165f),
                        new Vector3(heavy?.222f:.144f,.087f,.076f));
                    if(slot==3)Shell(rig.hands[i],new Vector3(s*(heavy?.061f:.044f),-.060f,0),
                        new Vector3(.10f,.087f,.035f),s*90);
                    if(slot==4)Shell(rig.thighs[i],new Vector3(s*(heavy?.034f:.013f),heavy?-.384f:-.298f,heavy?.119f:.093f),
                        new Vector3(heavy?.187f:.142f,.181f,.062f),s*9);
                }
                break;
        }
    }
}
}
