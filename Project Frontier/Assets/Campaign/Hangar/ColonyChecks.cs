#if UNITY_EDITOR
namespace Frontier.Campaign
{
using System;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

public sealed partial class SoloMenu
{
    const string ColonyTest="Frontier/Test bazy";
    [MenuItem(ColonyTest,true)]
    static bool CanTestColony()=>CanCheck() && FindAnyObjectByType<SoloMenu>().tab==0;

    [MenuItem(ColonyTest)]
    static void CheckSettlement()
    {
        if(!CanTestColony())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        Storage.VerifyStorage();
        VerifyArmory();
        menu.VerifyGuild();
        menu.VerifyResearch();
        ColonyModel.VerifyArchitecture();
        ColonyModel.VerifyCanyon();
        AresConvoys.Verify();
        AresCrew.Verify();
        AresAirfield.Verify();
        AresOrbit.Verify();
        VerifyRaids();
        menu.VerifyColony();
    }

    // Read just the game camera. No HUD, player identity or editor content is exported.
    const string Album="Frontier/Galeria bazy (PNG)";
    bool exporting;

    [MenuItem(Album,true)]
    static bool CanExportBase()=>CanTestColony() && !FindAnyObjectByType<SoloMenu>().exporting;
    [MenuItem(Album)]
    static void ExportBase()
    {
        if(!CanExportBase())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.StartCoroutine(menu.CaptureBase());
    }
    System.Collections.IEnumerator CaptureBase()
    {
        string dir=System.IO.Path.Combine(Application.temporaryCachePath,"Ares-"+DateTime.Now.ToString("yyyyMMdd-HHmmss"));
        System.IO.Directory.CreateDirectory(dir);
        exporting=true;
        try
        {
            Draw(7);
            planning=true;
            foreach(int lv in new[]{1,10,20,21,22,23})
            {
                modelRank=Math.Min(20,lv);
                string name;
                if(lv<=20)
                {
                    panorama.Reset();
                    Cut(panorama,Vector3.zero,25.9f,45,40,9.48f);
                    name="Frontier-Baza-"+lv.ToString("00");
                }
                else if(lv==21)
                {
                    Cut(panorama,ColonyMesh.Arc(225,20f)+Vector3.right*1.3f,6.3f,-47,34,13.97f);
                    name="Frontier-Lotnisko";
                }
                else if(lv==22)
                {
                    Cut(panorama,new Vector3(-12.2f,0,.52f),5.12f,-34,36,7.65f);
                    name="Frontier-Transport";
                }
                else
                {
                    Cut(panorama,new Vector3(3,0,9),38,26,38,5.1f);
                    name="Frontier-Kanion";
                }
                InspectSite(Facility.Command);
                var frame=stage;
                var camera=frame.Find("Base.View").GetComponent<ColonyViewport>();
                camera.PreparePhoto();
                yield return new WaitForEndOfFrame();
                if(!frame || stage!=frame || !camera)yield break;
                var target=(RenderTexture)frame.Find("Base.View").GetComponent<RawImage>().texture;
                var prior=RenderTexture.active;
                var photo=new Texture2D(target.width,target.height,TextureFormat.RGB24,false);
                try
                {
                    RenderTexture.active=target;
                    photo.ReadPixels(new Rect(0,0,target.width,target.height),0,0,false);
                    photo.Apply(false);
                    System.IO.File.WriteAllBytes(System.IO.Path.Combine(dir,name+".png"),photo.EncodeToPNG());
                }
                finally{RenderTexture.active=prior;Destroy(photo);}
            }
            Debug.Log("Frontier / Ares / PNG / "+dir);
        }
        finally
        {
            AresTime.FilmFrame=null;exporting=false;
            if(tab==7 && planning && deckRoot)Draw(0);
        }
    }

