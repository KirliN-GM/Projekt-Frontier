namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Stratos. The damaged weather engine is suspended between two induction
// shells. The inner shutter, four flywheels and ten vanes counter-rotate.
// One skin and the same 26 pivots/one material as the previous chassis.
internal sealed partial class DuneBeastModel
{
    static readonly Color32
        StormIvory = new(239,231,211,65),
        StormGold = new(197,134,62,65),
        Corona = new(60,163,255,255),
        Lightning = new(187,247,255,255);

    // A curved chamfered section in the local XY plane. Pivot at the centre
    // of the middle facet so it can fold about its tangent, even when detached.
    void Bow(float radius,float arc,float width,float depth,Color32 paint,int steps,float z=0,float offset=0)
    {
        for(int i=0;i<=steps;i++)
        {
            float t=i/(float)steps;
            float a=(t-.5f)*arc*Deg2Rad;
            var up=P(Sin(a),Cos(a),0);
            float taper=.59f+.41f*Min(1,Min(t,1-t)*4);
            var center=up*(radius+offset)-Vector3.up*radius+Vector3.forward*z;
            int k=coords.Count;
            for(int j=0;j<8;j++)
                V(center+up*(width*.5f*bevel[j].x*taper)+Vector3.forward*(depth*.5f*bevel[j].y),paint);
            if(i==0)
            {
                for(int j=1;j<7;j++)Tri(k,k+j+1,k+j);
            }
            else
            {
                for(int j=0;j<8;j++)
                {
                    int next=(j+1)%8;
                    Span(k+j-8,k+next-8,k+next,k+j);
                }
                if(i==steps)for(int j=1;j<7;j++)Tri(k,k+j,k+j+1);
            }
        }
    }

    void StormEngine()
    {
        bone=0;
        Pearl(O,1.01f,1.01f,.914f,Navy,0,0,0,0,18);
        Socket(P(0,0,.618f),Vector3.forward,1.17f,Rain,Corona,24);
        Socket(P(0,0,-.619f),Vector3.back,.967f,StormIvory,Corona,20);
        for(int i=0;i<12;i++)
        {
            var q=R(0,0,30*i);
            Plate(q*P(0,1.019f,.191f),.346f,.399f,.78f,StormIvory,17,0,30*i-12,.68f);
            Plate(q*P(0,1.082f,.587f),.28f,.077f,.078f,StormGold,17,0,30*i-12);
            Plate(q*P(0,.959f,.632f),.17f,.033f,.052f,Lightning,17,0,30*i-12);
        }
        bone=1;
        Socket(O,Vector3.forward,.832f,Indigo,Corona,20);
        Pearl(P(0,0,.064f),.382f,.382f,.342f,Lightning,0,0,0,0,12);
        for(int i=0;i<8;i++)
        {
            var q=R(0,0,i*45);
            Horn(q*P(.052f,.826f,.024f),q*P(.55f,.286f,.117f),q*P(.211f,.167f,.153f),.097f,Navy,Lightning);
        }
        for(int i=0;i<2;i++)
        {
            bone=2+i;
            Bow(.91f,142,.414f,.27f,StormIvory,12);
            Bow(.91f,133,.115f,.047f,StormGold,12,.14f,.041f);
            Bow(.91f,120,.061f,.063f,Lightning,10,.136f,-.101f);
        }
        for(int i=0;i<8;i++)
        {
            bone=4+i;
            Bow(1.47f,41,.34f,.374f,Steel,5);
            Bow(1.47f,36,.144f,.112f,Corona,5,.173f,-.038f);
            Frond(P(-.348f,.068f,0),P(.934f,.499f,-.224f),P(-.056f,.275f,.147f),Rain,Corona);
            Plate(P(.031f,.149f,.157f),.31f,.193f,.163f,StormGold,0,0,13);
        }
        for(int i=0;i<4;i++)
        {
            bone=12+i;
            Bow(2.798f,76,.441f,.484f,StormIvory,14);
            Bow(2.798f,72,.136f,.09f,StormGold,13,.217f,.083f);
            Bow(2.798f,70,.055f,.116f,Corona,14,.245f,-.103f);
            for(int j=-2;j<=2;j++)
            {
                var q=R(0,0,j*14);
                var tip=q*P(0,2.795f,.318f)-Vector3.up*2.798f;
                Plate(tip,.071f,.361f,.068f,Rain,0,0,j*14);
                Pearl(tip+Vector3.forward*.039f,.063f,.061f,.048f,Lightning,0,0,0,0,6);
            }
            Socket(P(0,.068f,.298f),Vector3.forward,.239f,StormGold,Corona,10);
        }
        for(int i=0;i<10;i++)
        {
            bone=16+i;
            Bow(2.018f,33,.399f,.59f,StormIvory,6);
            Bow(2.018f,28,.087f,.112f,Rain,5,.266f,.014f);
            Bow(2.018f,21,.037f,.034f,Lightning,5,.329f,.014f);
            Frond(P(-.372f,0,-.109f),P(.557f,.658f,-1.088f),P(.359f,-.086f,.11f),StormIvory,StormGold);
            Pipe(P(-.302f,-.061f,-.13f),P(-.277f,.132f,-.642f),.123f,.106f,StormGold,7);
            Pearl(P(-.277f,.132f,-.642f),.092f,.094f,.12f,Corona,0,0,0,0,7);
        }
    }
}

public sealed partial class ColonyBeast
{
    void StormPose()
    {
        float beat=Sin(clock*2.97f);
        float lift=1.94f-.3f*rage+.19f*beat+.34f*wind-.38f*hit-.49f*dash-.32f*opening;
        var body=P(.191f*Sin(clock*2.1f),Lerp(lift,.031f,fall),.328f*hit-.168f*wind);
        var tilt=R(Lerp(12+4*beat+15*wind+29*dash-9*hit,84,fall),-12*turn,5*beat-17*turn+32*fall);
        // Flatten the eccentric rings as they near ground level.
        var pitch=Quaternion.Slerp(tilt,R(76,0,30*fall),fall);
        Mark(body,body-Vector3.forward*.21f,2.61f,.48f+.19f*opening);
        Bone(0,body,pitch*R(0,0,spin));
        Bone(1,body+pitch*P(0,0,.825f+.31f*opening+.17f*hit),pitch*R(0,0,-spin*2));
        for(int i=0;i<2;i++)
        {
            var q=pitch*R(0,0,clock*24+i*180);
            Bone(2+i,body+q*P(0,.872f+.37f*opening,1.016f-.22f*wind),q*R(-48*opening+16*wind));
        }
        for(int i=0;i<8;i++)
        {
            var q=pitch*R(0,0,spin+i*45);
            Bone(4+i,body+q*P(0,1.437f+.316f*opening,.23f+.31f*wind),q*R(-14+34*hit));
        }
        for(int i=0;i<4;i++)
        {
            var q=pitch*R(0,0,-clock*24+i*90);
            var center=body+q*P(0,Lerp(2.75f+wind*.432f-.31f*hit,2.36f,fall),-.22f+.19f*beat);
            Bone(12+i,center,q*R(11*beat+28*wind-16*hit-52*opening));
            Mark(center,center,.788f,.28f);
        }
        for(int i=0;i<10;i++)
        {
            var q=pitch*R(0,0,-spin+i*36);
            var center=body+q*P(0,2.056f+.186f*wind+.111f*beat,-.391f-.306f*opening);
            Bone(16+i,center,q*R(5+11*beat+18*wind-48*opening-56*dash-47*hit));
        }
    }
}
}
