using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;
using System.Text.Json;

static partial class ColonyBake
{
    // FCO5 still supplies its original Ground bit. A compiled companion table
    // restores the authored types that the shipped hulls cannot express.
    sealed class TerrainExport
    {
        enum Kind { Fixed, Ground, LowObstacle, DeckSupport, RaisedDeck }

        // These Unity prefabs share a generic label with walls, counters and
        // machinery. Author the exceptions individually, in UE centimetres.
        // Neither the dimensions nor the order of colliders select a type.
        readonly HashSet<(int Map,int X,int Y,int Z)> approved=new()
        {
            // Dock, boarding dais, ramps, four decks and four connectors
            (1,0,0,-15), (1,2780,0,45), (1,2780,-780,38), (1,2780,780,38),
            (1,800,4800,-15), (1,800,2700,-15), (1,800,9200,-15), (1,800,6900,-15),
            (1,800,14000,-15), (1,800,11500,-15), (1,800,19900,-15), (1,800,16500,-15),
            // Upper cargo deck and both of its ramps
            (1,800,14000,173), (1,800,13150,83), (1,800,14850,83),
            // Loose cargo and pairs of crates. Triple stacks remain fixed.
            (11,8788,1303,32), (11,8788,932,64), (11,8212,1303,32), (11,8212,932,32),
            (11,16012,-1343,32), (11,16012,-972,64), (11,16588,-1343,32), (11,16588,-972,32),
            (11,28212,-1323,64), (11,28212,-952,64), (11,28788,-1323,64), (11,28788,-952,32),
            (11,31658,-868,32), (11,38808,1238,64), (11,38808,937,64), (11,38392,1238,64),
            (11,38392,937,32), (11,41826,1122,64), (11,41699,849,64), (11,41449,1298,64),
            (11,41321,1025,32), (11,47714,567,32), (11,48147,-1454,32),
            // Ward bed
            (12,11089,-1366,51), (12,11089,-806,51), (12,11781,-1366,51), (12,11781,-806,51),
            (12,13219,-1366,51), (12,13219,-806,51), (12,13911,-1366,51), (12,13911,-806,51),
            (12,11089,1366,51), (12,11781,1366,51), (12,13219,806,51), (12,13219,1366,51),
            (12,13911,806,51), (12,13911,1366,51), (12,18219,-1366,51), (12,18219,-806,51),
            (12,18911,-1366,51), (12,18911,-806,51), (12,16089,806,51), (12,16089,1366,51),
            (12,16781,806,51), (12,16781,1366,51), (12,21089,-806,51), (12,21781,-806,51),
            (12,23219,-1366,51), (12,23219,-806,51), (12,23911,-1366,51), (12,23911,-806,51),
            (12,21089,806,51), (12,21089,1366,51), (12,21781,806,51), (12,21781,1366,51),
            (12,23219,806,51), (12,23911,806,51), (12,26089,-1366,51), (12,26089,-806,51),
            (12,26781,-1366,51), (12,26781,-806,51), (12,28219,-1366,51), (12,28911,-1366,51),
            (12,26089,1366,51), (12,26781,1366,51), (12,28219,806,51), (12,28219,1366,51),
            (12,28911,806,51), (12,28911,1366,51),
            // Parcel
            (12,3219,-1390,48), (12,3219,-782,48), (12,3911,-1390,48), (12,3911,-782,48),
            (12,1089,782,48), (12,1089,1390,48), (12,1781,782,48), (12,1781,1390,48),
            (12,16089,-1390,48), (12,16089,-782,48), (12,16781,-1390,48), (12,16781,-782,48),
            (12,18219,782,48), (12,18219,1390,48), (12,18911,782,48), (12,18911,1390,48),
            (12,41089,-1390,48), (12,41089,-782,48), (12,41781,-1390,48), (12,41781,-782,48),
            (12,43219,782,48), (12,43219,1390,48), (12,43911,782,48), (12,43911,1390,48),
            // Meeting table
            (12,8219,-782,51), (12,8911,-1390,51), (12,8911,-782,51), (12,6089,782,51),
            (12,6781,782,51), (12,6781,1390,51), (12,53219,-782,51), (12,53911,-1390,51),
            (12,53911,-782,51), (12,51089,782,51), (12,51781,782,51), (12,51781,1390,51),
            // Canteen table
            (12,48219,-1390,50), (12,48219,-782,50), (12,48911,-1390,50), (12,48911,-782,50),
            (12,46089,782,50), (12,46089,1390,50), (12,46781,782,50), (12,46781,1390,50),
            (12,48219,782,50), (12,48219,1390,50), (12,48911,782,50), (12,48911,1390,50),
            // Lab stool
            (12,11145,782,49), (12,11725,782,49), (12,21145,-1390,49), (12,21725,-1390,49),
            (12,23275,1390,49), (12,23855,1390,49), (12,28275,-782,49), (12,28855,-782,49),
            (12,26145,782,49), (12,26725,782,49),
            // Cafe table
            (14,1655,-902,48), (14,1400,-853,48), (14,1145,-902,48), (14,16145,797,48),
            (14,16400,748,48), (14,16655,797,48), (14,26655,-797,48), (14,26400,-748,48),
            (14,26145,-797,48), (14,43855,-797,48), (14,43600,-748,48), (14,43345,-797,48),
        };
        readonly Dictionary<(int Map,int X,int Y,int Z),Kind> seen=new();
        readonly SortedDictionary<(int Map,int X,int Y,int Z),Kind> rows=new();
        readonly uint[] signatures=new uint[16];

