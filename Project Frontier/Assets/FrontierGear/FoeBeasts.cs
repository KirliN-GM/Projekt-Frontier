using UnityEngine;

// Living fauna. All coordinates describe the common bind pose. Limbs share
// anatomical landmarks, while the placement and articulation belong to a species.
public sealed partial class FoeRig
{
    sealed partial class Sculpt
    {
        const int Ivory=0xE2CC9F, Basalt=0x26202B, Brine=0x422335, Wine=0x9E3D51;
        const float HalfBeat=3.14159265f;

        void Beasts(int id)
        {
            switch(id)
            {
                case 9: SailMoth(); break;
                case 10: StoneHorn(); break;
                case 11: CrownTyrant(); break;
                case 12: WireGrub(); break;
                case 13: PulseMine(); break;
                case 14: CinderScarab(); break;
                case 15: ReefRunner(); break;
                case 16: SiegeHound(); break;
                case 17: SandHowler(); break;
                case 18: ShaleFin(); break;
            }
        }

        // Tiny features don't need the number of segments used for a shell.
        void Nodule(int j, Vector3 pos, Vector3 radius, int rgb, bool glow=false, float pitch=0, float yaw=0, float roll=0)
            => Ball(j,pos,radius,C(rgb,glow),P(pitch,yaw,roll),7,4);

        void BeastEye(int head,int side,Vector3 socket,float r,int rgb)
        {
            Vector3 outward=P(.55f*side,.36f,.56f);
            Nodule(head,socket,P(r,r,r),Basalt);
            Nodule(head,socket+outward*(.52f*r),P(.76f*r,.72f*r,.75f*r),rgb,true);
            Nodule(head,socket+outward*(.97f*r),P(.23f*r,.61f*r,.27f*r),Basalt,false,0,0,-12*side);
        }

        void BeastSpike(int bone,Vector3 from,Vector3 to,float radius,int rgb)
            => Tube(bone,from,to,radius,.0025f,C(rgb),6);

        // A two-part tapered horn keeps its curved profile visible from above.
        void Sickle(int bone,Vector3 root,Vector3 middle,Vector3 tip,float r,int baseTint,int edgeTint)
        {
            Tube(bone,root,middle,r,r*.58f,C(baseTint),7);
            BeastSpike(bone,Vector3.Lerp(root,middle,.92f),tip,r*.66f,edgeTint);
        }

        // digitigrade limb with ankle spurs and three spread toes
        void Paw(int s,Vector3 hip,Vector3 knee,Vector3 heel,Vector3 toe,float r,int muscle,int plate,int horn,float beat)
        {
            int thigh=Joint(Motion.Thigh,hip,s,beat);
            int shin=Joint(Motion.Shin,knee,s,beat,thigh);
            Tube(thigh,hip,knee,r,r*.69f,C(muscle));
            Nodule(thigh,Vector3.Lerp(hip,knee,.19f),P(1.16f*r,1.31f*r,1.24f*r),muscle);
            Nodule(thigh,Vector3.Lerp(hip,knee,.34f)+P(s*.73f*r,0,0),P(r*.59f,1.19f*r,.86f*r),plate,false,18);
            Nodule(shin,knee,P(.83f*r,.83f*r,.89f*r),plate);
            Tube(shin,knee,heel,.71f*r,.44f*r,C(muscle));
            BeastSpike(shin,heel+P(0,r*.16f,.03f),heel+P(s*.27f*r,r*.5f,-r*1.04f),r*.44f,horn);
            Tube(shin,heel,toe,.51f*r,.63f*r,C(muscle));
            Nodule(shin,toe,P(r*.85f,r*.52f,r*.82f),plate);
            for(int t=-1;t<=1;t++)
                BeastSpike(shin,toe+P(.43f*t*r,0,.24f*r),toe+P(.96f*t*r,.009f-toe.y,(t==0?1.8f:1.41f)*r),.34f*r,horn);
        }

