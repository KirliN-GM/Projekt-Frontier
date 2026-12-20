using UnityEngine;
using static UnityEngine.Mathf;

public sealed partial class FoeRig
{
    sealed partial class Sculpt
    {
        void Chitin(int id)
        {
            switch(id)
            {
                case 0: HookStalker();break;
                case 1: Glider();break;
                case 2: TuskedCarrier();break;
                case 3: Shellback(3);break;
                case 4: Shellback(4);break;
                case 5: Shellback(5);break;
                case 6: Shellback(6);break;
                case 7: ReefMouth();break;
                case 8: AirlessHound();break;
            }
        }

        // Separate corneal shell, luminous iris and reflected fleck.
        void LensOrgan(int bone,Vector3 centre,float radius,Color32 iris)
        {
            Ball(bone,centre,Vector3.one*radius,C(0x191520),default,7,5);
            var focus=centre+P(0,radius*.45f,radius*.64f);
            Ball(bone,focus,Vector3.one*(radius*.55f),iris,default,6,4);
            Ball(bone,focus+P(-.12f,.29f,.42f)*radius,Vector3.one*(radius*.16f),C(0xfffcd8,true),default,5,3);
        }

        // Stagger leg roots, femora and tibiae in a fan. Each opposing
        // tripod plants while the other recovers, including on heavy gait.
        void SkitterLegs(int pairs,float y,float width,float spread,float length,float gauge,
            Color32 shell,Color32 belly,bool serrated=false)
        {
            for(int side=-1;side<=1;side+=2)
            for(int j=0;j<pairs;j++)
            {
                float t=2f*j/(pairs-1)-1;
                float phase=(((side>0?1:0)+j)%2)*PI+j*.17f;
                var hip=P(side*width*.7f,y,t*length*.45f-.09f);
                var elbow=P(side*(width+.08f),y*.84f,t*length*.57f-.07f);
                var knee=P(side*(spread-.18f-.11f*Abs(t)),y+.26f+.08f*Cos(t*4),t*length*.77f-.13f);
                var ankle=P(side*(spread+.05f-.10f*Abs(t)),y*.54f,t*length-.13f);
                var toe=P(side*(spread-.05f-.10f*Abs(t)),.008f,t*length*1.12f-.1f);
                int thigh=Joint(Motion.Thigh,hip,side,phase);
                int shin=Joint(Motion.Shin,knee,side,phase,thigh);
                Tube(thigh,hip,elbow,gauge*1.3f,gauge*.8f,belly,6);
                Tube(thigh,elbow,knee,gauge,gauge*.78f,shell,7);
                Ball(thigh,knee,Vector3.one*gauge,shell,default,6,4);
                Tube(shin,knee,ankle,gauge*.86f,gauge*.62f,belly,6);
                Tube(shin,ankle,toe,gauge*.73f,0,shell,6);
                if(!serrated)continue;
                for(int n=0;n<3;n++)
                {
                    var p=Vector3.Lerp(elbow,knee,.38f+n*.22f);
                    Tube(thigh,p,p+P(side*.06f,.15f,-.04f),gauge*.53f,0,shell,5);
                }
            }
        }

