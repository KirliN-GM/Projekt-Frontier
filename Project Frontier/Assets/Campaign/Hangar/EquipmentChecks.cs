#if UNITY_EDITOR
namespace Frontier.Campaign
{
using UnityEngine;
using UnityEditor;
using UnityEngine.UI;
using System.IO;
using System.Collections;

public sealed partial class SoloMenu
{
    const string EquipmentTest="Frontier/Test porównań i efektów";
    const string EquipmentShots="Frontier/Zrzuty porównania przedmiotów";
    [MenuItem(EquipmentTest,true),MenuItem(EquipmentShots,true)]
    static bool CanTestEquipment()=>CanCheck() && FindAnyObjectByType<SoloMenu>().tab==0;
    [MenuItem(EquipmentTest)]
    static void CheckEquipment()
    {
        if(!CanTestEquipment())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.CheckRack();
        PilotRadio.Verify();
        PilotPreview.CheckAbilities();
        HangarCamera.VerifyCoverFade();
        FrontierQuality.Check();
        PulseEffects.VerifyImpacts();
    }

    static void RequireKit(bool good,string message)
    {
        if(!good)throw new System.InvalidOperationException("Frontier / Rack / "+message);
    }

    // Only the in-memory test career is allowed to receive or equip sample loot.
    static PlayerProgression SampleEquipment(GameObject root)
    {
        root.SetActive(false);
        var career=PlayerProgression.TestCareer(root);
        career.GrantExperience(100000);
        var bag=career.Gear;
        bag.Add("Vektor",Grade.Legendary);
        bag.Add("Mica",Grade.Uncommon);
        bag.Add("Atlas",Grade.Rare);
        bag.Add("Juno",Grade.Epic);
        bag.Add("Hydra",Grade.Mythic);
        var candidate=bag.Add("Spectra",Grade.Epic);
        candidate.work.rank=4;
        candidate.work.fitting=2;
        for(int i=0;i<6;i++)
        {
            var a=new ArmorCopy(i,2,ArmorWeight.Heavy);
            bag.stock.AddPiece(a);
            bag.Wear(a,career.Level);
        }
        bag.stock.AddPiece(new ArmorCopy(3,1,ArmorWeight.Light));
        var chest=new ArmorCopy(1,4,ArmorWeight.Heavy);
        chest.work.rank=6;
        chest.work.fitting=2;
        bag.stock.AddPiece(chest);
        return career;
    }

