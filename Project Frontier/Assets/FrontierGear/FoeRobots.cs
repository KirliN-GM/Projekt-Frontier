using UnityEngine;

public sealed partial class FoeRig
{
    sealed partial class Sculpt
    {
        static readonly Color32
            rRubber=C(0x171C23), rGraphite=C(0x333C48), rSteel=C(0x65707A),
            rNickel=C(0xBBC5C3), rGreen=C(0x69734A), rOlive=C(0x484F32),
            rSage=C(0x9EAA7C), rYellow=C(0xF5AE31), rOchre=C(0xAF6120),
            rMaroon=C(0x83291E), rRed=C(0xFF2821,true), rBlue=C(0x3DDEFF,true),
            rLamp=C(0xFFF3AC,true);

        // Hard links and hinge caps share the leg joint. The polished rod extends
        // inside the socket so a gap never appears during the recovery step.
        void RLink(int joint,Vector3 a,Vector3 b,float r,Color32 shell)
        {
            var axis=b-a;
            Tube(joint,a,b,r*.63f,r*.52f,rNickel,6);
            Tube(joint,a+axis*.05f,a+axis*.72f,r*1.1f,r*.85f,shell,7);
            Tube(joint,a+axis*.67f,a+axis*.78f,r*.96f,r*.96f,rGraphite,7);
        }

        void RHinge(int joint,Vector3 c,int side,float radius,Color32 cap)
        {
            var d=Vector3.right*(side*radius);
            Tube(joint,c-.68f*d,c+.78f*d,radius,radius,rGraphite);
            Tube(joint,c+.76f*d,c+.90f*d,radius*.76f,radius*.70f,cap);
            Tube(joint,c+.86f*d,c+d,radius*.38f,radius*.31f,rNickel,6);
        }

        void RLens(int joint,Vector3 c,float radius,Color32 glass)
        {
            var d=Vector3.forward*radius;
            Tube(joint,c-.7f*d,c+.42f*d,radius*1.22f,radius,rRubber,7);
            Tube(joint,c+.37f*d,c+.72f*d,radius*.74f,radius*.59f,glass,7);
        }

        // Inset top plating catches the key light from above.
        void RPlate(int joint,Vector3 c,Vector3 size,Color32 basePaint,Color32 top)
        {
            Box(joint,c,size,basePaint);
            Box(joint,c+Vector3.up*(size.y*.51f),P(size.x*.89f,size.y*.13f,size.z*.93f),top);
        }

        void RStripe(int joint,Vector3 c,int n,float pitch)
        {
            Box(joint,c,P((n+1)*pitch,.033f,.108f),rRubber);
            for(int i=0;i<n;i++)
                Box(joint,c+P((i-(n-1)*.5f)*pitch,.016f,0),P(pitch*.48f,.012f,.114f),rYellow,P(0,-29,0));
        }

        void RToes(int shin,Vector3 ankle,float r,int side,bool claw)
        {
            var heel=P(ankle.x,r*.37f,ankle.z);
            Tube(shin,heel,ankle,r,r*.75f,rGraphite,7);
            if(!claw)
            {
                Box(shin,heel+P(0,0,r*.27f),P(r*2,r*.74f,r*2.7f),rRubber);
                Box(shin,heel+P(0,.39f*r,r*.37f),P(r*1.8f,r*.35f,r*2.15f),rSteel);
                return;
            }
            for(int i=-1;i<=1;i++)
            {
                var tip=heel+P(i*r*1.16f,-r*.17f,(i==0?1.95f:1.41f)*r);
                Tube(shin,ankle,tip,r*.54f,r*.21f,i==0?rSteel:rGraphite,5);
            }
            Tube(shin,heel,heel+P(side*r*.29f,-r*.14f,-1.27f*r),r*.5f,r*.24f,rSteel,5);
        }

