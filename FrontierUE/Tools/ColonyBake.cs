using System;
using System.Collections.Generic;
using System.Linq;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Globalization;
using System.Text.RegularExpressions;
using UnityEngine;
using Frontier.Campaign;

static partial class ColonyBake
{
    static void Build(int id)
    {
        GameObject.Components.Clear();
        Texture2D.Projection=null;
        Physics.SyncTransforms();
        MissionTravel.Map=id;
        var site=new GameObject("Frontier");
        site.transform.position=Vector3.forward*DuneWorld.Origin;
        var eye=new GameObject("Observer");
        var lens=eye.AddComponent<Camera>();
        var scout=eye.AddComponent<HangarCamera>();
        scout.player=new GameObject("Arrival").transform;
        scout.player.position=site.transform.position+Vector3.forward*6;
        if(id==16)
        {
            // The sixteenth map already has a baked level. Reuse its exact collision
            // survey for the new posts and the secondary objective route.
            using var json=JsonDocument.Parse(File.ReadAllBytes(Path.Combine(Output,"Arsenal.json")));
            foreach(var row in json.RootElement.GetProperty("boxes").EnumerateArray())
            {
                if(!row.GetProperty("solid").GetBoolean()||row.GetProperty("kind").GetString() is "floor" or "deck" or "ramp")continue;
                Vector3 Read(string key)
                {
                    var a=row.GetProperty(key);
                    return new(a[0].GetSingle(),a[1].GetSingle(),a[2].GetSingle());
                }
                var b=new GameObject("Arsenal"){layer=1};
                b.transform.SetParent(site.transform,false);
                b.transform.localPosition=Read("p");
                b.transform.localRotation=Quaternion.Euler(0,row.GetProperty("yaw").GetSingle(),0);
                b.AddComponent<BoxCollider>().size=Read("s");
            }
            return;
        }
        switch(id)
        {
            case 2: site.AddComponent<DuneWorld>().Build();return;
            case 3: site.AddComponent<NereidaWorld>().Build(lens);break;
            case 4: site.AddComponent<StratosWorld>().Build(lens);break;
            case 5: site.AddComponent<EdenWorld>().Build(lens);break;
            case 6: case 7: site.AddComponent<RiftWorld>().Build(lens,id);break;
            case 8: site.AddComponent<HelixWorld>().Build(lens);break;
            case 9: case 10: site.AddComponent<CoreWorld>().Build(lens,id);break;
            case 11: site.AddComponent<RusthavenWorld>().Build(lens);break;
        }
        site.AddComponent<ColonyWorks>().Build(scout.player);
    }
    const string Output="Content/FrontierData";
    static bool check;
    static string source;
    static void Commit(string name,byte[] bytes)
    {
        var target=Path.Combine(Output,name);
        if(File.Exists(target)&&File.ReadAllBytes(target).AsSpan().SequenceEqual(bytes))return;
        if(check)throw new InvalidDataException("Stale content: "+name);
        File.WriteAllBytes(target,bytes);
    }

    static void Main(string[] args)
    {
        CultureInfo.CurrentCulture=CultureInfo.InvariantCulture;
        if(args.Length!=1||args[0] is not ("--check" or "--write" or "--check-terrain" or "--write-terrain"))
            throw new ArgumentException("Specify --check, --write, --check-terrain or --write-terrain");
        check=args[0] is "--check" or "--check-terrain";
        bool terrainOnly=args[0] is "--check-terrain" or "--write-terrain";
        var root=Environment.GetEnvironmentVariable("FrontierHangar")??"../Project Frontier/Assets/Campaign/Hangar";
        source=File.ReadAllText(Path.Combine(root,"FieldJobs.cs")).Split("switch(map){")[1].Split("MakeUI();")[0];
        using var buffer=new MemoryStream();
        using var routes=new BinaryWriter(buffer,Encoding.UTF8,true);
        routes.Write("FCR5"u8);
        var terrain=new TerrainExport();
        terrain.Ship();
        for(int id=2;id<=(terrainOnly?15:16);id++)
        {
            Build(id);
            var geometry=Survey();
            if(!terrainOnly)
            {
                routes.Write(id);
                WriteRoutes(routes,geometry);
                if(id<16)WriteMap(geometry);
                else Console.WriteLine("Map 16 | existing RedArsenal.umap");
            }
            if(id<16)terrain.Colony(id,geometry);
        }
        if(!terrainOnly)Commit("ColonyRoutes.bin",buffer.ToArray());
        terrain.Finish();
    }
}