        void InsectLeg(int s,Vector3 hip,Vector3 knee,Vector3 foot,float r,int skin,int outer,float beat)
        {
            int upper=Joint(Motion.Thigh,hip,s,beat);
            int shin=Joint(Motion.Shin,knee,s,beat,upper);
            Tube(upper,hip,knee,r,r*.59f,C(skin),6);
            Nodule(shin,knee,P(r*.9f,r*.92f,r*.91f),outer);
            Vector3 ankle=Vector3.Lerp(knee,foot,.58f)+P(.06f*s,.01f,0);
            Tube(shin,knee,ankle,r*.69f,r*.48f,C(outer),6);
            BeastSpike(shin,ankle,foot,r*.53f,skin);
            BeastSpike(shin,knee,knee+P(.105f*s,.09f,-.062f),.42f*r,outer);
        }

        // A layered ray fin. Slightly corrugated panels catch different highlights
        // as the leading edge flexes. The entire fan is driven from its root.
        void RayFin(int s,Vector3 basePoint,bool airborne)
        {
            int wing=Joint(airborne?Motion.Wing:Motion.Fin,basePoint,s);
            int bone=airborne?0xF9B8A8:0x9E9285;
            Vector3 lastOuter=default, lastInner=default, lastBase=default;
            for(int i=0;i<=8;i++)
            {
                float f=i/8f;
                float arch=Mathf.Sin(f*HalfBeat);
                Vector3 root=basePoint+P(.013f*s,arch*.05f,-f*.69f);
                Vector3 rim=basePoint+(airborne?
                    P(s*(.55f+arch*.48f-.13f*f),.13f+arch*.21f+.10f*f,.36f-1.34f*f):
                    P(s*(.21f+arch*.29f-.1f*f),.17f+arch*.54f,.07f-1.10f*f));
                Vector3 ridge=Vector3.Lerp(root,rim,.67f)+P(0,(i%2==0?.07f:.011f),0);
                if(i>0)
                {
                    Color32 panel=C(airborne?(i%2==0?0xB34F73:0xCC6981):(i%2==0?0x524953:0x675D5D));
                    Color32 margin=C(airborne?0xE0959F:0x8B8178);
                    Tri(wing,lastBase,root,ridge,panel);
                    Tri(wing,lastBase,ridge,lastInner,panel);
                    Tri(wing,lastInner,ridge,lastOuter,margin);
                    Tri(wing,lastOuter,ridge,rim,margin);
                    Tube(wing,lastOuter,rim,.013f,.013f,C(bone),5);
                }
                Tube(wing,root,ridge,.027f,.017f,C(bone),5);
                BeastSpike(wing,ridge,rim,.017f,bone);
                lastOuter=rim;lastInner=ridge;lastBase=root;
            }
        }

        void SailMoth()
        {
            flying=true;
            const int rind=0x894959, rose=0xDA8587;
            Ball(0,P(0,1,-.04f),P(.238f,.21f,.54f),C(rind));
            for(int i=0;i<5;i++)
            {
                float z=.29f-i*.173f;
                Nodule(0,P(0,1.13f,z),P(.213f-.014f*i,.119f,.154f),rose,false,12);
                for(int s=-1;s<=1;s+=2)
                    Nodule(0,P((.167f-.012f*i)*s,1.17f,z),P(.055f,.065f,.086f),0xFFE992,true,12);
            }
            int head=Joint(Motion.Head,P(0,.98f,.30f));
            Ball(head,P(0,.91f,.446f),P(.206f,.213f,.249f),C(rose),P(18,0,0));
            int jaw=Joint(Motion.Jaw,P(0,.84f,.47f),1,0,head);
            Sickle(jaw,P(0,.86f,.55f),P(0,.74f,.756f),P(0,.612f,.81f),.09f,rind,Ivory);
            int tail=Joint(Motion.Tail,P(0,1,-.42f));
            Sickle(tail,P(0,1,-.39f),P(0,.89f,-.66f),P(0,.61f,-.74f),.126f,rose,Ivory);
            for(int s=-1;s<=1;s+=2)
            {
                RayFin(s,P(.133f*s,1.06f,.34f),true);
                BeastEye(head,s,P(.138f*s,.966f,.588f),.074f,0xDEFD87);
                int feeler=Joint(Motion.Tendril,P(s*.09f,1.024f,.56f),s,0,head);
                Sickle(feeler,P(s*.09f,1.024f,.56f),P(.196f*s,1.15f,.733f),P(.34f*s,1.14f,.857f),.026f,rind,Ivory);
                for(int k=0;k<2;k++)
                {
                    int hook=Joint(Motion.Arm,P(.13f*s,.91f,.23f-k*.2f),s,k*HalfBeat);
                    Sickle(hook,P(.13f*s,.91f,.23f-k*.2f),P(.243f*s,.702f,.29f-k*.2f),
                        P(.128f*s,.674f,.47f-k*.2f),.033f,rind,rose);
                }
            }
        }

