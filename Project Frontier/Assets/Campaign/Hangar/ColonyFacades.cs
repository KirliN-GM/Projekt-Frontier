namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Sector-specific cladding belongs to the existing static station batch.
// Everything fits within the curb: no new colliders or per-frame updates.
public sealed partial class ColonyWorks
{
    static Color32 RimPaint(int id,Color32 standard)=>id switch {
        3=>new(37,76,88,255),4=>new(229,212,176,255),5=>new(94,71,43,255),
        6=>new(136,194,228,255),7=>new(63,49,42,255),8=>new(150,90,54,255),
        9=>new(82,60,130,255),_=>standard
    };

    // Faceted pipes, roots, thorns and spires share a small tapered sweep.
    void Spindle(Vector3 a,Vector3 b,float ra,float rb,Color32 tone,int sides=6)
    {
        Vector3 axis=(b-a).normalized;
        Vector3 right=Vector3.Cross(axis,Abs(axis.y)<.9f?Vector3.up:Vector3.forward).normalized;
        Vector3 up=Vector3.Cross(axis,right);
        Vector3 old=right;
        for(int i=1;i<=sides;i++)
        {
            float angle=(2*PI/sides)*i;
            var next=i==sides ? right : right*Cos(angle)+up*Sin(angle);
            int k=pos.Count;
            pos.Add(a+old*ra);pos.Add(a+next*ra);pos.Add(b+next*rb);pos.Add(b+old*rb);
            Vector3 n=Vector3.Cross(pos[k+1]-pos[k],pos[k+3]-pos[k]).normalized;
            for(int j=0;j<4;j++){normals.Add(n);colors.Add(tone);}
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            indices.Add(k);indices.Add(k+2);indices.Add(k+3);
            // Fan caps reuse rim vertices rather than extra rings.
            if(i>=2 && i<sides){
                indices.Add(k-4*(i-1));indices.Add(k+1);indices.Add(k);
                indices.Add(k-4*(i-1)+3);indices.Add(k+3);indices.Add(k+2);
            }
            old=next;
        }
    }