        // The rotor, rail gun and exosuit use heavier hip plates than the two
        // infantry chassis, which have short upper legs and narrow ankles.
        void RBiped(int side,Vector3 hip,Vector3 knee,Vector3 ankle,float r,Color32 paint,bool claw)
        {
            float phase=side<0 ? 0 : Mathf.PI;
            int upper=Joint(Motion.Thigh,hip,side,phase);
            int lower=Joint(Motion.Shin,knee,side,phase,upper);
            RLink(upper,hip,knee,r,paint);
            RLink(lower,knee,ankle,r*.82f,paint);
            RHinge(upper,hip,side,r*1.26f,rSteel);
            RHinge(lower,knee,side,r*1.12f,paint);
            var d=Vector3.right*(side*r*.83f);
            Tube(lower,knee+d,ankle+d*.5f,.34f*r,.23f*r,rRubber,5);
            RToes(lower,ankle,r*1.15f,side,claw);
        }

        void RQuad(int side,int end,bool small)
        {
            var hip=P((small?.23f:.38f)*side,small?.53f:.86f,(small?.19f:.31f)*end);
            var elbow=P((small?.66f:.82f)*side,small?.79f:.76f,(small?.52f:.57f)*end);
            var ankle=P((small?.88f:.94f)*side,.11f,(small?.76f:.82f)*end);
            float phase=side*end>0 ? Mathf.PI : 0;
            int arm=Joint(Motion.Thigh,hip,side,phase);
            int strut=Joint(Motion.Shin,elbow,side,phase,arm);
            float radius=small?.084f:.109f;
            RLink(arm,hip,elbow,radius,rOlive);
            RLink(strut,elbow,ankle,radius,rGreen);
            RHinge(strut,elbow,side,radius*1.24f,rSteel);
            RHinge(arm,hip,side,radius*1.35f,rOlive);
            if(small)
            {
                Tube(strut,ankle-Vector3.up*.11f,ankle,.115f,.096f,rRubber,7);
                Tube(strut,ankle,ankle+Vector3.up*.035f,.098f,.088f,rSage,7);
                var light=elbow+P(0,.097f,0);
                Tube(strut,light,light+Vector3.up*.052f,.055f,.054f,rRed,6);
            }
            else RToes(strut,ankle,.119f,side,true);
        }

        void Robots(int id)
        {
            switch(id)
            {
                case 19: RBattery(); break;
                case 20: RExcavator(); break;
                case 21: RRotor(); break;
                case 22: RLancer(); break;
                case 23: RSpider(); break;
                case 24:
                case 25: RInfantry(id==25); break;
            }
        }

        // 19. The squat chassis carries an independent turret and a pair of
        // recoiling cannons, with four loaded short-range tubes behind the mantlet.
        void RBattery()
        {
            for(int s=-1;s<=1;s+=2){ RQuad(s,1,false); RQuad(s,-1,false); }
            RPlate(0,P(0,.82f,0),P(.81f,.25f,.76f),rGraphite,rSteel);
            Tube(0,P(0,.93f,0),P(0,1.15f,0),.34f,.27f,rRubber,10);
            Tube(0,P(0,1.05f,0),P(0,1.13f,0),.33f,.32f,rNickel,10);
            int hull=Joint(Motion.Head,P(0,1.12f,0));
            int gun=Joint(Motion.Gun,P(0,1.38f,.16f),1,0,hull);
            RPlate(hull,P(0,1.4f,-.08f),P(.63f,.55f,.81f),rOlive,rGreen);
            Box(hull,P(0,1.56f,.31f),P(.52f,.18f,.18f),rGreen,P(14,0,0));
            RPlate(hull,P(0,1.744f,-.08f),P(.28f,.09f,.33f),rRubber,rSage);
            RStripe(hull,P(0,1.71f,-.35f),5,.072f);
            for(int s=-1;s<=1;s+=2)
            {
                var socket=P(.157f*s,1.32f,.298f);
                Tube(gun,socket,socket+P(0,0,.26f),.136f,.12f,rSteel);
                Tube(gun,socket+P(0,0,.24f),socket+P(0,0,.77f),.078f,.062f,rRubber,7);
                Tube(gun,socket+P(0,0,.57f),socket+P(0,0,.76f),.101f,.092f,rGraphite,7);
                RLens(gun,socket+P(0,0,.765f),.055f,rMaroon);
                RPlate(hull,P(.402f*s,1.44f,-.12f),P(.244f,.46f,.65f),rGreen,rSage);
                for(int i=0;i<2;i++)
                    RLens(hull,P(.402f*s,1.34f+.205f*i,.232f),.089f,rRed);
                for(int i=0;i<3;i++)
                    Box(hull,P(.402f*s,1.713f,-.18f+.086f*i),P(.147f,.019f,.04f),rGraphite);
                RLens(hull,P(.13f*s,1.55f,.413f),.054f,rLamp);
            }
        }