        // Massive low shoulders, knuckle-walking forelimbs and a jagged saddle.
        void StoneHorn()
        {
            const int hide=0x666653, slab=0x87836C, horn=0xB7AA87;
            Ball(0,P(0,.841f,-.08f),P(.55f,.522f,.804f),C(hide),P(-9,0,0),12,8);
            Ball(0,P(0,1.08f,.106f),P(.681f,.5f,.565f),C(slab));
            for(int i=0;i<5;i++)
            {
                float y=1.5f-i*.082f, z=.345f-i*.235f;
                Nodule(0,P(0,y-.095f,z),P(.402f-.031f*i,.163f,.195f),i%2==0?slab:hide,false,-14);
                Sickle(0,P(0,y-.019f,z),P(0,y+.151f,z-.065f),P(0,y+.238f,z-.174f),.117f,slab,horn);
                for(int s=-1;s<=1;s+=2)
                {
                    Nodule(0,P(.365f*s,y-.19f,z),P(.226f,.134f,.188f),slab,false,-17,0,-36*s);
                    BeastSpike(0,P(.4f*s,y-.143f,z),P(.56f*s,y+.04f,z-.156f),.089f,horn);
                }
            }
            int head=Joint(Motion.Head,P(0,1.075f,.38f));
            int jaw=Joint(Motion.Jaw,P(0,.961f,.562f),1,0,head);
            Ball(head,P(0,1.075f,.61f),P(.391f,.366f,.341f),C(hide));
            Ball(head,P(0,1.108f,.839f),P(.351f,.193f,.328f),C(slab));
            Sickle(head,P(0,1.18f,.94f),P(0,1.39f,1.074f),P(0,1.682f,1.187f),.161f,horn,Ivory);
            Ball(head,P(0,.857f,.88f),P(.282f,.20f,.219f),C(Brine));
            Ball(jaw,P(0,.702f,.857f),P(.326f,.125f,.348f),C(hide));
            Nodule(jaw,P(0,.808f,.986f),P(.179f,.073f,.258f),Wine,false,-9);
            int tail=Joint(Motion.Tail,P(0,.75f,-.61f));
            Sickle(tail,P(0,.75f,-.59f),P(0,.57f,-1.035f),P(0,.445f,-1.30f),.196f,hide,slab);
            for(int s=-1;s<=1;s+=2)
            {
                Paw(s,P(.47f*s,1.096f,.194f),P(.828f*s,.732f,.024f),P(.823f*s,.299f,.382f),P(.787f*s,.137f,.45f),
                    .269f,hide,slab,horn,s<0?0:HalfBeat);
                Paw(s,P(.352f*s,.778f,-.41f),P(.468f*s,.521f,-.30f),P(.406f*s,.253f,-.686f),P(.394f*s,.111f,-.573f),
                    .207f,hide,slab,horn,s<0?HalfBeat:0);
                BeastEye(head,s,P(.259f*s,1.213f,.902f),.079f,0xFF4F27);
                Nodule(head,P(.26f*s,1.303f,.833f),P(.169f,.085f,.235f),slab,false,13,-21*s,17*s);
                Sickle(head,P(.295f*s,1.178f,.702f),P(.412f*s,1.383f,.674f),P(.492f*s,1.575f,.55f),.122f,horn,Ivory);
                for(int j=0;j<3;j++)
                {
                    float x=s*(.247f-.025f*j), z=1.042f-j*.102f;
                    BeastSpike(head,P(x,.992f,z),P(x*.91f,j==0?.797f:.875f,z+.038f),.053f,Ivory);
                    BeastSpike(jaw,P(x,.783f,z+.048f),P(x*1.04f,.915f,z+.063f),.039f,Ivory);
                }
            }
        }

