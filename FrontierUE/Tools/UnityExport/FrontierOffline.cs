// Optional, explicitly invoked Windows preflight. This tool neither starts an engine
// nor writes to any game directory. The default/test path never touches PlayerPrefs.
#if FRONTIER_LOCAL_CHECK
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.Versioning;
using System.Text;
using Microsoft.Win32;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
using static Frontier.Migration.FrontierUnityExport;

namespace Frontier.Migration
{
    internal static class FrontierOffline
    {
        private static readonly UTF8Encoding Utf8 = new(false, true);

        private static string ResolveName(string[] names, string key)
        {
            // Different Unity versions store either plain keys or keys with a numeric suffix.
            string prefix = key + "_h";
            return names.SingleOrDefault(n => n == key || (n.StartsWith(prefix, StringComparison.Ordinal) &&
                n.Length > prefix.Length && n.AsSpan(prefix.Length).IndexOfAnyExceptInRange('0', '9') < 0));
        }

        [SupportedOSPlatform("windows")]
        private static string SnapshotFromEditor()
        {
            using var prefs = Registry.CurrentUser.OpenSubKey(
                @"Software\Unity\UnityEditor\DefaultCompany\Project Frontier", writable: false);
            if (prefs == null) throw new InvalidDataException();
            var names = prefs.GetValueNames();
            object Lookup(string key)
            {
                var name = ResolveName(names, key);
                return name == null ? null : prefs.GetValue(name, null, RegistryValueOptions.DoNotExpandEnvironmentNames);
            }
            string ReadGameData(string key)
            {
                if (key != CareerKey && key != GearKey) throw new InvalidDataException();
                return Lookup(key) switch
                {
                    byte[] data when data.Length <= Limit + 1 => Utf8.GetString(data).TrimEnd('\0'),
                    string s when s.Length <= Limit => s,
                    _ => throw new InvalidDataException()
                };
            }
            int Number(string key, int fallback) => Lookup(key) switch
            {
                int n => n,
                null => fallback,
                _ => throw new InvalidDataException()
            };
            // Snapshot requests an explicit allowlist. Do not fetch a nickname or arbitrary preference data.
            string first = Snapshot(ReadGameData, Number, includeNick: false);
            if (first != Snapshot(ReadGameData, Number, includeNick: false)) throw new InvalidDataException();
            return first;
        }

        private static void Require(bool ok)
        {
            if (!ok) throw new InvalidDataException();
        }

        private static int Int(JToken token, int max, int min = 0)
        {
            Require(token?.Type == JTokenType.Integer && (long)token >= min && (long)token <= max);
            return (int)token;
        }