        // 20. Industrial hull, sealed pilot window, two-stage actuators, auger
        // with helical cutting teeth, and a box scoop with a castellated edge.
        void RExcavator()
        {
            RPlate(0,P(0,.94f,-.13f),P(.926f,.32f,.57f),rOchre,rYellow);
            RPlate(0,P(0,1.385f,-.09f),P(.66f,.88f,.566f),rYellow,rOchre);
            Box(0,P(0,1.402f,.22f),P(.536f,.695f,.175f),rGraphite);
            Box(0,P(0,1.42f,.31f),P(.45f,.596f,.022f),C(0x263244));
            Box(0,P(0,1.63f,.329f),P(.336f,.045f,.021f),rLamp);
            Box(0,P(.16f,1.4f,.335f),P(.034f,.205f,.025f),rNickel);
            RStripe(0,P(0,1.893f,.01f),6,.076f);
            for(int s=-1;s<=1;s+=2)
            {
                var hip=P(.378f*s,.91f,-.064f);
                RBiped(s,hip,P(.449f*s,.547f,.18f),P(.49f*s,.158f,-.075f),.154f,rOchre,false);
                RLens(0,P(.26f*s,.935f,.188f),.086f,rLamp);
                // Paired boom rails, coiled hoses and crown-mounted warning bands.
                var baseHinge=P(.4f*s,1.615f,-.1f);
                var shoulder=P(.818f*s,1.92f,0);
                var elbow=P(.972f*s,1.284f,.264f);
                int boom=Joint(Motion.Arm,baseHinge,s);
                int claw=Joint(Motion.Claw,elbow,s,0,boom);
                Tube(boom,baseHinge,shoulder,.18f,.214f,rYellow,6);
                RHinge(boom,baseHinge,s,.152f,rOchre);
                RHinge(boom,shoulder,s,.213f,rYellow);
                RPlate(boom,shoulder+P(0,.123f,0),P(.415f,.186f,.487f),rYellow,rYellow);
                RStripe(boom,shoulder+P(0,.245f,.09f),5,.063f);
                RLink(boom,shoulder,elbow,.146f,rYellow);
                Tube(boom,shoulder+P(0,0,.158f),elbow+P(0,0,.13f),.058f,.044f,rNickel,7);
                Tube(boom,shoulder+P(0,0,-.145f),elbow+P(0,0,-.123f),.062f,.044f,rRubber,6);
                RHinge(claw,elbow,s,.169f,rYellow);
                var wrist=P(.919f*s,1.064f,.626f);
                RLink(claw,elbow,wrist,.18f,rOchre);
                if(s<0)
                {
                    Box(claw,wrist+P(0,-.083f,.057f),P(.491f,.379f,.191f),rYellow,P(-19,0,0));
                    Box(claw,wrist+P(0,-.11f,.127f),P(.403f,.259f,.159f),rGraphite,P(-19,0,0));
                    for(int j=-1;j<=1;j+=2)
                        Box(claw,wrist+P(.21f*j,-.116f,.213f),P(.074f,.345f,.313f),rOchre,P(10,0,0));
                    Box(claw,wrist+P(0,-.256f,.225f),P(.473f,.079f,.313f),rYellow);
                    for(int j=0;j<4;j++)
                        Box(claw,wrist+P(-.18f+.12f*j,-.235f,.4f),P(.078f,.056f,.167f),rNickel,P(-17,0,0));
                }
                else
                {
                    var hub=wrist+P(0,0,.101f);
                    int cutter=Joint(Motion.Drill,hub,s,0,claw);
                    Tube(claw,wrist-P(0,0,.083f),hub,.203f,.243f,rYellow,10);
                    Tube(cutter,hub,hub+P(0,0,.635f),.215f,.009f,rGraphite,10);
                    Vector3 last=default;
                    for(int j=0;j<=22;j++)
                    {
                        float t=j/22f, angle=t*5.2f*Mathf.PI;
                        float r=.239f*(1-t)+.014f;
                        var edge=hub+P(r*Mathf.Cos(angle),r*Mathf.Sin(angle),.608f*t);
                        if(j>0)Tube(cutter,last,edge,.035f,.034f,rNickel,4);
                        last=edge;
                    }
                }
            }
        }

