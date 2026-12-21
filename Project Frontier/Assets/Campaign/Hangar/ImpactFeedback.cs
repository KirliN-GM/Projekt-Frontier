namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;
using TerrainKind = GroundFootsteps.Surface;

// Contacts share the pulse mesh, material and camera basis. No particle
// objects, physics queries or draws per bullet, even for penetrating volleys.
public sealed partial class PulseEffects
{
    internal enum Mark { None, Armor, Breach, Robot, Fauna, Suit, Steel, Fuel, Plasma, Dust, Stone, Frost, Water }
    static bool IsTarget(Mark m) => m is Mark.Robot or Mark.Fauna or Mark.Armor or Mark.Breach;

    internal static Mark Target(int species, float armorBefore, float armorAfter) =>
        armorBefore>0 ? (armorAfter>0 ? Mark.Armor : Mark.Breach) :
        species>=0 && species<19 ? Mark.Fauna : Mark.Robot;

    static Mark Ground(TerrainKind floor) => floor switch {
        TerrainKind.Sand or TerrainKind.Soil => Mark.Dust,
        TerrainKind.Stone => Mark.Stone,
        TerrainKind.Frost => Mark.Frost,
        TerrainKind.Wet => Mark.Water,
        _ => Mark.Steel
    };

    internal static Mark Scenery(Collider hit, Vector3 contact)
    {
        if (!hit) return Mark.Steel;
        if (hit.TryGetComponent(out HangarBreakable container))
            return container.Kind switch {
                HazardKind.Fuel => Mark.Fuel, HazardKind.Plasma => Mark.Plasma, _ => Mark.Steel
            };
        return hit.gameObject.layer == LayerMask.NameToLayer("Ground")
            ? Ground(GroundFootsteps.TerrainAt(contact)) : Mark.Steel;
    }

    internal static void Splash(Vector3 point, Vector3 normal, Mark mark, bool defeated,
                                bool red=false, bool kinetic=false, bool stream=false)
    {
        if (mark==Mark.None || Time.timeScale<=0) return;
        EnsureBatch();
        if (!active.mesh) return;
        float life=mark==Mark.Breach ? .51f : defeated ? .44f : stream ? .146f : IsTarget(mark) ? .31f : .23f;
        if (normal.sqrMagnitude<.01f) normal=Vector3.up;
        active.AddContact(new Burst {
            point=point+normal*.055f, normal=normal, start=Time.time, duration=life,
            mark=mark, overdrive=red, kinetic=kinetic, defeated=defeated
        });
    }

    // A follow-up stream must not immediately erase the one fracture in
    // a full magazine. Discard ordinary or expired contacts first.
    void AddContact(Burst b)
    {
        if (bursts.Count==Bursts)
        {
            int i=0;
            while(i<Bursts && bursts[i].mark==Mark.Breach &&
                  bursts[i].start+bursts[i].duration>b.start) i++;
            if (i==Bursts && b.mark!=Mark.Breach) return;
            bursts.RemoveAt(i==Bursts ? 0 : i);
        }
        bursts.Add(b);
    }

    static Color Tone(Mark mark) => mark switch {
        Mark.Armor => new Color(.07f,.47f,1f),
        Mark.Breach => new Color(1f,.53f,.07f),
        Mark.Fauna => new Color(.42f,.92f,.08f),
        Mark.Suit or Mark.Fuel => new Color(1f,.11f,.025f),
        Mark.Plasma => Ice,
        Mark.Water => new Color(.12f,.62f,.87f),
        Mark.Frost => new Color(.62f,.89f,1f),
        Mark.Dust => new Color(.76f,.37f,.12f),
        Mark.Stone => new Color(.49f,.45f,.42f),
        _ => Hot
    };