        void HookStalker()
        {
            var black=C(0x222536);var plate=C(0x525975);var edge=C(0x8c99bc);var vein=C(0x8c7280);
            SkitterLegs(2,.8f,.3f,1.05f,.79f,.07f,black,vein,true);
            Ball(0,P(0,.84f,-.03f),P(.35f,.28f,.47f),black);
            for(int j=0;j<4;j++)
            {
                var a=P(0,.93f+.1f*j,-.14f-j*.16f);
                Ball(0,a,P(.39f-j*.051f,.24f-j*.025f,.24f),j%2==0?plate:black,P(33,0,0),9,5);
                Tube(0,a,a+P(0,.36f,-.15f),.085f,0,black,6);
            }
            int head=Joint(Motion.Head,P(0,.88f,.24f));
            Ball(head,P(0,.93f,.34f),P(.3f,.23f,.31f),plate);
            for(int s=-1;s<=1;s+=2)
            {
                Tube(head,P(s*.17f,1,.28f),P(s*.37f,1.27f,.17f),.105f,0,black);
                LensOrgan(head,P(s*.126f,1.035f,.565f),.071f,C(0x7197ff,true));
                var shoulder=P(s*.24f,.91f,.19f);
                var wrist=P(s*.98f,.95f,.71f);
                var bend=P(s*.88f,.58f,1.03f);
                int arm=Joint(Motion.Arm,shoulder,s,s>0?PI:0);
                int claw=Joint(Motion.Claw,wrist,s,0,arm);
                var elbow=P(s*.63f,1.13f,.46f);
                Tube(arm,shoulder,elbow,.116f,.078f,vein);
                Tube(arm,elbow,wrist,.084f,.075f,black);
                Tube(claw,wrist,bend,.078f,.12f,plate);
                var tip=P(s*.53f,.36f,1.21f);
                Tube(claw,bend,tip,.126f,0,black);
                Tri(claw,bend+Vector3.up*.103f,bend-P(0,.014f,.02f),tip,edge);
                for(int j=0;j<4;j++)
                {
                    var p=Vector3.Lerp(wrist,bend,.14f+.2f*j);
                    Tube(claw,p,p+P(-s*.15f,.014f,.054f),.049f,0,edge,5);
                }
            }
            int fang=Joint(Motion.Jaw,P(0,.84f,.49f),1,0,head);
            for(int j=0;j<4;j++)Ball(fang,P(0,.81f-.115f*j,.56f+.045f*j),P(.208f-j*.025f,.113f,.146f),j%2==0?plate:black);
            Tube(fang,P(0,.45f,.68f),P(0,.26f,.89f),.116f,0,black);
        }

        void Glider()
        {
            flying=true;
            var fold=C(0x272950);var bone=C(0x8d8cae);var blue=C(0x344c79);
            var fire=C(0xff6e79,true);
            Ball(0,P(0,1.09f,0),P(.234f,.253f,.417f),blue);
            Ball(0,P(0,1.01f,.025f),P(.17f,.225f,.367f),bone);
            int skull=Joint(Motion.Head,P(0,1.1f,.17f));
            Ball(skull,P(0,1.12f,.32f),P(.22f,.196f,.195f),fold);
            int jaw=Joint(Motion.Jaw,P(0,1.04f,.3f),1,0,skull);
            Ball(jaw,P(0,1.033f,.415f),P(.157f,.055f,.137f),C(0x702433));
            for(int i=-3;i<=3;i++)
            {
                float z=.535f-.007f*i*i;
                Tube(skull,P(.042f*i,1.137f,z),P(.042f*i,1.041f,z+.011f),.021f,0,C(0xe4cda2),5);
            }
            for(int s=-1;s<=1;s+=2)
            {
                LensOrgan(skull,P(s*.108f,1.203f,.435f),.056f,fire);
                int sensory=Joint(Motion.Tendril,P(s*.116f,1.22f,.3f),s,.4f*s,skull);
                Tube(sensory,P(s*.116f,1.22f,.3f),P(s*.31f,1.33f,.57f),.032f,0,fire,6);
                var root=P(s*.15f,1.12f,0);
                var elbow=P(s*.71f,1.21f,.31f);
                var tip=P(s*1.47f,1.58f,.26f);
                int wing=Joint(Motion.Wing,root,s);
                int finger=Joint(Motion.Fin,elbow,s,.7f,wing);
                var back=P(s*.13f,.97f,-.32f);
                var web=P(s*.74f,1.04f,-.38f);
                var fin=P(s*1.065f,1.24f,-.147f);
                Tube(wing,root,elbow,.109f,.052f,blue);
                Tube(finger,elbow,tip,.065f,0,fold);
                Tri(wing,root,elbow,back,fold);
                Tri(wing,back,elbow,web,blue);
                Tri(finger,elbow,web,fin,fold);
                Tri(finger,elbow,fin,tip,blue);
                Tube(wing,elbow,back,.033f,.012f,fold,5);
                Tube(wing,elbow,web,.039f,0,bone,5);
                Tube(finger,elbow,fin,.026f,.008f,fold,5);
            }
            int tail=Joint(Motion.Tail,P(0,1,-.17f));
            var hilt=P(0,.47f,-.47f);
            Tube(tail,P(0,1,-.17f),hilt,.16f,.034f,blue);
            Tube(tail,hilt,hilt+P(0,-.213f,.04f),.044f,0,fold,7);
            for(int j=0;j<5;j++)Ball(tail,hilt+P(Cos(j*1.26f)*.065f,Sin(j*1.26f)*.065f,.025f),Vector3.one*.054f,fire,default,7,4);
        }