        // Rusthaven's foreman has retrofitted an excavator with a shielded
        // command cab and twin anchor launchers. Both recoil on their own pivots.
        void Overseer()
        {
            var oxide=C(0x9E3925);
            var trim=C(0xDB6230);
            var arc=C(0x35FFCF,true);
            RPlate(0,P(0,1.43f,.36f),P(.674f,.612f,.128f),oxide,trim);
            Box(0,P(0,1.51f,.431f),P(.593f,.181f,.062f),rRubber);
            Box(0,P(0,1.51f,.468f),P(.514f,.046f,.024f),arc);
            RLens(0,P(0,1.51f,.511f),.119f,arc);
            for(int i=0;i<3;i++)
                Box(0,P(0,1.19f+.065f*i,.435f),P(.36f-.053f*i,.035f,.055f),rGraphite);
            RPlate(0,P(0,1.981f,-.21f),P(.986f,.192f,.331f),rGraphite,oxide);
            for(int s=-1;s<=1;s+=2)
            {
                var socket=P(.369f*s,2.185f,-.186f);
                int gun=Joint(Motion.Gun,socket,s);
                RPlate(gun,socket,P(.291f,.27f,.64f),oxide,trim);
                RStripe(gun,socket+P(0,.176f,.02f),4,.047f);
                var muzzle=socket+P(0,0,.81f);
                Tube(gun,socket,muzzle,.112f,.087f,rGraphite,8);
                for(int i=0;i<3;i++)
                {
                    var collar=muzzle-P(0,0,.065f+i*.119f);
                    Tube(gun,collar,collar+P(0,0,.058f),.115f,.115f,i==1?arc:rNickel,8);
                }
                RLens(gun,muzzle,.071f,arc);
                // Rear capacitor banks remain visible from the top camera.
                var foot=P(.249f*s,1.02f,-.52f);
                Tube(0,foot,foot+P(0,.812f,0),.142f,.142f,rSteel,8);
                for(int i=0;i<3;i++)
                {
                    var band=foot+P(0,.12f+i*.246f,0);
                    Tube(0,band,band+P(0,.063f,0),.155f,.155f,arc,8);
                }
            }
        }

