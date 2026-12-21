using UnityEngine;
using static FoeCatalog;

// The keypad is oriented along the locked line of fire. 5 is the pilot at
// wind-up, 2 faces the caster, 8 leads away. Never reacquire on the echo.
internal sealed class BossMove : Move
{
    readonly string cells;
    readonly BossMove echo;
    readonly string cuePL,cueEN,echoPL,echoEN;
    internal BossMove(string pl,string en,string cells,BossMove echo=null)
        :base(Style.Blast,pl,en,36,echo==null?1.72f:1.85f,echo==null?1:2,1.77f,echo==null?19:12,interval:1.12f)
    {
        this.cells=cells;
        this.echo=echo;
        var prefix=echo==null?"II  ":"III  ";
        cuePL=prefix+pl+" · "+Escape(true);
        cueEN=prefix+en+" · "+Escape(false);
        if(echo!=null)
        {
            echoPL="III  Echo · "+echo.Escape(true);
            echoEN="III  Echo · "+echo.Escape(false);
        }
    }
    string Escape(bool pl)=>!cells.Contains("8")?(pl?"od bossa":"back away"):
        !cells.Contains("2")?(pl?"do bossa":"move closer"):(pl?"w bok":"sidestep");
    internal string Hint(int beat)=>beat==0?LocalGameSettings.Text(cuePL,cueEN):LocalGameSettings.Text(echoPL,echoEN);
    internal string Counter=>echo==null?Escape(!LocalGameSettings.English):
        Escape(!LocalGameSettings.English)+LocalGameSettings.Text(", potem ",", then ")+echo.Escape(!LocalGameSettings.English);

    internal int Place(Vector3[] zones,Vector3 aim,Vector3 axis,int beat)
    {
        string pattern=beat==0?cells:echo.cells;
        Vector3 right=Vector3.Cross(Vector3.up,axis);
        for(int i=0;i<pattern.Length;i++)
        {
            int k=pattern[i]-'1';
            zones[i]=aim+(right*(k%3-1)+axis*(k/3-1))*(1.74f*width);
        }
        return pattern.Length;
    }

#if UNITY_EDITOR
    internal void Verify(System.Collections.Generic.HashSet<string> patterns)
    {
        if(!patterns.Add(cells))throw new System.Exception("Repeated boss pattern "+pl);
        var zones=new Vector3[9];
        for(int n=0;n<count;n++)
        {
            string grid=n==0?cells:echo.cells;
            Vector3 axis=Vector3.left,center=new Vector3(17,2,31);
            int size=Place(zones,center,axis,n);
            Vector3 exit=!grid.Contains("8")?axis:!grid.Contains("2")?-axis:Vector3.forward;
            if(size<3 || size>9 || !grid.Contains("5") || exit==Vector3.forward && grid.Contains("4"))
                throw new System.Exception("Invalid boss grid "+pl);
            for(int i=0;i<size;i++)
            {
                if(i>0 && grid[i-1]>=grid[i] || (zones[i]-center-exit*width*1.5f).magnitude<=width)
                    throw new System.Exception("Blocked exit "+pl);
            }
        }
    }
#endif
}

internal sealed class BossPhases
{
    internal readonly Move[] specials;
    readonly Move[] second,third;
    BossPhases(int map,string pl,string en,string grid,string finalPL,string finalEN,string finalGrid)
    {
        var k=Bosses[map-1].kit;
        var a=new BossMove(pl,en,grid);
        var b=new BossMove(finalPL,finalEN,finalGrid,a);
        specials=new Move[]{a,b};
        second=new Move[]{a,k[0],k[1],k[2],k[3]};
        third=new Move[]{b,k[0],k[1],a,k[2],k[3]};
    }
    internal Move[] Rotation(int stage)=>stage==1?second:third;
    internal static int Stage(float integrity)=>integrity<=.33334f?2:integrity<=.66667f?1:0;
    internal static BossPhases For(int id,int map)
    {
        if(map<1 || map>all.Length || Bosses[map-1].id!=id)
            map=1+System.Array.FindIndex(Bosses,b=>b.id==id);
        return all[map-1];
    }
    static readonly BossPhases[] all={
        new(1,"Korona","Crown","12456","Dekret","Decree","45789"),
        new(2,"Kły","Fangs","12589","Zatrzaśnięcie","Snap","13456"),
        new(3,"Przypływ","High tide","456789","Wir","Whirlpool","12358"),
        new(4,"Grom","Thunder","2589","Piorun","Lightning","123456"),
        new(5,"Ciernie","Thorns","13578","Splot","Tangle","124569"),
        new(6,"Fala","Breaker","12356","Odpływ","Undertow","1456789"),
        new(7,"Młot","Hammer","1258","Kuźnia","Forge","345678"),
        new(8,"Imadło","Vise","345689","Prasa złomu","Crusher","123457"),
        new(9,"Zarodniki","Spores","123579","Rozkwit","Bloom","14589"),
        new(10,"Wyrok","Verdict","14568","Egzekucja","Execution","125789"),
        new(11,"Kordon","Cordon","23456","Obława","Manhunt","1345789"),
        new(12,"Pieczęć","Seal","1345689","Skarbiec","Vault","123589"),
        new(13,"Żużel","Dross","2578","Wylew","Overflow","1345679"),
        new(14,"Akord","Chord","3456789","Rezonans","Resonance","1235789"),
        new(15,"Kra","Ice floe","12345679","Zawieja","Whiteout","13456789"),
        new(16,"Blokada sektora","Sector lockdown","123578","Pełny ostrzał","Full barrage","1234567")
    };
#if UNITY_EDITOR
    internal static void Verify(System.Collections.Generic.HashSet<string> pl,System.Collections.Generic.HashSet<string> en)
    {
        if(all.Length!=Bosses.Length || Stage(.67f)!=0 || Stage(2f/3)!=1 || Stage(.34f)!=1 || Stage(1f/3)!=2)
            throw new System.Exception("Boss phase thresholds");
        var grids=new System.Collections.Generic.HashSet<string>();
        for(int i=0;i<all.Length;i++)
        {
            var profile=For(Bosses[i].id,i+1);
            for(int stage=1;stage<=2;stage++)
            {
                var moves=profile.Rotation(stage);
                var special=(BossMove)profile.specials[stage-1];
                if(moves[0]!=special || special.count!=stage || !pl.Add(special.pl) || !en.Add(special.en))
                    throw new System.Exception("Boss phase opener "+i);
                foreach(var move in Bosses[i].kit)
                    if(System.Array.IndexOf(moves,move)<0)throw new System.Exception("Lost technique "+move.pl);
                special.Verify(grids);
            }
        }
    }
#endif
}
