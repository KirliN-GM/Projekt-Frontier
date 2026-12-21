namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Units are metres. The room builder owns collision, batching and culling.
// The local work side faces -X. Mirroring the layout never mirrors a normal.
public sealed partial class ColonyWorks
{
    void ArsenalProp(Vector3 p,int kind,int seed,int side)
    {
        int flip=(seed&1)==0?1:-1;
        Color32 black=new(21,27,34,255), rubber=new(36,42,45,255), steel=new(81,99,113,255),
            silver=new(160,177,181,255), ivory=new(218,215,196,255), ink=new(41,54,67,255),
            amber=new(242,167,47,255), red=new(147,39,35,255), navy=new(32,61,89,255),
            birch=new(171,129,86,255), aged=new(105,74,46,255), aqua=new(49,193,248,30),
            glass=new(28,78,101,110), led=(seed&2)==0?aqua:new Color32(245,134,44,30);
        Color32 paint=(seed&4)==0?navy:steel;
        Vector3 At(float x,float y,float z)=>p+P(side*x,y,flip*z);
        void B(float x,float y,float z,float w,float h,float d,Color32 color,float tilt=0)
            =>Box(At(x,y,z),w,h,d,color,side*tilt);
        void R(float x,float y,float z,float w,float h,float d,float yaw,Color32 color)
            =>SalvageBlock(At(x,y,z),w,h,d,side*flip*yaw,color);
        void Top(float x,float y,float z,float w,float d,Color32 color)
            =>Quad(At(x,y,z),P(0,0,d*.5f),P(w*.5f,0,0),color);
        void Face(float x,float y,float z,float w,float h,Color32 color)
            =>Quad(At(x,y,z),P(0,0,side*w*.5f),P(0,h*.5f,0),color);

        // Twelve-edge rims, a single fan for the lid and no hidden bottoms.
        void Band(float x,float y,float z,float radius,float height,Color32 wall,Color32 lid=default)
        {
            Vector3 center=At(x,y,z);
            Vector3 Edge(int i)
            {
                float a=i*PI/6;
                return P(radius*Sin(a),0,radius*Cos(a));
            }
            var up=Vector3.up*(height*.5f);
            for(int i=0;i<12;i++)
            {
                var a=Edge(i);
                var b=Edge(i+1);
                Quad(center+(a+b)*.5f,(b-a)*.5f,up,wall);
            }
            if(lid.a==0)return;
            int k=pos.Count;
            for(int i=0;i<12;i++)
            {
                pos.Add(center+up+Edge(i));normals.Add(Vector3.up);colors.Add(lid);
                if(i<2)continue;
                indices.Add(k);indices.Add(k+i-1);indices.Add(k+i);
            }
        }

        // Two steel trestles, a cable tray and a chipped laminate top.
        void Bench(float height,Color32 surface)
        {
            for(int s=-1;s<=1;s+=2)
            {
                B(-.01f,.046f,s*.87f,1.44f,.092f,.12f,rubber);
                B(.09f,height*.5f,s*.87f,.21f,height-.12f,.134f,steel);
                B(-.01f,height-.105f,s*.87f,1.39f,.104f,.105f,ink);
            }
            B(.55f,height-.25f,0,.08f,.23f,1.79f,steel);
            B(0,height-.051f,0,1.62f,.102f,2.1f,surface);
            B(-.819f,height-.051f,0,.024f,.093f,2.08f,black);
        }

        void Dispatch()
        {
            Bench(.79f,silver);
            B(-.27f,.345f,-.717f,.92f,.65f,.52f,paint);
            for(int j=0;j<3;j++)
            {
                B(-.743f,.15f+j*.202f,-.717f,.042f,.188f,.48f,steel);
                Face(-.768f,.19f+j*.202f,-.717f,.19f,.032f,black);
            }
            for(int j=0;j<2;j++)
            {
                float z=-.43f+j*.74f;
                B(.42f,.818f,z,.34f,.054f,.38f,ink);
                B(.53f,.975f,z,.075f,.33f,.081f,black);
                B(.38f,1.182f,z,.088f,.412f,.715f,black,-8);
                B(.332f,1.185f,z,.012f,.352f,.652f,glass,-8);
                for(int t=0;t<3;t++)
                    B(.304f+t*.012f,1.301f-t*.085f,z-.063f*t,.012f,.026f,.52f-.128f*t,
                      t==0?led:silver,-8);
            }
            B(-.26f,.812f,-.11f,.247f,.044f,.611f,black);
            for(int i=-1;i<=1;i++)Top(-.26f+i*.064f,.837f,-.11f,.03f,.52f,steel);
            R(-.26f,.824f,.423f,.164f,.068f,.097f,-8,rubber);
            R(-.37f,.801f,.762f,.31f,.021f,.23f,14,ivory);
            R(-.28f,.824f,.773f,.29f,.015f,.21f,-8,ivory);
            R(-.206f,.836f,.777f,.018f,.007f,.135f,-8,red);
            R(.032f,.803f,-.735f,.39f,.026f,.298f,-17,aged);
            R(.025f,.821f,-.751f,.312f,.008f,.234f,-17,ivory);
            B(.58f,.916f,.902f,.39f,.252f,.19f,ink);
            Face(.381f,.951f,.902f,.11f,.028f,aqua);

            // The workstation backs onto an equipment rack.
            B(1.117f,.401f,.215f,.58f,.802f,1.475f,ink);
            B(1.117f,.798f,.215f,.626f,.078f,1.512f,black);
            for(int j=0;j<3;j++)
            {
                float z=-.281f+.487f*j;
                B(1.117f,.841f,z,.467f,.04f,.371f,steel);
                for(int s=-1;s<=1;s+=2)Top(1.117f+s*.098f,.866f,z,.039f,.248f,rubber);
                B(1.411f,.574f,z,.019f,.031f,.186f,j==0?led:silver);
            }
            Band(1.125f,.247f,-.79f,.224f,.494f,rubber,black);
            R(1.092f,.501f,-.762f,.139f,.034f,.171f,-18,ivory);

            // Swivel chair with five caster arms.
            for(int i=0;i<5;i++)
            {
                float a=i*72;
                float dx=Sin(a*Deg2Rad),dz=Cos(a*Deg2Rad);
                R(-1.112f+.165f*dx,.108f,.026f+.165f*dz,.054f,.057f,.333f,a,steel);
                R(-1.112f+.31f*dx,.05f,.026f+.31f*dz,.074f,.1f,.082f,a,black);
            }
            B(-1.112f,.253f,.026f,.085f,.376f,.085f,silver);
            R(-1.096f,.473f,.026f,.517f,.13f,.529f,-11,navy);
            B(-1.394f,.711f,.026f,.086f,.6f,.49f,ink,8);
            B(-1.339f,.773f,.026f,.035f,.348f,.395f,navy,8);
            for(int s=-1;s<=1;s+=2)
            {
                B(-1.19f,.574f,s*.274f+.026f,.041f,.249f,.041f,steel);
                B(-1.117f,.71f,s*.274f+.026f,.283f,.05f,.077f,rubber);
            }
        }

        void Workbench()
        {
            Bench(.879f,(seed&2)==0?silver:steel);
            B(-.315f,.516f,.738f,.933f,.583f,.498f,red);
            for(int j=0;j<4;j++)B(-.792f,.335f+j*.125f,.738f,.031f,.036f,.426f,silver);
            Top(-.164f,.884f,-.12f,1.083f,1.697f,rubber);
            // A parts tray behind the bench and a squat wheeled tool chest
            // under the front edge make the footprint legible from above.
            B(1.088f,.328f,-.159f,.54f,.656f,1.592f,ink);
            B(1.088f,.717f,-.159f,.548f,.123f,1.631f,steel);
            for(int j=-1;j<=1;j++)
            {
                float z=-.151f+j*.52f;
                B(1.088f,.794f,z,.459f,.063f,.456f,black);
                for(int i=-1;i<=1;i++)B(1.088f+i*.119f,.848f,z,.081f,.094f,.322f,j==0?amber:paint);
            }
            B(-1.107f,.276f,-.384f,.633f,.471f,1.183f,red);
            for(int s=-1;s<=1;s+=2)
            {
                B(-1.106f,.05f,-.384f+s*.461f,.486f,.099f,.125f,rubber);
                B(-1.11f,.336f,-.384f+s*.401f,.664f,.397f,.078f,black);
            }
            B(-1.107f,.532f,-.384f,.662f,.072f,1.208f,ink);
            B(-1.107f,.602f,-.384f,.086f,.072f,.417f,silver);
            // A disassembled long gun, its bolt, magazine and sidearm.
            B(-.29f,.943f,-.205f,.18f,.109f,.516f,steel);
            B(-.203f,.951f,-.182f,.041f,.12f,.374f,black);
            B(-.29f,.949f,.163f,.112f,.084f,.235f,ink);
            B(-.29f,.954f,.401f,.048f,.043f,.252f,black);
            B(-.29f,.945f,.548f,.067f,.064f,.091f,steel);
            B(-.29f,.937f,-.56f,.071f,.058f,.23f,silver);
            B(-.336f,.93f,-.74f,.182f,.082f,.196f,ink);
            B(-.337f,.93f,-.856f,.195f,.098f,.045f,black);
            R(-.432f,.943f,-.354f,.176f,.076f,.068f,16,black);
            B(-.145f,.943f,-.171f,.065f,.071f,.275f,black);
            B(-.145f,.943f,-.033f,.078f,.078f,.035f,aqua);
            R(-.544f,.922f,.067f,.096f,.062f,.209f,-15,steel);
            R(-.555f,.924f,.178f,.084f,.046f,.029f,-15,amber);
            B(.185f,.921f,-.427f,.068f,.072f,.338f,silver);
            R(.104f,.922f,-.552f,.163f,.067f,.077f,18,black);
            B(.196f,.921f,-.263f,.062f,.056f,.053f,black);
            B(.111f,.927f,.311f,.045f,.052f,.479f,steel);
            B(.157f,.943f,.137f,.109f,.078f,.051f,black);
            B(.582f,.98f,-.523f,.342f,.202f,.836f,paint);
            B(.582f,1.084f,-.523f,.351f,.028f,.842f,ink);
            Top(.582f,1.1f,-.581f,.071f,.561f,amber);
            for(int i=0;i<3;i++)
            {
                float x=.425f+.121f*i;
                B(x,.905f,.45f,.031f,.032f,.53f,silver);
                B(x,.927f,.187f,.058f,.068f,.197f,i==0?red:amber);
            }
            for(int i=0;i<5;i++)B(-.421f+.077f*i,.918f,.864f,.042f,.052f,.147f,amber);
        }

        void Skid()
        {
            for(int s=-1;s<=1;s++)B(s*1.168f,.072f,0,.208f,.144f,2.074f,aged);
            for(int j=-3;j<=3;j++)B(0,.176f,j*.306f,2.862f,.064f,.25f,(j&1)==0?birch:aged);
        }

        void Cargo()
        {
            Skid();
            void Case(float x,float y,float z,float w,float h,float d,bool wood)
            {
                B(x,y,z,w,h,d,wood?aged:paint);
                for(int s=-1;s<=1;s+=2)
                {
                    B(x+s*(w*.5f-.098f),y,z,.122f,h+.032f,d+.052f,wood?birch:ink);
                    B(x,y,z+s*(d*.5f-.095f),w+.042f,h+.029f,.115f,wood?birch:steel);
                    B(x-w*.5f-.022f,y+s*(h*.5f-.097f),z,.037f,.118f,d,wood?birch:ink);
                }
                if(wood)R(x,y+h*.5f+.031f,z,.121f,.029f,Sqrt((w-.22f)*(w-.22f)+(d-.22f)*(d-.22f)),
                    Atan2(w-.22f,d-.22f)*Rad2Deg,birch);
                else
                {
                    B(x,y+h*.5f+.027f,z,.186f,.04f,.527f,rubber);
                    B(x,y+h*.5f+.055f,z,.051f,.029f,.373f,silver);
                }
                Face(x-w*.5f-.044f,y,z,.24f,.122f,ivory);
                Face(x-w*.5f-.048f,y,z+.01f,.147f,.049f,black);
            }
            Case(-.736f,.665f,0,1.24f,.876f,1.956f,true);
            Case(.683f,.762f,-.514f,1.39f,1.066f,.893f,false);
            Case(.683f,.621f,.506f,1.39f,.778f,.916f,true);
            Case(-.711f,1.543f,.296f,1.119f,.748f,1.197f,false);
            Case(.617f,1.645f,-.514f,1.138f,.583f,.873f,true);
        }

        void Generator()
        {
            B(.102f,.153f,0,2.651f,.306f,1.959f,black);
            B(.574f,1.201f,0,1.579f,1.876f,1.874f,paint);
            B(.574f,2.14f,0,1.684f,.12f,1.96f,rubber);
            B(-.401f,.781f,0,.604f,1.087f,1.732f,steel);
            B(-.722f,.851f,0,.087f,.499f,1.586f,ink);
            B(-.251f,1.775f,0,.114f,.59f,1.618f,black);
            Face(-.316f,1.783f,.327f,.673f,.461f,glass);
            Face(-.323f,1.897f,.327f,.516f,.047f,aqua);
            for(int s=-1;s<=1;s+=2)
            {
                B(.531f,1.222f,s*.946f,1.546f,.183f,.078f,amber);
                B(-.193f,1.219f,s*.884f,.182f,1.807f,.11f,ink);
                B(-.567f,1.363f,s*.692f,.299f,.075f,.119f,amber);
                B(-.334f,1.793f,-.322f+s*.114f,.082f,.118f,.116f,s<0?led:red);
                Band(.561f,2.159f,s*.46f,.43f,.064f,steel,ink);
                for(int i=0;i<5;i++)
                {
                    float angle=i*72;
                    R(.561f+.19f*Sin(angle*Deg2Rad),2.194f,s*.46f+.19f*Cos(angle*Deg2Rad),
                        .116f,.008f,.342f,angle+23,steel);
                }
                Top(.561f,2.2f,s*.46f,.116f,.115f,black);
            }
            // Segmented, sagging service harness with two bus couplers.
            for(int i=-1;i<=1;i++)
            {
                float z=i*.415f;
                B(-.826f,.801f,z,.128f,.207f,.21f,amber);
                B(-.881f,.801f,z,.116f,.152f,.149f,rubber);
                Vector3 last=At(-.881f,.801f,z);
                for(int j=1;j<=7;j++)
                {
                    float f=j/7f;
                    Vector3 next=At(-.881f-.51f*Sin(f*PI),.801f-.747f*f,z);
                    Vector3 step=next-last;
                    Box((last+next)*.5f,.069f,step.magnitude+.024f,.069f,
                        j==4?red:i==0?ink:black,Atan2(-step.x,step.y)*Rad2Deg);
                    last=next;
                }
            }
        }

        void Drums()
        {
            Skid();
            for(int j=-1;j<=1;j++)
            for(int s=-1;s<=1;s+=2)
            {
                float x=.913f*j,z=.485f*s;
                var coat=(seed&1)==1 && j==1 && s==1?new Color32(181,93,29,255):
                    j==0?new Color32(29,78,126,255):new Color32(39,93,146,255);
                Band(x,.842f,z,.425f,1.256f,coat,steel);
                Band(x,.26f,z,.44f,.083f,ink);
                Band(x,1.45f,z,.439f,.083f,ink);
                Band(x,.851f,z,.435f,.076f,steel);
                B(x-.155f,1.485f,z+.167f,.083f,.028f,.083f,black);
                Face(x-.43f,1.105f,z,.185f,.192f,ivory);
                Face(x-.436f,1.078f,z,.108f,.041f,red);
            }
        }

        void Locker()
        {
            B(.54f,1.225f,0,1.496f,2.45f,2.068f,ink);
            B(-.224f,1.235f,.445f,.119f,2.188f,1.076f,paint);
            B(-.312f,1.173f,.758f,.071f,.417f,.076f,black);
            B(-.359f,1.215f,.758f,.028f,.166f,.039f,led);
            for(int i=0;i<5;i++)
                Face(-.29f,1.839f+.075f*i,.443f,.764f,.039f,black);
            B(-.246f,1.322f,-.545f,.111f,1.95f,.832f,black);
            B(-.398f,.361f,-.545f,.58f,.113f,.885f,steel);
            B(-.398f,2.201f,-.545f,.58f,.143f,.885f,steel);
            for(int j=0;j<3;j++)
            {
                float z=-.817f+.268f*j;
                B(-.432f,.588f,z,.17f,.344f,.155f,j==1?aged:navy);
                B(-.432f,.83f,z,.079f,.169f,.083f,silver);
                B(-.432f,1.204f,z,.186f,.588f,.126f,steel);
                B(-.582f,1.165f,z,.153f,.196f,.079f,black,-18);
                B(-.432f,1.621f,z,.124f,.261f,.083f,rubber);
                B(-.432f,1.923f,z,.054f,.385f,.055f,silver);
            }
            B(-.551f,1.436f,-.545f,.071f,.094f,.882f,amber);
            B(-.384f,1.294f,-.946f,.268f,2.189f,.104f,ink);
            R(-.886f,1.294f,-.771f,.093f,2.189f,.898f,68,paint);
            R(-.923f,1.294f,-.689f,.036f,1.921f,.717f,68,steel);
            R(-1.184f,1.217f,-.619f,.061f,.317f,.074f,68,black);
            // Reinforced field trunk brought out for inspection.
            B(-.851f,.331f,.446f,1.044f,.658f,1.104f,navy);
            B(-.851f,.713f,.446f,1.069f,.114f,1.127f,paint);
            for(int s=-1;s<=1;s+=2)
            {
                B(-.851f,.391f,.446f+s*.398f,1.103f,.78f,.067f,black);
                B(-1.39f,.609f,.446f+s*.398f,.058f,.144f,.112f,silver);
            }
            Top(-.851f,.777f,.446f,.336f,.206f,ivory);
            Top(-.821f,.781f,.446f,.158f,.095f,red);
        }

        void Bins()
        {
            for(int i=-1;i<=1;i+=2)
            {
                float z=.553f*i;
                B(.16f,.777f,z,2.25f,1.186f,.948f,i==1?navy:paint);
                for(int s=-1;s<=1;s+=2)
                {
                    B(.17f,.12f,z+s*.343f,1.854f,.24f,.113f,black);
                    B(-.978f,.756f,z+s*.373f,.108f,1.163f,.109f,steel);
                }
                B(.16f,1.364f,z,2.328f,.105f,1.007f,black);
                B(.16f,1.465f,z,2.224f,.123f,.933f,steel);
                for(int s=-2;s<=2;s++)B(.16f,1.56f,z+s*.181f,2.06f,.096f,.074f,ink);
                B(1.318f,1.521f,z,.114f,.258f,1.014f,rubber);
                Face(-.971f,1.142f,z,.496f,.198f,ivory);
                Face(-.978f,1.171f,z,.401f,.054f,i==1?red:amber);
                B(-1.039f,1.409f,z,.115f,.112f,.431f,amber);
            }
            R(-1.258f,.148f,.573f,.344f,.296f,.52f,10,aged);
            R(-1.267f,.302f,.578f,.071f,.012f,.515f,10,birch);
            R(-1.203f,.012f,-.164f,.324f,.023f,.417f,14,birch);
            R(-1.284f,.026f,-.16f,.124f,.012f,.172f,16,ivory);
            R(-1.22f,.093f,-.732f,.211f,.186f,.339f,-28,navy);
        }

        void Washroom()
        {
            B(.943f,.697f,0,.493f,1.204f,2.088f,steel);
            B(.951f,1.254f,0,.594f,.092f,2.127f,ivory);
            B(.314f,.513f,0,.964f,.897f,1.991f,paint);
            B(.244f,.917f,0,1.154f,.163f,2.084f,ivory);
            for(int i=-1;i<=1;i+=2)
            {
                float z=i*.506f;
                B(-.201f,.476f,z,.101f,.687f,.927f,steel);
                B(-.272f,.735f,z-i*.242f,.059f,.041f,.193f,silver);
                B(.131f,1,z,.82f,.066f,.858f,silver);
                B(.131f,1.027f,z,.717f,.036f,.767f,glass);
                B(.246f,1.054f,z,.144f,.03f,.114f,rubber);
                B(.595f,1.125f,z,.086f,.26f,.081f,steel);
                B(.391f,1.226f,z,.468f,.084f,.087f,silver);
                B(.174f,1.191f,z,.064f,.101f,.071f,steel);
                B(.62f,1.08f,z+.189f,.067f,.144f,.074f,silver);
                B(.62f,1.158f,z+.189f,.111f,.041f,.115f,i==1?navy:red);
            }
            B(.174f,1.098f,.506f,.022f,.103f,.029f,glass);
            Top(.015f,1.051f,.603f,.036f,.379f,silver);
            B(-.234f,.911f,-.081f,.137f,.385f,.186f,aged);
            B(-.318f,.859f,-.081f,.032f,.281f,.186f,birch);
            // Spilled rinse water and a discarded cleaning pail.
            R(-.813f,.008f,.394f,.692f,.015f,.953f,21,glass);
            R(-.57f,.017f,.051f,.612f,.013f,.498f,-7,glass);
            R(-.951f,.029f,.234f,.068f,.011f,.456f,29,silver);
            Band(-1.057f,.25f,-.682f,.307f,.50f,navy,glass);
            Band(-1.057f,.515f,-.682f,.321f,.044f,steel);
            B(-.673f,.435f,-.599f,.061f,.898f,.048f,aged,-22);
            B(-.842f,.051f,-.599f,.182f,.087f,.379f,ivory);
        }

        switch(kind)
        {
            case 0: Dispatch();break;
            case 1: Workbench();break;
            case 2: Cargo();break;
            case 3: Generator();break;
            case 4: Drums();break;
            case 5: Locker();break;
            case 6: Bins();break;
            case 7: Washroom();break;
            default: throw new System.ArgumentOutOfRangeException(nameof(kind));
        }
    }
}
}
