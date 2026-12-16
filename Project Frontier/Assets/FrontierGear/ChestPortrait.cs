using UnityEngine;
using UnityEngine.UI;

// UV outlines in the original 1200 x 630 reference, ordered by Grade.
// The six views share one texture. No additional reward or random roll is created.
public sealed class ChestPortrait : RawImage
{
    static readonly Vector2[][] Profiles = {
        new Vector2[]{new(10,344),new(22,333),new(23,325),new(49,313),new(92,277),new(91,267),new(105,258),new(142,256),new(148,264),new(166,252),new(304,242),new(327,272),new(348,406),new(349,485),new(332,501),new(104,548),new(86,540),new(29,383),new(13,373)},
        new Vector2[]{new(349,280),new(359,237),new(444,228),new(458,231),new(517,223),new(572,272),new(579,438),new(565,451),new(400,486),new(381,479),new(353,327)},
        new Vector2[]{new(555,242),new(555,230),new(566,217),new(687,207),new(755,236),new(773,249),new(775,270),new(759,402),new(616,438),new(602,430),new(579,394),new(577,268)},
        new Vector2[]{new(721,218),new(729,204),new(828,193),new(930,219),new(938,237),new(910,368),new(798,399),new(769,380),new(779,249),new(755,232)},
        new Vector2[]{new(861,198),new(902,187),new(953,182),new(1059,204),new(1070,220),new(1033,342),new(938,368),new(915,361),new(941,232),new(933,217)},
        new Vector2[]{new(982,185),new(1023,176),new(1080,176),new(1173,194),new(1181,206),new(1140,318),new(1052,341),new(1039,336),new(1074,218),new(1062,201)}
    };

    static Texture2D atlas;
    int index;


    public void Show(Grade grade)
    {
        if (!atlas) atlas = Resources.Load<Texture2D>("FrontierChests");
        texture = atlas;
        index = Mathf.Clamp((int)grade, 0, Profiles.Length-1);
        raycastTarget = false;
        SetAllDirty();
    }

    protected override void OnPopulateMesh(VertexHelper vh)
    {
        vh.Clear();
        DrawClosed(vh);
        if(open<=0) return;
        vertices.Clear();
        vh.GetUIVertexStream(vertices);
        vh.Clear();
        for(int i=0;i<vertices.Count;i+=3)
        {
            Clip(vh,i,false);
            Clip(vh,i,true);
        }
    }

    float open;
    readonly System.Collections.Generic.List<UIVertex> vertices=new();
    public void Open(float progress)
    {
        open=Mathf.Clamp01(progress);
        SetVerticesDirty();
    }

    float Seam(Vector3 v)
    {
        var rect=rectTransform.rect;
        float unit=Mathf.Min(rect.width/220,rect.height/194);
        if(index>=3) return v.y-unit*36-Mathf.Max(-.46f*(v.x+41*unit),.153f*(v.x+41*unit));
        float h=Mathf.Min(rect.height,rect.width*(index==0?.903f:index==1?1.144f:1.05f));
        return v.y-h*(index==0?.105f:index==1?.132f:.12f)-v.x*.13f;
    }

    // Clip each textured triangle on the lid seam and lift only the upper half.
    void Clip(VertexHelper vh,int start,bool lid)
    {
        int first=vh.currentVertCount;
        void Emit(UIVertex v)
        {
            if(lid)
            {
                v.position.y+=open*(rectTransform.rect.height*.28f-.085f*v.position.x);
                v.position.x-=open*rectTransform.rect.width*.035f;
            }
            vh.AddVert(v);
        }
        var a=vertices[start+2];
        for(int j=0;j<3;j++)
        {
            var b=vertices[start+j];
            float da=Seam(a.position),db=Seam(b.position);
            if((da>=0)!=(db>=0))
            {
                float f=da/(da-db);
                var edge=a;
                edge.position=Vector3.Lerp(a.position,b.position,f);
                edge.uv0=Vector4.Lerp(a.uv0,b.uv0,f);
                Emit(edge);
            }
            if((db>=0)==lid) Emit(b);
            a=b;
        }
        for(int k=first+2;k<vh.currentVertCount;k++) vh.AddTriangle(first,k-1,k);
    }

    void DrawClosed(VertexHelper vh)
    {
        if (!atlas) return;
        if(index>=3) { DrawAngled(vh); return; }
        var points = Profiles[index];
        Vector2 min=points[0], max=points[0];
        foreach(var p in points) { min=Vector2.Min(min,p); max=Vector2.Max(max,p); }
        var rect = rectTransform.rect;
        float scale = Mathf.Min(rect.width/(max.x-min.x),rect.height/(max.y-min.y));
        var center = (max+min)*.5f;
        void Vertex(Vector2 p)
        {
            var xy = rect.center + Vector2.Scale(p-center,new Vector2(scale,-scale));
            vh.AddVert(xy,color,new Vector2(p.x/1200f,1-p.y/630f));
        }
        Vertex(center);
        foreach(var p in points) Vertex(p);
        for(int i=0;i<points.Length;i++) vh.AddTriangle(0,i+1,(i+1)%points.Length+1);
    }
    // The last three boxes overlap. Draw their own top and front with a shaded
    // side panel sampled from the unobstructed section of the blue case.
    void DrawAngled(VertexHelper vh)
    {
        Rect rect=rectTransform.rect;
        float unit=Mathf.Min(rect.width/220,rect.height/194);
        void Panel(Vector2[] shape,Vector2[] uv,Color tint)
        {
            int offset=vh.currentVertCount;
            for(int i=0;i<shape.Length;i++)
            {
                Vector2 v=shape[i];
                Vector2 xy=rect.center+unit*new Vector2(v.x-110,97-v.y);
                vh.AddVert(xy,tint*color,new Vector2(uv[i].x/1200f,1-uv[i].y/630f));
            }
            for(int j=1;j<shape.Length-1;j++) vh.AddTriangle(offset,offset+j,offset+j+1);
        }
        var lid=Profiles[index];
        Vector2 a=lid[0], b=lid[1], c=lid[2], d=lid[3], e=lid[4], f=lid[5], g=lid[6];
        Vector2 corner=index==3?new(800,268):index==4?new(949,246):new(1082,232);
        Vector2 upper=index==3?new(797,238):index==4?new(957,220):new(1090,206);
        var side=index==3 ? new Color(.56f,1,.77f):index==4?new Color(.85f,.74f,.57f):new Color(1,.44f,.24f);
        Panel(new Vector2[]{new(5,22),new(69,51),new(57,193),new(4,162)},
            new Vector2[]{new(581,275),new(607,291),new(607,426),new(584,398)},side);
        Panel(new Vector2[]{new(4,13),new(75,38),new(69,61),new(2,31)},
            new Vector2[]{new(557,228),new(607,259),new(606,289),new(556,243)},side);
        Panel(new Vector2[]{new(4,13),new(21,8),new(124,1),new(215,20),new(75,38)},
            new Vector2[]{a,b,c,d,upper},Color.white);
        Panel(new Vector2[]{new(75,38),new(215,20),new(219,38),new(69,61)},
            new Vector2[]{upper,d,e,corner},Color.white);
        Panel(new Vector2[]{new(69,61),new(219,38),new(194,164),new(57,193)},
            new Vector2[]{corner,e,f,g},Color.white);
    }
}