        // Shell boss: interlocking crests, ivory tusks, independently closing
        // jaw, three pairs of feet, and two hammer forelimbs.
        void TuskedCarrier()
        {
            var plate=C(0x99909a);var joint=C(0x655b61);var ivory=C(0xe5ccab);
            var deep=C(0x44333b);var gum=C(0x9b4950);
            SkitterLegs(3,.51f,.54f,1.03f,.77f,.143f,joint,deep);
            Ball(0,P(0,.74f,-.14f),P(.737f,.594f,.96f),joint,default,14,9);
            for(int j=0;j<4;j++)
            {
                float z=.24f-.287f*j,y=1.07f-.032f*j*j;
                Ball(0,P(0,y,z),P(.834f-.08f*j,.326f,.458f),j%2==0?plate:C(0x817887),P(-9+8*j,0,0),12,6);
                for(int s=-1;s<=1;s+=2)
                {
                    var baseSpine=P(s*(.446f-.04f*j),y+.169f,z);
                    Tube(0,baseSpine,baseSpine+P(s*.12f,.31f,-.25f),.128f,0,plate,7);
                    var rim=P(s*(.72f-.08f*j),y,z);
                    Tube(0,rim,rim+P(s*.205f,.098f,-.24f),.115f,0,ivory,6);
                }
            }
            int skull=Joint(Motion.Head,P(0,.96f,.275f));
            Ball(skull,P(0,.83f,.623f),P(.62f,.491f,.36f),gum);
            Ball(skull,P(0,.79f,.74f),P(.555f,.41f,.319f),C(0x391b25));
            Ball(skull,P(0,1.14f,.548f),P(.711f,.276f,.475f),plate);
            Ball(skull,P(0,1.113f,.927f),P(.491f,.144f,.249f),ivory);
            int mandible=Joint(Motion.Jaw,P(0,.67f,.54f),1,0,skull);
            Ball(mandible,P(0,.519f,.811f),P(.483f,.145f,.325f),joint);
            Ball(mandible,P(0,.631f,.974f),P(.219f,.086f,.26f),gum);
            for(int i=-4;i<=4;i++)
            {
                float x=i*.09f,z=1.141f-.009f*i*i;
                Tube(skull,P(x,1.07f,z),P(x*.95f,.84f+(i&1)*.059f,z-.013f),.049f,0,ivory,6);
                Tube(mandible,P(x,.575f,z-.052f),P(x*.95f,.743f,z-.032f),.045f,0,ivory,6);
            }
            for(int s=-1;s<=1;s+=2)
            {
                LensOrgan(skull,P(s*.223f,1.305f,.815f),.119f,C(0x352834));
                LensOrgan(skull,P(s*.491f,1.211f,.791f),.092f,C(0xff9b37,true));
                var a=P(s*.454f,1.033f,.84f);
                var b=P(s*.631f,.817f,1.085f);
                Tube(skull,a,b,.194f,.105f,ivory);
                Tube(skull,b,P(s*.485f,.5f,1.221f),.108f,0,ivory);
                var shoulder=P(s*.54f,.684f,.263f);
                var wrist=P(s*.921f,.36f,.714f);
                int arm=Joint(Motion.Arm,shoulder,s,s==1?0:PI);
                Tube(arm,shoulder,wrist,.26f,.166f,joint);
                Ball(arm,wrist,P(.255f,.228f,.291f),plate);
                for(int i=-1;i<=1;i++)
                {
                    var p=wrist+P(.104f*i,-.058f,.128f);
                    Tube(arm,p,p+P(.047f*i,-.258f,.355f),.105f,0,deep,7);
                }
            }
        }

