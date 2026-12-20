namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Colour alpha encodes material class, not opacity. Flecks, weathering and panel
// seams use the bind-space coordinates to stay attached throughout the animation.
internal sealed partial class DuneBeastModel
{
    static Vector3 P(float x,float y,float z) => new Vector3(x,y,z);
    static Quaternion R(float x,float y,float z) => Quaternion.Euler(x,y,z);
    static readonly Vector3 O=Vector3.zero;
    static readonly Color32
        Void=new Color32(15,16,24,0),
        Rubber=new Color32(33,34,41,0),
        Steel=new Color32(68,79,88,65),
        Aluminium=new Color32(169,182,176,65),
        Bone=new Color32(221,199,151,134),
        Pale=new Color32(241,234,209,65),
        Brass=new Color32(178,106,38,65),
        Orange=new Color32(248,145,30,65),
        Flame=new Color32(227,59,23,65),
        Tar=new Color32(19,31,44,134),
        Jade=new Color32(21,101,103,134),
        Scale=new Color32(34,160,151,134),
        Acid=new Color32(152,255,36,255),
        Amber=new Color32(255,144,14,255),
        Beam=new Color32(255,45,24,255),
        Flare=new Color32(255,239,154,255),
        Ice=new Color32(45,235,255,255),
        Indigo=new Color32(60,39,76,134),
        Carbon=new Color32(39,31,53,134),
        Wine=new Color32(137,32,55,134),
        Magma=new Color32(247,58,18,255);

    static readonly Vector2[] bevel={
        new Vector2(1,.57f),new Vector2(.64f,1),
        new Vector2(-.64f,1),new Vector2(-1,.57f),
        new Vector2(-1,-.57f),new Vector2(-.64f,-1),
        new Vector2(.64f,-1),new Vector2(1,-.57f)
    };
    readonly List<Vector3> coords=new List<Vector3>(12288);
    readonly List<Color32> tints=new List<Color32>(12288);
    readonly List<BoneWeight> weights=new List<BoneWeight>(12288);
    readonly List<int> faces=new List<int>(24576);
    int bone;
    void V(Vector3 v,Color32 paint)
    {
        coords.Add(v);
        weights.Add(new BoneWeight{boneIndex0=bone,weight0=1});
        tints.Add(paint);
    }
    void Tri(int i,int j,int k)
    {
        faces.Add(i); faces.Add(j); faces.Add(k);
    }
    void Span(int i,int j,int k,int l)
    {
        Tri(i,j,k);
        Tri(i,k,l);
    }

    // Clipped rectangular cross section, with the cap normals split from the sides.
    void Plate(Vector3 p,float w,float h,float depth,Color32 c,
        float pitch=0,float yaw=0,float roll=0,float taper=1)
    {
        var rot=R(pitch,yaw,roll);
        var u=rot*Vector3.right*(.5f*w);
        var v=rot*Vector3.up*(.5f*h);
        var z=rot*Vector3.forward*(.5f*depth);
        var a=p-z;
        var b=p+z;
        Vector3 Edge(int n) => u*bevel[n].x+v*bevel[n].y;
        Vector3 e=Edge(7);
        for(int i=0;i<8;i++)
        {
            Vector3 f=Edge(i);
            int k=coords.Count;
            V(a+e,c); V(a+f,c); V(b+f*taper,c); V(b+e*taper,c);
            Span(k,k+1,k+2,k+3);
            e=f;
        }
        int start=coords.Count;
        for(int i=0;i<8;i++) V(a+Edge(7-i),c);
        for(int i=0;i<8;i++) V(b+Edge(i)*taper,c);
        for(int i=1;i<7;i++)
        {
            Tri(start,start+i,start+i+1);
            Tri(start+8,start+8+i,start+9+i);
        }
    }