    void CheckRack()
    {
        var live=progression;
        string original=JsonUtility.ToJson(live.Gear)+JsonUtility.ToJson(live.Stock);
        var obj=new GameObject("Equipment tests");
        var oldPreview=preview;
        void Tap(string id)
        {
            var target=stage.Find(id);
            RequireKit(target && target.TryGetComponent<Button>(out _) && target.GetComponent<Button>().interactable,id);
            target.GetComponent<Button>().onClick.Invoke();
        }
        try
        {
            progression=SampleEquipment(obj);
            var bag=progression.Gear;
            var equipped=bag.Current;
            Draw(1);
            Tap("Pilot.Heavy");
            var item=stage.Find("Rack.Item.3").GetComponent<OrbitGraphic>();
            RequireKit(((Color32)item.color).Equals(Denied) && item.edge.Equals(BaseStock.Colors[3]),"class and rarity");
            Tap("Rack.Item.3");
            RequireKit(!stage.Find("Compare.Equip").GetComponent<Button>().interactable,"restricted button");
            Tap("Compare.Back");Tap("Rack.Item.1");
            RequireKit(stage.Find("Compare.Current") && stage.Find("Compare.Chosen"),"comparison panels");
            Tap("Compare.Target");Tap("Compare.Equip");
            RequireKit(bag.Side?.id=="Spectra" && bag.Current==equipped,"secondary");
            Tap("Rack.Item.1");Tap("Compare.Equip");
            RequireKit(bag.Current.id=="Spectra" && bag.Side==equipped,"primary");
            Tap("Rack.Armor");Tap("Rack.Item.0");Tap("Compare.Equip");
            RequireKit(bag.Worn(1)?.grade==4 && bag.Bonuses().sixes==0,"armor set change");
            Tap("Rack.Item.0");Tap("Compare.Equip");
            RequireKit(bag.Worn(1)==null,"remove");
            Tap("Rack.Types");Tap("Rack.Type.3");
            RequireKit(stage.Find("Rack.Item.6") && !stage.Find("Rack.Item.7"),"armor filter");
            Tap("Rack.Weapons");Tap("Rack.Types");Tap("Rack.Type.8");
            RequireKit(stage.Find("Rack.Item.0") && !stage.Find("Rack.Item.1"),"laser filter");
            Tap("Rack.Weapons");Tap("Pilot.Medic");
            var primary=bag.Current;
            var parked=bag.FittingRoom(FrontierRole.Medic,1);
            var wrong=bag.items.Find(g=>g.id=="Vektor");
            RequireKit(!bag.FitWeapon(FrontierRole.Medic,wrong,false,100),"incompatible weapon");
            var extra=bag.Add("Kite",Grade.Rare);
            RequireKit(!bag.FitWeapon(FrontierRole.Medic,extra,false,1),"level gate");
            RequireKit(bag.FitWeapon(FrontierRole.Medic,extra,false,7) && bag.Current==primary,"inactive weapon");
            var sleeve=bag.Armor.Find(a=>a.weight==ArmorWeight.Light);
            RequireKit(bag.FitArmor(FrontierRole.Medic,sleeve,1) && !bag.FitArmor(FrontierRole.Heavy,sleeve,50),"inactive armor");
            var after=bag.FittingRoom(FrontierRole.Medic,7);
            RequireKit(parked.Current.id=="Mica" && after.Current.id=="Kite" && after.Worn(3)?.weight==ArmorWeight.Light && bag.Worn(3).weight==ArmorWeight.Heavy,"class isolation");
            // The medic is still level one. Its rare gun cannot be worn even
            // when the active Titan is above the item's level requirement.
            Draw(1);Tap("Rack.Item.1");
            RequireKit(!stage.Find("Compare.Equip").GetComponent<Button>().interactable,"inactive level lock");
            Tap("Compare.Back");
            Tap("Rack.Armor");Tap("Rack.Item.1");Tap("Compare.Equip");
            RequireKit(bag.Current==primary && bag.FittingRoom(FrontierRole.Medic,1).Worn(3)==null,"inactive UI removal");
            Tap("Rack.Weapons");Tap("Gear.Filters");Tap("Filters.Usable");Tap("Filters.Apply");
            // The preview has a temporary starter plus one real Mica. Only
            // the owned copy can receive a star, the rare Kite is filtered.
            RequireKit(stage.Find("Rack.Item.1") && !stage.Find("Rack.Item.2"),"only usable for inactive level");
            Tap("Rack.Item.0");RequireKit(!stage.Find("Compare.Favorite"),"starter preview");Tap("Compare.Back");
            Tap("Rack.Item.1");Tap("Compare.Favorite");Tap("Compare.Back");
            var mica=bag.items.Find(g=>g.id=="Mica");
            RequireKit(mica.favorite && bag.Current==primary && bag.FittingRoom(FrontierRole.Medic,1).items.Exists(g=>g.favorite && g.id=="Mica"),"inactive favorite");
            Tap("Gear.Suggest");Tap("Suggest.Equip");
            RequireKit(bag.FittingRoom(FrontierRole.Medic,1).Worn(3)!=null && bag.Current==primary,"inactive recommendation");
            OpenInventory(Arms);Tap("Inventory.Item.0");Tap("Compare.Back");
            Tap("Inventory.Section.1");Tap("Inventory.Item.0");Tap("Compare.Back");
            Tap("Gear.Filters");Tap("Filters.1");Tap("Filters.Usable");Tap("Filters.Apply");
            Tap("Inventory.Item.0");Tap("Compare.Favorite");Tap("Compare.Back");
            var plate=bag.Armor.Find(a=>a.grade==4);
            RequireKit(plate.favorite && !stage.Find("Inventory.Recycle"),"favorite armor first by defense");
            Tap("Inventory.Section.0");Tap("Gear.Filters");Tap("Filters.Reset");Tap("Filters.Favorites");Tap("Filters.Apply");
            RequireKit(stage.Find("Inventory.Item.0") && !stage.Find("Inventory.Item.1"),"favorites only");
            Tap("Gear.Filters");Tap("Filters.Reset");Tap("Filters.3");Tap("Filters.Apply");
            Tap("Inventory.Item.0");Tap("Compare.Favorite");Tap("Compare.Back");
            RequireKit(bag.items.Find(g=>g.id=="Hydra").favorite,"rarity order");
            CheckAdvisor(bag);
            Tap("Gear.Suggest");Tap("Suggest.Back");
            RequireKit(bag.Worn(1)==null,"no automatic equip");
            Tap("Gear.Suggest");Tap("Suggest.Equip");
            RequireKit(bag.Worn(1)?.grade==2 && bag.Bonuses().sixes==1 && bag.CanWield(bag.Current),"complete set preferred");
            Tap("Gear.Suggest");RequireKit(!stage.Find("Suggest.Equip").GetComponent<Button>().interactable,"already optimal");Tap("Suggest.Back");
            RequireKit(live!=progression && original==JsonUtility.ToJson(live.Gear)+JsonUtility.ToJson(live.Stock),"save isolation");
            Debug.Log("Frontier / Rack / OK / weapon slots, filters, order, favorites, protection, set advisor, red locks, grade frames, class and save isolation");
        }
        finally
        {
            progression=live;preview=oldPreview;
            Destroy(obj);ResetRack();Draw(0);
        }
    }

