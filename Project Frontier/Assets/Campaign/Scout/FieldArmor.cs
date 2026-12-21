namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

// Each piece is authored in joint coordinates. One skinned draw for the whole
// outfit, with exactly the same rig indices in a mission, a preview and boarding.
internal sealed partial class HeavySculpt
{
    internal static Mesh Armor(ScoutMotion rig,GearBag bag)=>Armor(bag,rig.GetComponent<SkinnedMeshRenderer>(),
        rig.head,rig.chest,rig.arms,rig.elbows,rig.hands,rig.thighs,rig.calves,rig.feet);
    internal static Mesh Armor(global::ScoutMotion rig,GearBag bag)=>Armor(bag,rig.GetComponent<SkinnedMeshRenderer>(),
        rig.head,rig.chest,rig.arms,rig.elbows,rig.hands,rig.thighs,rig.calves,rig.feet);

    static Mesh Armor(GearBag bag,SkinnedMeshRenderer skin,Transform head,Transform chest,
        Transform[] arms,Transform[] elbows,Transform[] hands,Transform[] thighs,Transform[] calves,Transform[] feet)
    {
        if(bag==null)return null;
        HeavySculpt shape=null;
        for(int slot=0;slot<6;slot++)
        {
            var worn=bag.Worn(slot);
            if(worn==null)continue;
            shape??=new HeavySculpt(skin.bones);
            shape.Equip(worn,bag.role==FrontierRole.Heavy,head,chest,arms,elbows,hands,thighs,calves,feet);
        }
        if(shape==null)return null;
        var mesh=shape.Bake();
        mesh.name="Armory / "+bag.role;
        return mesh;
    }

    internal static SkinnedMeshRenderer Wear(SkinnedMeshRenderer skin,Mesh mesh,Material mat)
    {
        var node=new GameObject(mesh.name){layer=skin.gameObject.layer};
        node.transform.SetParent(skin.transform,false);
        var r=node.AddComponent<SkinnedMeshRenderer>();
        r.sharedMesh=mesh;
        r.sharedMaterial=mat;
        r.bones=skin.bones;
        r.rootBone=skin.rootBone;
        r.localBounds=new Bounds(Vector3.zero,Vector3.one*4.8f);
        r.shadowCastingMode=ShadowCastingMode.Off;
        r.lightProbeUsage=LightProbeUsage.Off;
        r.reflectionProbeUsage=ReflectionProbeUsage.Off;
        r.skinnedMotionVectors=false;
        r.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        return r;
    }

