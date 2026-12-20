namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;

// Both icons use the default UI material. Soft mesh edges also work when
// screen MSAA is disabled. Geometry is static as long as a skill is ready.
[RequireComponent(typeof(CanvasRenderer))]
public sealed class AbilityDial : MaskableGraphic
{
    static readonly Color32 Ink = new(5,16,29,245);
    static readonly Color32 Ice = new(237,254,255,255);
    static readonly Color32 Mint = new(101,248,241,255);
    static readonly Color32 Lilac = new(209,161,255,255);
    static readonly Color32 Gold = new(255,209,111,255);
    static readonly Vector2 Center = new(0,20);
    const float Feather = 1.2f;
    bool orb, live, cooling, heavy, boosting, special;
    int tick = -1;
    float glint;
    VertexHelper mesh;
    float scale;

    internal void Paint(bool sphere, bool active, bool charging, float fill, float age, bool rolePower=false)
    {
        int step = Mathf.RoundToInt(fill*256);
        float light = active && !charging && age < .48f ? 1-age/.48f : 0;
        if (special==rolePower && tick == step && orb == sphere && live == active && cooling == charging && light == glint &&
            heavy==HeavyPilot.Selected && boosting==HeavyPilot.Overdrive) return;
        heavy=HeavyPilot.Selected;boosting=HeavyPilot.Overdrive;
        special=rolePower;
        orb = sphere;
        live = active;
        cooling = charging;
        tick = step;
        glint = light;
        SetVerticesDirty();
    }

    protected override void OnPopulateMesh(VertexHelper vh)
    {
        vh.Clear();
        mesh = vh;
        scale = rectTransform.rect.width/200;
        Color accent = orb ? Lilac : Mint;
        Color signal = orb ? Gold : Ice;
        Color top = orb ? new Color32(105,65,161,243) : new Color32(14,101,131,243);
        Color bottom = orb ? new Color32(29,15,54,248) : new Color32(5,25,42,248);
        if(heavy){
            accent=orb ? new Color32(255,97,86,255):Gold;
            top=orb?new Color32(191,35,38,245):new Color32(178,88,14,244);
            bottom=orb?new Color32(63,7,23,248):new Color32(56,29,6,248);
        }
        if(special){accent=Gold;top=new Color32(175,99,19,250);bottom=new Color32(75,41,12,250);}
        if (!live || (cooling && !(orb && boosting))) { top = new Color32(38,51,68,240); bottom = Ink; }
        Color frame = live ? Color.Lerp(accent,Ice,glint) : new Color32(121,132,147,255);
        Disk(Vector2.zero,98,Ink,Ink);
        Disk(Vector2.zero,90,bottom,top);
        Ring(Vector2.zero,83,85,0,360,Color.Lerp(bottom,frame,.60f));
        Ring(Vector2.zero,89,95,0,360,Color.Lerp(bottom,frame,.30f));
        if (cooling)
        {
            // Clockwise progress starts at 12 o'clock. The numeric timer
            // remains readable even with a small ring or poor colour vision.
            if (tick > 0) Ring(Vector2.zero,88,96,90-tick*(360f/256),90,frame);
        }
        else
        {
            for (int i=0;i<4;i++)
            {
                float a=i*90;
                Ring(Vector2.zero,90,95,a-39,a+39,frame);
                Ring(Vector2.zero,90,95,a+42,a+48,signal);
            }
            if(special)
            {
                for(int i=0;i<4;i++)Ring(Center,22,32,45+i*90,135+i*90,Ice);
                Disk(Center,12,Gold,Ice);
            }
            else if (heavy) {
                if(orb) {
                    for(int i=0;i<6;i++) Disk(Center+Polar(i*60)*30,12,Gold,Ice);
                    Disk(Center,10,accent,Ice);
                }else {
                    for(int i=0;i<3;i++){
                        Vector2 p=Center+Vector2.right*(i*31-20);
                        for(int j=-1;j<=1;j+=2){
                            Strip(p,Vector2.right,-8,8,Ice,false);
                            Strip(p+new Vector2(-21,j*30),Vector2.right,-8,8,Gold,true);
                        }
                    }
                }
            } else if (orb) Sphere(); else Wave();
            if (glint>0)
            {
                float a = glint*360+90;
                Ring(Vector2.zero,86,98,a-24,a+24,new Color(1,1,1,glint));
            }
        }
        Ring(Vector2.zero,82,90,-5,5,signal);
        Ring(Vector2.zero,82,90,175,185,signal);
        mesh = null;
    }