        // Mirrors the current UE class masks, progression gates and catalog. The optional
        // engine test remains authoritative for actual USaveGame serialization.
        private static int Validate(string json, Dictionary<string, JObject> catalog)
        {
            Require(Utf8.GetByteCount(json) <= Limit);
            var root = JObject.Parse(json, new JsonLoadSettings { DuplicatePropertyNameHandling = DuplicatePropertyNameHandling.Error });
            Require((string)root["format"] == "Frontier.Unity" && Int(root["version"], 1) == 1);
            var stock = (JObject)root["career"]["stock"];
            var classes = (JArray)root["career"]["classes"];
            var talents = (JArray)root["talents"];
            var gear = (JObject)root["gear"];
            if (root["bestiary"] != null)
            {
                var counters = root["bestiary"] as JArray;
                Require(counters?.Count == 26);
                foreach (var countToken in counters) Int(countToken, int.MaxValue, int.MinValue);
            }
            var levels = new int[5];
            Require(classes.Count == 5 && talents.Count == 5);
            for (int i = 0; i < 5; ++i)
            {
                int level = levels[i] = Int(classes[i]["level"], 100, 1);
                int maxXp = level == 100 ? 0 : (int)Math.Round(100 * Math.Pow(1.08, level - 1)) - 1;
                Int(classes[i]["experience"], maxXp);
                int bits = Int(talents[i], 4095);
                int budget = new[] {2,3,4,6,8,10,12,15,18,22,26,30}.Count(n => n <= level);
                for (int slot = 0; slot < 6; ++slot)
                {
                    int rank = (bits >> (2 * slot)) & 3;
                    budget -= rank;
                    if (rank == 0) continue;
                    Require(level >= new[] {2,6,12}[slot % 3] &&
                        (slot % 3 == 0 || ((bits >> (2 * slot - 2)) & 3) >= 2));
                }
                Require(budget >= 0);
            }
            Int(stock["credits"], int.MaxValue);
            Int(stock["premium"], int.MaxValue);
            if (stock["antimatterFragments"] != null) Int(stock["antimatterFragments"], 4);
            var materials = (JArray)stock["materials"];
            var armor = (JArray)stock["armor"];
            Require(materials.Count == 6 && armor.Count == 6);
            var owned = new int[6];
            var worn = new int[22];
            int secondary = 0, count = 0;
            void Check(JArray items, bool outfit, bool pending)
            {
                foreach (JObject item in items)
                {
                    Require(++count <= 16384);
                    int grade = Int(item["grade"], 5);
                    Int(item["stars"], 5);
                    int required = new[] {1,1,7,15,25,35}[grade];
                    int slot, mask, side = 0, kind = -1, weight = -1;
                    if (outfit)
                    {
                        mask = Int(item["roles"], 0xfffff);
                        slot = 16 + Int(item["type"], 5);
                        weight = Int(item["weight"], 2);
                        if (!pending) ++owned[grade];
                    }
                    else
                    {
                        int primary = Int(item["mainMask"], 0xfffff);
                        int module = Int(item["moduleMask"], 0xfffff);
                        side = Int(item["sideMask"], 0xfffff);
                        var model = catalog[(string)item["id"]];
                        slot = Int(model["slot"], 15);
                        kind = Int(model["category"], 10);
                        required = Math.Max(required, Int(model["level"], 100, 1));
                        Require((primary & side) == 0 && (kind == 9 ? (primary | side) == 0 : module == 0));
                        mask = primary | module;
                    }
                    if (item["work"] != null)
                    {
                        Int(item["work"]["rank"], 20);
                        Int(item["work"]["fitting"], 3);
                        Int(item["work"]["livery"], 5);
                    }
                    if (pending) Require((mask | side) == 0);
                    mask &= 31;
                    side &= 31;
                    Require((worn[slot] & mask) == 0 && (secondary & side) == 0);
                    worn[slot] |= mask;
                    secondary |= side;
                    for (int i = 0; i < 5; ++i)
                        if (((mask | side) & (1 << i)) != 0)
                            Require(levels[i] >= required && (outfit ? weight == new[] {1,0,1,2,2}[i]
                                : kind == 9 || kind == new[] {2,1,0,5,5}[i] || (i == 4 && kind == 7)));
                }
            }
            var guns = (JArray)gear["items"];
            int role = Int(gear["role"], 4);
            int active = Int(gear["active"], guns.Count - 1);
            Require((Int(guns[active]["mainMask"], 0xfffff) & (1 << role)) != 0);
            Check(guns, false, false);
            Check((JArray)stock["outfits"], true, false);
            for (int i = 0; i < 6; ++i)
            {
                Int(materials[i], int.MaxValue);
                Require(Int(armor[i], 16384) == owned[i]);
            }
            if (stock["cargo"] != null)
            {
                Check((JArray)stock["cargo"]["items"], false, true);
                Check((JArray)stock["cargo"]["outfits"], true, true);
            }
            var settings = (JObject)root["preferences"];
            foreach (var (name, max) in new[] {("Quality",3),("Volume",100),("MusicMuted",1),("VoicesMuted",1),
                ("meter",1),("inboxRead",3),("inboxDeleted",3),("noticesRead",7),("view",2),("avatar",23),("edenModule",2)})
                if (settings[name] != null) Int(settings[name], max, name == "Quality" ? -1 : 0);
            if (settings["lastLanding"] != null) Int(settings["lastLanding"], 16, 1);
            return count;
        }