    // No calls to SaveOutfit. Two battles with the same serial exercise stale UI,
    // a full warehouse exercises the pending queue and a restart checks persistence.
    static void VerifyRaids()
    {
        static void Expect(bool ok,string part)
        {
            if(!ok)throw new InvalidOperationException("Frontier / Defense / "+part);
        }
        static void Run(AresRaid battle,bool command)
        {
            for(int i=0;i<3200 && !battle.Finished;i++)
            {
                if(command)
                {
                    battle.Overdrive();
                    if(Array.Exists(battle.Front,e=>e.Life>0 && e.Reload<=2))battle.Protect();
                    if(battle.Health<battle.Fort.Health*.7f)battle.Repair();
                }
                battle.Step();
            }
            Expect(battle.Finished,"bound on encounter time");
        }
        var stock=new BaseStock{credits=840,premium=12};
        var post=Outpost.Ensure(stock);
        post.levels=new[]{5,1,1,1,1,0};
        var bag=new GearBag{stock=stock};
        Expect(AresRaid.Begin(stock)==null,"no defenses");
        post.levels[5]=1;
        stock.materials[0]=Storage.Capacity(stock)*Storage.Stack;
        Storage.Release(bag);
        var before=JsonUtility.ToJson(stock);
        var failed=AresRaid.Begin(stock);
        Expect(!failed.Settle(bag) && !failed.Repair() && !failed.Focus(-1) && failed.Focus(2)
            && failed.Target==2 && failed.Focus(0),"arming");
        Run(failed,false);
        Expect(!failed.Won && failed.Health==0 && !failed.Settle(bag) &&
            !failed.Repair() && JsonUtility.ToJson(stock)==before,"breach or unauthorized claim");

        var first=AresRaid.Begin(stock);
        var duplicate=AresRaid.Begin(stock);
        Expect(first.Overdrive() && !first.Overdrive() && first.Boosted,"overdrive cooldown");
        Run(first,true);
        Run(duplicate,true);
        Expect(first.Won && duplicate.Won && first.Wave==3 && first.Destroyed==9 &&
            !first.Settle(new GearBag{stock=new BaseStock()}) && first.Settle(bag) &&
            !first.Settle(bag) && !duplicate.Settle(bag),"one reward per defense");
        Expect(stock.credits==840+first.Credits && stock.premium==12 && Storage.Waiting(stock)==first.Materials &&
            post.raidWins==1,"overcapacity reward");

        bag.stock=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(stock));
        var second=AresRaid.Begin(bag.stock);
        Expect(second.Number==2 && !duplicate.Settle(bag),"resume");
        Run(second,true);
        Expect(second.Settle(bag) && bag.stock.settlement.raidWins==2 &&
            bag.stock.credits==840+first.Credits+second.Credits,"repeatable defense");
        for(int level=5;level<=Outpost.Limit;level++)
        {
            post.levels[0]=post.levels[5]=level;
            post.raidWins=5;
            var high=AresRaid.Begin(stock);
            Run(high,true);
            Expect(high.Won,"level "+level+" at maximum threat");
        }
        Debug.Log("Frontier / Defense / OK / 3 waves, 9 units, breach, victory, stale payment, overflow, replay and HQ 5-20");
    }