        // Decontamination unit on four outrigger legs. A segmented blue halo
        // tracks the head. Two independent cutter arms flank the scanner.
        void Curator()
        {
            var porcelain=C(0xE2E9DF);
            var navy=C(0x233145);
            var ice=C(0x79F7FF,true);
            var orange=C(0xE77136);
            var hip=P(0,.92f,0);
            Tube(0,hip-P(0,.17f,0),hip+P(0,.23f,0),.48f,.59f,navy,14);
            Tube(0,hip+P(0,.112f,0),hip+P(0,.18f,0),.607f,.607f,ice,14);
            RPlate(0,P(0,1.28f,0),P(1.12f,.29f,.92f),navy,porcelain);
            var pivot=P(0,1.43f,0);
            int head=Joint(Motion.Head,pivot);
            int scanner=Joint(Motion.Gun,pivot,1,0,head);
            Ball(head,pivot+P(0,.19f,0),P(.47f,.424f,.45f),porcelain,default,16,9);
            RPlate(scanner,P(0,1.67f,.382f),P(.661f,.289f,.29f),navy,rNickel);
            for(int i=-2;i<=2;i++)
                RLens(scanner,P(i*.125f,1.67f,.56f),i==0?.076f:.048f,i==0?rRed:ice);
            Tube(head,pivot+P(0,.541f,0),pivot+P(0,.773f,0),.11f,.118f,rSteel);
            Tube(head,pivot+P(0,.752f,0),pivot+P(0,.875f,0),.155f,.091f,rRed,10);
            for(int i=0;i<16;i++)
            {
                var turn=Quaternion.Euler(0,22.5f*i,0);
                var center=pivot+turn*P(0,.739f,.49f);
                Box(head,center,P(.177f,.123f,.136f),i%4==0?orange:navy,P(0,22.5f*i,0));
                Box(head,center+P(0,.071f,0),P(.148f,.026f,.101f),ice,P(0,22.5f*i,0));
                if(i%4==0)Tube(head,pivot+P(0,.737f,0),center,.044f,.044f,rNickel,6);
            }
            for(int s=-1;s<=1;s+=2)
            {
                RQuad(s,1,false);RQuad(s,-1,false);
                var shoulder=P(.531f*s,1.351f,0);
                var elbow=P(.855f*s,1.663f,.102f);
                var wrist=P(.882f*s,1.35f,.671f);
                int arm=Joint(Motion.Arm,shoulder,s);
                int cutter=Joint(Motion.Claw,wrist,s,0,arm);
                RLink(arm,shoulder,elbow,.132f,orange);
                RHinge(arm,elbow,s,.151f,porcelain);
                RLink(arm,elbow,wrist,.141f,porcelain);
                RHinge(cutter,wrist,s,.158f,navy);
                for(int jaw=-1;jaw<=1;jaw+=2)
                {
                    var blade=wrist+P(0,jaw*.138f,.275f);
                    Box(cutter,blade,P(.112f,.116f,.514f),porcelain,P(-jaw*15,0,0));
                    Box(cutter,blade+P(-s*.019f,-jaw*.051f,.042f),P(.081f,.037f,.445f),ice,P(-jaw*15,0,0));
                }
                var tank=P(s*.295f,1.21f,-.48f);
                Tube(0,tank,tank+P(0,.63f,0),.164f,.164f,navy,10);
                for(int i=0;i<4;i++)
                    Tube(0,tank+P(0,.114f+i*.133f,0),tank+P(0,.185f+i*.133f,0),.176f,.176f,i==2?rBlue:porcelain,10);
            }
        }

        // Ferrum. The entire crucible rotates about the axle between two
        // trunnions. Its glowing surface and spillway share the same bone.
        void Smelter()
        {
            var iron=C(0x472C28);
            var copper=C(0xC45827);
            var hot=C(0xFF5815,true);
            var gold=C(0xFFB32B,true);
            RPlate(0,P(0,.89f,0),P(1.38f,.37f,1.17f),rGraphite,iron);
            RStripe(0,P(0,.97f,.61f),9,.093f);
            RLens(0,P(0,.84f,.63f),.104f,rLamp);

            var pivot=P(0,1.58f,.18f);
            int ladle=Joint(Motion.Ladle,pivot);
            void Ring(float lo,float hi,float bottom,float top,Color32 paint)
                =>Tube(ladle,pivot+P(0,lo,0),pivot+P(0,hi,0),bottom,top,paint,14);
            Ring(-.41f,.36f,.345f,.566f,iron);
            Ring(-.355f,-.265f,.394f,.421f,rSteel);
            Ring(-.162f,-.117f,.426f,.448f,hot);
            Ring(.153f,.223f,.534f,.563f,copper);
            Ring(.31f,.401f,.598f,.598f,rGraphite);
            Ring(.401f,.412f,.506f,.486f,hot);
            Ring(.412f,.42f,.394f,.355f,gold);
            Ring(.42f,.424f,.227f,.206f,rLamp);
            Box(ladle,pivot+P(0,.359f,.639f),P(.344f,.095f,.501f),rSteel);
            Box(ladle,pivot+P(0,.411f,.642f),P(.191f,.021f,.486f),gold);
            for(int s=-1;s<=1;s+=2)
            {
                RQuad(s,1,false);RQuad(s,-1,false);
                var axis=pivot+P(.676f*s,0,0);
                RLink(0,P(.565f*s,.925f,-.167f),axis,.188f,rYellow);
                RHinge(0,axis,s,.236f,copper);
                Box(ladle,pivot+P(s*.143f,.439f,.676f),P(.059f,.088f,.424f),iron);
                for(int i=1;i<=5;i++)
                {
                    float angle=30*i*s;
                    var radial=Quaternion.Euler(0,angle,0);
                    Box(ladle,pivot+radial*P(0,0,.473f),P(.093f,.615f,.054f),copper,P(16,angle,0));
                }
                var stack=P(s*.408f,1.02f,-.464f);
                Tube(0,stack,stack+P(0,1.173f,0),.166f,.127f,rGraphite,9);
                for(int i=0;i<3;i++)
                {
                    var vent=stack+P(0,.702f+.124f*i,0);
                    Tube(0,vent,vent+P(0,.043f,0),.154f,.154f,hot,9);
                }
                Tube(0,stack+P(0,1.062f,0),stack+P(0,1.199f,0),.179f,.203f,rSteel,9);
                Tube(0,stack+P(0,1.199f,0),stack+P(0,1.204f,0),.148f,.148f,rRubber,9);
            }
        }

