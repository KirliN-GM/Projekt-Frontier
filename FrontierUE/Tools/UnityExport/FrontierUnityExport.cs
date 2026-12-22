// Optional editor tool for the original Project Frontier Unity project.
// Install as Assets/Editor/FrontierUnityExport.cs. Never runs at startup or in a game build.
#if UNITY_EDITOR || FRONTIER_EXPORT_TEST || FRONTIER_LOCAL_CHECK
using System;
using System.IO;
using System.Text;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;
#if UNITY_EDITOR
using UnityEditor;
using UnityEngine;
#endif

namespace Frontier.Migration
{
    internal static class FrontierUnityExport
    {
        internal const string CareerKey = "Frontier_ClassCareers_v2";
        internal const string GearKey = "Frontier_gear_v1";
        internal const int Limit = 2 * 1024 * 1024;

#if UNITY_EDITOR
        [MenuItem("Tools/Frontier/Eksport profilu do Unreal")]
        static void ExportProfile()
        {
            if (EditorApplication.isPlayingOrWillChangePlaymode)
            {
                EditorUtility.DisplayDialog("Frontier", "Przed eksportem zakończ grę i wyłącz Play.", "OK");
                return;
            }
            string destination = EditorUtility.SaveFilePanel("Eksport lokalnego profilu edytora Unity",
                "", "FrontierUnity", "json");
            if (string.IsNullOrEmpty(destination)) return;
            try
            {
                bool includeNick = PlayerPrefs.HasKey("Frontier_LocalNick") &&
                    EditorUtility.DisplayDialog("Frontier", "Czy dołączyć nick do prywatnego pliku eksportu?",
                        "Dołącz nick", "Pomiń nick");
                string text = Snapshot(PlayerPrefs.GetString, PlayerPrefs.GetInt, includeNick);
                WriteNew(destination, text);
                EditorUtility.DisplayDialog("Frontier", "Zapisano plik profilu bez zmian w Unity.\n" + destination, "OK");
            }
            catch (Exception ex) when (ex is IOException || ex is InvalidDataException ||
                                       ex is UnauthorizedAccessException || ex is JsonException ||
                                       ex is ArgumentException || ex is OverflowException)
            {
                // A parser exception can contain personal data. Do not copy it to the editor log.
                EditorUtility.DisplayDialog("Eksport przerwany",
                    ex is InvalidDataException ? ex.Message :
                    "Sprawdź poprawność zapisu oraz dostęp do folderu. Wybierz nową nazwę pliku.", "OK");
            }
        }
#endif

        static JObject ObjectFrom(string raw)
        {
            if (string.IsNullOrWhiteSpace(raw))
                throw new InvalidDataException("Brak bieżącego zapisu kampanii lub wyposażenia w edytorze Unity.");
            if (raw.Length > Limit) throw new InvalidDataException("Profil przekracza limit 2 MiB.");
            using (var reader = new JsonTextReader(new StringReader(raw)) { DateParseHandling = DateParseHandling.None, MaxDepth = 32 })
            {
                var obj = JObject.Load(reader, new JsonLoadSettings { DuplicatePropertyNameHandling = DuplicatePropertyNameHandling.Error });
                if (reader.Read()) throw new InvalidDataException("Niespójny zapis profilu Unity.");
                return obj;
            }
        }

        static int Value(JToken field, int min, int max)
        {
            if (field == null || field.Type != JTokenType.Integer || (long)field < min || (long)field > max)
                throw new InvalidDataException("Wartości w zapisie nie mieszczą się w formacie importu Unreal.");
            return (int)field;
        }

        static void Require(bool valid)
        {
            if (!valid) throw new InvalidDataException("Zapis kampanii lub ekwipunku jest niekompletny.");
        }