        void Shellback(int id)
        {
            bool black=id==4, red=id==5, pale=id==6;
            var shell=C(black?0x323445:red?0xa54848:pale?0xadbac1:0xb8a179);
            var crest=C(black?0x575870:red?0xdf7060:pale?0xe0e4dd:0xdfc79e);
            var limb=C(black?0x24212c:red?0x6d333c:pale?0x6c7782:0x705344);
            var eye=C(pale?0xffdd52:0xff2618,true);
            float y=black?.774f:red?.508f:pale?.747f:.606f;
            float width=black?.44f:red?.422f:pale?.32f:.51f;
            float length=red?.418f:pale?.63f:.61f;
            SkitterLegs(black||red?3:4,y,width,black?1.154f:red?.881f:1.04f,length,black?.104f:red?.063f:pale?.048f:.075f,limb,shell);
            Ball(0,P(0,y,-.089f),P(width,.31f,length),limb);
            Ball(0,P(0,y+.112f,-.132f),P(width*1.1f,.341f,length*1.08f),shell,P(13,0,0),12,7);
            for(int j=0;j<3;j++)
            {
                var bulb=P(0,y+.31f+.049f*j,-.08f-j*.176f);
                Ball(0,bulb,P(width*(.97f-.17f*j),.137f,.204f),j%2==0?shell:crest,P(19,0,0),8,5);
                Tube(0,bulb,bulb+P(0,red?.27f:.15f,-.239f),.066f,0,crest,6);
            }
            int head=Joint(Motion.Head,P(0,y,.178f));
            Ball(head,P(0,y,.286f),P(.372f,.284f,.261f),shell);
            int jaw=Joint(Motion.Jaw,P(0,y-.12f,.291f),1,0,head);
            Ball(jaw,P(0,y-.172f,.373f),P(.211f,.134f,.181f),limb);
            for(int s=-1;s<=1;s+=2)
            {
                LensOrgan(head,P(s*.144f,y+.08f,.48f),black?.096f:.066f,eye);
                if(!pale)LensOrgan(head,P(s*.274f,y+.151f,.36f),.061f,eye);
                var p=P(s*.162f,y-.084f,.426f);
                var tooth=P(s*.225f,y-.23f,.578f);
                Tube(jaw,p,tooth,.088f,.061f,crest);
                Tube(jaw,tooth,tooth+P(-s*.166f,-.03f,.081f),.063f,0,limb);
                for(int j=0;j<3;j++)
                {
                    var organ=P(s*width*.91f,y+.21f,-.232f*j);
                    Ball(0,organ,P(.073f,.067f,.106f),red||black?C(0xff8a1b,true):crest,default,6,4);
                }
                var root=P(s*width*.76f,y,.132f);
                int arm=Joint(Motion.Arm,root,s,s<0?0:PI);
                var claw=root+P(s*(black?.526f:.316f),black?.08f:-.04f,.488f);
                int tip=Joint(Motion.Claw,claw,s,0,arm);
                Tube(arm,root,claw,black?.134f:.083f,black?.156f:.052f,shell);
                Ball(tip,claw,P(black?.155f:.09f,black?.234f:.096f,.137f),limb);
                if(black)
                {
                    Tube(tip,claw,claw+P(-s*.177f,-.55f,.267f),.188f,0,crest);
                    Tube(tip,claw,claw+P(s*.075f,-.408f,.308f),.098f,0,shell);
                    for(int i=0;i<3;i++)
                    {
                        var baseSpine=claw+P(-s*i*.035f,-i*.091f,.1f);
                        Tube(tip,baseSpine,baseSpine+P(-s*.16f,-.085f,0),.044f,0,shell,5);
                    }
                }
                else
                {
                    Tube(tip,claw,claw+P(-s*.123f,-.127f,.215f),.087f,0,crest,6);
                    Tube(tip,claw,claw+P(-s*.007f,-.029f,.19f),.052f,0,limb,6);
                }
            }
            if(black)LensOrgan(head,P(0,y+.245f,.411f),.117f,eye);
            if(id==3)
            {
                int acid=Joint(Motion.Gun,P(0,y-.035f,.393f),1,0,head);
                Tube(acid,P(0,y-.035f,.393f),P(0,y-.048f,.748f),.087f,.054f,C(0x84334a));
                Ball(acid,P(0,y-.048f,.74f),P(.056f,.056f,.082f),C(0xb9ff39,true));
            }
            if(!pale)return;
            var a=P(0,y+.104f,-.413f);var b=P(0,1.275f,-.89f);
            var c=P(0,1.655f,-.417f);var d=P(0,1.656f,.075f);
            int t1=Joint(Motion.Tail,a);
            int t2=Joint(Motion.Tail,b,1,.574f,t1);
            Tube(t1,a,b,.19f,.069f,limb);
            Tube(t2,b,c,.081f,.067f,shell);
            Tube(t2,c,d,.094f,.052f,crest);
            for(int j=0;j<5;j++)
            {
                float t=j/5f;
                Ball(t2,Vector3.Lerp(b,c,t),P(.094f,.079f,.091f),j%2==0?limb:shell,default,7,4);
                float r=j*1.257f;
                Ball(t2,d+P(.089f*Cos(r),.087f*Sin(r),0),Vector3.one*.068f,eye,default,6,4);
            }
            Tube(t2,d,d+P(0,-.253f,.12f),.074f,0,limb);
        }