        // Obsidian crest and forearm sabres on a reverse-jointed biped.
        void CrownTyrant()
        {
            const int hide=0x302938, plate=0x4C526C, edge=0x9796AB, core=0xFF5327;
            Ball(0,P(0,.903f,-.116f),P(.285f,.408f,.303f),C(Brine));
            Ball(0,P(0,1.227f,.054f),P(.445f,.305f,.321f),C(hide),P(16,0,0));
            for(int j=0;j<4;j++)
            {
                float y=.762f+j*.14f,z=.116f+j*.047f;
                Nodule(0,P(0,y,z),P(.243f+j*.028f,.105f,.096f),plate,false,16);
                Nodule(0,P(0,y,z+.089f),P(.033f,.052f,.015f),core,true);
                BeastSpike(0,P(0,y+.16f,-.316f),P(0,y+.411f,-.624f),.111f,plate);
            }
            int head=Joint(Motion.Head,P(0,1.408f,.133f));
            int jaw=Joint(Motion.Jaw,P(0,1.352f,.38f),1,0,head);
            Ball(head,P(0,1.552f,.374f),P(.328f,.294f,.435f),C(hide),P(-9,0,0));
            Sickle(head,P(0,1.647f,.345f),P(0,1.765f,.763f),P(0,2.088f,.989f),.22f,plate,edge);
            Nodule(head,P(0,1.376f,.582f),P(.227f,.193f,.139f),Brine);
            Nodule(head,P(0,1.341f,.701f),P(.118f,.087f,.054f),core,true);
            Ball(jaw,P(0,1.214f,.589f),P(.221f,.105f,.284f),C(plate),P(10,0,0));
            int tail=Joint(Motion.Tail,P(0,.89f,-.294f));
            Tube(tail,P(0,.888f,-.272f),P(0,.46f,-.816f),.197f,.118f,C(hide));
            Sickle(tail,P(0,.46f,-.796f),P(0,.414f,-1.138f),P(0,.56f,-1.563f),.124f,plate,edge);
            for(int s=-1;s<=1;s+=2)
            {
                Paw(s,P(.202f*s,.834f,-.129f),P(.36f*s,.584f,.121f),P(.32f*s,.256f,-.315f),P(.312f*s,.084f,-.041f),
                    .166f,hide,plate,edge,s<0?0:HalfBeat);
                int arm=Joint(Motion.Arm,P(.345f*s,1.328f,0),s,s<0?HalfBeat:0);
                int wrist=Joint(Motion.Claw,P(.598f*s,.842f,.196f),s,0,arm);
                Tube(arm,P(.347f*s,1.297f,.021f),P(.567f*s,.941f,-.109f),.135f,.098f,C(hide));
                Nodule(arm,P(.442f*s,1.331f,-.042f),P(.221f,.188f,.295f),plate,false,-22,-9*s);
                BeastSpike(arm,P(.493f*s,1.333f,-.108f),P(.69f*s,1.679f,-.448f),.115f,edge);
                Tube(arm,P(.567f*s,.941f,-.11f),P(.598f*s,.842f,.246f),.106f,.128f,C(plate));
                Sickle(wrist,P(.61f*s,.842f,.174f),P(.717f*s,.767f,.65f),P(.394f*s,.612f,1.113f),.121f,plate,edge);
                BeastSpike(wrist,P(.597f*s,.816f,.352f),P(.427f*s,.69f,.68f),.078f,Ivory);
                BeastEye(head,s,P(.248f*s,1.548f,.598f),.066f,core);
                for(int k=0;k<3;k++)
                {
                    float y=1.534f+k*.105f;
                    Sickle(head,P(.21f*s,y,.577f),P(.301f*s,y+.028f,.17f),
                        P((.42f+.04f*k)*s,y+.191f,-.275f-k*.095f),.106f,plate,k==2?edge:hide);
                    BeastSpike(head,P((.134f+.029f*k)*s,1.455f,.764f-k*.088f),P(.142f*s,1.304f,.809f-k*.088f),.049f,Ivory);
                    BeastSpike(jaw,P(.157f*s,1.262f,.783f-k*.088f),P(.175f*s,1.394f,.823f-k*.088f),.037f,Ivory);
                }
            }
        }

