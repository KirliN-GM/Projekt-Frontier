namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Borealis to Nexus. Only the marked ground can cause damage. The hovering
// ice, cargo and pollen below are visual cues, never separate hit objects.
public sealed partial class ColonyAttack
{
    Color accent;

    static Color Signature(int map) => map switch
    {
        6 => new Color(.3f,.85f,1),
        7 => new Color(1,.51f,.042f),
        8 => new Color(.86f,.91f,1),
        9 => new Color(.87f,.21f,1),
        _ => new Color(1,.78f,.21f)
    };

    void Diamond(Vector3 center,Vector3 direction,float length,float width) =>
        zones[count++]=new Zone {shape=Shape.Diamond,origin=Floor(center),
            axis=direction,reach=length,half=width};

    void Annulus(Vector3 center,float radius,float thickness) =>
        zones[count++]=new Zone {shape=Shape.Annulus,origin=Floor(center),
            axis=Vector3.forward,reach=radius+thickness,half=radius-thickness};

    void Strip(Vector3 center,Vector3 direction,float length,float width) =>
        Lane(center-direction*length,direction,2*length,width);

    float BeginOuter(int map,int kind,int phase,int turn)
    {
        bool boss=kind==4;
        accent=Signature(map);
        LastInCycle=boss && turn%3==2;
        var side=Side(axis);
        float sign=turn%2==0?1:-1;
        float distance=Flat(locked-source).magnitude;
        switch(map)
        {
            case 6:
                // Ice fractures have pointed ends. An oblique sidestep slips
                // between the extra faults even when all three have formed.
                move=Move.Fracture;
                if (!boss)
                {
                    Diamond(locked,Rotate(axis,25*sign),3.7f,1.52f);
                    return 1.18f;
                }
                var spine=Rotate(axis,turn%3==2 ? 72*sign : 0);
                var split=Side(spine)*sign;
                Diamond(locked,spine,6.35f,2.38f);
                if (phase>=2) Diamond(locked+split*5,Rotate(spine,-28*sign),4.4f,1.43f);
                if (phase>=3) Diamond(locked-split*5,Rotate(spine,28*sign),4.4f,1.43f);
                return 1.68f-.085f*phase;

            case 7:
                move=Move.Forge;
                if (!boss)
                {
                    Disc(locked,2.25f);
                    return 1.22f;
                }
                // Alternate a hammer and a hot pressure ring. A step towards
                // the giant is just as valid as retreating from the ring.
                if(turn%2==0 && distance>=4)
                {
                    float radius=Min(distance,13);
                    Vector3 hub=locked-axis*radius;
                    Annulus(hub,radius,1.82f);
                    if(phase>=2) Disc(locked+side*5.5f,2.23f);
                    if(phase>=3) Disc(locked-side*5.5f,2.23f);
                    return 1.76f;
                }
                Disc(locked,3.04f);
                if(phase>=2) Strip(locked,Rotate(axis,33*sign),9.2f,1.08f);
                if(phase>=3) Strip(locked,Rotate(axis,-33*sign),9.2f,1.08f);
                return 1.54f;

            case 8:
                // An overhead magnet releases salvaged hull panels. The
                // silhouettes descend onto fixed rectangles, without trapping
                // the scout or leaving invisible debris colliders.
                move=Move.Salvage;
                var rail=boss && turn%2==0?axis:Rotate(side,turn%3==0?0:45*sign);
                Strip(locked,rail,boss && turn%2==0?8.2f:boss?5.5f:3.74f,boss?1.52f:1.04f);
                if(phase>=2) Strip(locked+Side(rail)*(5.6f*sign),rail,4.52f,1.22f);
                if(phase>=3)
                {
                    if(LastInCycle) Strip(locked,Side(rail),7.8f,1.12f);
                    else Strip(locked-Side(rail)*(5.6f*sign),rail,4.52f,1.22f);
                }
                return boss ? 1.66f : 1.24f;

            case 9:
                move=Move.Spores;
                if(!boss)
                {
                    Disc(locked,1.6f);
                    Disc(locked+Rotate(axis,54*sign)*4.04f,1.6f);
                    return 1.35f;
                }
                // The bright pod is a single airburst. In the last phase
                // an outer halo punishes running too far from the inner pod.
                Disc(locked,2.25f);
                if(phase==3 && turn%2==0)
                {
                    Annulus(locked,7.26f,1.28f);
                    RootBeacon(turn);
                    return 1.73f;
                }
                if(phase>=2)
                {
                    var bloom=turn%2==0?axis:-axis;
                    Disc(locked+Rotate(bloom,57)*4.76f,2.07f);
                    Disc(locked+Rotate(bloom,-57)*4.76f,2.07f);
                }
                RootBeacon(turn);
                return 1.42f;

            default:
                move=Move.Verdict;
                // The Arbiter presents a fixed lattice, then turns it on the
                // next warning. Even at full power every spoke leaves a gap.
                var ray=Rotate(axis,(turn%3)*20*sign);
                if(!boss)
                {
                    Strip(locked,ray,5.75f,.91f);
                    Strip(locked,Side(ray),4.05f,.91f);
                    return 1.28f;
                }
                if(turn%3==1)
                {
                    Diamond(locked,ray,4.65f,3.08f);
                    if(phase>=2) Diamond(locked+Side(ray)*6.8f,ray,4.5f,1.8f);
                    if(phase>=3) Diamond(locked-Side(ray)*6.8f,ray,4.5f,1.8f);
                    return 1.62f;
                }
                if(phase==3 && LastInCycle)
                {
                    // Four open quadrants remain within a single five-metre
                    // roll. The glowing perimeter catches a second blind roll.
                    Annulus(locked,8.5f,1.99f);
                    Strip(locked,ray,12,1.35f);
                    Strip(locked,Side(ray),12,1.35f);
                    return 1.77f;
                }
                Strip(locked,ray,15,1.12f);
                Strip(locked,Rotate(ray,phase==1?90:60),15,1.12f);
                if(phase>=2) Strip(locked,Rotate(ray,-60),15,1.12f);
                return phase==3 ? 1.31f : 1.54f;
        }
    }

