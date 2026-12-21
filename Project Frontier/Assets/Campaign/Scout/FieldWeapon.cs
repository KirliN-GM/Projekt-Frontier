namespace Frontier.Campaign
{
using UnityEngine;

internal sealed partial class ScoutGear
{
    // One overview atlas supplies every playable weapon model. Sights, feeds
    // and finish strips are part of the original rig's separate animation.
    internal static void SetCatalog(Material material,GearBag bag)
    {
        if(bag==null || !bag.Definition.model)return;
        var source=bag.Definition.model.GetComponent<MeshRenderer>();
        if(source && source.sharedMaterial)material.SetTexture("_Catalog",source.sharedMaterial.mainTexture);
    }

    sealed partial class Builder
    {
        Vector3[] profile;
        // Remap the forged mesh's longitudinal axis to the fixed sockets.
        // Match the muzzle with the shot flash regardless of the stock length.
        internal bool Profile(GearDefinition def,GearCopy gun,FrontierRole role,bool spare)
        {
            if(!def.model || !def.model.TryGetComponent<MeshFilter>(out var filter))return false;
            var mesh=filter.sharedMesh;
            if(!mesh || !mesh.isReadable || mesh.vertexCount==0)return false;
            var vertices3D=mesh.vertices;
            var uv=mesh.uv;
            if(uv.Length!=vertices3D.Length)return false;
            var bounds=mesh.bounds;
            bool titan=role==FrontierRole.Heavy;
            // Cyclone is drawn facing left on the source sheet.
            float dir=gun.id=="Cyclone"?-1:1;
            float end=dir>0?bounds.max.z:-bounds.min.z;
            float yMin=float.PositiveInfinity,yMax=float.NegativeInfinity;
            foreach(var p in vertices3D)if(end-p.z*dir<.001f)
            {
                yMin=Mathf.Min(yMin,p.y);
                yMax=Mathf.Max(yMax,p.y);
            }
            float bore=(yMin+yMax)*.5f;
            float rear=titan?-.205f:role==FrontierRole.Medic?-.125f:-.191f;
            float front=titan?(def.category==GearKind.Laser?.719f:.36f):Muzzle(role);
            float length=spare?Mathf.Clamp(bounds.size.z*.635f,.38f,.925f):front-rear;
            float width=spare?.085f:titan?.30f:role==FrontierRole.Technician?.166f:.096f;
            float height=spare?.171f:titan?.28f:.214f;
            float yScale=Mathf.Min(height/bounds.size.y,spare?.64f:titan?1.12f:.91f);
            var dye=gun.work.livery>0?ArmoryBench.Paint(gun.work.livery):new Color32(255,97,46,255);
            profile=new Vector3[uv.Length];
            for(int i=0;i<vertices3D.Length;i++)
            {
                var p=vertices3D[i];
                float z=(end-p.z*dir)*length/bounds.size.z;
                float y=spare?(p.y-bounds.center.y)*yScale:(p.y-bore)*yScale+(titan?Axis:.107f);
                Add(new Vector3(p.x*dir*width/bounds.size.x,y,(spare?length*.5f:front)-z),dye);
                profile[i]=new Vector3(uv[i].x,uv[i].y,1);
            }
            indices.AddRange(mesh.triangles);
            return true;
        }
    }

    // Keep the hand-sculpted starter weapons. The other models use their
    // actual loadout meshes with a rig-specific adapter and a live magazine.
    static void BuildWeapon(Builder b,FrontierRole role,GearBag bag)
    {
        bool titan=role==FrontierRole.Heavy;
        var gun=bag?.Current;
        bool custom=gun!=null && gun.id!=GearLibrary.Starter(role) && b.Profile(bag.Definition,gun,role,false);
        if(!custom)
        {
            if(titan)BuildHousing(b);
            else BuildEmitter(b,role);
        }
        else if(titan)
        {
            b.Plate(0,0,0,.19f,.034f,.042f,.011f,Graphite);
            for(int i=-1;i<=1;i+=2)
                b.Plate(.09f*i,-.063f,0,.037f,.133f,.064f,.011f,Alloy);
            b.Plate(0,Axis,.026f,.307f,.163f,.157f,.025f,Gunmetal);
            b.Plate(-.172f,Axis-.025f,.019f,.035f,.152f,.203f,.012f,Recess);
            Arc(b,0,Axis,.237f,.303f,.015f,.149f,Gunmetal);
            Arc(b,0,Axis,.271f,.286f,.139f,.155f,Glow);
            for(int j=0;j<4;j++)Arc(b,0,Axis,.228f,.313f,.15f,.166f,Alloy,7+j*90,76,6);
        }
        else
        {
            // Fixed receiver. Leave the underside open for the sliding feed.
            b.Plate(0,0,0,.038f,.143f,.053f,.007f,Graphite);
            b.Plate(0,.067f,.106f,.071f,.058f,.298f,.013f,Gunmetal);
            b.Plate(0,.045f,.084f,.073f,.035f,.09f,.008f,Alloy);
            b.Plate(0,.034f,.197f,.081f,.042f,.137f,.012f,Graphite);
            float end=Muzzle(role);
            Arc(b,0,.107f,end-.039f,end,.014f,.027f,Graphite);
            Arc(b,0,.107f,end,end+.002f,.002f,.014f,Glow);
            if(role==FrontierRole.Scout)
            {
                b.Plate(0,.177f,.043f,.029f,.055f,.151f,.009f,Graphite);
                Arc(b,0,.204f,-.104f,.192f,.003f,.029f,Gunmetal);
                Arc(b,0,.204f,-.123f,-.098f,.013f,.037f,Alloy);
                Arc(b,0,.204f,.149f,.202f,.023f,.037f,Alloy);
                Arc(b,0,.204f,.2f,.203f,.002f,.023f,Glow);
            }
        }
        if(gun==null)return;
        b.PaintShell(gun.work.livery);
        var trim=HeavySculpt.Finish((int)gun.grade);
        float z=titan?.276f:Muzzle(role)-.033f;
        float radius=titan?.17f:role==FrontierRole.Technician?.08f:.038f;
        Arc(b,0,titan?Axis:.107f,z,z+.012f,radius*.61f,radius,trim);
        for(int i=0;i<Mathf.Clamp(gun.stars,0,5);i++)
            b.Plate(0,titan?.019f:.177f,(titan?.117f:-.013f)+i*.012f,
                titan?.054f:.032f,.009f,.007f,.002f,trim);
    }

    static void BuildRotor(Builder b,bool laser)
    {
        if(!laser){BuildWheel(b);return;}
        // Optical iris uses the original six flash positions and spindle.
        for(int i=0;i<6;i++)
        {
            float a=60*i;
            Arc(b,0,Axis,.304f,.71f,.108f,.123f,Alloy,a+4,29,4);
            Arc(b,0,Axis,.346f,.678f,.121f,.127f,Glow,a+13,11,3);
            Arc(b,0,Axis,.641f,.747f,.085f,.133f,Gunmetal,a+5,43,6);
            float x=-.091f*Mathf.Sin(a*Mathf.Deg2Rad),y=Axis+.091f*Mathf.Cos(a*Mathf.Deg2Rad);
            Arc(b,x,y,.726f,.779f,.002f,.033f,Gunmetal,0,360,10);
            Arc(b,x,y,.779f,.782f,.001f,.024f,Glow,0,360,10);
        }
        Arc(b,0,Axis,.709f,.756f,.046f,.084f,Graphite);
        Arc(b,0,Axis,.712f,.759f,.001f,.045f,Glow);
    }

    internal static Mesh Reserve(GearBag bag,bool primary=false)
    {
        var gun=primary?bag?.Current:bag?.Side;
        if(gun==null)return null;
        var b=new Builder();
        if(!b.Profile(bag.library.Find(gun.id),gun,bag.role,true))return null;
        b.Plate(0,.015f,0,.11f,.141f,.058f,.012f,Gunmetal);
        b.Plate(0,.015f,0,.114f,.15f,.018f,.004f,HeavySculpt.Finish((int)gun.grade));
        return b.ToMesh("Sling / "+gun.id);
    }

    internal static void Holster(Transform t,FrontierRole role,bool primary=false)
    {
        // Muzzle down on the left. The active weapon swings around the right shoulder.
        bool titan=role==FrontierRole.Heavy;
        float side=primary?1:-1;
        t.SetLocalPositionAndRotation(new Vector3(side*(titan?.242f:.192f),.16f,titan?-.337f:-.294f),
            Quaternion.AngleAxis(-12*side,Vector3.forward)*Quaternion.Euler(90,0,90*side));
    }
}
}
