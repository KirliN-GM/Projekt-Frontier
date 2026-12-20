namespace Frontier.Campaign
{
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;

public sealed partial class SoloMenu
{
    static string PresetName(int index) => T("ZESTAW ","LOADOUT ")+(char)('A'+index);

    void PresetHeader(GearBag bag)
    {
        Press("Inventory.Pilot","",439,244,362,94,()=>Draw(1));
        Mark(S.Pilot,309,244,46,46,Aqua);
        Type(RoleName(bag.role).ToUpperInvariant(),453,244,220,58,27,Aqua,A.Center);
        Mark(S.Forward,587,244,27,27,White);
        Press("Inventory.Presets","",771,244,282,94,()=>PresetPicker(bag));
        Type(PresetName(bag.ActivePreset),749,244,207,58,28,Gold,A.Center);
        Mark(S.Forward,876,244,27,27,Gold);
    }

    void PresetPicker(GearBag bag)
    {
        var cover=Mark(S.Panel,0,0,4100,2200,new Color32(1,9,17,232));
        cover.raycastTarget=true;
        Mark(S.Panel,0,0,1768,720,Ink,Trim);
        Press("Preset.Back",T("WRÓĆ","BACK"),-716,291,248,90,()=>Draw(5),false,false,29);
        Type(T("ZESTAWY","LOADOUTS")+"   /   "+RoleName(bag.role).ToUpperInvariant(),
            0,298,1110,72,42,White,A.Center);
        Type(T("Zmiany wyposażenia zapisują się w aktywnym zestawie tej klasy.",
            "Equipment changes are saved in the active loadout of this class."),
            0,235,1540,51,28,Pale,A.Center,false);

        var pilot=bag.role;
        var active=bag.ActivePreset;
        var current=bag.DescribePreset(active);
        for(int i=0;i<GearBag.PresetCount;i++)
        {
            int index=i;
            bool selected=index==active;
            var kit=selected?current:bag.DescribePreset(index);
            bool empty=kit.Empty;
            if(empty)kit=current;
            bool locked=kit.required>Level;
            float x=(i-1)*568;
            Mark(S.Panel,x,-26,546,447,Glass,selected?Aqua:Trim);
            Type(PresetName(index),x,142,475,60,37,selected?Aqua:White,A.Center);
            Bar(x,99,467,2,selected?Aqua:Trim);
            void Item(string slot,GearCopy copy,int y)
            {
                Type(slot,x-168,y,88,48,25,Pale,A.Center);
                Type(copy==null?T("Puste","Empty"):LootRules.WeaponLabel(copy.id)+StarLevel(copy.stars),
                    x+43,y,359,51,30,copy==null?Pale:BaseStock.Colors[(int)copy.grade]);
            }
            Item("I",kit.primary??kit.secondary??bag.items.Find(g=>g.id==GearLibrary.Starter(pilot) && g.grade==Grade.Common),55);
            Item("II",kit.primary==null?null:kit.secondary,1);
            Type(T("Pancerz  ","Armor  ")+kit.armor+"/6     "+T("Moduły  ","Modules  ")+kit.modules,
                x,-67,485,53,28,Pale,A.Center);
            string label=selected?T("AKTYWNY","ACTIVE"):
                locked?T("WYMAGANY POZ. ","REQUIRES LV. ")+kit.required:
                empty?T("KOPIUJ I UŻYJ","COPY AND USE"):T("UŻYJ","EQUIP");
            Press("Preset."+index,label,x,-171,481,99,()=>{
                if(!cover || !cover.gameObject.activeInHierarchy || bag.role!=pilot || bag.ActivePreset!=active)return;
                if(bag.SwitchPreset(index,Level))SaveLoadout();
                else Draw(5);
            },selected,!locked && !selected && !empty,30).interactable=!selected && !locked;
        }
        Type(T("Kopiowanie zapisuje układ. Oba zestawy korzystają z tych samych przedmiotów.",
            "Copying saves the layout. Both loadouts use the same owned items."),
            0,-301,1655,66,27,Pale,A.Center,false);
    }
}
}