        void ReefMouth()
        {
            var flesh=C(0xcf8e8d);var tip=C(0xefbdaf);var blood=C(0x74324a);
            Ball(0,P(0,.553f,-.076f),P(.494f,.429f,.571f),flesh);
            Ball(0,P(0,.837f,-.124f),P(.627f,.368f,.565f),tip,P(18,0,0),12,7);
            for(int j=0;j<4;j++)
            {
                var p=P(0,1.016f+j*.094f,-.158f-j*.119f);
                Ball(0,p,P(.302f-j*.049f,.188f,.261f),j%2==0?flesh:tip,P(24,0,0),9,5);
                Tube(0,p,p+P(0,.301f,-.049f),.078f,0,tip,6);
            }
            int head=Joint(Motion.Head,P(0,.616f,.238f));
            Ball(head,P(0,.651f,.366f),P(.377f,.36f,.299f),flesh);
            Ball(head,P(0,.526f,.56f),P(.305f,.31f,.193f),blood);
            Ball(head,P(0,.552f,.601f),P(.222f,.241f,.185f),C(0x360e22));
            int jaw=Joint(Motion.Jaw,P(0,.524f,.485f),1,0,head);
            Ball(jaw,P(0,.36f,.674f),P(.157f,.066f,.219f),C(0xce3e68));
            Ball(jaw,P(0,.44f,.749f),P(.089f,.066f,.109f),C(0xff6364,true));
            for(int i=0;i<16;i++)
            {
                float a=i*PI/8;
                var r=P(Sin(a),Cos(a),0);
                var p=P(0,.526f,.715f)+r*.238f;
                Tube(Cos(a)>0?head:jaw,p,p-r*.094f+P(0,0,.088f),.038f,0,C(0xffddbe),5);
            }
            for(int s=-1;s<=1;s+=2)
            for(int j=0;j<3;j++)
            {
                LensOrgan(head,P(s*(.087f+j*.117f),.913f-.043f*j,.523f-.032f*j),.052f,C(0x341e35));
                var baseSpike=P(s*.441f,.875f,-.29f+j*.221f);
                Tube(0,baseSpike,baseSpike+P(s*.261f,.115f,-.112f),.098f,0,tip,6);
            }
            for(int i=0;i<8;i++)
            {
                float a=(i+.5f)*PI/4;
                int s=i<4?1:-1;
                var r=P(Sin(a),0,Cos(a));
                var hip=r*.28f+P(0,.467f,0); var mid=r*.596f+P(0,.185f,0);
                var end=r*1.038f+P(.093f*Cos(a),.067f,-.093f*Sin(a));
                int arm=Joint(Motion.Thigh,hip,s,i*PI+.17f);
                int foot=Joint(Motion.Shin,mid,s,i*PI+.17f,arm);
                Tube(arm,hip,mid,.158f,.081f,flesh);
                Tube(foot,mid,end,.091f,.061f,tip);
                Ball(foot,end,P(.132f,.052f,.129f),flesh,default,7,4);
                for(int n=-1;n<=1;n++)
                {
                    var p=end+P(Cos(a),0,-Sin(a))*(n*.07f);
                    Tube(foot,p,p+r*.181f+P(0,-.052f,0),.038f,0,tip,5);
                }
            }
        }

