using UnityEngine;
using UnityEditor;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;
using System;
using Object = UnityEngine.Object;

// Build game meshes from profile sections. Depth and the hidden side are artistic estimates.
public static class ForgeBuilder
{
    const string Root="Assets/FrontierGear/";
    static Texture2D[] atlases;
    static Material[] mats;
    static readonly CultureInfo Inv=CultureInfo.InvariantCulture;

    static Mesh Build(GearDefinition def,int source,int x,int y,int right,int bottom)
    {
        Texture2D tex=atlases[source];
        int w=right-x,h=bottom-y;
        int stride=Mathf.Max(1,Mathf.RoundToInt(w/78f));
        float unit=def.IsWeapon ? .0051f : (def.category==GearKind.Module ? .24f : Mathf.Clamp(w*.005f,.06f,1.8f))/Mathf.Max(w,h);
        List<Vector3> pos=new();
        List<Vector2> uv=new();
        List<int> tri=new();
        bool Sample(int u,int v)
        {
            if (v>=h) return false;
            var c=tex.GetPixel(x+u,tex.height-y-v-1);
            float threshold=source==1 ? .235f : .125f+.074f*(y+v)/tex.height;
            return Mathf.Max(c.r,c.g,c.b)>threshold || Mathf.Abs(c.r-c.b)>.09f;
        }
        // Reject disconnected JPEG noise and parts of neighbouring thumbnails.
        var mask=new bool[w*h];
        var keep=new bool[w*h];
        for(int i=0;i<mask.Length;i++)mask[i]=Sample(i%w,i/w);
        var largest=new List<int>();
        for(int i=0;i<mask.Length;i++)
        {
            if(!mask[i])continue;
            var region=new List<int>{i};
            mask[i]=false;
            for(int j=0;j<region.Count;j++)
            {
                int px=region[j]%w,py=region[j]/w;
                for(int yy=Math.Max(0,py-2);yy<=Math.Min(h-1,py+2);yy++)
                for(int xx=Math.Max(0,px-2);xx<=Math.Min(w-1,px+2);xx++)
                {
                    int q=yy*w+xx;
                    if(!mask[q])continue;
                    mask[q]=false;
                    region.Add(q);
                }
            }
            if(region.Count>largest.Count)largest=region;
        }
        foreach(int i in largest)keep[i]=true;
        bool Solid(int u,int v) => keep[v*w+u];
        void Cap(int start,bool forward)
        {
            for(int i=1;i<7;i++)
            {
                tri.Add(start);tri.Add(start+i+(forward?0:1));tri.Add(start+i+(forward?1:0));
            }
        }
        int Ring(float u,int top,int end,int sample)
        {
            int k=pos.Count;
            float radius=(end-top+1)*.5f;
            float thick=Mathf.Min(radius*.88f+1,def.IsWeapon? (def.category==GearKind.Heavy?20:13):w*.185f);
            float bevel=Mathf.Min(radius*.55f,thick*.48f);
            void Point(float a,float b)
            {
                pos.Add(new Vector3(a,h*.5f-b,u-w*.5f)*unit);
                uv.Add(new Vector2((x+sample+.5f)/tex.width,1-(y+Mathf.Clamp(b,top+.5f,end+.5f))/tex.height));
            }
            float low=end+1;
            Point(thick,low-bevel); Point(thick,top+bevel);
            Point(thick-bevel,top);Point(-thick+bevel,top);
            Point(-thick,top+bevel);Point(-thick,low-bevel);
            Point(-thick+bevel,low);Point(thick-bevel,low);
            return k;
        }
        void Join(int a,int b)
        {
            for(int i=0;i<8;i++){
                int j=(i+1)%8;
                tri.Add(a+i);tri.Add(a+j);tri.Add(b+j);
                tri.Add(a+i);tri.Add(b+j);tri.Add(b+i);
            }
        }
        List<(int top,int end,int ring)> last=new();
        for(int u=0;u<w;u+=stride)
        {
            int sample=Math.Min(w-1,u+stride/2);
            List<(int top,int end,int ring)> next=new();
            for(int v=0;v<h;v++)
            {
                if(!Solid(sample,v))continue;
                int top=v;
                while(v+1<h && Solid(sample,v+1))v++;
                if(v==top && h>25) continue;
                int index=last.FindIndex(q=>q.end>=top && q.top<=v);
                int start;
                if(index>=0){start=last[index].ring;last.RemoveAt(index);}
                else {start=Ring(u,top,v,sample);Cap(start,false);}
                int stop=Ring(Math.Min(w,u+stride),top,v,sample);
                Join(start,stop); next.Add((top,v,stop));
            }
            foreach(var q in last) Cap(q.ring,true);
            last=next;
        }
        foreach(var q in last) Cap(q.ring,true);
        if(pos.Count==0) throw new Exception("No visible section "+def.id);
        var mesh=new Mesh{name=def.id};
        mesh.SetVertices(pos);mesh.SetUVs(0,uv);mesh.SetTriangles(tri,0);
        mesh.RecalculateNormals();mesh.RecalculateBounds();
        return mesh;
    }

