namespace Frontier.Campaign
{
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    // Keep the salvage affordance next to pagination, separate from Equip and Fuse.
    void InventorySalvage(GearBag bag, GearCopy gun, ArmorCopy armor, int pageIndex, int pages)
    {
        if (gun == null && armor == null)
        {
            Type(T("Strona ","Page ")+(pageIndex+1)+"  /  "+pages,-464,-248,434,60,28,Pale,A.Center);
            return;
        }

        Type((pageIndex+1)+"  /  "+pages,-627,-248,164,60,27,Pale,A.Center);
        var item = gun != null ? new BenchItem(gun) : new BenchItem(armor);
        var protection = Storage.RecyclingGuard(bag,item,Level);
        if (protection != Storage.Protection.None)
        {
            string reason = protection switch {
                Storage.Protection.Favorite => T("Ulubiony","Favorite"),
                Storage.Protection.Loadout => T("W zestawie","In a loadout"),
                Storage.Protection.Starter => T("Broń startowa","Starter weapon"),
                Storage.Protection.Level => T("Za niski poziom","Level too low"),
                _ => T("Niedostępny","Unavailable")
            };
            Type(T("RECYKLING","RECYCLE"),-380,-232,306,30,20,Pale,A.Center);
            Type(reason,-380,-265,306,36,24,Gold,A.Center);
            return;
        }
        var shown = stage;
        Press("Inventory.Recycle",T("ODZYSKAJ","RECYCLE"),-380,-248,308,79,()=>{
            if (!shown || shown!=stage || !shown.gameObject.activeInHierarchy ||
                stage.Find("Recycle.Overlay") || bag!=progression.Gear ||
                Storage.RecyclingGuard(bag,item,Level)!=Storage.Protection.None) return;
            ConfirmRecycling(bag,item);
        },false,false,26);
    }

    void ConfirmRecycling(GearBag bag, BenchItem item)
    {
        var order = new Storage.RecycleQuote(bag,item);
        var tint = BaseStock.Colors[(int)item.Grade];
        var cover = Mark(S.Panel,0,0,4100,2200,new Color32(1,9,17,234),default,"Recycle.Overlay");
        cover.raycastTarget = true;
        Mark(S.Panel,0,0,1260,640,Ink,Trim);
        Type(T("ODZYSK MATERIAŁÓW","RECYCLE EQUIPMENT"),0,243,1140,72,42,White,A.Center);
        Bar(0,186,1120,2,Trim);
        if (item.IsArmor)
            PilotArt.Draw(Node("Recycle.Armor",-333,95,137,137),24+item.part.type*6+item.part.grade);
        else if (!GearThumbnail.Draw(Node("Recycle.Gun",-333,95,269,132),bag.library.Find(item.gun.id)))
            Mark(S.Spark,-333,95,74,74,tint);
        Type(item.Name+StarLevel(item.Stars),-333,-8,528,50,31,White,A.Center);
        Type(RoundChest.GradeName(item.Grade),-333,-58,530,48,28,tint,A.Center);
        Mark(S.Forward,0,43,58,58,Aqua);
        StockIcons.Draw(Node("Recycle.Material",333,95,132,132),order.Material);
        string receipt = StockIcons.Name(order.Material)+"   +"+order.Units;
        Type(receipt,333,-8,530,50,33,tint,A.Center);
        int owned = bag.stock.materials[(int)item.Grade];
        Type(T("W tej rzadkości   ","Owned in tier   ")+owned+"  >  "+(owned+(long)order.Units),
            333,-58,530,48,26,Pale,A.Center);
        string warning = item.Work.Modified
            ? T("Stracisz przedmiot wraz z modyfikacjami. Tej operacji nie można cofnąć.",
                "This item and its modifications will be lost. This cannot be undone.")
            : T("Wybrany egzemplarz zostanie zniszczony. Tej operacji nie można cofnąć.",
                "The selected copy will be destroyed. This cannot be undone.");
        Type(warning,0,-128,1150,60,29,Gold,A.Center,false);
        Press("Recycle.Cancel",T("ANULUJ","CANCEL"),-276,-233,505,104,()=>Draw(5));
        Press("Recycle.Confirm",T("ODZYSKAJ","RECYCLE"),276,-233,505,104,()=>{
            if (!cover || !cover.gameObject.activeInHierarchy || cover.transform.parent!=stage) return;
            if (!order.Apply(progression.Gear,Level)){Draw(5);return;}
            SaveLoadout();
            // The new page clears this receipt on the next action. The wallet
            // remains clickable even when all free slots are already occupied.
            Mark(S.Panel,-221,375,243,92,Shadow,tint);
            Type(T("ODZYSKANO","RECYCLED"),-221,397,222,36,22,Aqua,A.Center);
            Type(receipt,-221,355,222,42,26,tint,A.Center);
        },false,true);
    }
}
}