        void WireGrub()
        {
            const int rind=0x455572, shield=0x697793, vein=0x84E7E1;
            // Each flexible section pivots around the seam of its shell.
            for(int i=0;i<7;i++)
            {
                float z=.415f-i*.203f, r=.264f-.025f*Mathf.Abs(i-2);
                int section=i==3?0:Joint(Motion.Tail,P(0,.27f,z+.113f),1,i*.8f);
                Ball(section,P(0,r,z),P(r,r,.187f),C(rind),default,8,5);
                Nodule(section,P(0,r*1.564f,z-.013f),P(r*.941f,r*.579f,.162f),shield,false,18);
                for(int s=-1;s<=1;s+=2)
                {
                    Nodule(section,P(s*.805f*r,r*1.472f,z),P(.044f,.037f,.062f),vein,true);
                    int foot=Joint(Motion.Thigh,P(s*.71f*r,r*.7f,z),s,i*.92f+(s<0?HalfBeat:0),section);
                    Sickle(foot,P(.616f*r*s,r*.8f,z),P(r*1.134f*s,.101f,z-.06f),
                        P(r*1.24f*s,.007f,z+.077f),.062f,shield,Ivory);
                }
            }
            int head=Joint(Motion.Head,P(0,.29f,.459f));
            Ball(head,P(0,.306f,.615f),P(.244f,.233f,.217f),C(Brine));
            for(int s=-1;s<=1;s+=2)
            {
                BeastEye(head,s,P(.147f*s,.411f,.724f),.079f,vein);
                int claw=Joint(Motion.Claw,P(.155f*s,.295f,.723f),s,0,head);
                Sickle(claw,P(.157f*s,.261f,.731f),P(.221f*s,.205f,.924f),P(.039f*s,.32f,1.039f),.087f,rind,Ivory);
            }
            BeastSpike(head,P(0,.461f,.607f),P(0,.673f,.993f),.086f,shield);
        }

        void PulseMine()
        {
            const int shell=0x573F49, flesh=0xB15F47, core=0xFF6533;
            Ball(0,P(0,.551f,0),P(.457f,.544f,.457f),C(shell));
            int head=Joint(Motion.Head,P(0,.733f,0));
            Ball(head,P(0,.866f,0),P(.334f,.35f,.334f),C(flesh));
            for(int i=0;i<8;i++)
            {
                float a=i*HalfBeat*.25f;
                Vector3 v=P(Mathf.Sin(a),0,Mathf.Cos(a));
                var petal=Joint(Motion.Tendril,P(0,.804f,0)+v*.246f,i%2==0?1:-1,a,head);
                Vector3 bud=P(0,1.074f,0)+v*.294f;
                Tube(petal,P(0,.813f,0)+v*.203f,bud,.103f,.068f,C(flesh));
                Nodule(petal,bud,P(.073f,.093f,.073f),core,true);
                BeastSpike(petal,bud,P(0,1.301f,0)+v*.347f,.043f,Ivory);
                for(int row=0;row<3;row++)
                {
                    float y=.282f+row*.226f;
                    Vector3 p=v*(row==1?.414f:.377f)+P(0,y,0);
                    Nodule(0,p,P(.134f,.146f,.128f),row==1?0x684E53:shell);
                    Nodule(0,p+.086f*v,P(.061f,.081f,.061f),row==2?core:Wine,row==2);
                }
                int leg=Joint(Motion.Thigh,P(0,.289f,0)+v*.305f,i%2==0?-1:1,i%2==0?0:HalfBeat);
                Sickle(leg,P(0,.323f,0)+v*.242f,P(0,.143f,0)+v*.503f,P(0,.013f,0)+v*.715f,.103f,shell,flesh);
            }
        }