    static void CheckAdvisor(GearBag source)
    {
        var saved=JsonUtility.ToJson(source)+JsonUtility.ToJson(source.stock);
        var bag=GearBag.Read(source.library,JsonUtility.ToJson(source));
        bag.stock=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(source.stock));
        bag.Restore(58);
        var hydra=bag.items.Find(g=>g.id=="Hydra");
        var plate=bag.Armor.Find(a=>a.grade==4);
        RequireKit(hydra.favorite && plate.favorite,"favorite persistence");
        var blocked=new Storage.RecycleQuote(bag,new BenchItem(hydra));
        RequireKit(Storage.RecyclingGuard(bag,new BenchItem(plate),58)==Storage.Protection.Favorite &&
            !blocked.Apply(bag,58),"favorite recycling guard");
        var gun=bag.Add("Hydra",Grade.Mythic);
        var part=new ArmorCopy(1,4,ArmorWeight.Heavy);
        bag.stock.AddPiece(part);
        plate.work=default;
        RequireKit(!bag.Merge(gun) && !bag.Upgrade(part),"favorite cannot be consumed");
        hydra.favorite=plate.favorite=false;
        RequireKit(bag.Duplicate(gun)==hydra && bag.Spare(part)==plate,"protection removed");
        var order=bag.items.ConvertAll(g=>new BenchItem(g));
        GearListing.Order(order,bag,GearListing.Sort.Level);
        RequireKit(order[0].gun==hydra && order[1].gun==gun,"stable level order");
        GearListing.Order(order,bag,GearListing.Sort.Power);
        for(int i=1;i<order.Count;i++)
            RequireKit(GearListing.Dps(bag,order[i-1].gun)>=GearListing.Dps(bag,order[i].gun),"campaign DPS order");
        GearListing.Order(order,bag,GearListing.Sort.Hit);
        for(int i=1;i<order.Count;i++)
            RequireKit(WeaponShooting.Profile(bag,order[i-1].gun).power>=WeaponShooting.Profile(bag,order[i].gun).power,"hit order");
        var plan=new GearAdvice(source,source,58);
        RequireKit(plan.after.sixes==1 && plan.dpsRatio*plan.healthRatio>1 &&
            !plan.Apply(source,1) && saved==JsonUtility.ToJson(source)+JsonUtility.ToJson(source.stock),"non-mutating preview and level gate");
    }

    [MenuItem(EquipmentShots)]
    static void RenderKit()
    {
        if(!CanTestEquipment())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.StartCoroutine(menu.SampleScreens());
    }
    IEnumerator SampleScreens()
    {
        var obj=new GameObject("Preview equipment");
        var live=progression;
        var prior=preview;
        var sample=SampleEquipment(obj);
        string folder=Path.Combine(Path.GetTempPath(),"FrontierKit-"+System.Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            sample.Gear.items.Find(g=>g.id=="Hydra").favorite=true;
            foreach(var name in new[]{"Klasy","Bron","Pancerz","Pokaz","Dobor"})
            {
                progression=sample;
                Draw(1);preview=FrontierRole.Heavy;
                rackArmor=name=="Pancerz";demonstrating=name=="Pokaz";
                Draw(1);
                var bag=sample.Gear;
                if(name=="Bron")CompareGear(bag,new BenchItem(bag.items[bag.items.Count-1]));
                if(rackArmor)CompareGear(bag,new BenchItem(bag.Armor[bag.Armor.Count-1]));
                if(name=="Dobor"){bag.Wear(bag.Worn(1),sample.Level);Suggestion(bag);}
                Mark(OrbitGraphic.Style.Panel,0,0,4200,2500,Color.clear).raycastTarget=true;
                var displayed=stage;
                progression=live;
                yield return new WaitForSecondsRealtime(demonstrating?1.8f:.5f);
                yield return new WaitForEndOfFrame();
                if(!displayed || stage!=displayed || !displayed.gameObject.activeInHierarchy)yield break;
                var image=ScreenCapture.CaptureScreenshotAsTexture();
                try{File.WriteAllBytes(Path.Combine(folder,"Frontier-"+name+".png"),image.EncodeToPNG());}
                finally{Destroy(image);}
            }
            Debug.Log("Frontier / Kit screenshots / "+folder);
        }
        finally
        {
            progression=live;preview=prior;ResetRack();Destroy(obj);
            if(deckRoot)Draw(0);
        }
    }
}
}
#endif
