namespace Frontier.Campaign
{
using UnityEngine;

// Local distances measured from the landing apron. The scenery, patrols,
// collision boundaries, checkpoints and readout all use this same route.
public static class ColonyPath
{
    static int Map => MissionTravel.Map;
    public static int SectorCount(int map) => map switch { 1 or 2 => 5, 3 => 10, 4 or 5 => 6, >=11 => SectorCount(10), _ => map+2 };
    public static int Count => SectorCount(Map);
    public static int End => Count*50+20;
    public static int Final => (Count-1)*50;
    public static bool Arena(int sector) => sector==Count || Map==3 && sector==5;
    public static bool Fork(int sector) => Fork(Map,sector);
    internal static bool Fork(int map,int sector) => map>=6 ? sector<SectorCount(map) && sector%3==0 : map==3 ? sector==3 || sector==7 : map==4 ? sector==3 || sector==4 : sector==4;
    public static float Center(float z) => ColonyTraversal.Bend(z);
    // Flaring both verges opens a pair of flanking bays in each combat
    // sector. A level collar on either end preserves door seals, hydraulic
    // press and arena approaches. Every mesh and collider samples Width.
    public static float Width(float z)
    {
        float original=LegacyWidth(z);
        if(z<0 || z>=Final || (Map==3 && z>=200 && z<250))return original;
        float depth=z%50;
        int sector=(int)(z/50);
        int profile=Map>=11?10:Map;
        float reach=6f+((profile+sector)%3);
        float flare=Mathf.InverseLerp(3,14,Mathf.Min(depth,50-depth));
        return original+Mathf.SmoothStep(0,reach,flare);
    }
    internal static float LegacyWidth(float z)
    {
        float open=Mathf.InverseLerp(Final-14,Final-2,z);
        if(Map==3) open=Mathf.Max(open, Mathf.InverseLerp(38,25,Mathf.Abs(z-225)));
        float span=Map>=6?14+2.6f*Mathf.Pow(Mathf.Sin(z*Mathf.PI/50),2):Map==3?15:14;
        float width=Mathf.Lerp(span,21,Mathf.SmoothStep(0,1,open));
        // Match Nexus at every cross-section without displacing the settlement grid.
        float offset=Map>=11?ColonyTraversal.RouteBend(10,z):Center(z);
        return Mathf.Min(width,23.8f-Mathf.Abs(offset));
    }
    // Stagger the pairs together with their cover. Preserve the outside lane.
    public static int Side(int sector) => ((sector+(Map>=6?Map:0))%2==1?-1:1);
    public static float Cover(int sector,bool first)
    {
        float offset=Map<6?5:3.85f+.79f*((sector*3+Map+(first?0:1))%5);
        return (first?1:-1)*Side(sector)*offset;
    }
    public static Vector3 Point(float z,float lateral=0) =>
        new Vector3(Center(z)+lateral,1+ColonyTraversal.Height(z),DuneWorld.Origin+z);