        void CinderScarab()
        {
            const int lava=0xFF601A, coal=0x3D2730, outer=0x67332E;
            Ball(0,P(0,.689f,-.163f),P(.481f,.486f,.609f),C(coal));
            int head=Joint(Motion.Head,P(0,.65f,.307f));
            Ball(head,P(0,.583f,.477f),P(.312f,.24f,.281f),C(outer));
            for(int s=-1;s<=1;s+=2)
            {
                int shell=Joint(Motion.Fin,P(.076f*s,.945f,.11f),s);
                Ball(shell,P(.197f*s,.889f,-.243f),P(.276f,.341f,.496f),C(outer),P(13,-7*s,16*s));
                for(int k=0;k<3;k++)
                {
                    float z=.058f-k*.274f;
                    Vector3 vent=P((.304f+(k==1?.045f:0))*s,1.109f,z);
                    Nodule(shell,vent,P(.122f,.178f,.132f),lava,true,16,0,-28*s);
                    Nodule(shell,vent+P(.044f*s,.125f,.011f),P(.062f,.068f,.061f),0xFFE872,true);
                    BeastSpike(shell,vent+P(-.101f*s,-.062f,-.061f),vent+P(-.042f*s,.232f,-.205f),.088f,coal);
                    InsectLeg(s,P(.31f*s,.60f,z+.204f),P((k==1?.854f:.783f)*s,.731f,z+.383f-.17f*k),
                        P((k==1?.978f:.888f)*s,0,.673f-k*.788f),.101f,coal,outer,(s<0?0:HalfBeat)+k*HalfBeat);
                }
                BeastEye(head,s,P(.171f*s,.672f,.659f),.065f,lava);
                int claw=Joint(Motion.Claw,P(.188f*s,.548f,.599f),s,0,head);
                Sickle(claw,P(.202f*s,.538f,.576f),P(.355f*s,.379f,.873f),P(.133f*s,.48f,1.067f),.087f,outer,Ivory);
                BeastSpike(claw,P(.29f*s,.438f,.766f),P(.082f*s,.533f,.88f),.052f,lava);
            }
        }

        void ReefRunner()
        {
            const int back=0x466384, flank=0x283D58, ridge=0x87B2C7, eye=0x7EFFFF;
            Ball(0,P(0,.693f,-.034f),P(.267f,.272f,.574f),C(flank),P(-9,0,0));
            int head=Joint(Motion.Head,P(0,.786f,.325f));
            int jaw=Joint(Motion.Jaw,P(0,.693f,.47f),1,0,head);
            Ball(head,P(0,.865f,.572f),P(.243f,.218f,.394f),C(back),P(7,0,0));
            Ball(jaw,P(0,.676f,.691f),P(.171f,.069f,.253f),C(flank));
            for(int j=0;j<5;j++)
            {
                float z=.37f-j*.192f, y=.931f-j*.03f;
                Nodule(0,P(0,y,z),P(.21f,.11f,.175f),back,false,-11);
                BeastSpike(0,P(0,y+.045f,z),P(0,y+.297f-j*.027f,z-.191f),.081f,ridge);
            }
            int tail=Joint(Motion.Tail,P(0,.612f,-.33f));
            Sickle(tail,P(0,.621f,-.32f),P(0,.552f,-.978f),P(0,.713f,-1.62f),.153f,back,ridge);
            for(int s=-1;s<=1;s+=2)
            {
                BeastSpike(tail,P(.028f*s,.622f,-1.30f),P(.194f*s,.654f,-1.127f),.061f,ridge);
                BeastEye(head,s,P(.196f*s,.914f,.709f),.057f,eye);
                BeastSpike(head,P(.178f*s,.979f,.541f),P(.223f*s,1.24f,.221f),.083f,ridge);
                for(int j=0;j<3;j++)
                    BeastSpike(head,P(.114f*s,.784f,.895f-j*.071f),P(.119f*s,.687f,.912f-j*.073f),.025f,Ivory);
                Paw(s,P(.186f*s,.695f,-.189f),P(.317f*s,.433f,.011f),P(.372f*s,.193f,-.333f),P(.328f*s,.091f,-.134f),
                    .166f,flank,back,ridge,s<0?0:HalfBeat);
                int arm=Joint(Motion.Arm,P(.152f*s,.712f,.31f),s,s<0?HalfBeat:0);
                int hand=Joint(Motion.Claw,P(.469f*s,.482f,.38f),s,0,arm);
                Tube(arm,P(.156f*s,.764f,.26f),P(.479f*s,.477f,.39f),.083f,.071f,C(back));
                for(int k=0;k<2;k++)
                    Sickle(hand,P(.47f*s,.48f,.38f),P((.452f+.117f*k)*s,.46f,.697f),P((.351f+.123f*k)*s,.252f,.823f),.061f,back,Ivory);
            }
        }