        static int Cm(double value)=>checked((int)Math.Round(value,MidpointRounding.AwayFromZero));

        void Register(int id,double x,double y,double z,string label,bool ground,double thickness,double pitch)
        {
            var key=(id,Cm(x),Cm(y),Cm(z));
            var kind=(id,label) switch
            {
                (>=12 and <=15,"Gantry support")=>Kind.DeckSupport,
                (>=12 and <=15,"Gantry | grating")=>Kind.RaisedDeck,
                (11,"Rusthaven | cot" or "Rusthaven | tyres" or
                    "Rusthaven | table" or "Rusthaven | rubble") or (15,"Polar barrier")=>Kind.LowObstacle,
                (11,"Rusthaven | cargo") or (12,"Helios | furniture") or (14,"Neon | street furniture")
                    when approved.Remove(key)=>Kind.LowObstacle,
                (1,"hull") when approved.Remove(key)=>Kind.Ground,
                _=>ground?Kind.Ground:Kind.Fixed
            };
            // Two crossing fixed walls may legitimately have the same centre.
            // Special types must each identify one and only one source hull.
            if(!seen.TryAdd(key,kind) && (kind!=Kind.Fixed || seen[key]!=Kind.Fixed))
                throw new InvalidDataException($"Ambiguous terrain centre {key} ({label})");
            if(id!=1 && ground!=(kind is Kind.Ground or Kind.RaisedDeck))
                throw new InvalidDataException($"Mismatched ground layer {key}");
            if(kind==Kind.LowObstacle && (pitch!=0 || thickness>1.5001) ||
               kind is Kind.Ground or Kind.RaisedDeck && thickness>3 ||
               pitch!=0 && kind is not (Kind.Ground or Kind.RaisedDeck))
                throw new InvalidDataException($"Unsafe terrain type {kind} at {key}");
            if(kind!=Kind.Fixed && (kind!=Kind.Ground || id==1))rows.Add(key,kind);
        }

        public void Ship()
        {
            using var json=JsonDocument.Parse(File.ReadAllBytes(Path.Combine(Output,"MapOne.json")));
            foreach(var b in json.RootElement.GetProperty("boxes").EnumerateArray())
            {
                if(!b.GetProperty("solid").GetBoolean())continue;
                var p=b.GetProperty("p");
                Register(1,p[2].GetDouble()*100,p[0].GetDouble()*100,p[1].GetDouble()*100,
                    b.GetProperty("kind").GetString(),false,b.GetProperty("s")[1].GetDouble(),b.GetProperty("pitch").GetDouble());
            }
        }

        public void Colony(int id,List<Solid> geometry)
        {
            // Refuse to pair fresh labels with a stale cooked collision survey.
            using var memory=new MemoryStream();
            using var writer=new BinaryWriter(memory);
            WriteHulls(writer,geometry);
            var expected=memory.ToArray();
            using var file=File.OpenRead(Path.Combine(Output,$"Colony{id:00}.bin"));
            using var reader=new BinaryReader(file);
            if(!reader.ReadBytes(4).AsSpan().SequenceEqual("FCO5"u8)||reader.ReadInt32()!=id||reader.ReadInt32()<expected.Length)
                throw new InvalidDataException($"Invalid FCO5 header on map {id}");
            using var stream=new ZLibStream(file,CompressionMode.Decompress);
            var actual=new byte[expected.Length];
            stream.ReadExactly(actual);
            if(!expected.AsSpan().SequenceEqual(actual))
                throw new InvalidDataException($"Re-export collision before updating terrain types on map {id}");
            uint hash=2166136261;
            foreach(byte b in actual)hash=unchecked((hash^b)*16777619);
            signatures[id]=hash;
            foreach(var b in geometry)
                Register(id,b.At.z*100,b.At.x*100,b.At.y*100,b.Label,b.Ground,b.Size.y,b.Pitch);
        }

        public void Finish()
        {
            if(approved.Count!=0)throw new InvalidDataException($"Orphan terrain annotation at {approved.First()}");
            var output=new StringBuilder("// Generated by Tools/ColonyBake.cs --write-terrain. Do not edit.\n");
            output.Append("inline constexpr unsigned int SurveySignatures[]={\n    ");
            output.Append(string.Join(", ",signatures.Select(v=>$"0x{v:X8}u")));
            output.Append("\n};\ninline constexpr FEntry Entries[]={\n");
            foreach(var ((id,x,y,z),kind) in rows)
                output.Append($"    {{{id},{x},{y},{z},ESurface::{kind}}},\n");
            output.Append("};\n");
            const string path="Source/Frontier/FrontierTerrain.inl";
            if(!File.Exists(path)||File.ReadAllText(path).ReplaceLineEndings("\n")!=output.ToString())
            {
                if(check)throw new InvalidDataException("Stale terrain export: "+path);
                File.WriteAllText(path,output.ToString(),new UTF8Encoding(false));
            }
            Console.WriteLine($"Terrain entries {rows.Count}, "+string.Join(", ",rows.GroupBy(x=>x.Value).Select(g=>$"{g.Key} {g.Count()}")));
        }
    }
}
