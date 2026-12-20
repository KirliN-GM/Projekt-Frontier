namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// A colony drilling core caged in a thorax. As the queen loses health,
// the ten overlapping dorsal vanes separate and expose their molten faces.
internal sealed partial class DuneBeastModel
{
    void Queen()
    {
        bone=0;
        Pearl(P(0,0,-.453f),1.482f,1.161f,1.833f,Carbon,-9,0,0,-.126f,16);
        Pearl(P(0,-.465f,-.187f),1.239f,.877f,1.439f,Void,6,0,0,0,14);
        for(int i=0;i<5;i++)
        {
            float z=.049f-.427f*i;
            float f=1-.041f*i;
            Pearl(P(0,.325f-.052f*i,z),1.424f*f,1.112f*f,.686f,Void,21,0,0,.2f,14);
            Pearl(P(0,.369f-.052f*i,z-.079f),1.403f*f,1.104f*f,.668f,Indigo,25,0,0,.26f,14);
            Spike(P(0,1.316f-.115f*i,z-.216f),P(0,1.68f-.088f*i,z-.49f),
                P(0,1.761f-.09f*i,z-.92f),.244f,Wine,Bone);
            for(int s=-1;s<=1;s+=2)
            {
                float x=s*f;
                Pearl(P(.71f*x,1.243f-.079f*i,z-.289f),.082f,.122f,.215f,Magma,32,8*s,-23*s);
                Spike(P(1.121f*x,.654f,z),P(1.597f*x,.869f,z-.414f),P(1.713f*x,.892f,z-.881f),.237f,Carbon,Indigo);
                Plate(P(1.414f*x,.316f,z-.16f),.11f,.398f,.246f,i%2==0?Wine:Magma,15,0,-12*s);
                Pipe(P(.816f*x,-.754f,z),P(.413f*x,-1.272f,z+.27f),.187f,.023f,Wine,8);
            }
        }
        // Concentric mineral layers around the vertical furnace slit.
        var core=P(0,-.443f,1.029f);
        Socket(core,Vector3.forward,.713f,Brass,Void,20);
        Pipe(core+Vector3.forward*.091f,core+Vector3.forward*.128f,.513f,.503f,Magma,18);
        Pearl(core+Vector3.forward*.109f,.445f,.445f,.187f,Wine,0,0,0,0,16);
        Pearl(core+Vector3.forward*.162f,.193f,.336f,.201f,Amber,0,0,0,0,14);
        Pearl(core+Vector3.forward*.245f,.061f,.258f,.134f,Flare,0,0,0,0,12);
        for(int j=0;j<18;j++)
        {
            float angle=j*20;
            var u=R(0,0,angle)*Vector3.up;
            Plate(core+u*.591f+Vector3.forward*.097f,.144f,.186f,.136f,j%3==0?Brass:Steel,-8,0,angle+13);
            Plate(core+u*.601f+Vector3.forward*.169f,.058f,.093f,.028f,j%3==0?Amber:Void,-8,0,angle+13);
        }
        for(int s=-1;s<=1;s+=2)
        {
            for(int j=0;j<4;j++)
            {
                float y=.049f-j*.327f;
                Spike(P(1.281f*s,y,.259f),P(.997f*s,y-.035f,1.016f),
                    P((.668f+j*.018f)*s,y-.147f,1.246f),.204f,j==3?Wine:Indigo,Bone);
                Pipe(P(1.245f*s,y-.113f,.374f),P(1.034f*s,y-.158f,.951f),.086f,.061f,Magma);
            }
            // Hydraulic return lines and two mismatched regulator stacks.
            var start=P(1.169f*s,-.491f,-.99f);
            var elbow=P(1.715f*s,-.176f,-1.37f);
            Pipe(start,elbow,.132f,.131f,Steel);
            Pipe(elbow,P(1.278f*s,.629f,-1.051f),.135f,.163f,Brass);
            Pipe(P(1.201f*s,.289f,-1.443f),P(1.314f*s,1.47f,-1.889f),.267f,.238f,Steel,12);
            for(int j=0;j<3;j++)
            {
                var socket=P((1.265f+.017f*j)*s,.978f+.168f*j,-1.705f-.064f*j);
                Pipe(socket,socket+P(.007f*s,.081f,-.03f),.277f,.271f,j==1?Magma:Brass,12);
            }
        }

        bone=1;
        Pearl(P(0,.081f,.213f),.769f,.554f,.856f,Carbon,7,0,0,.27f,14);
        Pearl(P(0,.328f,.235f),.816f,.497f,.828f,Indigo,22,0,0,.249f,14);
        Plate(P(0,.264f,.712f),.467f,.413f,.734f,Wine,27,0,0,.36f);
        Spike(P(0,.713f,.144f),P(0,1.113f,.011f),P(0,1.39f,-.476f),.233f,Carbon,Bone);
        Pearl(P(0,.442f,.789f),.133f,.209f,.115f,Amber,17);
        Pearl(P(0,.45f,.854f),.054f,.125f,.061f,Flare,17);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=1;
            // Ridged brows are partially detached from the upper skull.
            Plate(P(s*.431f,.317f,.667f),.729f,.18f,.542f,Carbon,11,s*18,s*24,.71f);
            Plate(P(s*.44f,.414f,.661f),.72f,.107f,.495f,Wine,9,22*s,s*24,.465f);
            for(int j=0;j<3;j++)
            {
                float x=s*(.226f+.159f*j),y=.092f+j*.079f,z=.954f-.086f*j;
                Pearl(P(x,y,z),.156f,.108f,.136f,Void,0,24*s,22*s);
                Pearl(P(x+s*.014f,y+.005f,z+.047f),.141f,.077f,.137f,Magma,0,24*s,22*s);
                Pearl(P(x+s*.041f,y+.012f,z+.138f),.078f,.044f,.058f,Flare,0,24*s,22*s);
            }
            Spike(P(s*.562f,.493f,.29f),P(1.122f*s,.903f,.166f),P(1.337f*s,1.74f,-.514f),.286f,Carbon,Bone);
            Pipe(P(s*.681f,.638f,.393f),P(1.106f*s,.957f,.253f),.11f,.036f,Magma);
            Spike(P(.603f*s,.287f,.239f),P(1.132f*s,.499f,-.016f),P(1.464f*s,.853f,-.481f),.205f,Wine,Indigo);
            for(int j=0;j<3;j++)
            {
                float x=s*(.069f+.119f*j);
                Pipe(P(x,-.071f,.954f),P(.95f*x,-.298f-.043f*j,1.035f-.017f*j),.063f,0,Bone,7);
            }
            bone=2+side;
            Pearl(P(.162f*s,-.076f,.138f),.242f,.218f,.386f,Indigo,13,16*s);
            Plate(P(.172f*s,-.106f,.374f),.377f,.251f,.43f,Carbon,6,-11*s,-11*s,.733f);
            Spike(P(.143f*s,-.173f,.513f),P(.09f*s,-.238f,.766f),P(-.211f*s,-.127f,.928f),.194f,Wine,Bone);
            Pipe(P(.224f*s,-.025f,.223f),P(.182f*s,-.067f,.59f),.064f,.028f,Magma);
            for(int k=0;k<3;k++)
                Pipe(P(.052f*s,-.032f,.181f+.161f*k),P((-.134f+.011f*k)*s,-.09f,.237f+.137f*k),.082f,.003f,Bone,7);
            for(int j=0;j<3;j++)
            {
                bone=4+side*6+j*2;
                Plate(P(0,0,.458f),.505f,.488f,1.141f,Carbon,0,0,0,.71f);
                Plate(P(0,.101f,.587f),.514f,.441f,.87f,Indigo,0,0,0,.721f);
                Plate(P(0,.297f,.446f),.082f,.059f,.497f,Magma);
                Pipe(P(.174f,-.114f,.041f),P(.163f,-.056f,.946f),.085f,.073f,Brass);
                Pipe(P(-.174f,-.114f,.041f),P(-.163f,-.056f,.946f),.085f,.073f,Steel);
                bone++;
                Plate(P(0,0,.44f),.516f,.561f,1.079f,Carbon,0,0,0,.113f);
                Plate(P(0,.083f,.213f),.645f,.562f,.62f,Indigo,0,0,0,.683f);
                Plate(P(0,.275f,.27f),.175f,.091f,.516f,Wine,9,0,0,.39f);
                Plate(P(0,.25f,.37f),.094f,.045f,.301f,Magma,9,0,0,.39f);
                Plate(P(0,.11f,.011f),.684f,.606f,.235f,Steel,0,0,0,.87f);
                Plate(P(0,.374f,.021f),.421f,.135f,.126f,Brass);
                Pipe(P(0,0,.644f),P(0,0,1.019f),.148f,.001f,Bone);
                for(int k=0;k<3;k++)
                    Pipe(P(.137f*s,.223f-.041f*k,.098f+.159f*k),
                        P(.324f*s,.577f-.091f*k,-.091f+.162f*k),.101f-.012f*k,0,Carbon);
            }

            // Hydraulics where a mechanical arm meets a growing pincer.
            bone=16+side*2;
            var hinge=P(1.24f*s,.24f,1.36f);
            var mid=P(.792f*s,.246f,.477f);
            Pipe(O,mid,.454f,.337f,Steel,10);
            Pipe(mid,hinge,.342f,.263f,Brass,10);
            Pipe(P(.239f*s,.256f,.068f),P(1.116f*s,.412f,1.195f),.139f,.138f,Aluminium);
            Plate(P(.683f*s,.413f,.556f),1.017f,.807f,1.387f,Carbon,-6,39*s,0,.637f);
            Plate(P(.728f*s,.622f,.561f),.987f,.599f,1.231f,Indigo,-11,39*s,0,.667f);
            for(int k=0;k<4;k++)
            {
                float f=1-k*.12f;
                Spike(P((.466f+.163f*k)*s,.694f,.259f+.158f*k),
                    P((.927f+.149f*k)*s,.712f+.361f*f,-.028f+.167f*k),
                    P((1.009f+.15f*k)*s,.993f+.572f*f,-.433f+.188f*k),.181f*f,Wine,Bone);
            }
            Pearl(hinge,.497f,.493f,.542f,Carbon);
            Socket(hinge+P(.411f*s,0,0),P(s,0,0),.357f,Brass,Magma);
            var bend=hinge+P(.592f*s,.018f,.821f);
            var tip=hinge+P(-.047f*s,-.168f,1.789f);
            Spike(hinge,bend,tip,.412f,Indigo,Bone);
            Pipe(hinge+P(.199f*s,.237f,.071f),bend+P(.093f*s,.153f,0),.125f,.079f,Wine);
            Pipe(hinge+P(.137f*s,.279f,.156f),bend+P(.044f*s,.18f,.007f),.075f,.037f,Magma);
            bone++;
            Spike(P(-.116f*s,-.018f,.017f),P(-.482f*s,-.176f,.689f),
                P(-.332f*s,-.127f,1.412f),.311f,Carbon,Bone);
            for(int k=0;k<3;k++)
                Pipe(P((-.304f-.032f*k)*s,-.126f,.434f+.206f*k),
                    P((.043f-.071f*k)*s,-.077f,.561f+.194f*k),.114f,.001f,Wine);

            for(int j=0;j<5;j++)
            {
                bone=20+side*5+j;
                float height=2.347f-.138f*j+(j%2==0?.152f:-.163f);
                float width=.38f-j*.019f;
                Pearl(P(0,.32f,-.079f),width,.661f,.267f,Steel,-14,0,0,0,8);
                var fin=P(.217f*s,height*.627f,-.284f);
                var end=P(.158f*s,height,-.972f);
                Spike(P(0,.17f,0),fin,end,width,Carbon,Indigo);
                // A veined thermal membrane fans outward as the jaws unlock.
                var membrane=P(.54f*s,height*.8f,-1.47f);
                Frond(P(0,.16f,0),membrane,P(.074f*s,.416f,.309f),Wine,Magma);
                Horn(P(.027f*s,.221f,0),fin+P(.589f*s,.12f,-.41f),membrane,.088f,Wine,Bone);
                Pipe(P(0,.28f,.132f),fin+P(.021f*s,0,.187f),width*.643f,width*.34f,Wine);
                Pipe(P(0,.445f,.198f),fin+P(.011f*s,.087f,.209f),width*.416f,width*.218f,Magma);
                Pipe(fin+P(.011f*s,.035f,.199f),end+P(.003f*s,-.159f,.217f),width*.267f,0,Amber);
                for(int r=0;r<3;r++)
                {
                    float t=.23f+.127f*r;
                    var collar=Vector3.Lerp(O,fin,t);
                    Pipe(collar,collar+P(.008f*s,.083f,-.018f),width*(1.09f-.073f*r),width*(1.08f-.073f*r),r==1?Brass:Steel);
                }
            }
        }
    }
}
}