    void VerifyColony()
    {
        static void Expect(bool pass,string name)
        {
            if(!pass)throw new InvalidOperationException("Frontier / Outpost / "+name);
        }
        // A stockpile of scrap or premium currency cannot bypass rarities.
        var edge=new BaseStock{credits=10000,premium=77,cargo=new StorageQueue()};
        Outpost.Ensure(edge).levels=new[]{20,19,1,1,1,1};
        var last=new Outpost.Bill(Facility.Warehouse,20);
        Array.Copy(last.Materials,edge.materials,6);
        edge.materials[5]=0;
        edge.materials[0]++;
        edge.EnsureSlots();
        void Reject(string reason)
        {
            string before=JsonUtility.ToJson(edge);
            Expect(!Outpost.Upgrade(edge,Facility.Warehouse,19) && JsonUtility.ToJson(edge)==before,reason);
        }
        Reject("missing mythic");
        edge.materials[0]--;
        edge.quantities[0]--;
        edge.materials[5]=1;
        edge.cargo.pending[46]=1;
        edge.credits=last.Credits-1;
        Reject("not enough credits");
        edge.credits++;
        edge.cargo.pending[46]=0;
        Reject("inconsistent delivery");
        edge.cargo.pending[46]=1;
        edge.quantities[1]=1;
        edge.quantities[0]--;
        Expect(Outpost.Upgrade(edge,Facility.Warehouse,19) && edge.credits==0 && edge.premium==77 &&
            edge.TotalMaterials==0 && Storage.Waiting(edge)==0 && !Array.Exists(edge.quantities,v=>v!=0),"exact mixed payment");
        Reject("stale mixed payment");

        const int perTier=100000;
        const int initialCredits=1000000;
        var stock=new BaseStock{credits=initialCredits,premium=25};
        Outpost.Ensure(stock);
        Expect(!Outpost.Upgrade(stock,Facility.Warehouse,0),"too few materials");
        for(int i=0;i<6;i++)stock.materials[i]=perTier;
        stock.EnsureSlots();
        Expect(!Outpost.Upgrade(stock,Facility.Command,1),"warehouse first");
        for(int i=2;i<=5;i++)Expect(!Outpost.Upgrade(stock,(Facility)i,0),"construction sequence");
        int paid=0,steps=0,credits=0;
        var gates=new[]{1,4,7,11,15,18};
        void Buy(Facility f,int current)
        {
            var bill=new Outpost.Bill(f,current+1);
            int[] before=(int[])stock.materials.Clone();
            Expect(bill.Total>0 && bill.Credits>new Outpost.Bill(f,current).Credits &&
                Outpost.Upgrade(stock,f,current),f+" step "+current);
            for(int i=0;i<6;i++)
            {
                Expect((bill.Materials[i]>0)==(current+1>=gates[i]),"tier gate "+i);
                Expect(before[i]-stock.materials[i]==bill.Materials[i],"tier debit "+i);
            }
            paid+=bill.Total;
            credits+=bill.Credits;
            ++steps;
            Expect(!Outpost.Upgrade(stock,f,current) && stock.TotalMaterials==6*perTier-paid &&
                stock.credits==initialCredits-credits && stock.premium==25,"stale button");
        }
        for(int h=1;h<=20;h++)
        {
            if(h>1)Buy(Facility.Command,h-1);
            for(int i=1;i<=Math.Min(5,h);i++)
            {
                var f=(Facility)i;
                for(int at=Outpost.Level(stock,f);at<h;at++)Buy(f,at);
                Expect(!Outpost.Upgrade(stock,f,h),"command gate "+f);
            }
            Expect(Storage.Capacity(stock)==Outpost.Slots(h) && Outpost.Slots(h)>Outpost.Slots(h-1),"slots "+h);
            if(h>1)Expect(Outpost.Slots(h)-Outpost.Slots(h-1)!=Outpost.Slots(h-1)-Outpost.Slots(h-2),"slot increments");
            for(int w=1;w<=h;w++)
            {
                var before=new FortStats(h,w-1);
                var after=new FortStats(h,w);
                Expect(after.Health>before.Health && after.Armor>before.Armor && after.Defense>before.Defense &&
                    after.Attack>before.Attack && after.Guns>=before.Guns && after.Incoming(300)<=before.Incoming(300),"wall "+w);
            }
        }
        var copy=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(stock));
        Expect(!Array.Exists(copy.settlement.levels,v=>v!=20) && steps==119 && copy.TotalMaterials==6*perTier-paid &&
            copy.credits==initialCredits-credits && copy.premium==25 &&
            Outpost.Slots(1)==30 && Storage.Capacity(copy)==600 && !Outpost.Upgrade(copy,Facility.Command,20),"max or save");
        var snapshot=JsonUtility.ToJson(progression.Gear);
        var shared=JsonUtility.ToJson(progression.Stock);
        void TapSite(string id)
        {
            var obj=stage.Find(id);
            Expect(obj && obj.GetComponent<Button>().interactable,id);
            obj.GetComponent<Button>().onClick.Invoke();
        }
        try
        {
            Draw(7);
            TapSite("Base.Plan");
            Expect(planning && !stage.Find("Base.Upgrade"),"read-only preview");
            TapSite("Base.Forecast");
            Expect(quote && !stage.Find("Base.Confirm"),"read-only price");
            TapSite("Base.Cancel");
            TapSite("Base.Higher");
            Expect(modelRank==1 && Forecast(modelRank,facility)[5]==0,"first preview");
            TapSite("Base.Lower");
            Expect(modelRank==20,"last preview");
            TapSite("Base.Expand");
            stage.Find("Base.View").GetComponent<ColonyViewport>().VerifyGestures();
            TapSite("Base.Airport");
            TapSite("Base.ZoomIn");
            TapSite("Base.Orbit");
            Expect(panoramic && panorama.Rotate && panorama.Size<7 && panorama.Centre.magnitude>18,"airport zoom");
            TapSite("Base.ZoomOut");
            TapSite("Base.Centre");
            Expect(!panorama.Rotate && panorama.Centre==Vector3.zero,"reset");
            TapSite("Base.Collapse");
            TapSite("Base.Site.5");
            TapSite("Base.Drill");
            var view=stage.Find("Base.View").GetComponent<ColonyViewport>();
            view.VerifyDrill();
            Expect(!stage.Find("Base.Raid") && !stage.Find("Base.Alert"),"unpaid preview");
            view.VerifyRaidScene();
            TapSite("Base.ExitPlan");
            Expect(!planning && !siege,"exit preview");
            TapSite("Deck.Back");
            Expect(tab==0 && snapshot==JsonUtility.ToJson(progression.Gear) && shared==JsonUtility.ToJson(progression.Stock),"preview changed live game");
            Debug.Log("Frontier / Outpost / OK / "+steps+" upgrades, "+paid+" materials, 6 tiers, "+credits+" credits, limits, save, model and 3 waves");
        }
        finally{if(tab!=0)Draw(0);}
    }
}
}
#endif
