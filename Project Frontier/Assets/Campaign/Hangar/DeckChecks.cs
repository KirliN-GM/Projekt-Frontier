#if UNITY_EDITOR
using System;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

namespace Frontier.Campaign
{
public sealed partial class SoloMenu
{
    const string TestMenu="Frontier/Test menu i klas";
    const string BuildMenu="Frontier/Wyłącz sceny Areny w kompilacji";
    static bool Retired(string path) => path=="Assets/Scenes/Arena_Posterunek.unity" || path=="Assets/Scenes/Arena_Hangar.unity";

    [MenuItem(BuildMenu,true)]
    static bool CanConfigure() => !EditorApplication.isPlayingOrWillChangePlaymode &&
        Array.Exists(EditorBuildSettings.scenes,s=>Retired(s.path));
    [MenuItem(BuildMenu)]
    static void DisableArena()
    {
        var list=EditorBuildSettings.scenes;
        if(!Array.Exists(list,s=>s.enabled && s.path=="Assets/Scenes/Mapa_2_Hangar.unity"))
            throw new InvalidOperationException("Frontier / Missing campaign scene");
        // Replace the scene array. Mutating its objects in place can leave the
        // serialized build list unchanged after closing the editor.
        EditorBuildSettings.scenes=Array.FindAll(list,s=>!Retired(s.path));
        Debug.Log("Frontier / Build / Arena disabled, original scenes preserved.");
    }

    [MenuItem(TestMenu,true)]
    static bool CanCheck()
    {
        if(!EditorApplication.isPlaying || EditorApplication.isPaused || Time.timeScale!=0 || MissionTravel.Busy)return false;
        var menu=FindAnyObjectByType<SoloMenu>();
        return menu && menu.CanProbeFoes;
    }
    [MenuItem(TestMenu)]
    static void CheckMain()
    {
        if(!CanCheck())return;
        PlayerProgression.VerifyMerge();
        HangarCamera.VerifyAim();
        FoeEncounters.VerifyPopulation();
        FrontierShuttle.VerifyModel();
        FlightOverlay.VerifyRoutes();
        GearBag.VerifyPresets();
        MissionBalance.Verify();
        PlayerProgression.VerifySalvage();
        MissionHud.VerifyContracts();
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.VerifyHome();
        menu.VerifyTalents();
        menu.VerifyBestiary();
        menu.VerifyHangar();
        menu.VerifyRange();
    }
    const string Survey="Frontier/Test 16 map", Flight="Frontier/Test lotu", Preview="Frontier/Podgląd mapy 11";
    const string Helios="Frontier/Podgląd mapy 12";
    const string Ferrum="Frontier/Podgląd mapy 13";
    const string Arsenal="Frontier/Podgląd mapy 16";
    [MenuItem(Arsenal,true)]static bool CanOpenArsenal()=>CanSurvey();
    [MenuItem(Arsenal)]static void OpenArsenal(){if(CanSurvey())MissionTravel.PreviewSettlement(16);}
    const string Polar="Frontier/Podgląd mapy 15";
    [MenuItem(Polar,true)]static bool CanOpenPolar()=>CanSurvey();
    [MenuItem(Polar)]static void OpenPolar(){if(CanSurvey())MissionTravel.PreviewSettlement(15);}
    const string Neon="Frontier/Podgląd mapy 14";
    [MenuItem(Neon)]
    static void OpenNeon(){if(CanSurvey())MissionTravel.PreviewSettlement(14);}
    [MenuItem(Ferrum)]
    static void OpenFerrum(){if(CanSurvey())MissionTravel.PreviewSettlement(13);}
    [MenuItem(Helios)]
    static void OpenHelios(){if(CanSurvey())MissionTravel.PreviewSettlement(12);}
    [MenuItem(Neon,true)]
    [MenuItem(Ferrum,true)]
    [MenuItem(Helios,true)]
    [MenuItem(Preview,true)]
    [MenuItem(Survey,true)]
    [MenuItem(Flight,true)]
    static bool CanSurvey() => CanCheck() && MissionTravel.Map==1 && !ShuttleFlight.Active;

    [MenuItem(Survey)]
    static void CheckMaps()
    {
        if(CanSurvey()) MissionTravel.VerifyMaps();
    }

    [MenuItem(Preview)]
    static void PreviewSettlement()
    {
        if(CanSurvey()) MissionTravel.PreviewSettlement();
    }

    [MenuItem(Flight)]
    static void CheckFlight()
    {
        if(!CanSurvey())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.launching=false;
        menu.Close();
        ShuttleFlight.Preview(menu.scout);
    }