    static readonly Color32 Lens=new(17,44,58,162), Neon=new(12,212,250,208);
    internal static Color32 Finish(int grade,int paint=0)
    {
        Color32 c=paint>0?ArmoryBench.Paint(paint):BaseStock.Colors[Mathf.Clamp(grade,0,5)];
        c.a=139;
        return c;
    }
    void Equip(ArmorCopy piece,bool titan,Transform head,Transform chest,
        Transform[] arms,Transform[] elbows,Transform[] hands,Transform[] thighs,Transform[] calves,Transform[] feet)
    {
        int tier=Mathf.Clamp(piece.grade,0,5);
        var trim=Finish(tier);
        var panel=Finish(tier,piece.work.livery);
        var shell=Color32.Lerp(Joint,panel,.45f);
        bool bulky=piece.weight==ArmorWeight.Heavy;
        float bulk=bulky?1.12f:piece.weight==ArmorWeight.Medium?1f:.93f;
        float scale=(titan?1.24f:bulk)*(1+.014f*tier);
        // Steel borders, contrasting panels and individual bars identify the
        // set even after applying paint in the armory.
        void Guard(Vector3 center,float w,float h,float d,float yaw=0,float roll=0)
        {
            var local=Quaternion.Euler(0,yaw,roll);
            Vector3 Face(float x,float y,float z)=>center+local*P(x*w,y*h,d*.5f+z);
            Plate(Joint,center,w,h,d,roll,yaw);
            Plate(panel,Face(0,0,.002f),.91f*w,.90f*h,.016f,roll,yaw);
            Plate(Lens,Face(0,.1f,.011f),.72f*w,.22f*h,.006f,roll,yaw);
            for(int j=0;j<=tier;j++)
                Plate(j==0?Neon:trim,Face(-.27f+j*.106f,.1f,.015f),.069f*w,.11f*h,.004f,roll,yaw);
            if(bulky || tier>2)Plate(Steel,Face(0,-.34f,.012f),.6f*w,.071f*h,.008f,roll,yaw);
        }
        if(piece.type==0)
        {
            JointAt(head);
            float r=(titan?.145f:.157f)+tier*.002f;
            float y=titan?.115f:.119f;
            // Closed crown, raised brow, recessed face shield and two cheek vents.
            Loft(shell,14,new R(y-.075f,r*.91f,.156f),new R(y-.01f,r,.18f),
                new R(y+.099f,r,.168f),new R(y+.15f,r*.75f,.133f),new R(y+.165f,r*.46f,.082f));
            Plate(panel,P(0,y+.105f,.134f),r*1.93f,.064f,.113f);
            Plate(Rubber,P(0,y+.018f,.152f),r*1.84f,.134f,.092f);
            Plate(Lens,P(0,y+.02f,.194f),r*1.65f,.091f,.035f);
            Plate(Neon,P(0,y+.028f,.213f),r*1.31f,.012f,.008f);
            Plate(panel,P(0,y-.065f,.156f),r*.78f,.094f,.074f);
            for(int j=0;j<3;j++)Plate(Joint,P(0,y-.085f+j*.019f,.193f),.076f,.011f,.008f);
            for(int s=-1;s<=1;s+=2)
            {
                Guard(P(s*r,y,-.015f),.135f,.14f,.053f,90*s);
                Plate(panel,P(s*r*.76f,y-.046f,.132f),.117f,.114f,.081f,12*s,41*s);
                if(tier>=3)Plate(trim,P(s*r*.64f,y+.138f,.003f),.026f,.066f,.2f);
            }
            return;
        }
        if(piece.type==5)
        {
            JointAt(chest);
            float z=titan?-.241f:-.183f;
            Guard(P(0,.197f,z),.26f*scale,.328f,.142f,180);
            Plate(Rubber,P(0,.15f,z-.093f),.068f,.19f,.021f);
            Plate(Light,P(0,.15f,z-.106f),.025f,.163f,.008f);
            for(int s=-1;s<=1;s+=2)
            {
                float x=.133f*scale*s;
                Link(shell,P(x,.034f,z),P(x,.354f,z),.054f*scale,10);
                for(int j=0;j<3;j++)Link(j==2?trim:Iron,P(x,.057f+j*.127f,z),P(x,.087f+j*.127f,z),.061f*scale,10);
                if(tier>=2)Link(Steel,P(x,.354f,z),P(x,.42f+.019f*tier,z),.009f);
            }
            return;
        }
        for(int i=0;i<2;i++)
        {
            int s=i==0?-1:1;
            switch(piece.type)
            {
                case 1:
                    JointAt(chest);
                    float front=titan?.215f:.141f;
                    Guard(P(s*(titan?.138f:.09f),.235f,front),titan?.267f:.186f,.183f,.093f,s*16,s*8);
                    for(int j=0;j<2;j++)
                        Plate(j==1?Iron:shell,P(s*(titan?.098f:.066f),.127f-j*.058f,front-.01f*j),titan?.192f:.131f,.079f,.071f,s*7,s*16);
                    JointAt(arms[i]);
                    if(bulky || tier>=2)
                        Guard(P(s*(titan?.145f:.156f),.029f,.001f),.17f*scale,.126f*scale,.055f,s*84);
                    break;
                case 2:
                    JointAt(feet[i]);
                    Guard(P(0,-.059f,titan?.221f:.165f),titan?.223f:.151f,.093f,.088f);
                    Plate(trim,P(0,-.061f,titan?-.118f:-.095f),.158f*scale,.057f,.049f);
                    JointAt(calves[i]);
                    Guard(P(0,-.27f,titan?.128f:.081f),.132f*scale,.22f,.054f);
                    break;
                case 3:
                    JointAt(hands[i]);
                    Guard(P(s*(titan?.068f:.048f),-.062f,0),.105f*scale,.092f,.034f,s*90);
                    JointAt(elbows[i]);
                    float cuff=titan?-.237f:-.201f;
                    Loft(shell,10,new R(cuff-.052f,.079f*scale,.078f*scale),new R(cuff+.065f,.089f*scale,.087f*scale));
                    Guard(P(.073f*scale*s,cuff,0),.111f,.12f,.048f,s*90);
                    break;
                case 4:
                    JointAt(thighs[i]);
                    Guard(P(s*(titan?.044f:.031f),-.227f,titan?.147f:.092f),.141f*scale,.238f,.062f,s*15);
                    Guard(P(s*.022f,-.438f,titan?.157f:.11f),.157f*scale,.171f,.062f,s*4);
                    if(bulky || tier>=3)
                        Plate(shell,P(s*(titan?.135f:.105f),-.324f,.022f),.038f,.143f,.147f,0,s*7);
                    break;
            }
        }
    }
}
}