    void StationTrim(Vector3 center,float length,float width,bool rib=false)
    {
        int id=MissionTravel.Map;
        var along=rib?Vector3.forward:Vector3.right;
        var across=rib?Vector3.right:Vector3.forward;
        float half=width*.5f;
        Vector3 At(float x,float y,float side=0)=>center+along*x+Vector3.up*y+across*side;
        var rim=RimPaint(id,plate);
        var amber=new Color32(255,176,45,255);
        var cold=new Color32(205,241,247,255);
        float start=-length*.5f+.18f,end=-start;
        int runs=Max(2,CeilToInt((end-start)/2.22f));
        float unit=(end-start)/runs;
        if(id==3)
        {
            // Nereida: twin spillway pipes with steel flanges and clamps.
            float space=Min(half*.56f,.46f);
            for(int d=-1;d<=1;d+=2){
                Spindle(At(start,.145f,d*space),At(end,.145f,d*space),.137f,.137f,d<0?plate:Steel,8);
                for(int i=0;i<=runs;i++){
                    float x=start+unit*i;
                    Spindle(At(x-.09f,.145f,d*space),At(x+.09f,.145f,d*space),.18f,.18f,i%2==0?amber:Bone,8);
                }
            }
        }
        else if(id==4)
        {
            // Stratos: ivory flight-control fairings framed in bronze.
            for(int i=0;i<runs;i++){
                float x=start+i*unit;
                for(int d=-1;d<=1;d+=2){
                    Spindle(At(x,0,d*(half-.13f)),At(x+unit*.83f,.32f,d*(half-.13f)),.18f,.07f,rim,5);
                    Spindle(At(x+unit*.79f,0,d*(half-.13f)),At(x+unit*.83f,.32f,d*(half-.13f)),.084f,.075f,amber,5);
                }
            }
        }
        else if(id==5)
        {
            // Eden: thick roots crawl over the brow, silver-green leaf fans.
            var wood=new Color32(115,81,44,255);
            var bark=new Color32(81,66,34,255);
            var moss=new Color32(101,143,54,255);
            var leaf=new Color32(171,201,87,255);
            var p=At(start,.11f);
            for(int i=0;i<runs;i++){
                float x=start+(i+.5f)*unit;
                float d=i%2==0?1:-1;
                Vector3 q=At(x,.17f+.09f*Sin(i),d*half*.31f);
                var next=At(x+.5f*unit,.09f,-d*half*.27f);
                Spindle(p,q,.205f,.23f,bark);
                Spindle(q,next,.235f,.16f,wood);
                var elbow=At(x-.20f,.052f,d*half);
                Spindle(q,elbow,.19f,.126f,wood);
                Spindle(elbow,At(x+.18f,-1.23f,d*(half+.08f)),.145f,.034f,bark);
                for(int j=-2;j<=2;j++){
                    var tip=At(x+j*.33f,.57f+.31f*Cos(j*1.1f+i),d*(.25f*half+.14f*Cos(j*3)));
                    var bud=Vector3.Lerp(q,tip,.44f);
                    Spindle(q,bud,.034f,.132f,moss,4);
                    Spindle(bud,tip,.133f,.004f,j%2==0?leaf:moss,4);
                }
                p=next;
            }
        }
        else if(id==6)
        {
            // Borealis: ice cleaves into leaning hexagonal points.
            for(int i=0;i<runs*3;i++){
                float x=start+(i+.5f)*unit/3;
                float h=.37f+.54f*(.5f+.5f*Sin(i*2.76f+center.z));
                var basePoint=At(x,-.11f,half*.3f*Sin(i));
                var waist=At(x+.13f,h*.62f,half*.38f*Sin(i));
                Spindle(basePoint,waist,.272f,.168f,i%2==0?rim:plate);
                Spindle(waist,At(x+.18f,h,half*.38f*Sin(i)),.174f,.008f,i%3==0?accent:cold);
            }
        }
        else if(id==7)
        {
            // Vulcan: glowing furnace stacks with independent collars.
            Color32 coal=new(255,77,13,35);
            for(int i=0;i<runs;i++){
                float x=start+(i+.5f)*unit;
                for(int j=-1;j<=1;j++){
                    float u=x+j*.39f, h=.24f+.35f*Abs(Sin(i*.49f+j));
                    Spindle(At(u,0),At(u,h),.196f,.154f,rim,7);
                    Spindle(At(u,h),At(u,h+.072f),.155f,.155f,coal,7);
                    Spindle(At(u,h+.072f),At(u,h+.16f),.18f,.15f,Dark,7);
                    Spindle(At(u,h+.16f),At(u,h+.164f),.11f,.11f,coal,7);
                }
            }
        }
        else if(id==8)
        {
            // Helix: cargo winch eyes, sagging cables and alternating straps.
            for(int i=0;i<=runs;i++){
                float x=start+i*unit;
                Spindle(At(x,-.12f),At(x,.42f),.145f,.125f,Steel,5);
                Spindle(At(x,.42f),At(x,.52f),.132f,.132f,amber,5);
                if(i==runs)break;
                for(int j=0;j<2;j++){
                    float h=.40f-.13f*j;
                    Spindle(At(x,h),At(x+unit*.52f,h-.19f),.048f,.048f,j==0?Dark:plate);
                    Spindle(At(x+unit*.52f,h-.19f),At(x+unit,h),.048f,.048f,j==0?Dark:plate);
                }
                for(int j=-1;j<=1;j+=2){
                    float depth=j*(half+.074f);
                    Spindle(At(x+.18f,.016f,depth),At(x+.47f,-1.74f,depth),.078f,.087f,amber,4);
                }
            }
        }
        else if(id==9)
        {
            // Lumen: a mycelial lattice with translucent-looking gills.
            Color32 teal=new(92,248,213,34), stem=new(121,132,175,255), cap=new(61,186,173,255);
            for(int i=0;i<runs*2;i++){
                float x=start+(i+.49f)*unit*.5f, d=i%2==0?1:-1;
                float h=.24f+.39f*(.5f+.5f*Cos(i*2.75f+center.x));
                var foot=At(x,-.08f,d*.42f*half);
                var neck=At(x-.12f,h,d*.23f*half);
                var rimpt=neck+Vector3.up*.067f;
                Spindle(foot,neck,.123f,.059f,stem);
                Spindle(neck,rimpt,.069f,.35f,i%2==0?teal:accent,7);
                Spindle(rimpt,rimpt+Vector3.up*.195f,.358f,.064f,i%2==0?cap:rim,7);
                Spindle(foot,At(x-.23f,-.21f,d*(half+.078f)),.091f,.074f,stem,5);
                Spindle(At(x-.23f,-.21f,d*(half+.078f)),At(x+.05f,-1.18f,d*(half+.086f)),.072f,.007f,cap,5);
            }
        }
        else if(id==10)
        {
            // Nexus: split gold lozenges framing energy nodes.
            for(int i=0;i<runs;i++){
                float x=start+(i+.5f)*unit;
                for(int d=-1;d<=1;d+=2){
                    var tip=At(x+d*.59f,.35f);
                    Spindle(At(x,0),tip,.095f,.074f,plate,4);
                    Spindle(tip,At(x,.69f),.074f,.052f,amber,4);
                }
                Spindle(At(x,.16f),At(x,.35f),.005f,.145f,accent,4);
                Spindle(At(x,.35f),At(x,.54f),.145f,.005f,accent,4);
            }
        }
    }
}
}