    void VerifyHome()
    {
        static void Expect(bool ok,string part)
        {
            if(!ok)throw new InvalidOperationException("Frontier / Menu / "+part);
        }
        void Tap(string name)
        {
            var control=stage.Find(name);
            Expect(control,name);
            var button=control.GetComponent<Button>();
            Expect(button && button.interactable && control.gameObject.activeInHierarchy,"inactive "+name);
            button.onClick.Invoke();
        }
        var bag=progression.Gear;
        int originalMap=selectedMap,originalKit=kit,originalPrefs=prefs,originalTier=inventoryTier;
        var previous=HeavyPilot.Role;
        var priorState=JsonUtility.ToJson(bag);
        int originalTab=accountTab;
        try
        {
            Expect(!stage.Find("Deck.Arena") && stage.Find("Deck.Play"),"single play button");
            Expect(!Array.Exists(EditorBuildSettings.scenes,s=>Retired(s.path)),"retired scenes in build");
            foreach(int i in new[]{0,1,2,3,4,5,6,7,8})
            {
                Tap("Home."+i);
                Expect(tab==new[]{6,5,5,7,6,8,9,6,10}[i],"link "+i);
                if(i==0)
                {
                    ChooseFace(0);Expect(page.Find("Avatar.0"),"first avatar");
                    ChooseFace(1);Expect(page.Find("Avatar.23"),"last avatar");
                }
                if(i==1)
                {
                    Tap("Inventory.Presets");
                    Expect(stage.Find("Preset.0") && stage.Find("Preset.1") && stage.Find("Preset.2"),"presets");
                    Tap("Preset.Back");
                    for(int j=0;j<9;j++)
                    {
                        Tap("Inventory.Slot."+j);
                        Tap("Inventory.Section.4");
                    }
                    for(int j=0;j<5;j++)Tap("Inventory.Section."+j);
                }
                if(i==2)
                {
                    for(int j=0;j<6;j++)Tap("Inventory.Grade."+j);
                }
                Tap("Deck.Back");
                Expect(tab==0,"return home");
            }
            Tap("Deck.1");
            foreach(FrontierRole r in Enum.GetValues(typeof(FrontierRole)))
            {
                Tap("Pilot."+r);
                Expect(preview==r && stage.Find("Pilot.Active") && stage.Find("Rack.Armor") && stage.Find("Rack.Weapons"),"preview "+r);
                var image=stage.Find("Class model/Class portrait").GetComponent<RawImage>();
                Expect(image.texture && image.texture.width>0,"render target "+r);
                Tap("Pilot.Demo");Expect(stage.Find("Ability model"),"animated power "+r);Tap("Pilot.StopDemo");
                Expect(HeavyPilot.Role==previous && bag.role==previous,"preview changed role");
            }
            Tap("Deck.2");
            Expect(stage.Find("Map.Contracts"),"mission preview");
            Tap("Maps.Next");Expect(stage.Find("10   NEXUS"),"Nexus");
            Tap("10   NEXUS");
            Expect(stage.Find("Map.Contracts") && selectedMap==10,"Nexus mission preview");
            Tap("Maps.Last");
            Tap("11   "+MissionTravel.Name(11).ToUpperInvariant());
            Expect(stage.Find("Map.Contracts") && selectedMap==11 && art && art.texture &&
                   art.uvRect.yMin>=0 && art.uvRect.yMax<=1,"Rusthaven mission preview");
            Tap("12   "+MissionTravel.Name(12).ToUpperInvariant());
            Expect(selectedMap==12 && stage.Find("Map.Contracts") && art.texture==HeliosPreview.Texture,"Helios preview");
            Tap("13   "+MissionTravel.Name(13).ToUpperInvariant());
            Expect(selectedMap==13 && stage.Find("Map.Contracts") && art.texture==FerrumPreview.Texture,"Ferrum preview");
            Tap("14   "+MissionTravel.Name(14).ToUpperInvariant());
            Expect(selectedMap==14 && stage.Find("Map.Contracts") && art.texture && art.texture.name=="NeonArcade","Night market preview");
            Tap("15   "+MissionTravel.Name(15).ToUpperInvariant());
            Expect(selectedMap==15 && stage.Find("Map.Contracts") && art.texture && art.texture.name=="PolarStation","polar preview");
            Tap("16   "+MissionTravel.Name(16).ToUpperInvariant());
            Expect(selectedMap==16 && stage.Find("Map.Contracts") && art.texture && art.texture.name=="RedArsenal","arsenal preview");
            Tap("Maps.First");Expect(selectedMap==1,"first page");
            Tap("Deck.3");Tap("Kit.1");Tap("Kit.2");Tap("Kit.0");
            Tap("Deck.4");
            for(int i=0;i<5;i++)
            {
                Tap("Options."+i);
                if(i==0)Expect(stage.Find("Quality.0") && stage.Find("Quality.1") && stage.Find("Quality.2") && stage.Find("Quality.3") && stage.Find("Quality.Apply"),"graphics presets");
                if(i==2)Expect(stage.Find("Pilot.Voices.Up") && stage.Find("Pilot.Voices.Down"),"radio controls");
                if(i==1)
                {
                    Expect(stage.Find("Aim.Auto") && stage.Find("Aim.Manual"),"aim modes");
                    Tap("Look.Tune");
                    Expect(stage.Find("LookX.Up") && stage.Find("LookY.Down") &&
                           stage.Find("LookZone.Up") && stage.Find("Look.Invert"),"look tuning");
                    Tap("Look.Back");
                }
            }
            Expect(Time.timeScale==0 && tab==6 && priorState==JsonUtility.ToJson(bag),"inventory/clock");
            Debug.Log($"Frontier / Menu / OK / 9 home links, 5 classes, 24 avatars, 9 slots, 6 tiers, {MissionTravel.MapCount} maps, abilities & settings");
        }
        finally
        {
            selectedMap=originalMap;kit=originalKit;prefs=originalPrefs;inventoryTier=originalTier;
            accountTab=originalTab;preview=previous;Draw(0);
        }
    }
}
}
#endif