        // 21. Twin rotating four-barrel clusters, thermite tubes rising from
        // the back of a dark spherical receiver and long reverse-jointed legs.
        void RRotor()
        {
            var body=P(0,1.18f,0);
            int head=Joint(Motion.Head,body);
            int gun=Joint(Motion.Gun,body,1,0,head);
            Ball(head,body,P(.416f,.418f,.43f),rGraphite,default,14,9);
            Tube(head,body-P(0,.086f,0),body+P(0,.024f,0),.427f,.428f,rRubber,14);
            Tube(head,body-P(0,.095f,0),body-P(0,.061f,0),.425f,.431f,rSteel,14);
            RLens(head,body+P(0,.202f,.364f),.103f,rRed);
            for(int s=-1;s<=1;s+=2)
            {
                RBiped(s,P(.243f*s,.921f,-.04f),P(.355f*s,.591f,-.27f),P(.409f*s,.127f,.126f),.088f,rGraphite,true);
                RHinge(head,body+P(.356f*s,.043f,0),s,.128f,rSteel);
                for(int j=0;j<2;j++)
                {
                    var vent=body+P((.143f+.159f*j)*s,.283f-.107f*j,-.141f);
                    var dir=P((.084f+.132f*j)*s,.255f-.051f*j,-.106f);
                    Tube(head,vent,vent+dir,.122f,.118f,rRubber);
                    Tube(head,vent+dir*.42f,vent+dir*.87f,.128f,.128f,rRed);
                    Tube(head,vent+dir*.85f,vent+dir*1.07f,.127f,.119f,rSteel);
                    Tube(head,vent+dir*1.04f,vent+dir*1.085f,.078f,.077f,rRubber);
                }
                var breech=body+P(.208f*s,.027f,.265f);
                Tube(gun,breech,breech+P(0,0,.252f),.15f,.14f,rRubber);
                Tube(gun,breech+P(0,0,.19f),breech+P(0,0,.246f),.154f,.145f,rSteel);
                int rotor=Joint(Motion.Drill,breech,s,0,gun);
                for(int j=0;j<4;j++)
                {
                    var start=breech+P(j==0?.069f:j==1?-.069f:0,j==2?.069f:j==3?-.069f:0,.241f);
                    Tube(rotor,start,start+P(0,0,.52f),.037f,.034f,rSteel,6);
                    Tube(rotor,start+P(0,0,.45f),start+P(0,0,.54f),.044f,.039f,rNickel,6);
                    Tube(rotor,start+P(0,0,.53f),start+P(0,0,.547f),.025f,.023f,rRubber,6);
                }
                Tube(rotor,breech+P(0,0,.54f),breech+P(0,0,.63f),.129f,.126f,rRubber);
            }
        }

