using UnityEditor;
using UnityEngine;
using UnityEngine.EventSystems;

// Preview the actual presentation without creating progress, writing player
// preferences or consuming the next random roll in the current game.
public static class FrontierChestPreview
{
    const string Path = "Frontier/Test skrzyni";

    [MenuItem(Path,true)]
    static bool Available() => EditorApplication.isPlaying && !EditorApplication.isPaused &&
        EventSystem.current && !Object.FindAnyObjectByType<RoundRewardsView>();

    [MenuItem(Path)]
    static void Preview()
    {
        var gear = new GearBag { library=Resources.Load<GearLibrary>("GearLibrary"), stock=new BaseStock() };
        var original=Random.state;
        RoundChest demo=null;
        try
        {
            // Prefer a complete example for the UI, including both item slots.
            Random.InitState(17122026);
            for(int i=0;i<5000;i++)
            {
                demo=new RoundChest(gear,10,15,LootRules.Points(FoeDifficulty.Boss));
                if(demo.weapon!=null && demo.armorType>=0 && demo.premium>0 && demo.grade>=Grade.Rare)break;
            }
        }
        finally { Random.state=original; }
        var sound=Resources.Load<AudioClip>("FrontierRewards/open_box");
        if(sound)Debug.Log($"Frontier • open_box / {sound.samples} samples / {sound.frequency} Hz / {sound.loadState}");
        RoundRewardsView.Show(demo,new[] {14,6,3,1,1,0},demo.level,540,25,
            LocalGameSettings.Text("Podgląd nagród","Reward preview"),
            LocalGameSettings.Text("Zamknij podgląd","Close preview"),null);
    }
}

