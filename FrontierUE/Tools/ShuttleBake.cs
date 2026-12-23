using System;
using System.IO;
using System.Collections.Generic;
using UnityEngine;

partial class ShuttleBake
{
    static readonly MemoryStream bytes = new();
    static readonly BinaryWriter output = new(bytes);
    static void Save(string label,List<Vector3> pos,List<int> indices,List<Color32> colors,List<Vector3> normals)
    {
        if (pos.Count==0 || pos.Count>65535 || colors.Count!=pos.Count || indices.Count%3!=0)
            throw new InvalidDataException(label);
        var sums=new Vector3[pos.Count];
        if(normals==null)
            for(int i=0;i<indices.Count;i+=3)
            {
                int a=indices[i],b=indices[i+1],c=indices[i+2];
                var n=Vector3.Cross(pos[b]-pos[a],pos[c]-pos[a]);
                sums[a]+=n;sums[b]+=n;sums[c]+=n;
            }
        output.Write(pos.Count);
        output.Write(indices.Count);
        byte Pack(float v)=>(byte)MathF.Round(v*127+127);
        for(int i=0;i<pos.Count;i++)
        {
            var p=pos[i]*100;
            var n=normals==null?sums[i].normalized:normals[i];
            var c=colors[i];
            output.Write(p.z);output.Write(p.x);output.Write(p.y);
            output.Write(Pack(n.z));output.Write(Pack(n.x));output.Write(Pack(n.y));
            output.Write(c.r);output.Write(c.g);output.Write(c.b);output.Write(c.a);
        }
        // Unity's dock quads already have clockwise winding opposite the supplied normals.
        for(int i=0;i<indices.Count;i+=3)
        {
            output.Write((ushort)indices[i]);
            output.Write((ushort)indices[i+(normals==null?2:1)]);
            output.Write((ushort)indices[i+(normals==null?1:2)]);
        }
        Console.WriteLine($"{label} | {pos.Count} vertices, {indices.Count/3} triangles");
    }

    static void Main()
    {
        output.Write(0x3154534B); // KST1
        output.Write(10);
        var ship=new Builder();
        ship.Fuselage();ship.Boom(-1);ship.Boom(1);ship.Finish("Hull");
        ship.Nacelle(-1);ship.Nacelle(1);ship.Finish("Motors");
        ship.Struts();ship.Finish("Skids");
        ship.Gate();ship.Finish("Ramp");
        ship.Rams(false);ship.Finish("Sleeves");
        ship.Rams(true);ship.Finish("Pistons");
        var dock=new Yard();
        dock.Build();dock.Leaf(-1);dock.Leaf(1);dock.Guidance();
        File.WriteAllBytes("Content/FrontierData/Kestrel.bin",bytes.ToArray());
    }
}