        // 22. Heavy power pack behind the hip, blue edge-lit magnetic rails
        // above it and flexible cable loops from the pack into the weapon.
        void RLancer()
        {
            RPlate(0,P(0,.764f,-.132f),P(.64f,.548f,.955f),rOlive,rGreen);
            RPlate(0,P(0,.821f,-.642f),P(.72f,.656f,.406f),rGreen,rSage);
            RStripe(0,P(0,1.2f,-.54f),7,.084f);
            for(int j=0;j<4;j++) Box(0,P(0,.662f+.099f*j,-.857f),P(.535f,.058f,.033f),rGraphite);
            for(int s=-1;s<=1;s+=2)
            {
                RBiped(s,P(.343f*s,.8f,-.16f),P(.471f*s,.504f,-.383f),P(.489f*s,.165f,.04f),.13f,rGreen,true);
                RHinge(0,P(.31f*s,.817f,.138f),s,.168f,rOlive);
                Box(0,P(.358f*s,1.04f,-.56f),P(.019f,.035f,.209f),rRed);
                RLens(0,P(.185f*s,.812f,.359f),.083f,rLamp);
            }
            Tube(0,P(0,.964f,.09f),P(0,1.371f,.09f),.167f,.147f,rGraphite);
            Tube(0,P(0,1.137f,.09f),P(0,1.241f,.09f),.209f,.198f,rSteel);
            int head=Joint(Motion.Head,P(0,1.301f,.09f));
            int gun=Joint(Motion.Gun,P(0,1.416f,.082f),1,0,head);
            RPlate(head,P(0,1.45f,-.119f),P(.519f,.343f,.615f),rGreen,rOlive);
            RPlate(head,P(0,1.67f,-.058f),P(.18f,.094f,.317f),rGraphite,rSteel);
            RStripe(head,P(0,1.65f,-.302f),4,.094f);
            for(int s=-1;s<=1;s+=2)
            {
                RPlate(gun,P(.156f*s,1.447f,.577f),P(.124f,.185f,1.043f),rGreen,rSage);
                Box(gun,P(.08f*s,1.45f,.596f),P(.036f,.056f,.947f),rBlue);
                Box(gun,P(.156f*s,1.441f,1.058f),P(.143f,.233f,.15f),rGraphite);
                RLens(gun,P(.156f*s,1.444f,1.15f),.059f,rBlue);
                Box(gun,P(.221f*s,1.458f,.247f),P(.058f,.264f,.188f),rSteel);
                var bend=P(.267f*s,1.151f,.236f);
                Tube(head,P(.211f*s,1.364f,-.245f),bend,.032f,.037f,rRubber,6);
                Tube(head,bend,P(.196f*s,1.391f,.62f),.037f,.027f,rRubber,6);
            }
            RLens(head,P(0,1.685f,.109f),.049f,rRed);
        }

        // 23. Four long low-strung servo legs, quadrant lamps, belly autocannon
        // and a pair of exposed red detonation cells.
        void RSpider()
        {
            var c=P(0,.622f,0);
            int head=Joint(Motion.Head,c);
            int gun=Joint(Motion.Gun,c-P(0,.141f,0),1,0,head);
            Ball(head,c,P(.393f,.36f,.441f),rGreen,default,12,8);
            Tube(head,c-P(0,.192f,0),c-P(0,.111f,0),.352f,.416f,rRubber,12);
            Tube(head,c+P(0,.291f,0),c+P(0,.34f,0),.237f,.205f,rOlive,10);
            Tube(head,c+P(0,.33f,0),c+P(0,.368f,0),.184f,.148f,rSage,10);
            for(int s=-1;s<=1;s+=2)
            {
                RQuad(s,1,true); RQuad(s,-1,true);
                for(int j=0;j<3;j++)
                    RLens(head,c+P(s*(.087f+j*.078f),.074f+.05f*j,.423f-.058f*j),.051f,rRed);
                var cell=c+P(.219f*s,.168f,-.27f);
                var axis=P(.032f*s,.129f,-.102f);
                Tube(head,cell-axis,cell+axis,.089f,.089f,rMaroon,7);
                Tube(head,cell+axis*.15f,cell+axis*.81f,.093f,.092f,rRed,7);
                Tube(head,cell+axis*.79f,cell+axis,.096f,.099f,rGraphite,7);
                Box(head,c+P(.39f*s,.016f,-.023f),P(.019f,.05f,.176f),rBlue);
            }
            var p=c+P(0,-.116f,.328f);
            Tube(gun,p,p+P(0,0,.277f),.108f,.096f,rGraphite);
            Tube(gun,p+P(0,0,.232f),p+P(0,0,.519f),.068f,.063f,rSteel);
            Tube(gun,p+P(0,0,.367f),p+P(0,0,.415f),.079f,.079f,rYellow);
            RLens(gun,p+P(0,0,.521f),.058f,rRubber);
        }

