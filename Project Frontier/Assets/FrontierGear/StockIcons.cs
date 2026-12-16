using UnityEngine;
using UnityEngine.UI;

public static class StockIcons
{
    // Eight slots per grade, seven for Mythic. Keep the order stable in saved games.
    static readonly (int tile,string pl,string en)[] entries = {
        (24,"Złom","Scrap"),
        (0,"Folia izolacyjna","Insulation"),
        (4,"Blok stalowy","Steel block"),
        (7,"Drut","Wire"),
        (12,"Sztaba","Ingot"),
        (14,"Pył mineralny","Mineral dust"),
        (22,"Włókna","Fibers"),
        (25,"Rury","Pipes"),
        (13,"Stopy","Alloys"),
        (1,"Włókno węglowe","Carbon fiber"),
        (5,"Pianka","Foam"),
        (6,"Płyty tytanowe","Titanium plates"),
        (8,"Siatka","Mesh"),
        (21,"Cement","Cement"),
        (23,"Miedź","Copper"),
        (28,"Kompozyt","Composite"),
        (29,"Obwody","Circuits"),
        (3,"Łącznik","Coupling"),
        (9,"Ceramika","Ceramics"),
        (11,"Panel","Panel"),
        (20,"Światłowód","Optical fiber"),
        (26,"Matryca","Matrix"),
        (27,"Membrana","Membrane"),
        (37,"Zaczep","Clasp"),
        (30,"Rdzenie","Cores"),
        (2,"Moduł danych","Data module"),
        (15,"Ruda słoneczna","Solar ore"),
        (18,"Nanowęgiel","Nanocarbon"),
        (31,"Emiter","Emitter"),
        (33,"Serwomotor","Servo motor"),
        (34,"Skaner","Scanner"),
        (35,"Czujnik","Sensor"),
        (16,"Kryształy","Crystals"),
        (10,"Kriolód","Cryo ice"),
        (17,"Kobalt","Cobalt"),
        (32,"Sonda","Probe"),
        (36,"Magnes","Magnet"),
        (38,"Zestaw napraw","Repair kit"),
        (39,"Oświetlacz","Headlamp"),
        (42,"Katalizator","Catalyst"),
        (19,"Antymateria","Antimatter"),
        (40,"Stabilizator","Stabilizer"),
        (41,"Nanopasta","Nanopaste"),
        (43,"Procesor","Processor"),
        (44,"Napęd jonowy","Ion drive"),
        (45,"Moduł bazy","Base module"),
        (46,"Sejf danych","Data vault"),
    };
    public static int Count(int grade) => grade == 5 ? 7 : 8;
    public static string Name(int slot) => LocalGameSettings.Text(entries[slot].pl,entries[slot].en);
    static Texture2D sheet;
    public static void Draw(RectTransform rect,int slot)
    {
        if(!sheet) sheet=Resources.Load<Texture2D>("MaterialAtlas");
        var image=rect.gameObject.AddComponent<RawImage>();
        image.raycastTarget=false;
        image.texture=sheet;
        int tile=entries[slot].tile;
        int cell=tile<40 ? tile : tile==46 ? 54 : tile+4;
        float x=94+112.5f*(cell%10), y=56+112.5f*(cell/10);
        image.uvRect=new Rect((x-53)/1200f,1-(y+53)/675f,106/1200f,106/675f);
    }
}