        // Do not call GearBag.Load, PlayerProgression.Awake, or any of the legacy migration code.
        // They may award starter weapons, change preferences or bank an unfinished mission.
        internal static string Snapshot(Func<string, string> read, Func<string, int, int> number, bool includeNick = false)
        {
            JObject career = ObjectFrom(read(CareerKey));
            JObject gear = ObjectFrom(read(GearKey));
            var classes = career["classes"] as JArray;
            var stock = career["stock"] as JObject;
            var items = gear["items"] as JArray;
            Require(classes?.Count == 5 && items != null && items.Count > 0 &&
                    (stock?["materials"] as JArray)?.Count == 6 && (stock?["armor"] as JArray)?.Count == 6 &&
                    stock?["outfits"] is JArray);
            Value(stock["credits"], 0, int.MaxValue);
            Value(stock["premium"], 0, int.MaxValue);
            int role = Value(gear["role"], 0, 4);
            int active = Value(gear["active"], 0, items.Count - 1);
            Require(items[active] is JObject && (Value(items[active]["mainMask"], 0, 0xfffff) & (1 << role)) != 0);

            var talents = new JArray();
            for (int i = 0; i < 5; i++)
            {
                Require(classes[i] is JObject);
                int level = Value(classes[i]["level"], 1, 100);
                int threshold = (int)Math.Round(100 * Math.Pow(1.08, level - 1));
                Value(classes[i]["experience"], 0, level == 100 ? 0 : threshold - 1);
                int build = number("Frontier_TalentTree_v1_" + i, 0);
                Require(build >= 0 && build <= 4095);
                talents.Add(build);
            }

            // Only game settings and progression counters are read. No arbitrary key enumeration.
            var prefs = new JObject
            {
                ["view"] = number("Frontier_HangarView_v1", 0),
                ["avatar"] = number("Frontier_LocalAvatar", 0),
                ["lastLanding"] = number("Frontier_LastLanding", 1),
                ["edenModule"] = number("Frontier_Eden_Module", 0),
                ["swap"] = number("Frontier_SwapJoysticks", 0) == 1,
                ["english"] = number("Frontier_Options_English", 0) != 0,
                ["effectsMuted"] = number("Frontier_Options_EffectsMuted", 0) != 0,
                ["paint"] = number("Frontier_Kestrel_Enamel_v1", 0),
                ["meter"] = number("Frontier_PerformanceMeter", 0)
            };
            foreach (string option in new[] { "Quality", "Volume", "MusicMuted", "VoicesMuted", "Sensitivity", "LookX",
                     "LookY", "MoveSensitivity", "LookZone", "InvertLook", "SeparateFire", "AutoAim" })
            {
                int stored = number("Frontier_Options_" + option, int.MinValue);
                if (stored != int.MinValue) prefs[option] = stored;
            }
            // Store only read/deleted markers for the five built-in previews.
            // No private messages, support reports or linked account identifiers.
            int Markers(string prefix, params string[] labels)
            {
                int mask = 0;
                for (int i = 0; i < labels.Length; ++i)
                    if (number(prefix + labels[i], 0) != 0) mask |= 1 << i;
                return mask;
            }
            prefs["inboxRead"] = Markers("Frontier_InboxRead_", "prototype-welcome", "prototype-tip");
            prefs["inboxDeleted"] = Markers("Frontier_InboxDeleted_", "prototype-welcome", "prototype-tip");
            prefs["noticesRead"] = Markers("Frontier_NoticeRead_", "preview-event", "preview-promotion", "preview-update");
            if (includeNick)
            {
                string nick = (read("Frontier_LocalNick") ?? "").Trim();
                if (nick.Length != 0)
                {
                    if (nick.Length < 3 || nick.Length > 20 || Array.Exists(nick.ToCharArray(),
                        c => char.IsControl(c) || c == '\u2028' || c == '\u2029'))
                        throw new InvalidDataException("Niepoprawny nick. Ponów eksport bez nicku.");
                    prefs["nick"] = nick;
                }
            }
            var variants = new JArray();
            for (int map = 1; map <= 16; ++map) variants.Add(number("Frontier_SideOrders_v1_" + map, -1));
            var bestiary = new JArray();
            // Match FrontierGear/BestiaryLog.Read. Do not subtract the discovery flag from the counter.
            for (int unit = 0; unit < 26; ++unit)
                bestiary.Add(Math.Max(0, number("Frontier_Bestiary_v1_" + unit, 0)));

            // Keep individual copies, role/preset masks, overflow receipts and workshop fields as stored.
            // JSON objects are copied without serializing through a reduced DTO.
            var root = new JObject
            {
                ["format"] = "Frontier.Unity", ["version"] = 1, ["career"] = career, ["gear"] = gear,
                ["talents"] = talents, ["preferences"] = prefs, ["sideOrders"] = variants, ["bestiary"] = bestiary
            };
            string text = root.ToString(Formatting.None);
            if (Encoding.UTF8.GetByteCount(text) > Limit) throw new InvalidDataException("Profil przekracza limit 2 MiB.");
            return text;
        }

        internal static void WriteNew(string path, string json)
        {
            if (!string.Equals(Path.GetExtension(path), ".json", StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Plik eksportu musi mieć rozszerzenie .json.");
            if (File.Exists(path)) throw new InvalidDataException("Plik już istnieje. Wybierz nową nazwę.");
            string temp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
            bool created = false;
            try
            {
                using (var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                {
                    created = true;
                    byte[] data = new UTF8Encoding(false, true).GetBytes(json);
                    stream.Write(data, 0, data.Length);
                    stream.Flush(true);
                }
                File.Move(temp, path); // Same directory, never overwrite a file created after the initial check.
                created = false;
            }
            finally
            {
                if (created) File.Delete(temp);
            }
        }
    }
}
#endif
