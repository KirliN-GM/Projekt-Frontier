namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Six secondary joints reserved for landmarks that read from above and in
// profile. No child renderers, lights, physics objects or animator updates.
internal sealed partial class DuneBeastModel
{
    void ApexSilhouette(int map)
    {
        if(map==7)
        {
            // Suspended crucible between the two exhaust stacks.
            bone=0;
            var hub=P(0,1.08f,-.79f);
            Pipe(hub,hub+P(0,1.01f,0),.59f,1.08f,Soot,16);
            Pipe(hub+P(0,.84f,0),hub+P(0,1.105f,0),1.079f,1.155f,Copper,16);
            Pipe(hub+P(0,1.097f,0),hub+P(0,1.13f,0),1.01f,.987f,Ember,16);
            for(int j=0;j<12;j++)
            {
                var q=R(0,j*30,0);
                Plate(hub+q*P(0,.578f,.87f),.239f,.93f,.214f,Basalt,22,j*30);
                Plate(hub+q*P(0,1.132f,.86f),.138f,.115f,.391f,Steel,5,j*30);
            }
            // One forearm ends in an elongated, riveted industrial ram.
            bone=13;
            Plate(P(0,0,.775f),2.18f,1.431f,.499f,Copper);
            Plate(P(0,0,.926f),2.429f,1.625f,.396f,Soot);
            for(int j=-3;j<=3;j++)
            {
                Plate(P(.302f*j,0,1.128f),.138f,1.178f,.106f,Ember,0,0,14);
                for(int s=-1;s<2;s+=2)Pearl(P(.307f*j,.683f*s,1.132f),.064f,.063f,.059f,Steel,0,0,0,0,6);
            }
        }
        if(map==8)
        {
            // Trussed shipbreaking crane, not another shoulder attachment.
            bone=0;
            var front=P(-.357f,1.13f,-.618f);
            var peak=P(-2.772f,3.126f,-.346f);
            for(int s=-1;s<=1;s+=2)
            {
                Pipe(front+P(.223f*s,0,.328f*s),peak+P(0,0,.206f*s),.153f,.117f,Rust);
                Pipe(peak+P(0,0,.206f*s),P(-3.23f,2.994f,.269f*s),.142f,.111f,Steel);
                Pipe(peak+P(0,0,.187f*s),P(.81f,1.452f,-1.02f+.188f*s),.055f,.062f,Rubber,6);
            }
            for(int j=0;j<8;j++)
            {
                var p=Vector3.Lerp(front,peak,j*.125f);
                var b=Vector3.Lerp(front,peak,(j+1)*.125f);
                float y=j%2==0?.291f:-.291f;
                Pipe(p+P(0,0,y),b-P(0,0,y),.077f,.077f,Steel,5);
            }
            Socket(P(-3.104f,3.011f,.246f),Vector3.forward,.267f,Rust,AmberLamp);
        }

        for(int i=0;i<6;i++)
        {
            bone=26+i;
            int s=i<3?-1:1;
            int j=i%3;
            switch(map)
            {
                case 3:
                    // Luminous, highly tapered cephalic fins tip backward in a surge.
                    var tip=P(s*(2.85f-.28f*j),.49f-.23f*j,-.816f);
                    Frond(O,tip,P(.121f*s,.563f,.182f),Navy,Ocean);
                    var bend=P(s*1.829f,.917f-.21f*j,.293f);
                    Horn(O,bend,tip,.131f,Reef,Ice);
                    for(int k=0;k<6;k++)
                    {
                        float t=(k+1)/7f;
                        var p=Vector3.Lerp(Vector3.Lerp(O,bend,t),Vector3.Lerp(bend,tip,t),t);
                        Pearl(p+P(0,.029f,.075f),.134f-.012f*k,.072f,.071f,Ice,0,0,0,0,6);
                    }
                    break;
                case 5:
                    // Woody antlers carry pairs of hanging seed capsules.
                    var fork=P(.092f*s,1.24f,.267f);
                    var shoot=P(s*1.051f,2.36f,.098f);
                    Horn(P(0,-.139f,0),P(-.346f*s,.824f,.169f),fork,.235f,Amberwood,Moss);
                    Horn(fork,P(.213f*s,1.84f,.361f),shoot,.152f,Amberwood,Leaf);
                    Horn(fork,P(-.58f*s,1.524f,.281f),P(-.728f*s,1.987f,.261f),.106f,Amberwood,Moss);
                    for(int k=0;k<3;k++)
                    {
                        var end=shoot+P((k-1)*.427f,.428f-.173f*k,-.234f*k);
                        Frond(shoot,end,P(-.126f,.164f,.048f),Moss,Leaf);
                    }
                    Pipe(shoot,shoot-Vector3.up*.578f,.029f,.042f,Moss,5);
                    Pearl(shoot-Vector3.up*.704f,.181f,.334f,.195f,Rose);
                    Pearl(shoot-Vector3.up*.855f,.118f,.216f,.141f,Sap);
                    break;
                case 6:
                    // Broad articulated tail with a forked sail.
                    var size=.587f-.071f*i;
                    Pipe(P(0,0,-.079f),P(0,0,1.115f),size,size-.041f,Glacier,9);
                    Pipe(P(0,0,.137f),P(0,0,.255f),size+.011f,size+.034f,IceShelf,9);
                    Crystal(P(0,size*.469f,.281f),P(0,size*2.489f,1.225f),size*.416f,IceShelf);
                    if(i==5)
                    {
                        for(int k=-1;k<=1;k+=2)
                        {
                            Frond(O,P(1.412f*k,.512f,2.47f),P(.243f*k,.032f,-.793f),Glacier,Ice);
                            Horn(O,P(.79f*k,.178f,.718f),P(k*1.55f,.52f,2.54f),.17f,Navy,Ice);
                        }
                    }
                    break;
                case 7:
                    // Individual tongues of plasma remain attached to the bath.
                    Pipe(O,P(0,.28f,0),.242f,.154f,Ember,6);
                    Horn(P(0,.226f,0),P(.328f,.679f,.17f),P(.135f,1.11f,0),.171f,Ember,Flare);
                    Pearl(P(.074f,1.323f,.091f),.053f,.084f,.064f,Flare,0,0,0,0,6);
                    break;
                case 8:
                    if(i<5)
                    {
                        Pipe(O,P(0,0,1.07f),.069f,.069f,Steel,6);
                        Pipe(P(0,0,.27f),P(0,0,.69f),.092f,.095f,i%2==0?Rust:AmberLamp,7);
                    }
                    else
                    {
                        Pipe(O,P(0,-.29f,0),.127f,.588f,Rust,12);
                        Pipe(P(0,-.27f,0),P(0,-.49f,0),.682f,.692f,RustedSteel,12);
                        Pipe(P(0,-.48f,0),P(0,-.564f,0),.58f,.571f,AmberLamp,12);
                        for(int k=0;k<6;k++)
                            Plate(R(0,60*k,0)*P(0,-.376f,.621f),.21f,.226f,.217f,k%2==0?Rust:Rubber,0,60*k);
                    }
                    break;
                case 9:
                    // Three layers of cap gills, plus long phosphorescent threads.
                    float r=.576f+.163f*j;
                    var cap=P(0,1.274f+.316f*j,0);
                    Horn(O,P(-s*.258f,1,.056f),cap,.171f,Inkcap,Phosphor);
                    Pipe(cap,cap+P(0,.337f,0),r,r*.516f,Orchid,14);
                    Pearl(cap+P(0,.281f,0),r*.631f,.198f,r*.631f,Orchid);
                    for(int k=0;k<10;k++)
                    {
                        var q=R(0,36*k,0);
                        var edge=cap+q*P(0,-.042f,r);
                        Pipe(cap-Vector3.up*.139f,edge,.035f,.063f,Phosphor,5);
                        var trail=edge+q*P(.066f,-.51f-.356f*(k%3),.172f);
                        if(k%2==0)
                        {
                            Pipe(edge,trail,.018f,.012f,Violet,5);
                            Pearl(trail,.042f,.083f,.054f,Phosphor,0,0,0,0,6);
                        }
                    }
                    break;
                case 10:
                    // Six levitating black/gold wedges form a different
                    // mirrored glyph on each side of the judicial engine.
                    for(int k=-1;k<=1;k+=2)
                    {
                        var crown=P(0,.81f*k,0);
                        Pipe(O,crown,.43f,.021f,Onyx,4);
                        for(int l=0;l<4;l++)
                            Pipe(R(0,l*90,0)*P(0,0,.427f),crown,.054f,.011f,Orichalcum,4);
                    }
                    Plate(O,.682f,.682f,.716f,Orichalcum,0,0,45);
                    Plate(P(0,.003f,.399f),.354f,.354f,.118f,Onyx,0,0,45);
                    Plate(P(0,0,.461f),.187f,.184f,.058f,Halo,0,0,45);
                    break;
            }
        }
    }
}