        private static void Synthetic(Dictionary<string, JObject> catalog)
        {
            FrontierUnityExportTests.Main();
            Require(ResolveName(new[] {"a_h123","a_habc","a_h","a_long_h42"}, "a") == "a_h123");
            Require(ResolveName(new[] {"a_h123","b"}, "b") == "b");
            const string career = @"{""classes"":[{""level"":2,""experience"":41},{""level"":1,""experience"":0},
                {""level"":1,""experience"":0},{""level"":1,""experience"":0},{""level"":1,""experience"":0}],
                ""stock"":{""credits"":73,""premium"":3,""materials"":[4,2,1,0,0,1],""armor"":[0,1,0,0,0,0],
                ""outfits"":[{""type"":3,""weight"":2,""roles"":16,""grade"":1,""stars"":0}]}}";
            const string gear = @"{""active"":0,""role"":4,""items"":[
                {""id"":""Cyclone"",""grade"":1,""stars"":0,""mainMask"":16,""sideMask"":0,""moduleMask"":0},
                {""id"":""Magazine-002"",""grade"":0,""stars"":0,""mainMask"":0,""sideMask"":0,""moduleMask"":16}]}";
            string json = Snapshot(k => k == CareerKey ? career : gear, (k, fallback) => fallback);
            Require(Validate(json, catalog) == 3);
            Require(Validate(json.Replace("\"moduleMask\":16", "\"moduleMask\":32"), catalog) == 3);
            var sample = JObject.Parse(json);
            sample.Remove("bestiary");
            Require(Validate(sample.ToString(Formatting.None), catalog) == 3);
            string WithRecords(JToken records)
            {
                sample["bestiary"] = records;
                return sample.ToString(Formatting.None);
            }
            string WithLast(JToken last) => WithRecords(new JArray(Enumerable.Repeat(0, 25), last));
            Require(Validate(WithLast(int.MaxValue), catalog) == 3);
            Require(Validate(WithLast(int.MinValue), catalog) == 3);
            int rejected = 0;
            foreach (string invalid in new[] {
                WithRecords(new JArray()), WithRecords(new JArray(Enumerable.Repeat(0, 27))), WithRecords(JValue.CreateNull()),
                WithLast(2147483648L), WithLast(-2147483649L), WithLast("9"), WithLast(1.5), WithLast(JValue.CreateNull()),
                json.Replace("Cyclone", "Unknown"), json.Replace("\"weight\":2", "\"weight\":1"),
                json.Replace("\"credits\":73", "\"credits\":-1"), json.Replace("\"experience\":41", "\"experience\":108"),
                json.Replace("\"grade\":1", "\"grade\":5"), json.Replace("\"moduleMask\":16", "\"moduleMask\":1048576"),
                json.Replace("\"armor\":[0,1", "\"armor\":[0,0"), json.Replace("\"view\":0", "\"view\":5") })
            {
                try { Validate(invalid, catalog); }
                catch (Exception e) when (e is InvalidDataException || e is KeyNotFoundException) { ++rejected; }
            }
            Require(rejected == 16);
            Console.WriteLine("OK. Syntetyczna kopia i 16 niepoprawnych wariantów. Bez odczytu PlayerPrefs.");
        }

        static int Main(string[] args)
        {
            if (args.Length != 2 || (args[0] != "--self-test" && args[0] != "--copy")) return 2;
            try
            {
                var campaign = JObject.Parse(File.ReadAllText(args[1], Utf8));
                var catalog = new[] {"weapons","modules","utilities"}.SelectMany(k => campaign[k].Children<JObject>())
                    .ToDictionary(item => (string)item["id"], StringComparer.Ordinal);
                if (args[0] == "--self-test") { Synthetic(catalog); return 0; }
                if (!OperatingSystem.IsWindows()) return 2;
                string snapshot = SnapshotFromEditor();
                int count = Validate(snapshot, catalog);
                string target = Path.Combine(Directory.CreateTempSubdirectory("Frontier-Unity-").FullName, "FrontierUnity.json");
                WriteNew(target, snapshot);
                string copy = File.ReadAllText(target, Utf8);
                Require(copy == snapshot && Validate(copy, catalog) == count);
                Console.WriteLine("OK. Sprawdzono 5 klas, 6 rodzajów materiałów, obie waluty i {0} przedmiotów.", count);
                Console.WriteLine("Prywatna kopia lokalna bez nicku. Zachowaj ją poza repozytorium.");
                Console.WriteLine(target);
                Console.WriteLine("Nie uruchomiono silnika i nie zastąpiono zapisów gry.");
                return 0;
            }
            catch (Exception e)
            {
                // Parser errors can contain fragments of player data. Never print messages or stack traces.
                Console.Error.WriteLine(e is UnauthorizedAccessException || e is System.Security.SecurityException
                    ? "Brak dostępu do danych lub katalogu tymczasowego."
                    : "Brak pełnego zapisu edytora, nieprawidłowa kopia lub niezgodność z katalogiem UE.");
                return 1;
            }
        }
    }
}
#endif
