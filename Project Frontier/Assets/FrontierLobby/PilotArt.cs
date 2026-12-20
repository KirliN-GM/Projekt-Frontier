using UnityEngine;
using UnityEngine.UI;

public static class PilotArt
{
    public const string Key="Frontier_LocalAvatar";
    public static int Selected=>Mathf.Clamp(PlayerPrefs.GetInt(Key,0),0,23);
    static readonly string[] Pl={"Hełm","Napierśnik","Buty","Rękawice","Spodnie","Plecak"};
    static readonly string[] En={"Helmet","Chestplate","Boots","Gloves","Leggings","Backpack"};
    static readonly string[] Sets={"Vega","Orion","Sirius","Nova","Helios","Eclipse"};
    public static string Piece(int type,int grade)=>LocalGameSettings.Text(Pl[type],En[type])+" "+Sets[grade];
    static Texture2D faces,kit;
    public static void Draw(RectTransform rect,int slot)
    {
        if(!faces)faces=Resources.Load<Texture2D>("FrontierFaces");
        if(slot>=36 && !kit)kit=Resources.Load<Texture2D>("FrontierKit");
        var image=rect.GetComponent<RawImage>()??rect.gameObject.AddComponent<RawImage>();
        image.raycastTarget=false;
        image.texture=slot<36?faces:kit;
        int cell=slot<36?slot:slot-36;
        float rows=slot<36?6:4;
        float top=cell/6/rows,bottom=(cell/6+1)/rows;
        // Last two rows on the portrait sheet differ slightly in height.
        if(slot>=24 && slot<30)bottom=.818f;
        if(slot>=30 && slot<36)top=.818f;
        image.uvRect=new Rect(cell%6/6f+.002f,1-bottom+.002f,1/6f-.004f,bottom-top-.004f);
    }
}

public sealed partial class SoloMenu
{
    void Portraits(int sheet)
    {
        ClearPage();
        for(int i=0;i<12;i++)
        {
            int id=sheet*12+i;
            var frame=Box("Portrait "+id,page);
            frame.sizeDelta=new Vector2(100,100);
            frame.anchoredPosition=new Vector2((i%6-2.5f)*106,89-106*(i/6));
            var btn=frame.gameObject.AddComponent<Button>();
            btn.targetGraphic=Plate(frame,id==PilotArt.Selected?new Color32(56,240,201,255):PanelColor);
            var view=Box("Face",frame);
            view.sizeDelta=new Vector2(92,92);
            PilotArt.Draw(view,id);
            btn.onClick.AddListener(()=>{
                PlayerPrefs.SetInt(PilotArt.Key,id);
                PlayerPrefs.Save();
                var top=GameObject.Find("Pilot portrait");
                if(top)PilotArt.Draw((RectTransform)top.transform,id);
                Profile();
            });
        }
        AddButton(page,T("Wróć","Back"),-208,-114,164,Profile,19,45);
        Label(page,$"{sheet+1} / 2",20,-114,40);
        AddButton(page,sheet==0?T("Dalej","Next"):T("Poprzednie","Previous"),208,-114,175,()=>Portraits(1-sheet),19,45);
    }

    void ArmorPage(int tier, ArmorWeight? weight=null)
    {
        ClearPage();
        var stock=progression.Stock;
        stock.PrepareArmor();
        int legacy=stock.armor[tier];
        for(int i=0;i<6;i++)legacy-=stock.Pieces(i,tier);
        var counts=new int[6];
        int total=0;
        foreach(var part in stock.outfits){
            if(part.grade!=tier || (weight.HasValue && part.weight!=weight.Value))continue;
            counts[part.type]++;
            total++;
        }
        var header=Box("Armor tier",page);
        header.sizeDelta=new Vector2(335,40);
        header.anchoredPosition=new Vector2(-151,136);
        Line(header,(Grade)tier+"  ×"+(weight.HasValue?total:stock.armor[tier])+"   /   "+LevelHint(LootRules.MinimumLevel((Grade)tier)),0,19,Tints[tier]);
        CategoryButton(page,WeightTitle(weight),175,136,278,()=>ArmorPage(tier,NextWeight(weight)));
        for(int i=0;i<6;i++)
        {
            var tile=Box("Armor "+i,page);
            tile.sizeDelta=new Vector2(204,99);
            tile.anchoredPosition=new Vector2((i%3-1)*212,65-104*(i/3));
            Plate(tile,new Color32(18,33,49,255),false);
            var icon=Box("Piece",tile);
            icon.anchoredPosition=new Vector2(-32,13);
            icon.sizeDelta=new Vector2(70,70);
            PilotArt.Draw(icon,24+i*6+tier);
            var amount=Box("Owned",tile);
            amount.sizeDelta=new Vector2(98,36);
            amount.anchoredPosition=new Vector2(49,12);
            Label(amount,"×"+counts[i],21,0,35).color=Tints[tier];
            Label(tile,PilotArt.Piece(i,tier),17,-34,27);
        }
        AddButton(page,"<",-262,-123,91,()=>ArmorPage((tier+5)%6,weight),24,43);
        AddButton(page,">",262,-123,91,()=>ArmorPage((tier+1)%6,weight),24,43);
        AddButton(page,T("Magazyn","Storage")+(legacy>0?T("   •   Stare części ","   •   Legacy parts ")+legacy:""),0,-123,380,()=>StockPage(tier),18,43);
    }
}