public sealed partial class ColonyBeast
{
    void ArticulateSilhouette()
    {
        var hub=joint[0].localPosition;
        var q=joint[0].localRotation;
        var basePoint=hub+q*P(0,0,-1.461f);
        if(map==8)basePoint=hub+q*P(-3.104f,3.011f,0);
        float graft=map==9 && attack.GraftRate>1?1:0;
        transfer=MoveTowards(transfer,graft,6.3f*Time.deltaTime);
        for(int i=0;i<6;i++)
        {
            int s=i<3?-1:1;
            int j=i%3;
            int n=26+i;
            float wave=Sin(clock*3.67f-.719f*i);
            switch(map)
            {
                case 3:
                    var root=hub+q*P(s*.869f,.782f-.286f*j,.513f-.22f*j);
                    Bone(n,root,q*R(17*wave,s*(37*dash+27*hit-12*wind),s*(24-18*j+6*wave+13*wind-27*fall)));
                    break;
                case 5:
                    var stalk=hub+q*P(.86f*s,.32f,-.84f+j*.613f);
                    Bone(n,stalk,q*R(17*(j-1)+6*wave-17*wind+53*fall,-s*j*27,s*(-54+18*j+5*wave-13*opening)));
                    break;
                case 6:
                    float slice=Sin(clock*2.69f-.791f*i);
                    var end=basePoint+R(4+i*8+23*wind-36*dash-19*fall,166+29*slice+14*turn)*Vector3.forward*.678f;
                    end.y=Max(-.53f,end.y);
                    Link(n,basePoint,end);
                    basePoint=end;
                    break;
                case 7:
                    var ring=R(0,i*60);
                    Bone(n,hub+q*(P(0,2.169f,0)+ring*P(0,0,.568f)+P(0,0,-.79f)),q*ring*R(-9+11*wave));
                    joint[n].localScale=P(1,(.58f+.23f*wave+1.12f*wind+.52f*hit)*(1-.8f*opening-.17f*fall),1);
                    break;
                case 8:
                    var swing=R(-11+15*Sin(clock*2-.061f*i)+8*wind,0,-12+13*Sin(clock*2.1f-.142f*i)+24*hit);
                    if(i==5)Bone(n,basePoint,swing);
                    else
                    {
                        float hang=Min(.688f,Max(.003f,(basePoint.y+.19f)/(5-i)));
                        var bob=basePoint+swing*Vector3.down*(hang*(1-.39f*wind-.26f*opening));
                        Link(n,basePoint,bob);
                        basePoint=bob;
                    }
                    break;
                case 9:
                    var radial=R(0,60*i+clock*5);
                    var stem=hub+radial*P(0,1.062f,.681f);
                    Bone(n,stem,radial*R(24+8*wave+23*wind+16*fall-13*opening-35*transfer));
                    joint[n].localScale=Vector3.one*(1-.33f*transfer+.074f*wave-.28f*fall);
                    break;
                case 10:
                    var orbit=R(0,0,s*(32+24*j+9*wave+18*wind+26*opening-19*rage));
                    float radius=3.994f+.218f*wave-.75f*hit+.42f*wind;
                    var p=hub+orbit*P(0,radius,-.874f+.573f*wind);
                    Bone(n,new Vector3(p.x,Lerp(Max(-.033f,p.y),-.48f,fall),p.z),orbit*R(81*fall,Sin(clock+i)*42,0));
                    break;
            }
        }
    }
    float transfer;
}
}
