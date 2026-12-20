namespace Frontier.Campaign
{
using UnityEngine;

internal sealed partial class HeavySculpt
{
    public void Torso(Transform hips,Transform chest)
    {
        JointAt(hips);
        Loft(Pants,16,new(-.145f,.156f,.121f),new(-.084f,.256f,.171f),new(0,.248f,.166f),new(.095f,.209f,.144f));
        Loft(Belt,20,new(.029f,.248f,.176f),new(.106f,.233f,.166f));
        Plate(Joint,P(0,.067f,.171f),.146f,.078f,.044f);
        Plate(Steel,P(0,.065f,.196f),.109f,.052f,.015f);
        Plate(Rubber,P(0,.065f,.206f),.07f,.027f,.008f);
        for(int s=-1;s<=1;s+=2)
        {
            for(int j=0;j<3;j++)
            {
                float a=s*(.43f+j*.40f);
                Vector3 p=P(.245f*Mathf.Sin(a),.068f,.167f*Mathf.Cos(a));
                Plate(j==1?Iron:Rubber,p,.04f,.092f,.032f,0,a*57);
            }
            Plate(Leather,P(s*.105f,.041f,-.163f),.16f,.108f,.082f,0,-s*16);
            Plate(Belt,P(s*.111f,.059f,-.205f),.152f,.063f,.026f,0,-s*16);
            Plate(Iron,P(s*.119f,.043f,-.222f),.031f,.052f,.013f,0,-s*16);
            Plate(Copper,P(s*.12f,.044f,-.232f),.017f,.016f,.007f,0,-s*16);
        }

        JointAt(chest);
        Loft(Shirt,20,new(-.135f,.211f,.139f),new(-.075f,.22f,.153f),new(-.046f,.21f,.148f),
             new(.011f,.227f,.154f),new(.068f,.241f,.16f),new(.18f,.296f,.188f),
             new(.253f,.335f,.204f),new(.338f,.306f,.16f),new(.391f,.209f,.113f));
        Loft(Skin,20,new(.281f,.262f,.134f),new(.353f,.288f,.151f),
            new(.394f,.225f,.129f),new(.44f,.14f,.104f),new(.507f,.1f,.112f,0,.022f));
        for(int s=-1;s<=1;s+=2)
        {
            // Trapezius, collarbone and the two arm holes of the tank top.
            Oval(Skin,P(.186f*s,.37f,.004f),.173f,.078f,.129f,-15*s,12);
            Oval(Shirt,P(.139f*s,.244f,.065f),.154f,.1f,.12f,6*s,14);
            Oval(Shirt,P(.145f*s,.231f,-.067f),.152f,.136f,.104f,-10*s,12);
            Oval(Shirt,P(.202f*s,.356f,0),.067f,.104f,.155f,-9*s);
            for(int d=-1;d<=1;d+=2)
            {
                var collar=P(.176f*s,.424f,d*.1f);
                var mid=P(.097f*s,.339f,d*.16f);
                Link(Fabric,collar,mid,.011f);
                Link(Fabric,mid,P(0,.31f,d*.183f),.011f);
            }
            Link(Fabric,P(.277f*s,.277f,-.135f),P(.205f*s,.01f,-.083f),.01f);
            for (int j=0;j<3;++j) Plate(Joint,P(.19f*s,.036f*j,.113f),.074f,.033f,.045f,-9*s,29*s);
        }
        // Diagonal harness laid over the rib cage, with a matching return on the back.
        for(int s=-1;s<=1;s+=2)
        {
            Plate(Rubber,P(-.036f,.136f,s*.163f),.075f,.435f,.046f,-39,0,s*15);
            Plate(Belt,P(-.036f,.136f,s*.187f),.058f,.437f,.013f,-39,0,s*15);
            Plate(Iron,P(-.102f,.06f,s*.176f),.084f,.067f,.026f,-39,0,s*15);
            Plate(Rubber,P(-.102f,.06f,s*.191f),.056f,.039f,.011f,-39);
            Plate(Joint,P(.145f,.337f,s*.159f),.087f,.225f,.064f,-33,0,-s*28);
            Plate(Belt,P(.148f,.337f,s*.193f),.058f,.22f,.014f,-33,0,-s*28);
            Plate(Iron,P(.125f,.305f,s*.218f),.105f,.089f,.034f,-33);
            Plate(Copper,P(.125f,.305f,s*.24f),.079f,.043f,.018f,-33);
            Plate(Joint,P(.012f,.254f,s*.203f),.093f,.104f,.041f,45);
            Plate(Light,P(.012f,.254f,s*.227f),.066f,.07f,.012f,45);
            Plate(Iron,P(.012f,.254f,s*.235f),.041f,.043f,.01f,45);
            Plate(Light,P(.012f,.254f,s*.243f),.023f,.025f,.008f,45);
            Plate(Joint,P(-.175f,-.016f,s*.126f),.08f,.082f,.043f,-29,-s*29);
            Plate(Copper,P(-.18f,-.015f,s*.15f),.043f,.037f,.013f,-29,-s*29);
            for(int j=0;j<3;j++)
            {
                var point=P(-.058f+.02f*j,.116f+.023f*j,s*(.19f+.006f*j));
                Plate(Joint,point,.081f,.023f,.021f,-39);
                Plate(Iron,point+P(0,0,s*.011f),.044f,.012f,.004f,-39);
            }
        }
        Plate(Belt,P(.201f,.451f,0),.075f,.035f,.206f,-12);
        Plate(Joint,P(-.164f,.143f,-.139f),.081f,.192f,.051f,18,24,7);
        // The rear plate extends the actuator supply past the shoulder.
        // Twin hot strips and a large open coupler read at mobile TPP scale.
        Plate(Joint,P(.135f,.103f,-.145f),.128f,.173f,.078f,-8,-21,5);
        Plate(Iron,P(.157f,.11f,-.185f),.109f,.153f,.028f,-8,-21,5);
        Plate(Rubber,P(.163f,.114f,-.202f),.086f,.135f,.014f,-8,-21,5);
        for(int s=-1;s<=1;s+=2)
            Plate(Light,P(.165f+.02f*s,.115f,-.217f+.008f*s),.016f,.105f,.012f,-8,-21,5);
        Plate(Iron,P(.165f,.129f,-.23f),.091f,.016f,.013f,-8,-21);
        Plate(Iron,P(.165f,.093f,-.23f),.091f,.016f,.013f,-8,-21);
        Plate(Iron,P(-.172f,.145f,-.162f),.073f,.173f,.017f,18,24,7);
        Plate(Rubber,P(-.177f,.146f,-.171f),.057f,.148f,.011f,18,24,7);
        for(int i=0;i<5;i++)
        {
            var p=P(-.164f-.0068f*i,.104f+.021f*i,-.179f+i*.001f);
            Plate(i==4?Light:Steel,p,.045f,.009f,.009f,18,24,7);
        }
        // Ceramic feed to the prosthesis with reinforced collars.
        Link(Joint,P(.035f,.235f,-.186f),P(.171f,.198f,-.164f),.016f);
        Link(Joint,P(.169f,.199f,-.163f),P(.306f,.296f,-.061f),.017f);
        Link(Amber,P(.142f,.206f,-.174f),P(.166f,.2f,-.166f),.022f);
        for(int s=-1;s<=1;s+=2)
        {
            Plate(Joint,P(.015f+s*.039f,.254f+s*.034f,-.225f),.019f,.019f,.012f,45);
            Plate(Steel,P(.015f+s*.039f,.254f+s*.034f,-.233f),.009f,.009f,.006f,45);
        }
        // Power umbilical from temple to shoulder.
        for(int i=0;i<3;i++)
        {
            Link(i==1?Copper:Joint,P(.085f,.489f,-.043f+i*.014f),P(.134f,.408f,-.103f+i*.016f),.009f);
            Link(Joint,P(.134f,.408f,-.103f+i*.016f),P(.277f,.357f,-.098f+i*.016f),.009f);
            Plate(Joint,P(.11f,.314f-i*.022f,-.239f),.085f,.014f,.023f,-33);
        }
    }

    public void Face(Transform head)
    {
        JointAt(head);
        // Contour the jaw and sockets continuously. The lower cheek shades
        // into the short beard, whose edge climbs back up to the temple.
        int chin=pos.Count;
        const int steps=40;
        void Arc(float y,float rx,float front,float rear,float cheek,float hairline)
        {
            int n=pos.Count;
            float origin=(front+rear)*.5f, depth=(front-rear)*.5f;
            for(int j=0;j<steps;j++)
            {
                float a=j*Mathf.PI*2/steps;
                float side=Mathf.Cos(a), plane=-Mathf.Sin(a);
                float x=rx*side, z=origin+depth*plane;
                float brow=Mathf.Max(0,1-Mathf.Abs(Mathf.Abs(x)-.051f)*17);
                if(plane>0) z+=cheek*brow;
                var c=Color32.Lerp(Skin,Hair,Mathf.Clamp01((hairline-plane)*4+.41f)*Mathf.Clamp01((plane+.5f)*6));
                if(plane>0 && y>.1f && y<.12f) c=Color32.Lerp(Skin,Shade,brow*.79f);
                V(P(x,y,z),c);
            }
            if(n!=chin) Connect(n,steps);
        }
        Arc(-.029f,.054f,.137f,.022f,0,2);
        Arc(-.017f,.078f,.151f,.002f,.003f,2);
        Arc(.011f,.099f,.151f,-.02f,.004f,2);
        Arc(.022f,.1f,.152f,-.033f,.006f,.88f);
        Arc(.047f,.104f,.151f,-.054f,.003f,.61f);
        Arc(.064f,.105f,.141f,-.07f,.006f,.37f);
        Arc(.088f,.112f,.14f,-.096f,.012f,.29f);
        Arc(.097f,.113f,.139f,-.107f,.01f,.29f);
        Arc(.107f,.111f,.137f,-.11f,.005f,.24f);
        Arc(.115f,.11f,.137f,-.112f,.003f,.19f);
        Arc(.127f,.11f,.146f,-.116f,.01f,.16f);
        Arc(.149f,.11f,.14f,-.12f,.009f,.13f);
        Arc(.184f,.108f,.138f,-.123f,.003f,-1);
        Arc(.228f,.093f,.111f,-.112f,0,-1);
        Caps(chin,steps);
        Oval(Lip,P(0,.032f,.15f),.039f,.007f,.007f);
        for(int s=-1;s<=1;s+=2)
        {
            Oval(Skin,P(s*.113f,.093f,-.005f),.017f,.04f,.023f,6*s);
            Oval(Shade,P(s*.123f,.093f,.001f),.01f,.028f,.018f,9*s);
            // Taper both lids into the eye corners instead of drawing an
            // eyeball above the face. The iris sits against the top lid.
            void Eye(Color32 tint,float radius,float height,float offset)
            {
                int n=pos.Count;
                V(P(s*.044f,.11f,.137f+offset),tint);
                for(int j=0;j<14;j++)
                {
                    float a=2*Mathf.PI*j/14, u=radius*Mathf.Cos(a);
                    V(P(s*(.044f+u),.11f+u*.14f+height*Mathf.Sin(a),
                        .136f+offset-u*.43f-u*u*5),tint);
                    int k=n+1+j,l=n+1+(j+1)%14;
                    if(s>0) T(n,k,l); else T(n,l,k);
                }
            }
            Eye(Hair,.024f,.008f,.0001f);
            Eye(Bone,.019f,.005f,.001f);
            Eye(Hair,.0068f,.006f,.002f);
            if(s>0) Oval(Light,P(.044f,.109f,.14f),.003f,.003f,.002f);
            else Oval(Ivory,P(-.042f,.111f,.14f),.0014f,.0014f,.001f);
            Link(Hair,P(.016f*s,.123f,.148f),P(.057f*s,.135f,.134f),.008f,8,1.21f);
            Link(Hair,P(.057f*s,.135f,.134f),P(.09f*s,.135f,.097f),.009f,8,.22f);
            Link(Hair,P(0,.034f,.157f),P(.041f*s,.03f,.152f),.0016f);
            Link(Hair,P(0,.048f,.15f),P(.038f*s,.044f,.144f),.006f,8,1.18f);
            Link(Hair,P(.038f*s,.044f,.144f),P(.054f*s,.021f,.139f),.007f,8,1.08f);
            Oval(Shade,P(.019f*s,.071f,.151f),.011f,.009f,.011f);
            Oval(Hair,P(.014f*s,.067f,.159f),.007f,.0035f,.006f);
        }
        Loft(Skin,12,new(.062f,.011f,.012f,0,.148f),new(.074f,.019f,.021f,0,.153f),
            new(.087f,.015f,.022f,0,.148f),new(.115f,.012f,.017f,0,.139f),new(.143f,.015f,.012f,0,.13f));
        // Cropped hair with a satin fade and swept crown.
        Loft(Fade,20,new(.076f,.065f,.042f,0,-.078f),new(.113f,.108f,.093f,0,-.048f),
            new(.17f,.117f,.123f,0,-.015f),new(.222f,.106f,.128f),new(.249f,.076f,.086f));
        Loft(Hair,20,new(.183f,.115f,.135f,0,.008f),new(.21f,.113f,.141f,0,.006f),
            new(.236f,.1f,.123f,-.007f,.014f),new(.25f,.065f,.085f,-.015f,.024f),new(.256f,.034f,.037f,-.02f,.026f));
        for(int j=-6;j<=6;j++)
            Link(j==4?Steel:Hair,P(j*.015f,.205f-.0006f*j*j,.135f-.0015f*j*j),
                P(j*.013f-.019f,.257f-.0005f*j*j,.071f),.01f,7,.38f);
        // Temple plate, cheekbone conductor, and visible rear neural port.
        Plate(Joint,P(.111f,.134f,.042f),.016f,.058f,.061f,4,0,-18);
        Link(Copper,P(.115f,.154f,.056f),P(.098f,.092f,.089f),.005f);
        Link(Joint,P(.098f,.092f,.089f),P(.067f,.074f,.128f),.005f);
        Link(Joint,P(.067f,.074f,.128f),P(.09f,.045f,.092f),.004f);
        Link(Joint,P(.09f,.045f,.092f),P(.083f,.001f,.093f),.005f);
        Link(Light,P(.071f,.077f,.126f),P(.079f,.081f,.117f),.003f);
        Link(Shade,P(-.059f,.159f,.13f),P(-.039f,.122f,.146f),.0026f);
        Link(Light,P(.114f,.127f,.042f),P(.123f,.127f,.042f),.01f,12);
        Link(Joint,P(.112f,.078f,-.026f),P(.085f,.034f,-.062f),.01f);
        Link(Copper,P(.086f,.034f,-.062f),P(.097f,-.017f,-.053f),.009f);
        Plate(Joint,P(0,.041f,-.1f),.07f,.106f,.037f);
        for(int i=0;i<3;i++)
            Plate(i==1?Light:Iron,P(0,.012f+i*.023f,-.121f),.045f,.012f,.009f);
    }

    public void Arms(Transform[] arm,Transform[] elbow,Transform[] hand)
    {
        JointAt(arm[0]);
        // Organic shoulder, biceps, triceps and inner elbow.
        Loft(Skin,14,new(-.389f,.057f,.055f,-.053f),new(-.322f,.089f,.083f,-.055f),
            new(-.247f,.118f,.116f,-.055f),new(-.138f,.135f,.134f,-.041f),
            new(-.071f,.121f,.137f,-.021f),new(.035f,.112f,.109f));
        Oval(Skin,P(-.029f,.004f,0),.153f,.142f,.159f,15,16);
        Oval(Skin,P(-.046f,-.196f,.065f),.105f,.137f,.089f,-7,14);
        Oval(Skin,P(-.064f,-.15f,-.071f),.098f,.162f,.088f,-18,14);
        Oval(Skin,P(-.117f,-.196f,-.007f),.065f,.122f,.076f,-9,12);
        JointAt(elbow[0]);
        Loft(Skin,16,new(-.321f,.06f,.058f,-.015f),new(-.235f,.073f,.079f,-.014f),
            new(-.132f,.108f,.103f,-.017f),new(-.071f,.108f,.114f,-.01f),
            new(-.025f,.098f,.103f),new(.05f,.063f,.066f));
        Oval(Skin,P(-.058f,-.103f,.041f),.064f,.124f,.076f,-6,12);
        Link(Copper,P(-.014f,-.25f,0),P(-.014f,-.21f,0),.087f,16,1.08f);
        Link(Rubber,P(-.014f,-.307f,0),P(-.014f,-.249f,0),.078f,16,1.1f);
        Plate(Iron,P(-.093f,-.263f,0),.025f,.063f,.087f);
        JointAt(arm[1]);
        Link(Joint,P(.055f,-.365f,0),P(0,.057f,0),.101f,12,1.23f);
        for(int s=-1;s<=1;s+=2)
        {
            Link(Steel,P(.069f,-.295f,.085f*s),P(.049f,-.074f,.094f*s),.029f,9);
            Link(Joint,P(.063f,-.213f,.09f*s),P(.045f,-.074f,.097f*s),.042f,10);
            Plate(Bone,P(.047f,-.183f,.115f*s),.128f,.185f,.048f,10,0,-s*6);
        }
        Plate(Bone,P(.145f,-.187f,.001f),.079f,.209f,.18f,11);
        Plate(Iron,P(.181f,-.192f,0),.019f,.119f,.105f,11);
        Plate(Light,P(.19f,-.192f,0),.014f,.072f,.021f,11);
        Link(Joint,P(.02f,-.107f,0),P(.02f,.007f,0),.179f,16);
        Link(Light,P(.02f,-.102f,0),P(.02f,-.087f,0),.181f,20);
        Loft(Amber,16,new(-.087f,.185f,.186f,.02f),new(-.017f,.19f,.193f,.02f),
            new(.064f,.174f,.174f,.02f),new(.12f,.134f,.142f,.02f),
            new(.147f,.069f,.079f,.02f));
        for(int i=-1;i<=1;i++)
        {
            Plate(Ivory,P(.196f-.009f*i*i,.008f,.052f*i),.024f,.119f,.024f,9,0,-34);
            Plate(Ivory,P(.072f+i*.042f,.015f,-.179f+.016f*i),.024f,.133f,.02f,-26,-16);
            Plate(Ivory,P(.089f+i*.04f,.011f,.175f-.017f*i),.023f,.114f,.02f,25,18);
        }
        Link(Joint,P(.166f,.056f,-.02f),P(.187f,.083f,-.027f),.009f,6);
        Plate(Iron,P(.027f,.137f,0),.104f,.036f,.155f);
        for(int j=0;j<4;j++) Plate(Joint,P(.022f,.157f,-.045f+j*.031f),.081f,.01f,.018f);
        JointAt(elbow[1]);
        Link(Joint,P(-.079f,0,0),P(.102f,0,0),.108f,18);
        Link(Steel,P(.1f,0,0),P(.123f,0,0),.085f,18);
        Link(Light,P(.12f,0,0),P(.132f,0,0),.07f,20);
        Link(Joint,P(.131f,0,0),P(.146f,0,0),.052f,18);
        Link(Copper,P(.145f,0,0),P(.15f,0,0),.027f,10);
        Loft(Joint,12,new(-.337f,.069f,.067f,.015f),new(-.234f,.094f,.09f,.012f),
            new(-.141f,.127f,.127f,.005f),new(-.04f,.104f,.096f));
        for(int i=0;i<6;i++)
        {
            float a=i*60;
            Vector3 p=Quaternion.Euler(0,a,0)*Vector3.forward*.105f;
            Plate(i==3?Iron:Bone,p+P(.011f,-.154f,0),.098f,.168f,.041f,0,a,-9);
            if(i%2==0) Plate(Joint,p*1.24f+P(.011f,-.15f,0),.044f,.101f,.013f,0,a,-9);
        }
        Link(Amber,P(.015f,-.271f,0),P(.015f,-.235f,0),.097f,14,1.13f);
        Link(Light,P(.015f,-.288f,0),P(.015f,-.272f,0),.089f,14);
        for(int i=0;i<2;++i)
        {
            JointAt(hand[i]);
            float s=i==0?-1:1;
            Oval(i==1?Joint:Rubber,P(0,-.066f,0),.068f,.085f,.075f);
            Plate(i==1?Bone:Belt,P(.05f*s,-.062f,0),.035f,.09f,.111f,6*s);
            for(int j=0;j<4;++j)
            {
                float z=(j-1.5f)*.031f;
                Plate(i==1?Steel:Shirt,P(.018f*s,-.115f,z),.086f,.049f,.03f,18*s);
                Plate(i==1?Iron:Rubber,P(-.037f*s,-.096f,z),.044f,.067f,.029f,-23*s);
            }
            Link(i==1?Iron:Belt,P(0,-.02f,.05f),P(-.044f*s,-.076f,.06f),.029f);
        }
    }

    public void Legs(Transform[] thigh,Transform[] calf,Transform[] foot,Transform flap,Transform tip)
    {
        for(int i=0;i<2;i++)
        {
            float s=i==0?-1:1;
            JointAt(thigh[i]);
            Loft(Pants,16,new(-.504f,.096f,.107f,.022f*s),new(-.411f,.117f,.128f,.021f*s),
                new(-.304f,.125f,.142f,.017f*s,.01f),new(-.198f,.146f,.158f,.014f*s,.011f),
                new(-.094f,.148f,.169f),new(.033f,.125f,.132f));
            for(int j=0;j<2;j++)
            {
                float y=-.13f-.162f*j,r=.154f-j*.014f;
                Loft(Belt,14,new(y-.024f,r,r+.023f,.013f*s),new(y+.024f,r+.004f,r+.027f,.013f*s));
                Plate(Iron,P(.104f*s,y,.13f),.061f,.059f,.026f,0,37*s);
            }
            Plate(Fabric,P(.156f*s,-.214f,.004f),.095f,.239f,.211f,0,0,6);
            Plate(Shirt,P(.195f*s,-.152f,.009f),.039f,.094f,.216f,0,0,6);
            Plate(Leather,P(.212f*s,-.178f,.003f),.021f,.088f,.063f);
            Plate(Rubber,P(.02f*s,-.448f,.098f),.205f,.198f,.089f);
            Plate(Bone,P(.02f*s,-.448f,.144f),.181f,.172f,.058f);
            Plate(Iron,P(.02f*s,-.502f,.173f),.099f,.023f,.015f);
            JointAt(calf[i]);
            Loft(Shirt,12,new(-.482f,.087f,.087f),new(-.311f,.098f,.104f,0,-.02f),
                new(-.157f,.119f,.122f,0,-.021f),new(.015f,.094f,.103f));
            Link(Rubber,P(0,-.443f,0),P(0,-.133f,-.015f),.11f,12,1.19f);
            Plate(Joint,P(0,-.257f,-.122f),.126f,.207f,.048f,0,0,-5);
            Plate(Iron,P(0,-.25f,-.148f),.061f,.186f,.021f,0,0,-5);
            Plate(Amber,P(0,-.25f,-.16f),.022f,.125f,.011f,0,0,-5);
            Plate(Iron,P(0,-.26f,.09f),.164f,.263f,.062f,0,0,6);
            Plate(Bone,P(0,-.263f,.126f),.129f,.214f,.032f,0,0,6);
            Plate(Amber,P(0,-.267f,.148f),.023f,.16f,.013f,0,0,6);
            for(int k=0;k<2;k++)
            {
                float y=-.169f-k*.194f;
                Link(Belt,P(0,y-.023f,-.01f),P(0,y+.024f,-.01f),.133f-k*.015f,12);
                Plate(Iron,P(s*(.132f-k*.015f),y,0),.03f,.063f,.086f);
            }
            JointAt(foot[i]);
            Plate(Rubber,P(0,-.129f,.064f),.232f,.062f,.363f);
            Plate(Joint,P(0,-.092f,.06f),.226f,.034f,.359f);
            Plate(Belt,P(0,-.038f,.037f),.215f,.126f,.287f);
            Plate(Iron,P(0,-.054f,.169f),.217f,.083f,.146f,0,0,8);
            Plate(Joint,P(0,-.036f,-.081f),.223f,.138f,.073f);
            Plate(Amber,P(0,-.045f,-.122f),.091f,.016f,.012f);
            Plate(Light,P(0,-.045f,-.129f),.065f,.009f,.007f);
            for(int j=0;j<6;j++)
                Plate(Joint,P(0,-.157f,-.087f+j*.058f),.209f,.009f,.031f);
            for(int j=0;j<3;j++)
                Plate(Rubber,P(0,.002f+j*.022f,.143f-j*.022f),.169f,.032f,.026f,0,0,34);
        }
        JointAt(flap);
        Loft(Sash,10,new(-.26f,.026f,.098f,.041f,-.039f),
            new(-.119f,.036f,.113f,.047f,-.014f),new(0,.041f,.063f));
        Oval(Sash,P(.009f,-.015f,0),.062f,.054f,.078f);
        JointAt(tip);
        Loft(Sash,10,new(-.214f,.009f,.052f,.013f,-.021f),
            new(-.107f,.019f,.099f,.01f,-.023f),new(.016f,.026f,.096f));
        for(int j=0;j<3;j++) Plate(Ivory,P(.03f,-.075f+j*.034f,-.015f),.009f,.017f,.146f,0,0,22);
        for(int j=-2;j<=2;j++)
            Link(Sash,P(.01f,-.154f,-.014f+j*.031f),P(.012f,-.275f+Mathf.Abs(j)*.032f,-.052f+j*.039f),.014f,5,.3f);
    }
}
}