        void SiegeHound()
        {
            const int muscle=0x433B46, hide=0x645966, steel=0x87848A, rig=0x383D49, visor=0xFFC948;
            Ball(0,P(0,.70f,-.069f),P(.366f,.356f,.626f),C(muscle));
            int head=Joint(Motion.Head,P(0,.753f,.311f));
            int jaw=Joint(Motion.Jaw,P(0,.64f,.545f),1,0,head);
            Ball(head,P(0,.771f,.548f),P(.352f,.304f,.379f),C(hide));
            Ball(head,P(0,.697f,.816f),P(.281f,.155f,.209f),C(muscle));
            Nodule(head,P(0,.751f,.984f),P(.14f,.081f,.077f),Basalt);
            Nodule(jaw,P(0,.54f,.767f),P(.224f,.066f,.201f),hide);
            Box(head,P(0,.922f,.768f),P(.384f,.14f,.249f),C(rig),P(16,0,0));
            int gun=Joint(Motion.Gun,P(0,1.115f,-.173f));
            Box(0,P(0,1.008f,-.214f),P(.529f,.154f,.512f),C(steel));
            Box(gun,P(0,1.194f,-.138f),P(.297f,.269f,.532f),C(rig));
            Tube(gun,P(0,1.213f,.039f),P(0,1.213f,.601f),.088f,.081f,C(steel));
            Tube(gun,P(0,1.213f,.452f),P(0,1.213f,.657f),.111f,.111f,C(rig));
            Tube(gun,P(0,1.213f,.658f),P(0,1.213f,.672f),.079f,.079f,C(visor,true));
            for(int s=-1;s<=1;s+=2)
            {
                Paw(s,P(.271f*s,.732f,.214f),P(.379f*s,.43f,.133f),P(.39f*s,.178f,.32f),P(.398f*s,.079f,.391f),
                    .152f,muscle,hide,Ivory,s<0?HalfBeat:0);
                Paw(s,P(.237f*s,.699f,-.403f),P(.346f*s,.44f,-.235f),P(.35f*s,.216f,-.622f),P(.321f*s,.073f,-.541f),
                    .151f,muscle,hide,Ivory,s<0?0:HalfBeat);
                Box(0,P(.317f*s,.874f,-.088f),P(.097f,.45f,.281f),C(rig),P(-9,0,-29*s));
                Box(0,P(.369f*s,.879f,-.074f),P(.069f,.159f,.159f),C(steel),P(0,0,-29*s));
                Box(gun,P(.156f*s,1.198f,-.121f),P(.026f,.061f,.245f),C(visor,true));
                BeastSpike(head,P(.215f*s,.978f,.502f),P(.327f*s,1.174f,.361f),.105f,hide);
                Nodule(head,P(.27f*s,.833f,.777f),P(.054f,.037f,.105f),visor,true,13,-43*s,14*s);
                Sickle(jaw,P(.191f*s,.545f,.851f),P(.253f*s,.628f,.956f),P(.309f*s,.754f,.961f),.054f,Ivory,Ivory);
            }
        }

