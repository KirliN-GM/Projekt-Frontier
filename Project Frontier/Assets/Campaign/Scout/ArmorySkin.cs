namespace Frontier.Campaign
{
using UnityEngine;

internal sealed partial class ScoutGear
{
    [SerializeField] SkinnedMeshRenderer plates;
    [SerializeField] MeshRenderer reserve;
    [SerializeField] int primaryFinish,cycloneFinish,gloveFinish,fistFinish;
    [SerializeField] FrontierRole emitterRole;
    [System.NonSerialized] PlayerProgression pilot;
    [System.NonSerialized] GearBag dressedBag;
    [System.NonSerialized] int revision;
    [System.NonSerialized] int handFinish;
    [System.NonSerialized] GearCopy fitted,stowed;
    [System.NonSerialized] int stars,reserveFinish;
    [SerializeField] int[] fittedArmor=new int[6];

    // Listen to the accepted kit revision. Saving the game, switching guns or
    // changing an inactive pilot should not recreate the same six plates.
    void ApplyWorkshop(PlayerHealth health)
    {
        if(!pilot && !health.TryGetComponent(out pilot))return;
        var bag=pilot.Gear;
        if(bag==null || (uint)bag.active>=bag.items.Count)return;
        if(dressedBag!=bag || revision!=bag.outfitRevision || emitterRole!=bag.role)
        {
            bool reset=dressedBag!=bag || emitterRole!=bag.role;
            dressedBag=bag;
            revision=bag.outfitRevision;
            emitterRole=bag.role;
            var rig=body.GetComponent<ScoutMotion>();
            bool replace=reset;
            for(int slot=0;slot<6;slot++)
            {
                var part=bag.Worn(slot);
                int finish=part==null?0:1+part.grade+part.work.livery*6;
                if(slot==3)handFinish=part==null?0:part.work.livery==0?6+part.grade:part.work.livery;
                replace|=finish!=fittedArmor[slot];
                fittedArmor[slot]=finish;
            }
            if(replace)
            {
                RemovePlates();
                var mesh=HeavySculpt.Armor(rig,bag);
                if(mesh)
                {
                    plates=HeavySculpt.Wear(body,mesh,surface);
                    owned.Add(mesh);
                }
            }

            var side=bag.Side;
            int sidePaint=side?.work.livery??0;
            if(reset || side!=stowed || reserveFinish!=sidePaint)
            {
                RemoveReserve();
                stowed=side;
                reserveFinish=sidePaint;
                var mesh=Reserve(bag);
                if(mesh)
                {
                    reserve=Attach(mesh,mesh.name,rig.chest);
                    Holster(reserve.transform,bag.role);
                }
            }
            int paint=bag.Current.work.livery;
            if(reset || fitted!=bag.Current || stars!=bag.Current.stars || paint!=(heavy?cycloneFinish:primaryFinish))
            {
                SetCatalog(surface,bag);
                fitted=bag.Current;
                stars=fitted.stars;
                var shape=new Builder();
                BuildWeapon(shape,bag.role,bag);
                ReplaceMesh(emitter,shape.ToMesh("Primary / "+fitted.id));
                if(heavy)
                {
                    cycloneFinish=paint;
                    bool optical=bag.Definition.category==GearKind.Laser;
                    if(laserHousing!=optical)
                    {
                        laserHousing=optical;
                        var wheel=new Builder();
                        BuildRotor(wheel,optical);
                        ReplaceMesh(rotor,wheel.ToMesh(rotor.name));
                    }
                }
                else primaryFinish=paint;
            }
            ShowPlates();
        }
        if(heavy)
        {
            if(fist && fistFinish!=handFinish)Refinish(fist,ref fistFinish,handFinish,BuildProsthetic);
        }
        else if(glove && gloveFinish!=handFinish)
            Refinish(glove.GetComponent<MeshRenderer>(),ref gloveFinish,handFinish,BuildGlove);
    }

    void Refinish(MeshRenderer renderer,ref int previous,int finish,System.Action<Builder> build)
    {
        if(!renderer || previous==finish)return;
        var shape=new Builder();
        build(shape);
        if(renderer==fist)shape.Translate(Vector3.up*Axis);
        shape.PaintShell(finish);
        ReplaceMesh(renderer,shape.ToMesh(renderer.name));
        previous=finish;
    }

    void ReplaceMesh(MeshRenderer renderer,Mesh mesh)
    {
        var filter=renderer.GetComponent<MeshFilter>();
        var old=filter.sharedMesh;
        filter.sharedMesh=mesh;
        owned.Add(mesh);
        if(owned.Remove(old))Object.Destroy(old);
    }

    void ShowPlates()
    {
        if(plates)plates.enabled=!view && !cloaked;
        if(reserve)reserve.enabled=!view && !cloaked;
        if(module)module.enabled=!heavy && !view && !cloaked && fittedArmor[5]==0;
    }

    void RemovePlates()
    {
        if(!plates)return;
        plates.enabled=false;
        if(owned.Remove(plates.sharedMesh))Object.Destroy(plates.sharedMesh);
        Object.Destroy(plates.gameObject);
        plates=null;
    }

    void RemoveReserve()
    {
        if(!reserve)return;
        reserve.enabled=false;
        var mesh=reserve.GetComponent<MeshFilter>().sharedMesh;
        if(owned.Remove(mesh))Object.Destroy(mesh);
        Object.Destroy(reserve.gameObject);
        reserve=null;
    }
}
}