        // 24 and 25. A spherical weapons platform with underbarrel grenades and
        // a light infantry droid with a separate optical head and carbine.
        void RInfantry(bool scout)
        {
            var paint=scout?rGreen:rGraphite;
            var trim=scout?rSage:rSteel;
            float bodyHeight=scout?1.11f:1.291f;
            float spread=scout?.217f:.299f;
            var headCentre=P(0,scout?1.481f:1.333f,0);
            var grip=P(.072f,scout?1.034f:.989f,.467f);
            var axis=Quaternion.Euler(0,29,0);
            Vector3 Offset(float y,float z)=>grip+axis*P(0,y,z);
            int head=Joint(Motion.Head,headCentre);
            int gun=Joint(Motion.Gun,P(0,bodyHeight,0));
            Tube(0,P(0,.71f,0),P(0,1.41f,0),.112f,.102f,rRubber);
            Ball(0,P(0,.782f,0),P(spread,.161f,.146f),rGraphite,default,9,5);
            if(scout)
            {
                Ball(0,P(0,1.081f,0),P(.182f,.25f,.141f),rGreen);
                Box(0,P(0,1.151f,.112f),P(.206f,.187f,.094f),rSage,P(-13,0,0));
                Tube(0,P(.121f,1.07f,-.13f),P(.164f,1.798f,-.21f),.018f,.008f,rGraphite,5);
            }
            else
            {
                RPlate(0,P(0,1.22f,-.277f),P(.461f,.393f,.211f),rRubber,rGraphite);
                Box(0,P(0,.973f,.06f),P(.347f,.149f,.159f),rSteel);
            }
            float radius=scout?.219f:.361f;
            Ball(head,headCentre,P(radius,radius*(scout?.869f:1.071f),radius),paint,default,13,9);
            Tube(head,headCentre-P(0,.36f*radius,0),headCentre-P(0,.206f*radius,0),radius*.96f,radius,rRubber,12);
            Box(head,headCentre+P(0,radius*.839f,radius*.367f),P(radius*.661f,.059f,radius*.477f),trim,P(21,0,0));
            for(int s=-1;s<=1;s+=2)
            {
                RBiped(s,P(.627f*spread*s,.76f,0),P(.88f*spread*s,.415f,.125f),P(spread*s,.091f,-.059f),
                    scout?.061f:.085f,paint,false);
                var ear=headCentre+P(radius*s,0,0);
                RHinge(head,ear,s,radius*.3f,rSteel);
                for(int i=0;i<3;i++)
                    RLens(head,headCentre+P((.218f+.205f*i)*s,.065f+.162f*i,.963f-.134f*i)*radius,radius*.148f,rRed);
                var shoulder=P((scout?.203f:.406f)*s,bodyHeight+.033f,0);
                var elbow=P((scout?.32f:.485f)*s,scout?.939f:.882f,.156f);
                var hand=Offset(-.05f,s*(scout?.156f:.216f));
                float r=scout?.057f:.084f;
                RLink(gun,shoulder,elbow,r,paint);
                RLink(gun,elbow,hand,r,rGraphite);
                RHinge(gun,shoulder,s,r*1.41f,trim);
                Tube(gun,hand-P(0,.069f,0),hand+P(0,.078f,0),r,r,rSteel,6);
            }
            var ang=P(0,29,0);
            Box(gun,Offset(0,-.09f),P(.155f,.146f,scout?.519f:.708f),rRubber,ang);
            Box(gun,Offset(.061f,-.076f),P(.171f,.074f,scout?.445f:.639f),paint,ang);
            Box(gun,Offset(-.131f,-.123f),P(.097f,.167f,.123f),trim,ang);
            Tube(gun,Offset(0,.109f),Offset(0,scout?.485f:.632f),.055f,.043f,rSteel,7);
            Tube(gun,Offset(.131f,-.189f),Offset(.131f,.051f),.049f,.052f,rSteel,6);
            Tube(gun,Offset(.131f,.047f),Offset(.131f,.061f),.039f,.038f,rBlue,6);
            if(!scout)
            {
                Tube(gun,Offset(-.071f,.023f),Offset(-.071f,.392f),.082f,.081f,rGraphite);
                Tube(gun,Offset(-.071f,.35f),Offset(-.071f,.411f),.088f,.084f,rYellow);
                Tube(gun,Offset(-.071f,.402f),Offset(-.071f,.425f),.065f,.06f,rRubber);
            }
        }
    }
}