        void SandHowler()
        {
            const int shell=0xB49B7C, pelt=0x977260, crests=0xD6B593;
            Ball(0,P(0,.789f,-.163f),P(.407f,.441f,.671f),C(pelt));
            for(int j=0;j<4;j++)
            {
                float z=.182f-j*.221f,y=1.018f-.063f*j;
                Ball(0,P(0,y,z),P(.447f-.028f*j,.294f,.241f),C(shell),P(-24,0,0),8,5);
                BeastSpike(0,P(0,y+.151f,z),P(0,y+.471f,z-.255f),.101f,crests);
            }
            int head=Joint(Motion.Head,P(0,.813f,.256f));
            Ball(head,P(0,.917f,.463f),P(.346f,.348f,.335f),C(shell));
            Ball(head,P(0,.962f,.733f),P(.253f,.292f,.15f),C(Brine),P(23,0,0));
            Nodule(head,P(0,.962f,.843f),P(.137f,.153f,.061f),0xE95929,true,23);
            int jaw=Joint(Motion.Jaw,P(0,.731f,.506f),1,0,head);
            Ball(jaw,P(0,.683f,.829f),P(.237f,.08f,.277f),C(pelt),P(-5,0,0));
            Ball(head,P(0,1.187f,.742f),P(.263f,.116f,.27f),C(crests),P(-5,0,0));
            Sickle(head,P(0,1.242f,.637f),P(0,1.497f,.702f),P(0,1.721f,.617f),.084f,pelt,Ivory);
            for(int s=-1;s<=1;s+=2)
            {
                Paw(s,P(.305f*s,.871f,.22f),P(.461f*s,.479f,.166f),P(.483f*s,.164f,.359f),P(.48f*s,.069f,.443f),
                    .134f,pelt,shell,Ivory,s<0?0:HalfBeat);
                Paw(s,P(.301f*s,.75f,-.467f),P(.412f*s,.487f,-.293f),P(.419f*s,.19f,-.652f),P(.418f*s,.085f,-.561f),
                    .165f,pelt,shell,Ivory,s<0?HalfBeat:0);
                BeastEye(head,s,P(.258f*s,1.08f,.661f),.067f,0xFEDA56);
                int feeler=Joint(Motion.Tendril,P(.214f*s,1.128f,.683f),s,0,head);
                Sickle(feeler,P(.213f*s,1.13f,.689f),P(.452f*s,1.235f,.85f),
                    P(.64f*s,1.493f,1.146f),.071f,pelt,crests);
                for(int k=0;k<4;k++)
                {
                    float x=s*(.05f+.049f*k);
                    BeastSpike(head,P(x,1.122f,.941f-.032f*k),P(x*.861f,.989f,.974f-.03f*k),.029f,Ivory);
                    BeastSpike(jaw,P(x,.74f,1.021f-.034f*k),P(x*.907f,.86f,1.064f-.034f*k),.027f,Ivory);
                }
            }
        }

        void ShaleFin()
        {
            const int scale=0x696768, bone=0xB9AA91, armor=0x4B4851, sun=0xFFCA7A;
            Ball(0,P(0,.428f,-.103f),P(.275f,.246f,.574f),C(scale));
            int head=Joint(Motion.Head,P(0,.42f,.269f));
            Ball(head,P(0,.421f,.489f),P(.25f,.176f,.345f),C(armor),P(15,0,0));
            int tail=Joint(Motion.Tail,P(0,.381f,-.334f));
            Sickle(tail,P(0,.42f,-.361f),P(0,.325f,-.671f),P(0,.471f,-1.126f),.172f,scale,bone);
            for(int s=-1;s<=1;s+=2)
            {
                RayFin(s,P(.154f*s,.495f,.318f),false);
                BeastEye(head,s,P(.159f*s,.49f,.665f),.067f,0xCAFF41);
                for(int i=0;i<5;i++)
                {
                    float z=.247f-i*.145f;
                    Nodule(0,P(.137f*s,.63f,z),P(.054f,.066f,.077f),sun,true);
                }
                for(int i=0;i<3;i++)
                    InsectLeg(s,P(.194f*s,.424f,.23f-i*.246f),P(.408f*s,.367f,.381f-i*.401f),
                        P(.546f*s,.005f,.484f-i*.55f),.054f,armor,scale,(s<0?HalfBeat:0)+HalfBeat*i);
                int jaw=Joint(Motion.Claw,P(.124f*s,.357f,.594f),s,0,head);
                Sickle(jaw,P(.122f*s,.341f,.599f),P(.209f*s,.274f,.815f),P(.071f*s,.43f,.973f),.052f,scale,bone);
            }
        }
    }
}