    public static void UpdateProfiles()
    {
        if(Application.productName!="IsolatedRoundTest14")throw new Exception("Test project only");
        atlases=new Texture2D[2];
        for(int i=0;i<2;i++){
            atlases[i]=new Texture2D(2,2,TextureFormat.RGBA32,false,true);
            atlases[i].LoadImage(File.ReadAllBytes(Root+(i==0?"Overview":"Options")+".jpg"));
        }
        var library=AssetDatabase.LoadAssetAtPath<GearLibrary>(Root+"Resources/GearLibrary.asset");
        foreach(var row in File.ReadLines(Root+"Editor/Registry.csv").Skip(1)){
            string[] c=row.Split(',');
            int I(int i)=>int.Parse(c[i]);
            var d=library.Find(c[0]);
            var mesh=Build(d,I(3),I(4),I(5),I(6),I(7));
            var existing=d.model.GetComponent<MeshFilter>().sharedMesh;
            EditorUtility.CopySerialized(mesh,existing);
            EditorUtility.SetDirty(existing);
            Object.DestroyImmediate(mesh);
        }
        AssetDatabase.SaveAssets();
        Debug.Log("PROFILES_UPDATED");
    }

    public static void Bake()
    {
        if(File.Exists(Root+"Resources/GearLibrary.asset"))throw new Exception("Library already present");
        string[] names={"Overview","Options"};
        mats=new Material[2];atlases=new Texture2D[2];
        for(int i=0;i<2;i++)
        {
            string path=Root+names[i]+".jpg";
            var imp=(TextureImporter)AssetImporter.GetAtPath(path);
            imp.maxTextureSize=4096;imp.npotScale=TextureImporterNPOTScale.None;
            imp.textureCompression=TextureImporterCompression.CompressedHQ;
            imp.SaveAndReimport();
            atlases[i]=new Texture2D(2,2,TextureFormat.RGBA32,false,true);
            atlases[i].LoadImage(File.ReadAllBytes(path));
            mats[i]=new Material(Shader.Find("Frontier/Forge"));
            mats[i].mainTexture=AssetDatabase.LoadAssetAtPath<Texture2D>(path);
            AssetDatabase.CreateAsset(mats[i],Root+names[i]+".mat");
        }
        var library=ScriptableObject.CreateInstance<GearLibrary>();
        var all=new List<GearDefinition>();
        AssetDatabase.StartAssetEditing();
        try {
            foreach(var row in File.ReadLines(Root+"Editor/Registry.csv").Skip(1))
            {
                string[] c=row.Split(',');
                int I(int i)=>int.Parse(c[i]);
                float F(int i)=>float.Parse(c[i],Inv);
                var d=new GearDefinition{id=c[0],category=Enum.Parse<GearKind>(c[1]),slot=Enum.Parse<GearSlot>(c[2]),
                    stats=new GearStats{range=F(8),damage=F(9),rate=F(10),accuracy=F(11),reload=F(12),capacity=I(13)}};
                var mesh=Build(d,I(3),I(4),I(5),I(6),I(7));
                string path=Root+"Models/"+d.id;
                AssetDatabase.CreateAsset(mesh,path+".asset");
                var go=new GameObject(d.id);
                go.AddComponent<MeshFilter>().sharedMesh=mesh;
                go.AddComponent<MeshRenderer>().sharedMaterial=mats[I(3)];
                PrefabUtility.SaveAsPrefabAsset(go,path+".prefab",out bool ok);
                Object.DestroyImmediate(go);
                if(!ok)throw new Exception(path);
                all.Add(d);
            }
        }finally{AssetDatabase.StopAssetEditing();}
        foreach(var d in all)
        {
            d.model=AssetDatabase.LoadAssetAtPath<GameObject>(Root+"Models/"+d.id+".prefab");
            if(!d.model || !d.model.GetComponent<MeshFilter>().sharedMesh)throw new Exception(d.id);
        }
        library.entries=all.ToArray();
        AssetDatabase.CreateAsset(library,Root+"Resources/GearLibrary.asset");
        AssetDatabase.SaveAssets();
        Debug.Log("FORGE_DONE "+all.Count);
    }
}