    void DrawDiamond(Zone z,Color rim,Color fill,float burst)
    {
        var a=z.axis*z.reach;
        var b=Side(z.axis)*z.half;
        var c=z.origin;
        Quad(c+a,c+b,c-a,c-b,fill);
        for(int i=0;i<4;i++)
        {
            Vector3 p=i==0?a:i==1?b:i==2?-a:-b;
            Vector3 q=i==0?b:i==1?-a:i==2?-b:a;
            Stroke(c+p,c+q,.076f,rim,.27f+burst);
            Stroke(c+p*charge,c+q*charge,.053f,rim);
            Spark(c+p,.5f+burst,.08f,rim);
        }
    }

    void DrawAnnulus(Zone z,Color rim,Color fill,float burst)
    {
        Vector3 u=z.origin;
        Vector3 a=Vector3.forward;
        // Progress moves within the marked ring. The safe interior stays
        // unpainted for the entire wind-up, including the final flash.
        float wave=Lerp(z.half,z.reach,charge);
        int n=segments==22 ? 28 : 36;
        for(int i=1;i<=n;i++)
        {
            var b=Rotate(Vector3.forward,360f*i/n);
            Quad(u+a*z.half,u+b*z.half,u+b*z.reach,u+a*z.reach,fill);
            Stroke(u+a*z.half,u+b*z.half,.08f,rim,.26f+burst);
            Stroke(u+a*z.reach,u+b*z.reach,.08f,rim,.26f+burst);
            Stroke(u+a*wave,u+b*wave,.049f,rim*.9f);
            if(i%4==0) Spark(u+b*wave,.7f+1.6f*burst,.095f,rim);
            a=b;
        }
    }