    static readonly string[][] pl={
        new[]{"Szyb światła","Dom pomp","Zalane kwatery","Osadniki","Wirnik","Dno zbiornika","Galeria turbin","Korona zapory","Wrota rdzenia","Przelew"},
        new[]{"Dok kurierski","Ogrody","Rozdzielnia","Hala balastowa","Galeria","Antena"},
        new[]{"Osiedle","Hydroponika","Warsztat","Tunel","Schron","Drzewo życia"},
        new[]{"Lodowiec","Stacja polarna","Hangar sond","Szczelina","Łączność","Kriokomory","Latarnia","Serce lodu"},
        new[]{"Kaldera","Chłodnia","Stalownia","Suwnice","Piec łukowy","Kratery","Rozlewnia","Komin","Tygiel"},
        new[]{"Port orbitalny","Złomowisko","Dok C","Mostek","Sterówka","Rój wraków","Pas orbitalny","Rampa","Maszt","Drednot"},
        new[]{"Wejście","Źródło","Gaj","Staw","Krypta","Jezioro","Zarodniki","Laboratorium","Zatoka","Świetliki","Krąg grzybni"},
        new[]{"Próg","Archiwum","Satelity","Zwornik","Wieże","Matryca","Sygnał","Zegar","Pierścień","Przekaźnik","Pieczęć","Osobliwość"},
        new[]{"Przedmieście","Kantyna","Trakt","Składnica","Przychodnia","Pasaż","Sypialnie","Brama serwisowa","Warsztaty","Garaże","Osadniki","Złomowisko"},
        new[]{"Śluza","Biura","Izolatka","Apteka","Sala operacyjna","Laboratorium","Serwerownia","Szyb serwisowy","Magazyn","Kantyna","Sterownia","Rdzeń Heliosa"},
        new[]{"Śluza","Waga","Przenośniki","Rozdzielnia","Hala dronów","Chłodnia","Stacja zasilania","Szyb serwisowy","Piece","Lej zasypowy","Sterownia","Tygiel Ferrum"},
        new[]{"Pasaż X47","Most kurierów","Stacja sygnałowa","Nocny targ","Podstacja","Tarasy","Kładka metra","Zaułek serwisowy","Ogrody neonów","Pętla tramwaju","Radiowęzeł","Plac syren"},
        new[]{"Maszt SOS","Most zaworów","Magazyn ogniw","Agregaty","Most dowodzenia","Nasłuch","Przeprawa dronów","Wymiennik","Kriokomora A","Kriokomora B","Lądowisko","Gniazdo Szronu"},
        new[]{"Zbrojownia","Most odpraw","Skład amunicji","Estakada","Przepompownia","Pomost dronów","Akumulatorownia","Prasa","Most archiwum","Dyspozytornia","Galeria anten","Plac konwoju"}
    };
    static readonly string[][] en={
        new[]{"Sun shaft","Pump house","Flooded quarters","Filters","The rotor","Reservoir","Turbines","The dam","Core gate","Spillway"},
        new[]{"Courier dock","Gardens","Switchyard","Ballast hall","Skywalk","Antenna"},
        new[]{"Settlement","Hydroponics","Workshop","Tunnel","Shelter","Heart tree"},
        new[]{"Glacier","Polar station","Probe bay","Crevasse","Comms","Cryo pods","Beacon","Heart of ice"},
        new[]{"Caldera","Cooling plant","Steelworks","Cranes","Arc furnace","Craters","Casting line","Chimney","Crucible"},
        new[]{"Orbital port","Scrapyard","Dock C","Bridge","Helm","Debris field","Orbital belt","Ramp","Mast","Dreadnought"},
        new[]{"Mouth","Spring","Grove","Pond","Crypt","Lake","Spore beds","Laboratory","Cove","Fireflies","Fungal ring"},
        new[]{"Threshold","Archive","Satellites","Keystone","Towers","Matrix","Signal","Clock","Ring","Repeater","Seal","Singularity"},
        new[]{"Outskirts","Canteen","Highway","Warehouse","Infirmary","Arcade","Dormitories","Service gate","Workshops","Garages","Settling tanks","Scrapyard"},
        new[]{"Airlock","Offices","Quarantine","Pharmacy","Operating theatre","Laboratory","Server room","Service shaft","Depot","Canteen","Control room","Helios core"},
        new[]{"Intake","Weighbridge","Conveyors","Switchyard","Drone hall","Cooling plant","Power station","Service shaft","Furnaces","Hopper","Control room","Ferrum crucible"},
        new[]{"X47 arcade","Courier bridge","Signal station","Night market","Substation","Terraces","Metro crossing","Service alley","Neon gardens","Tram terminus","Broadcast tower","Siren square"},
        new[]{"SOS mast","Valve bridge","Cell depot","Generators","Command bridge","Listening post","Drone crossing","Heat exchanger","Cryo ward A","Cryo ward B","Landing pad","Frost nest"},
        new[]{"Armory","Dispatch bridge","Ammo store","Overpass","Pump hall","Drone gantry","Battery room","Press","Archive bridge","Dispatch office","Antenna gallery","Convoy yard"}
    };
    public static string Title(int area,bool english) => (english?en:pl)[Map-3][area-1];
    static string T(string pl,string en) => LocalGameSettings.Text(pl,en);
    public static string Goal(int area,bool duel)
    {
        if(Map>=6) return duel ? T("BOSS","BOSS") : T("Dotrzyj na arenę","Reach the arena");
        if (duel) return Map==3 ? (area==5 ? T("PRASA","PRESS") : T("STRAŻNIK","WARDEN")) :
            Map==4 ? T("GROM","STORM") : T("MATKA","MOTHER");
        if(Fork(area)) return T("Wybierz drogę wokół instalacji","Take either route past the station");
        if(Map==3) return area<5 ? T("Dotrzyj do wirnika pomp","Reach the pump rotor") :
            T("Przejdź do komory przelewowej","Reach the spillway");
        return Map==4 ? T("Przejmij antenę nad burzą","Retake the antenna") :
            T("Odszukaj serce kolonii","Find the heart of the colony");
    }
    public static string Boss(int sector) => BossName(Map,sector);
    public static string BossName(int id,int sector=0) => id switch {
        1=>"Regent",2=>T("Królowa Szczeliny","Rift Queen"),6=>T("Lewiatan","Leviathan"),
        7=>T("Hefajstos","Hephaestus"),8=>T("Złomiarz","Scrapper"),9=>T("Grzybnia","Mycelium"),
        10=>T("Arbiter","Arbiter"),11=>T("Nadzorca","Overseer"),12=>T("Kustosz","Curator"),13=>T("Wytapiacz","Smelter"),14=>T("Syreniarz","Siren Keeper"),
        16=>T("Komendant","Commandant"),
        15=>T("Strażnik Szronu","Frost Warden"), _=>id==3 ?
        (sector==5?T("Prasa","Hydraulic press"):T("Strażnik Głębin","Deep Guardian")) :
        id==4?T("Gromowładca","Storm Lord"):T("Matka Korzeni","Root Mother") };
}
}