    // Turned pieces, spikes, joint sockets and irregular ellipsoid shells.
    // Revolve uses welded vertices around a ring for continuous highlights.
    void Circle(Vector3 centre,Vector3 u,Vector3 v,Color32 c,int sides)
    {
        for(int i=0;i<sides;i++)
        {
            float a=i*(2*PI/sides);
            V(centre+u*Cos(a)+v*Sin(a),c);
        }
    }
    void Join(int start,int n)
    {
        for(int i=0;i<n;i++)
        {
            int a=start+i,b=start+(i+1)%n;
            Span(a,b,b+n,a+n);
        }
    }
    void End(int start,int n,bool reverse)
    {
        for(int i=1;i<n-1;i++)
        {
            if(reverse) Tri(start,start+i+1,start+i);
            else Tri(start,start+i,start+i+1);
        }
    }

    void Pipe(Vector3 a,Vector3 b,float r,float end,Color32 paint,int n=8)
    {
        var axis=b-a;
        var q=Quaternion.LookRotation(axis,Abs(axis.normalized.y)>.94f?Vector3.forward:Vector3.up);
        var u=q*Vector3.right;
        var v=q*Vector3.up;
        int k=coords.Count;
        end=Max(.001f,end);
        Circle(a,u*r,v*r,paint,n);
        Circle(b,u*end,v*end,paint,n);
        Join(k,n);
        // Keep the rim flat. Tiny tips do not need a second face.
        if(r>.012f)
        {
            k=coords.Count;
            Circle(a,u*r,v*r,paint,n);
            End(k,n,true);
        }
        if(end>.012f)
        {
            k=coords.Count;
            Circle(b,u*end,v*end,paint,n);
            End(k,n,false);
        }
    }
    void Pearl(Vector3 centre,float x,float y,float z,Color32 paint,
        float pitch=0,float yaw=0,float roll=0,float taper=0,int n=10)
    {
        var q=R(pitch,yaw,roll);
        var u=q*Vector3.right*x;
        var v=q*Vector3.up*y;
        var axis=q*Vector3.forward*z;
        int rings=n>=12?8:n>=9?6:4, k=coords.Count;
        for(int i=0;i<rings;i++)
        {
            float a=(i/(rings-1f)-.5f)*3.015f;
            float extent=Sin(a);
            float r=Cos(a)*(1-taper*extent);
            Circle(centre+axis*extent,u*r,v*r,paint,n);
            if(i!=0) Join(k+(i-1)*n,n);
        }
        End(k,n,true);
        End(k+(rings-1)*n,n,false);
    }

    void Spike(Vector3 root,Vector3 curve,Vector3 tip,float r,Color32 body,Color32 edge)
    {
        Pipe(root,curve,r,.64f*r,body);
        Pipe(Vector3.Lerp(root,curve,.925f),tip,.665f*r,0,edge);
    }
    // Prestressed armour rivets. Two contrasting rims surround an embedded lens.
    void Socket(Vector3 origin,Vector3 axis,float r,Color32 paint,Color32 glow,int sides=12)
    {
        var d=axis.normalized*r;
        Pipe(origin-d*.32f,origin,r,r,paint,sides);
        Pipe(origin,origin+.084f*d,.85f*r,.74f*r,Void,sides);
        Pipe(origin+.08f*d,origin+.12f*d,.57f*r,.56f*r,glow,sides);
    }

    public Mesh Create(int kind,int bones)
    {
        switch(kind)
        {
            case 0: Scorpion();break;
            case 1: Probe();break;
            case 2: Miner();break;
            case 4: Riftmaw();break;
            default: Queen();break;
        }
        var mesh=new Mesh{name=kind==0?"Vitreous scorpion":kind==1?"Lost prospector":kind==2?"Excavation crawler":kind==4?"Khepri Riftmaw":"Rift queen"};
        if(coords.Count>65534) mesh.indexFormat=IndexFormat.UInt32;
        var poses=new Matrix4x4[bones];
        for(int i=0;i<bones;i++) poses[i]=Matrix4x4.identity;
        mesh.SetVertices(coords);
        mesh.SetColors(tints);
        mesh.SetUVs(0,coords);
        mesh.SetTriangles(faces,0);
        mesh.bindposes=poses;
        mesh.boneWeights=weights.ToArray();
        mesh.RecalculateNormals();
        // Keep this shared source readable for the single fall-pose bake.
        mesh.UploadMeshData(false);
        return mesh;
    }