    void Wave()
    {
        // The two pairs of outward-moving wavefronts surround a bright core.
        for (int i=0;i<2;i++)
        {
            float a = 180*i;
            Ring(Center,38,47,a-48,a+48,Mint);
            Ring(Center,20,30,a-55,a+55,Ice);
        }
        Disk(Center,10,Mint,Ice);
    }

    void Sphere()
    {
        // Tilted orbit crosses in front of the sphere on its lower arc.
        Orbit(0,180);
        Disk(Center,30,new Color32(83,33,156,255),Lilac);
        Disk(Center,23,new Color32(252,149,68,255),new Color32(255,247,181,255));
        Disk(Center+new Vector2(-5,7),11,Gold,Ice);
        Orbit(180,360);
        Disk(Center+new Vector2(41,20),6,Gold,Ice);
    }

    void Orbit(int start, int end)
    {
        for (int a=start; a<=end; a+=10)
        {
            Vector2 v = Polar(a);
            Vector2 p = new(46*v.x,16*v.y);
            Vector2 n = new Vector2(16*v.x,46*v.y).normalized;
            Vector2 Tilt(Vector2 u) => new(.90f*u.x-.436f*u.y,.436f*u.x+.90f*u.y);
            Strip(Center+Tilt(p),Tilt(n),-3,3,Ice,a!=start);
        }
    }

    static Vector2 Polar(float degrees)
    {
        float a = degrees*Mathf.Deg2Rad;
        return new Vector2(Mathf.Cos(a),Mathf.Sin(a));
    }

    void Disk(Vector2 center,float radius,Color low,Color high)
    {
        int count = Mathf.Clamp(Mathf.CeilToInt(.75f*radius),16,72);
        int root = mesh.currentVertCount;
        Add(center, Color.Lerp(low,high,.5f));
        for (int i=0;i<=count;i++)
        {
            Vector2 v = Polar(i*360f/count);
            var col = Color.Lerp(low,high,v.y*.5f+.5f);
            int k = mesh.currentVertCount;
            Add(center+v*radius,col);
            col.a = 0;
            Add(center+v*(radius+Feather),col);
            if (i==0) continue;
            mesh.AddTriangle(root,k,k-2);
            mesh.AddTriangle(k-2,k,k+1);
            mesh.AddTriangle(k-2,k+1,k-1);
        }
    }

    void Ring(Vector2 center,float inner,float outer,float start,float end,Color col)
    {
        int count = Mathf.CeilToInt((end-start)/6f);
        for (int i=0;i<=count;i++)
            Strip(center,Polar(Mathf.Lerp(start,end,(float)i/count)),inner,outer,col,i>0);
    }

    void Strip(Vector2 center,Vector2 normal,float inner,float outer,Color col,bool link)
    {
        var clear = col;
        clear.a = 0;
        int k = mesh.currentVertCount;
        Add(center+normal*(inner-Feather),clear);
        Add(center+normal*inner,col);
        Add(center+normal*outer,col);
        Add(center+normal*(outer+Feather),clear);
        if (!link) return;
        for (int i=k; i<k+3; i++)
        {
            mesh.AddTriangle(i-4,i,i+1);
            mesh.AddTriangle(i-4,i+1,i-3);
        }
    }

    void Add(Vector2 p,Color col) => mesh.AddVert(p*scale,col,Vector2.zero);
}
}
