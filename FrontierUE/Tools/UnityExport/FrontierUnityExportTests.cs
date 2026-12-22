// Standalone synthetic tests. Build with FRONTIER_EXPORT_TEST, without Unity references or PlayerPrefs.
#if FRONTIER_EXPORT_TEST
using System;
using System.Collections.Generic;
using System.IO;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
using static Frontier.Migration.FrontierUnityExport;

namespace Frontier.Migration
{
    internal static class FrontierUnityExportTests
    {
        static int checks;
        static void Expect(bool condition, string name)
        {
            if (!condition) throw new Exception(name);
            ++checks;
        }
        static void Invalid(Action test, string name)
        {
            try { test(); }
            catch (Exception e) when (e is InvalidDataException || e is JsonException)
            { ++checks; return; }
            throw new Exception(name);
        }

        internal static void Main()
        {
            const string weapon = @"{""id"":""Cyclone"",""grade"":0,""stars"":0,""mainMask"":528,
                ""sideMask"":0,""moduleMask"":0,""work"":{""rank"":3,""fitting"":2,""livery"":5}}";
            var cargo = new JObject { ["items"] = new JArray(JObject.Parse(weapon.Replace("528", "0"))), ["outfits"] = new JArray() };
            var bag = new JObject { ["items"] = new JArray(JObject.Parse(weapon)), ["role"] = 4, ["active"] = 0 };
            var stock = JObject.Parse(@"{""credits"":47,""premium"":2,""materials"":[1,2,0,0,0,0],
                ""armor"":[0,1,0,0,0,0],""outfits"":[{""type"":3,""weight"":2,""roles"":16,""grade"":1,""stars"":0}],
                ""settlement"":{""research"":[0,1,0,0,0],""raidWins"":2}}");
            stock["cargo"] = cargo;
            var classes = new JArray();
            for (int i = 0; i < 5; i++)
                classes.Add(new JObject { ["level"] = i + 2, ["experience"] = i * 5 });
            var profile = new JObject { ["classes"] = classes, ["stock"] = stock };
            string raw = profile.ToString(Formatting.None);
            string gear = bag.ToString(Formatting.None);

            var values = new Dictionary<string, int>
            {
                ["Frontier_Options_English"] = 1, ["Frontier_HangarView_v1"] = 2,
                ["Frontier_Eden_Module"] = 1, ["Frontier_TalentTree_v1_0"] = 1,
                ["Frontier_SideOrders_v1_16"] = 7, ["Frontier_Bestiary_v1_25"] = 9,
                ["Frontier_Bestiary_v1_0"] = int.MinValue, ["Frontier_Bestiary_v1_1"] = 1,
                ["Frontier_Bestiary_v1_2"] = 2, ["Frontier_Bestiary_v1_3"] = int.MaxValue,
                ["Frontier_Bestiary_v1_26"] = 999
            };
            string Read(string key)
            {
                if (key == CareerKey) return raw;
                if (key == GearKey) return gear;
                throw new Exception("unexpected key");
            }
            int Number(string key, int fallback) => values.TryGetValue(key, out int n) ? n : fallback;

            string json = Snapshot(Read, Number);
            var result = JObject.Parse(json);
            Expect((int)result["version"] == 1 && (string)result["format"] == "Frontier.Unity", "format");
            Expect(JToken.DeepEquals(profile, result["career"]), "career, armor, research and pending gear");
            Expect(JToken.DeepEquals(bag, result["gear"]), "gear, masks and workshop");
            Expect((int)result["talents"][0] == 1 && (int)result["talents"][4] == 0, "talents");
            Expect((bool)result["preferences"]["english"] && (int)result["preferences"]["view"] == 2 &&
                   (int)result["preferences"]["edenModule"] == 1, "preferences");
            Expect((int)result["bestiary"][25] == 9 && (int)result["sideOrders"][15] == 7, "decisions");
            var counters = (JArray)result["bestiary"];
            Expect(counters.Count == 26 && (int)counters[0] == 0 && (int)counters[4] == 0, "unknown species");
            Expect((int)counters[1] == 1 && (int)counters[2] == 2 && (int)counters[3] == int.MaxValue,
                "discovered, defeated, and saturated species counters");
            Expect(Snapshot(Read, Number) == json, "repeat snapshot");
            Expect(result["preferences"]["nick"] == null, "skip nickname by default");
            values["Frontier_Options_Quality"] = 3;
            values["Frontier_Options_MusicMuted"] = 1;
            values["Frontier_Options_Volume"] = 70;
            values["Frontier_InboxRead_prototype-tip"] = 1;
            values["Frontier_InboxDeleted_prototype-welcome"] = 1;
            values["Frontier_NoticeRead_preview-event"] = 1;
            values["Frontier_NoticeRead_preview-update"] = 1;
            string WithNick(string value) => Snapshot(key => key == "Frontier_LocalNick" ? value : Read(key), Number, true);
            JToken prefs = JObject.Parse(WithNick("  Pilot  "))["preferences"];
            Expect((string)prefs["nick"] == "Pilot", "opt-in nickname");
            Expect((int)prefs["Quality"] == 3 && (int)prefs["MusicMuted"] == 1 && (int)prefs["Volume"] == 70,
                "Unity encoded quality, mute and volume");
            Expect((int)prefs["inboxRead"] == 2 && (int)prefs["inboxDeleted"] == 1 &&
                (int)prefs["noticesRead"] == 5, "local inbox and notice flags");
            Expect(JObject.Parse(WithNick(""))["preferences"]["nick"] == null, "no nickname stored");
            Invalid(() => WithNick("ab"), "nickname too short");
            Invalid(() => WithNick("Ab\nc"), "multiline nickname");
            Invalid(() => WithNick(new string('a', 21)), "nickname too long");
            void BadProfile(string input) => Snapshot(key => key == CareerKey ? input : Read(key), Number);
            Invalid(() => BadProfile(""), "missing save");
            Invalid(() => BadProfile(raw.Substring(0, raw.Length - 1)), "torn save");
            Invalid(() => BadProfile(raw + raw), "trailing data");
            Invalid(() => BadProfile(raw.Replace("\"credits\":47", "\"credits\":1,\"credits\":47")), "duplicate key");
            Invalid(() => BadProfile(raw.Replace("\"level\":2", "\"level\":0")), "bad level");
            Invalid(() => BadProfile(raw.Replace("\"experience\":0", "\"experience\":108")), "bad XP");
            Invalid(() => BadProfile(raw.Replace("\"credits\":47", "\"credits\":2147483648")), "wallet overflow");
            Invalid(() => BadProfile(new string('x', Limit + 1)), "size limit");
            Invalid(() => Snapshot(key => key == GearKey ? "{}" : Read(key), Number), "missing items");

            string path = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "Synthetic-" + Guid.NewGuid().ToString("N") + ".json");
            WriteNew(path, json);
            try
            {
                Invalid(() => WriteNew(path, "{}"), "existing target");
                Expect(File.ReadAllText(path) == json && File.ReadAllBytes(path)[0] == 123, "original intact, no BOM");
            }
            finally { File.Delete(path); }
            Console.WriteLine("Frontier.Unity exporter: " + checks + " checks passed");
        }
    }
}
#endif