    void Scorpion()
    {
        bone=0;
        Pearl(P(0,.01f,-.044f),.294f,.224f,.57f,Tar);
        for(int i=0;i<5;i++)
        {
            float z=.207f-i*.145f;
            float f=1-.065f*i;
            Pearl(P(0,.079f-i*.006f,z),.369f*f,.203f*f,.196f,Tar,18,0,0,.1f);
            Pearl(P(0,.113f-i*.006f,z-.011f),.353f*f,.19f*f,.181f,i==0?Scale:Jade,19,0,0,.19f);
            Plate(P(0,.296f-.018f*i,z-.061f),.047f,.023f,.073f,Acid,21,0,0,.48f);
            for(int s=-1;s<=1;s+=2)
            {
                Pipe(P(.204f*s*f,.209f*f,z-.056f),P(.365f*s*f,.325f*f,z-.195f),.049f,.002f,Bone,6);
                Pearl(P(.334f*s*f,.102f-.007f*i,z+.019f),.025f,.043f,.058f,Acid,0,16*s,0,0,7);
            }
        }
        Pearl(P(0,.007f,.38f),.289f,.195f,.225f,Tar,9,0,0,.23f);
        Pearl(P(0,.11f,.344f),.301f,.168f,.217f,Jade,8,0,0,.19f);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=0;
            for(int i=0;i<3;i++)
            {
                float x=(.069f+.072f*i)*s;
                float z=.591f-.026f*i-.009f*i*i;
                Pearl(P(x,.052f+.027f*i,z),.049f,.04f,.036f,Void,0,21*s,18*s,0,7);
                Pearl(P(x,.052f+.027f*i,z+.016f),.039f,.026f,.036f,Acid,0,21*s,18*s,0,7);
            }
            Plate(P(s*.148f,.139f,.538f),.224f,.071f,.105f,Scale,11,25*s,17*s,.76f);
            Spike(P(s*.125f,-.037f,.5f),P(s*.141f,-.113f,.635f),P(s*.052f,-.232f,.608f),.061f,Tar,Bone);
            Pipe(P(s*.067f,-.054f,.51f),P(s*.05f,-.174f,.576f),.029f,.002f,Bone,6);
            bone=1+side;
            Pipe(O,P(.26f*s,-.056f,.172f),.078f,.105f,Tar);
            Pearl(P(.275f*s,-.052f,.256f),.135f,.14f,.22f,Jade,0,19*s);
            Plate(P(.301f*s,.078f,.253f),.096f,.041f,.204f,Scale,5,16*s,0,.6f);
            Spike(P(.371f*s,-.027f,.314f),P(.439f*s,.027f,.503f),P(.281f*s,.067f,.689f),.098f,Tar,Bone);
            Spike(P(.238f*s,-.086f,.341f),P(.168f*s,-.097f,.47f),P(.214f*s,-.011f,.589f),.071f,Jade,Acid);
            for(int j=0;j<3;j++)
            {
                bone=3+side*6+j*2;
                Plate(P(0,0,.45f),.129f,.121f,1.08f,Tar,0,0,0,.8f);
                Plate(P(0,.025f,.52f),.138f,.105f,.72f,Jade,0,0,0,.8f);
                Plate(P(0,.073f,.67f),.021f,.017f,.27f,Acid);
                bone++;
                Plate(P(0,0,.42f),.149f,.153f,1.09f,Tar,0,0,0,.085f);
                Plate(P(0,.012f,.156f),.172f,.155f,.51f,Jade,0,0,0,.6f);
                Plate(P(0,.047f,.014f),.153f,.131f,.19f,Scale);
                Pipe(P(0,.007f,.658f),P(0,0,1.02f),.046f,.002f,Bone,6);
            }
        }
        for(int i=0;i<7;i++)
        {
            bone=15+i;
            float r=.129f-.0068f*i;
            Pipe(O,P(0,0,.209f),r*.78f,r*.87f,Tar);
            Pearl(P(0,0,.108f),r,r,.133f,Jade,0,0,0,-.17f);
            Pipe(P(0,0,.097f),P(0,0,.118f),r*1.04f,r*1.05f,i%2==0?Acid:Scale);
            Pipe(P(0,.74f*r,.144f),P(0,r*1.71f,.018f),r*.36f,0,Tar,6);
        }
        bone=22;
        Pearl(P(0,0,.058f),.125f,.121f,.167f,Tar);
        Pearl(P(0,.01f,.11f),.12f,.119f,.154f,Acid);
        for(int s=-1;s<=1;s+=2)
            Plate(P(s*.098f,.017f,.133f),.057f,.079f,.253f,Jade,0,-9*s,0,.23f);
        Spike(P(0,0,.186f),P(0,-.022f,.289f),P(0,-.166f,.38f),.073f,Tar,Acid);
    }

    // Swept, tapered shell ridge. The centreline is a quadratic Bezier;
    // a stable side vector keeps the cross section from flipping at the hook.
    void Horn(Vector3 a,Vector3 control,Vector3 b,float root,Color32 shell,Color32 tip)
    {
        const int n=7;
        var normal=Vector3.Cross(control-a,b-control);
        if(normal.sqrMagnitude<.0000001f) normal=Vector3.Cross(b-a,Vector3.up);
        normal.Normalize();
        int start=coords.Count;
        for(int i=0;i<5;i++)
        {
            float t=i*.25f;
            Vector3 p=Vector3.Lerp(Vector3.Lerp(a,control,t),Vector3.Lerp(control,b,t),t);
            var axis=Vector3.Lerp(control-a,b-control,t).normalized;
            float radius=root*(1-.985f*t*t);
            Circle(p,normal*(radius*.71f),Vector3.Cross(axis,normal)*radius,
                Color32.Lerp(shell,tip,t*t),n);
            if(i>0) Join(start+(i-1)*n,n);
        }
        End(start,n,true);
    }

    // Overlapping growth ridges. Raised enamel and recessed dark seams are
    // built into the shell once and travel with it, even in the fall pose.
    void Carapace(Vector3 centre,float x,float y,float z,Color32 paint,
        float pitch=0,float yaw=0,float roll=0,float taper=0,int n=10)
    {
        var q=R(pitch,yaw,roll);
        var u=q*Vector3.right*x;
        var v=q*Vector3.up*y;
        var axis=q*Vector3.forward*z;
        int k=coords.Count;
        var enamel=new Color32(159,136,149,134);
        for(int i=0;i<11;i++)
        {
            float t=Sin((i*.1f-.5f)*3.015f);
            bool lip=i==2 || i==5 || i==8;
            bool seam=i==1 || i==4 || i==7;
            float r=Sqrt(Max(0,1-t*t))*(1-t*taper)*(lip?1.048f:seam?.904f:1);
            var c=lip?Color32.Lerp(paint,enamel,.39f):seam?Color32.Lerp(paint,Void,.64f):paint;
            Circle(centre+axis*t,u*r,v*r,c,n);
            if(i!=0) Join(k+(i-1)*n,n);
        }
        End(k,n,true);
        End(k+10*n,n,false);
    }

    void Riftmaw()
    {
        var shell=new Color32(28,21,49,134);
        var edge=new Color32(128,49,63,134);
        var crest=new Color32(61,38,77,134);
        var flesh=new Color32(111,19,32,134);
        var cheek=new Color32(179,43,31,134);
        var lumen=new Color32(10,183,154,255);
        var tooth=new Color32(255,244,199,134);
        var eye=new Color32(255,139,24,255);
        var throat=new Color32(55,244,168,255);
        bone=0;
        Pearl(P(0,-.076f,-.046f),.339f,.244f,.398f,flesh,3,0,0,.12f,12);
        Pearl(P(0,.044f,-.052f),.386f,.289f,.402f,Carbon,-7,0,0,.04f,12);
        for(int i=0;i<3;i++)
        {
            float z=.084f-i*.136f;
            Carapace(P(0,.118f,z),.394f-.029f*i,.232f-.014f*i,.195f,
                i==0?crest:shell,23,0,0,.19f);
            Horn(P(0,.278f,z),P(0,.441f,z-.068f),P(0,.426f,z-.246f),.069f,edge,tooth);
            for(int s=-1;s<=1;s+=2)
            {
                Pearl(P(.243f*s,-.173f,z),.086f,.11f,.065f,edge,-26,0,s*21,0,7);
                // Paired branchial vents set into dark, backward-raked slits.
                float rib=.371f-.022f*i;
                Pearl(P(rib*s,.093f,z),.050f,.142f,.061f,Void,26,0,s*10,0,7);
                Pearl(P((rib+.033f)*s,.095f,z),.024f,.112f,.025f,lumen,26,0,s*10,0,7);
            }
        }
        // Broad upper jaw, fleshy recessed palate and independently hinged chin.
        bone=1;
        Pearl(P(0,.048f,.121f),.349f,.234f,.325f,Carbon,5,0,0,.15f,12);
        Carapace(P(0,.118f,.077f),.382f,.225f,.361f,crest,13,0,0,.19f,12);
        Pearl(P(0,-.073f,.247f),.265f,.091f,.225f,flesh,4);
        Pearl(P(0,-.178f,.158f),.206f,.125f,.111f,Void,0);
        Pearl(P(0,-.211f,.233f),.101f,.065f,.050f,lumen,12,0,0,0,8);
        Pearl(P(0,-.227f,.262f),.047f,.042f,.032f,throat,12,0,0,0,7);
        Horn(P(0,.233f,.296f),P(0,.421f,.075f),P(0,.335f,-.248f),.079f,edge,lumen);
        bone=2;
        Pearl(P(0,-.056f,.179f),.242f,.098f,.257f,shell,-6,0,0,.1f);
        Pearl(P(0,.019f,.207f),.199f,.067f,.215f,flesh,-6);
        Pearl(P(0,.043f,.213f),.079f,.059f,.187f,cheek,-6);
        Pearl(P(0,.098f,.187f),.025f,.022f,.114f,lumen,-6,0,0,.4f,7);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            bone=1;
            Horn(P(.24f*s,.172f,.156f),P(.513f*s,.414f,.014f),P(.392f*s,.449f,-.278f),.102f,shell,tooth);
            Horn(P(.062f*s,.132f,.403f),P(.271f*s,.276f,.322f),P(.481f*s,.208f,-.04f),.063f,edge,crest);
            Pearl(P(.172f*s,.099f,.334f),.149f,.104f,.072f,Void,0,37*s,21*s);
            Pearl(P(.181f*s,.105f,.365f),.119f,.058f,.067f,eye,0,37*s,26*s,0,9);
            Pearl(P(.218f*s,.106f,.419f),.026f,.056f,.015f,Void,0,37*s,11*s,0,7);
            Pearl(P(.31f*s,.062f,.21f),.043f,.035f,.055f,eye,0,31*s,0,0,7);
            for(int j=0;j<3;j++)
            {
                float x=(.092f+.041f*j)*s;
                Pipe(P(x,-.141f,.226f-.025f*j),P(x*.84f,-.237f,.212f-.025f*j),.014f,.008f,lumen,5);
            }
            for(int i=0;i<4;i++)
            {
                float x=(.036f+i*.054f)*s,z=.425f-.009f*i*i;
                float length=i==2?.225f:i==0?.113f:i==1?.142f:.165f;
                bone=1;
                Horn(P(x,-.086f,z+.008f),P(x*1.14f,-.138f-.43f*length,z+.098f),
                    P(x*.87f,-.096f-length,z+.015f),i==2?.056f:.035f,Bone,tooth);
                bone=2;
                Pipe(P(x,-.016f,z-.035f),P(x*.94f,i==3?.126f:.081f+.008f*i,z+.008f),.031f,0,tooth,6);
            }
            bone=17+side;
            Pearl(P(.043f*s,0,.117f),.088f,.101f,.154f,shell,3,18*s);
            Horn(P(.079f*s,0,.182f),P(.123f*s,-.038f,.387f),P(-.111f*s,.023f,.423f),.071f,edge,tooth);
            // Muscular forearms and enamel-edged sickles.
            bone=11+side*2;
            Pipe(O,P(.249f*s,.041f,.392f),.112f,.075f,flesh);
            Carapace(P(.121f*s,.065f,.176f),.133f,.139f,.277f,crest,-8,32*s,0,-.14f);
            Horn(P(.161f*s,.136f,.147f),P(.26f*s,.238f,.159f),P(.314f*s,.26f,.057f),.066f,edge,Bone);
            bone++;
            Carapace(P(.059f*s,.034f,.132f),.136f,.15f,.233f,shell,-11,19*s);
            Horn(P(.079f*s,.065f,.189f),P(.165f*s,.173f,.54f),P(-.215f*s,-.089f,.715f),.125f,edge,tooth);
            Horn(P(.052f*s,.002f,.191f),P(.091f*s,.054f,.444f),P(-.128f*s,-.101f,.566f),.055f,Wine,Bone);
            Pearl(P(.135f*s,.089f,.208f),.032f,.053f,.158f,lumen,-9,16*s,0,.29f,7);
            for(int j=0;j<2;j++)
            {
                bone=3+side*4+j*2;
                Pipe(O,P(0,0,.97f),.085f,.059f,flesh,7);
                Carapace(P(0,.041f,.546f),.113f,.089f,.449f,shell,0,0,0,-.18f,8);
                Horn(P(0,.08f,.741f),P(0,.166f,.844f),P(0,.239f,.674f),.057f,crest,tooth);
                bone++;
                Pearl(P(0,0,.088f),.122f,.12f,.181f,crest,0,0,0,.28f,8);
                Horn(O,P(.031f*s,-.142f,.377f),P(0,0,1.016f),.11f,Carbon,Bone);
                Pearl(P(0,.107f,.109f),.047f,.036f,.077f,lumen,0,0,0,0,6);
            }
        }
        bone=15;
        Pearl(P(0,-.046f,-.219f),.288f,.203f,.339f,flesh,3,0,0,-.31f);
        for(int i=0;i<3;i++)
        {
            float r=.319f-.039f*i,z=-.072f-.144f*i;
            Pearl(P(0,.036f,z),r,r*.75f,.171f,i==0?shell:crest,19,0,0,-.11f);
            for(int s=-1;s<=1;s+=2)
            {
                Pearl(P(.74f*r*s,.14f,z),.061f,.05f,.094f,lumen,17,0,-s*39,.03f,7);
                Horn(P(.78f*r*s,.079f,z),P(r*1.22f*s,.198f,z-.093f),
                    P(r*1.27f*s,.17f,z-.235f),.061f,edge,Bone);
            }
        }
        bone=16;
        Pearl(P(0,0,-.096f),.174f,.132f,.247f,Carbon,8,0,0,-.28f);
        for(int s=-1;s<=1;s+=2)
            Horn(P(.084f*s,0,-.06f),P(.264f*s,.086f,-.243f),P(.128f*s,.222f,-.434f),.076f,crest,lumen);
    }

    void Probe()
    {
        bone=0;
        Pearl(O,.364f,.365f,.399f,Void,0,0,0,-.1f,16);
        Pipe(P(0,0,-.37f),P(0,0,-.164f),.285f,.365f,Steel,16);
        Socket(P(0,0,-.382f),Vector3.back,.249f,Pale,Beam);
        Pearl(P(0,.279f,-.12f),.267f,.152f,.356f,Pale,-9,0,0,.19f);
        Plate(P(0,.413f,-.09f),.168f,.049f,.21f,Brass,-11);
        Plate(P(0,-.322f,.052f),.272f,.168f,.405f,Pale,-11,0,0,.74f);
        for(int s=-1;s<=1;s+=2)
        {
            Plate(P(.322f*s,.018f,-.075f),.128f,.24f,.472f,Pale,0,4*s,0,.76f);
            Pipe(P(s*.277f,.138f,-.243f),P(s*.402f,.541f,-.464f),.024f,.013f,Steel);
            Pipe(P(s*.401f,.535f,-.46f),P(s*.41f,.572f,-.481f),.02f,.017f,Beam);
            for(int j=0;j<4;j++)
                Plate(P(.379f*s,.012f,-.18f+j*.059f),.018f,.159f,.03f,Void,19);
        }
        bone=1;
        Socket(P(0,0,.141f),Vector3.forward,.311f,Aluminium,Void,20);
        Pipe(P(0,0,.168f),P(0,0,.184f),.237f,.212f,Beam,20);
        Pipe(P(0,0,.184f),P(0,0,.199f),.18f,.155f,Rubber,20);
        Pearl(P(0,0,.19f),.133f,.133f,.099f,Beam,0,0,0,0,14);
        Pearl(P(0,0,.237f),.054f,.104f,.069f,Flare,0,0,0,0,12);
        Pearl(P(.067f,.092f,.254f),.026f,.026f,.022f,Pale,0,0,0,0,7);
        bone=2;
        for(int i=0;i<20;i++)
        {
            float a=i*18f;
            var u=R(0,0,a)*Vector3.up;
            Plate(u*.406f+P(0,0,.208f),.134f,.051f,.096f,i%5==0?Flame:Steel,0,0,a);
            Plate(u*.404f+P(0,0,.258f),.081f,.024f,.015f,i%5==0?Flare:Beam,0,0,a);
        }
        for(int i=0;i<4;i++)
        {
            bone=3+i;
            Plate(P(0,.131f,-.031f),.112f,.309f,.159f,Void,-14);
            Plate(P(0,.201f,-.021f),.077f,.114f,.172f,Beam,-14);
            Pearl(P(0,.339f,-.051f),.236f,.138f,.35f,Steel,-2,0,0,-.17f);
            Plate(P(0,.415f,-.081f),.367f,.173f,.636f,Pale,1,0,0,1.15f);
            Plate(P(0,.416f,-.159f),.394f,.179f,.073f,Flame);
            Plate(P(0,.459f,.135f),.188f,.105f,.185f,Aluminium,13,0,0,.84f);
            Plate(P(0,.392f,.248f),.284f,.058f,.044f,Void);
            Plate(P(0,.392f,.272f),.191f,.021f,.015f,Beam);
            Socket(P(0,.333f,-.376f),Vector3.back,.144f,Steel,Beam);
            for(int j=-1;j<2;j++)
                Plate(P(j*.058f,.505f,-.009f),.033f,.013f,.114f,Void,1);
        }
    }

    void Miner()
    {
        bone=0;
        Plate(P(0,.01f,-.076f),1.205f,.952f,1.18f,Rubber,4,0,0,.91f);
        Plate(P(0,-.214f,-.062f),1.233f,.361f,1.143f,Brass,-5);
        Plate(P(0,.208f,-.136f),1.051f,.659f,.987f,Orange,4);
        Plate(P(0,.46f,-.192f),.604f,.25f,.903f,Steel,4);
        for(int i=0;i<6;i++)
            Plate(P(0,.591f-i*.007f,-.436f+i*.096f),.421f,.035f,.058f,Void,4);
        Plate(P(0,.071f,-.662f),.697f,.535f,.093f,Steel);
        for(int j=0;j<5;j++)
            Plate(P(0,-.113f+.087f*j,-.723f),.583f,.048f,.061f,j==3?Ice:Void);
        Socket(P(0,.063f,.419f),Vector3.forward,.469f,Steel,Void,20);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            Plate(P(.472f*s,.255f,.047f),.386f,.507f,.758f,Orange,21,17*s,-13*s,.76f);
            Plate(P(.469f*s,.319f,.39f),.194f,.159f,.114f,Void,15,12*s);
            Plate(P(.47f*s,.324f,.443f),.133f,.067f,.046f,Ice,15,12*s);
            Socket(P(.634f*s,-.142f,-.301f),P(s,0,0),.193f,Steel,Orange);
            Pipe(P(.363f*s,.309f,-.444f),P(.429f*s,.939f,-.603f),.14f,.12f,Steel);
            Pipe(P(.414f*s,.794f,-.569f),P(.421f*s,.859f,-.587f),.135f,.132f,Aluminium);
            Pipe(P(.431f*s,.934f,-.603f),P(.439f*s,.972f,-.614f),.129f,.11f,Void);
            for(int j=0;j<3;j++)
                Plate(P((.312f+j*.106f)*s,-.306f,.516f),.052f,.156f,.04f,Void,0,0,24);
        }
        bone=1;
        Socket(P(0,0,.084f),Vector3.forward,.284f,Orange,Ice);
        Pipe(P(0,0,.119f),P(0,0,.143f),.052f,.049f,Flare,12);
        for(int j=0;j<12;j++)
        {
            float a=30*j;
            var u=R(0,0,a)*Vector3.up;
            Plate(u*.349f+P(0,0,.047f),.144f,.137f,.137f,j%3==0?Aluminium:Steel,0,0,a+22);
            Plate(u*.339f+P(0,0,.119f),.037f,.077f,.018f,j%3==0?Ice:Void,0,0,a+22);
        }
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            for(int j=0;j<2;j++)
            {
                bone=2+side*6+j*3;
                Plate(P(0,0,.473f),.241f,.244f,1.11f,Steel);
                Plate(P(0,.061f,.532f),.266f,.208f,.69f,Brass);
                Plate(P(0,.171f,.416f),.156f,.024f,.259f,Rubber);
                bone++;
                Plate(P(0,0,.461f),.233f,.267f,1.04f,Rubber,0,0,0,.71f);
                Plate(P(0,.066f,.302f),.361f,.295f,.723f,Orange,0,0,0,.73f);
                Plate(P(0,.148f,.061f),.372f,.196f,.258f,Steel);
                Plate(P(0,.241f,.064f),.208f,.046f,.151f,Aluminium);
                for(int k=-1;k<=1;k+=2)
                    Pipe(P(.105f*k,.082f,.536f),P(.09f*k,.049f,.921f),.038f,.032f,Aluminium);
                bone++;
                Plate(O,.327f,.212f,.41f,Steel);
                Plate(P(0,.011f,.227f),.315f,.196f,.13f,Brass,8);
                for(int k=-1;k<=1;k++)
                    Plate(P(.095f*k,-.045f,.277f),.073f,.091f,.213f,Aluminium,6,0,0,.79f);
            }
            bone=14+side*2;
            Plate(P(.146f*s,.04f,.254f),.337f,.349f,.741f,Rubber,-7,34*s);
            Plate(P(.219f*s,.141f,.289f),.351f,.266f,.55f,Orange,-6,32*s);
            Pipe(P(.411f*s,.046f,.079f),P(.482f*s,.071f,.526f),.061f,.061f,Aluminium);
            Plate(P(.382f*s,.078f,.698f),.479f,.499f,.533f,Brass);
            Plate(P(.382f*s,.196f,.728f),.527f,.344f,.562f,Orange,4);
            Plate(P(.382f*s,.121f,1.005f),.379f,.133f,.046f,Void);
            for(int j=-1;j<2;j++)
                Plate(P((.382f+.112f*j)*s,.121f,1.032f),.059f,.129f,.021f,Orange,0,0,23);
            Plate(P(.382f*s,.307f,.704f),.297f,.191f,.289f,Steel);
            Plate(P(.382f*s,.399f,.701f),.171f,.023f,.191f,Ice);
            bone++;
            Pipe(O,P(0,-.189f,0),.209f,.191f,Steel,12);
            Pipe(P(0,-.11f,0),P(0,-.169f,0),.202f,.195f,Ice,12);
            Pipe(P(0,-.178f,0),P(0,-.867f,0),.226f,.017f,Steel,12);
            for(int i=0;i<18;i++)
            {
                float a=i*53;
                float r=.231f-.011f*i;
                var u=R(0,a,0)*Vector3.forward;
                Plate(u*r+P(0,-.199f-i*.034f,0),.213f-i*.008f,.084f,.078f,i%4==0?Brass:Aluminium,
                    12,a,12);
            }
        }
    }
}
}