    void DrawBurst(Burst b, float t)
    {
        bool breach=b.mark==Mark.Breach;
        bool liquid=b.mark is Mark.Fauna or Mark.Water;
        bool powder=b.mark is Mark.Dust or Mark.Stone;
        float depth=Vector3.Dot(b.point-eye,forward);
        // Restrict near-camera flashes, particularly from the pilot's own suit.
        float size=Min(depth*.16f, breach ? 1.28f : b.defeated ? 1.1f :
            b.overdrive ? .48f : IsTarget(b.mark) ? .72f : .47f);
        float fade=1-t, expand=1-fade*fade;
        var tint=Tone(b.mark);
        var flash=b.overdrive ? Scarlet : b.kinetic ? TracerGold : tint;
        float a=fade*fade;
        var p=b.point+b.normal*(.06f*size*expand);
        if (!powder) Disc(p,size*(.43f+.41f*expand),flash*(a*(liquid?.31f:.83f)),0);
        if (powder || liquid) Disc(p+Vector3.up*(size*.27f*expand),size*(.32f+.65f*expand),tint*fade,6);
        if (b.mark==Mark.Armor || breach)
        {
            // Blue intact hex vs individual split edges moving away from a hot core.
            if (!breach) Disc(p,size*(.31f+.46f*expand),tint*fade,4);
            else
            {
                Disc(p,size*(.13f+.87f*expand),tint*a,2);
                for (int j=0;j<6;j++)
                {
                    float angle=j*PI/3f;
                    var ray=right*Cos(angle)+up*Sin(angle);
                    var at=p+ray*(size*(.16f+expand*(.5f+.09f*(j%3))))-Vector3.up*(size*t*t*.45f);
                    float spin=angle+t*(j%2==0?2.7f:-3.2f);
                    var turn=right*Cos(spin)+up*Sin(spin);
                    var tangent=Vector3.Cross(forward,turn);
                    Quad(at,tangent*(size*.17f*fade),turn*(size*.077f),Color.Lerp(Ice,tint,t)*fade,5);
                }
            }
        }
        int detail=FrontierQuality.Detail;
        int count=(breach||b.defeated ? 8 : IsTarget(b.mark) ? 5 : 3)+3*detail;
        // Disperse into the hemisphere outside the struck surface. Compute
        // each trajectory analytically so pauses and slow frames agree.
        var x=Vector3.Cross(b.normal,Abs(b.normal.y)>.9f ? Vector3.right : Vector3.up).normalized;
        var y=Vector3.Cross(b.normal,x);
        for(int j=0;j<count;j++)
        {
            float angle=j*2.399963f+Repeat(b.start,6.28f)*3;
            float k=Repeat(.364f*j+.21f,1);
            var ray=x*Cos(angle)+y*Sin(angle);
            var travel=ray*(.42f+.61f*k)+b.normal*(.22f+.5f*(1-k));
            var center=p+size*(travel*expand-Vector3.up*(.48f*t*t));
            if (Vector3.Dot(center-eye,forward)<=.2f) continue;
            var velocity=travel*fade-Vector3.up*(.48f*t);
            var along=Vector3.ProjectOnPlane(velocity,forward).normalized;
            var across=Vector3.Cross(forward,along);
            if (liquid || powder || b.mark==Mark.Frost)
            {
                float radius=size*(.025f+.065f*k)*Sqrt(fade);
                Quad(center,along*radius*1.65f,across*radius,tint*fade,liquid?7:5);
            }
            else
            {
                // Thin sparks and occasional dark-edged chips from the casing.
                var color=j%3==0 ? flash : tint;
                bool chip=(breach || b.mark==Mark.Robot) && j%3==1;
                Quad(center,along*(size*(chip?.095f:.22f)*fade),across*(size*(chip?.049f:.029f)),
                    color*fade,chip?5:1);
            }
        }
    }
#if UNITY_EDITOR
    internal static void VerifyImpacts()
    {
        static void Check(bool ok,string part)
        {
            if(!ok) throw new System.InvalidOperationException("Frontier / Impacts / "+part);
        }
        float armor=35f;
        var loss=FoeAgent.DamageAfterArmor(22f,ref armor);
        Check(loss==0 && armor==13f && Target(19,35,armor)==Mark.Armor,"armor absorbs");
        loss=FoeAgent.DamageAfterArmor(19f,ref armor);
        Check(loss==6 && armor==0f && Target(19,13,armor)==Mark.Breach,"breach with spill");
        Check(Target(18,0,0)==Mark.Fauna && Target(19,0,0)==Mark.Robot &&
              Target(2,1,0)==Mark.Breach && Ground(TerrainKind.Metal)==Mark.Steel &&
              Ground(TerrainKind.Wet)==Mark.Water && Ground(TerrainKind.Sand)==Mark.Dust &&
              Ground(TerrainKind.Frost)==Mark.Frost && Ground(TerrainKind.Stone)==Mark.Stone,"materials");

        var fixture=new GameObject("Contact batch check");
        try
        {
            var fx=fixture.AddComponent<PulseEffects>();
            Check(fx.mesh && fx.lightMaterial.shader.isSupported,"pulse shader");
            fx.right=Vector3.right; fx.up=Vector3.up; fx.forward=Vector3.forward; fx.eye=Vector3.back*7;
            var b=new Burst{ mark=Mark.Breach, normal=Vector3.back, duration=.51f };
            fx.AddContact(b);
            b.mark=Mark.Steel;
            for(int i=0;i<100;i++)fx.AddContact(b);
            Check(fx.bursts.Count==Bursts && fx.bursts[0].mark==Mark.Breach,"burst limit and priority");
            foreach(Mark m in System.Enum.GetValues(typeof(Mark)))
            {
                if(m==Mark.None)continue;
                b.mark=m;
                int begin=fx.corners.Count;
                fx.DrawBurst(b,.42f);
                Check(fx.corners.Count>begin && fx.corners.Count-begin<=36*4,"budget "+m);
            }
            Check(fx.corners.Count==fx.colors.Count && fx.colors.Count==fx.tex.Count &&
              fx.indices.Count==fx.corners.Count/4*6 && !fixture.GetComponent<Collider>(),"mesh");
            foreach(var p in fx.corners)Check(p.sqrMagnitude<100f,"finite vertices");
        }
        finally{fixture.SetActive(false);Destroy(fixture);}
        FrontierAbilityFX.VerifyBursts();
        Debug.Log("Frontier / Impacts / OK / armor, breach, flesh, steel, surfaces, batch budget, 4 explosion types");
    }
#endif
}
}