        void AirlessHound()
        {
            var skin=C(0x17213a);var mane=C(0x273b63);var talon=C(0x65819a);
            var ivory=C(0xe4ddca);var glint=C(0xff7c6a,true);
            Ball(0,P(0,.721f,-.162f),P(.298f,.263f,.679f),skin,P(-12,0,0),12,7);
            Ball(0,P(0,.787f,.249f),P(.396f,.386f,.375f),mane);
            for(int i=0;i<4;i++)
            {
                var p=P(0,1.024f-i*.083f,.144f-i*.221f);
                Ball(0,p,P(.259f-.021f*i,.119f,.241f),i%2==0?mane:skin,P(-18,0,0),8,5);
            }
            int head=Joint(Motion.Head,P(0,.88f,.414f));
            Ball(head,P(0,.899f,.643f),P(.309f,.311f,.39f),skin,P(9,0,0));
            Ball(head,P(0,.69f,.87f),P(.217f,.212f,.209f),C(0x4b1427));
            int jaw=Joint(Motion.Jaw,P(0,.746f,.699f),1,0,head);
            Ball(jaw,P(0,.532f,.907f),P(.212f,.106f,.264f),mane,P(16,0,0));
            Ball(head,P(0,.886f,.933f),P(.26f,.123f,.234f),skin);
            for(int n=-4;n<=4;n++)
            {
                float x=n*.05f,z=1.148f-.0066f*n*n;
                Tube(head,P(x,.88f,z),P(x*.896f,.679f+.045f*(n&1),z+.036f),.03f,0,ivory,5);
                Tube(jaw,P(x*.85f,.556f,z-.035f),P(x*.81f,.686f,z+.023f),.027f,0,ivory,5);
            }
            for(int s=-1;s<=1;s+=2)
            {
                LensOrgan(head,P(s*.199f,1.003f,.879f),.052f,glint);
                for(int i=0;i<2;i++)
                {
                    var root=P(s*.17f,1.064f,.697f-i*.17f);
                    int whip=Joint(Motion.Tendril,root,s,i*.88f,head);
                    Tube(whip,root,root+P(s*.277f,.23f,-.31f-i*.068f),.034f,0,glint,6);
                }
                for(int j=0;j<2;j++)
                {
                    int d=j==0?-1:1;
                    float phase=s==d?PI:0;
                    var shoulder=P(.221f*s,.724f,.411f*d-.083f);
                    var elbow=P(.612f*s,.709f,.688f*d-.033f);
                    var ankle=P(.688f*s,.173f,.69f*d);
                    int limb=Joint(Motion.Thigh,shoulder,s,phase);
                    int toe=Joint(Motion.Shin,elbow,s,phase,limb);
                    Tube(limb,shoulder,elbow,.207f,.134f,mane);
                    Ball(limb,elbow,P(.131f,.149f,.157f),skin);
                    Tube(toe,elbow,ankle,.149f,.072f,skin);
                    Tube(toe,elbow,elbow+P(s*.152f,.257f,-.073f),.095f,0,talon,7);
                    for(int i=-1;i<=1;i++)
                        Tube(toe,ankle+P(.046f*i,0,0),ankle+P(.101f*i,-.166f,.166f),.063f,0,talon,6);
                }
            }
        }
    }
}