    void DrawOuter(float fade,float burst)
    {
        Color glow=accent*fade;
        if(move==Move.ChargeTrack)
        {
            Vector3 p=Floor(source);
            Vector3 edge=Side(axis);
            for(int i=0;i<4;i++)
            {
                float t=Repeat(.25f*i+charge,1);
                var point=Floor(p+axis*(wakeLength*t));
                float height=.12f+.55f*charge*(1-t);
                Spark(point-edge,height,.065f,glow);
                Spark(point+edge,height,.065f,glow);
            }
            return;
        }
        for(int i=0;i<count;i++)
        {
            var zone=zones[i];
            // The ring itself already uses raised traces. No central effect
            // should suggest that its clear interior is dangerous.
            if(zone.shape==Shape.Annulus) continue;
            int firstVertex=cursor;
            var p=zone.origin;
            if(zone.shape==Shape.Lane)p+=zone.axis*(zone.reach*.5f);
            var right=Side(zone.axis);
            switch(move)
            {
                case Move.Fracture:
                    for(int j=-2;j<=2;j++)
                    {
                        Vector3 basePoint=p+zone.axis*(j*.345f*zone.reach);
                        float scale=1-Abs(j)*.25f;
                        Vector3 top=basePoint+Vector3.up*(.24f+charge*.5f+burst*2.7f)*scale;
                        Vector3 width=right*(.38f*scale);
                        Vector3 front=basePoint+zone.axis*.31f;
                        Quad(basePoint-width,front,top,top,glow*.85f);
                        Quad(front,basePoint+width,top,top,glow*.4f);
                        Stroke(basePoint-width,top,.046f,glow);
                    }
                    break;
                case Move.Salvage:
                    var end=zone.axis*(zone.reach*.49f);
                    var span=right*zone.half;
                    var high=p+Vector3.up*(3.25f*(1-charge*charge)+.14f);
                    Quad(high-end-span,high+end-span,high+end+span,high-end+span,glow*.105f);
                    for(int s=-1;s<=1;s+=2)
                    {
                        Stroke(high-end+span*s,high+end+span*s,.058f,glow,.1f);
                        Stroke(high+end*s-span,high+end*s+span,.058f,glow,.1f);
                        Spark(p+end*s,1.04f+burst,.082f,glow);
                    }
                    break;
                case Move.Forge:
                case Move.Spores:
                    float rad=zone.shape==Shape.Lane ? zone.half : zone.reach;
                    for(int j=0;j<6;j++)
                    {
                        float t=Repeat(charge*1.7f+j*.43f,1);
                        Vector3 spoke=Rotate(axis,60*j+charge*80);
                        Vector3 foot=p+spoke*(rad*(.66f-.29f*charge));
                        if(move==Move.Forge)
                            Spark(foot,.12f+t*.71f+burst*2.12f,.079f,glow*(1.4f-t));
                        else
                        {
                            Vector3 seed=foot+Vector3.up*(.21f+t*(.4f+.84f*charge)+burst);
                            Stroke(seed-right*.09f,seed+right*.09f,.086f,glow,.14f);
                            Spark(seed,.24f,.078f,glow);
                        }
                    }
                    break;
                case Move.Verdict:
                    if(zone.shape==Shape.Lane)
                    {
                        var line=zone.axis*(zone.reach*.5f);
                        var light=p+Vector3.up*(.2f+1.45f*(1-charge));
                        Stroke(light-line,light+line,.032f,glow,.055f+burst*.42f);
                        Spark(p-line*(1-charge),.96f,.064f,glow);
                        Spark(p+line*(1-charge),.96f,.064f,glow);
                    }
                    else
                    {
                        float r=Lerp(zone.half*.85f,.22f,charge);
                        for(int j=0;j<6;j++)
                            Stroke(p+Rotate(zone.axis,60*j)*r,p+Rotate(zone.axis,60*(j+1))*r,
                                .072f,glow,.37f+burst);
                    }
                    break;
            }
            ProjectMark(firstVertex,zone.origin);
        }
    }
}
}
