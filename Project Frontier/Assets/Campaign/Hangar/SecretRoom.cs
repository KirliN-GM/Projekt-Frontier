namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;
using static UnityEngine.Mathf;

// A single vault belongs to the current sortie, never to the persistent menu.
// Supplies enter the normal salvage pool and are saved with the round chest.
[DisallowMultipleComponent]
public sealed class SecretRoom : MonoBehaviour
{
    static readonly Color32 Steel=new(122,137,143,255), Dark=new(33,41,50,255),
        Amber=new(227,152,52,255), Mint=new(72,246,193,35), Black=new(25,26,32,255);
    static Vector3 P(float x,float y,float z)=>new(x,y,z);
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);
    PlayerHealth hero;
    PlayerProgression pilot;
    HangarRoutes grid;
    Material metal;
    Transform shutter, roof, lid, cores;
    BoxCollider seal,ceiling;
    RectTransform prompt;
    TextMeshProUGUI label;
    int map,lastLine;
    bool opened,claimed;
    float scan,lift,unlock,stamp;
    int Supply=>8+map*2;
    static int Obstacles=>LayerMask.GetMask("ArenaObstacle");

    internal static void Install(PlayerHealth player,HangarRoutes routes)
    {
        if(!player || !routes || FindAnyObjectByType<SecretRoom>())return;
        Physics.SyncTransforms();
        var go=new GameObject("Hidden stockroom");
        var room=go.AddComponent<SecretRoom>();
        room.hero=player;
        room.pilot=player.GetComponent<PlayerProgression>();
        room.grid=routes;
        room.map=MissionTravel.Map;
        if(!room.Site())
        {
            Debug.LogError("Frontier / No accessible hidden stockroom site / "+room.map);
            Destroy(go);
            return;
        }
        room.Build();
        Physics.SyncTransforms();
        routes.RefreshArea(new Bounds(go.transform.position,P(5,8,5)));
    }

    // Only use a level, empty shoulder. Reserve clearance on every side,
    // a walkable approach to the scanner, and space for every existing post.
    bool Site()
    {
        int mask=Obstacles;
        var props=FindObjectsByType<FieldProp>(FindObjectsInactive.Include,FindObjectsSortMode.None);
        bool Clear(Vector3 pos,float yaw)
        {
            var facing=Quaternion.Euler(0,yaw,0);
            Vector3 outward=facing*Vector3.back;
            float y=pos.y;
            if(Physics.CheckBox(pos+Vector3.up*(1.9f-y*.5f),P(3.77f,1.81f+y*.5f,3.77f),
                facing,mask,QueryTriggerInteraction.Ignore))return false;
            if(Physics.CheckBox(pos+outward*4.85f+Vector3.up,P(1.33f,.92f,2.4f),
                facing,mask,QueryTriggerInteraction.Ignore))return false;
            foreach(var item in props)
                if(item && (item.transform.position-pos).sqrMagnitude<7*7)return false;
            foreach(var unit in EnemyMovement.Units)
            {
                if(!unit)continue;
                var d=unit.transform.position-pos;
                if(Abs(d.x)<3.9f && Abs(d.z)<3.9f)return false;
            }
            transform.SetPositionAndRotation(pos,facing);
            return true;
        }
        if(map==1)
        {
            // The first hall uses world XZ. The next halls turn east.
            foreach(int z in new[]{152,104,60})
                for(int offset=0;offset<=11;offset++)
                for(int sign=-1;sign<=1;sign+=2)
                {
                    float x=sign*(z==152?9.6f:z==104?7.7f:6.7f);
                    if(Clear(ShipMission.East(x,z+offset),sign<0?0:180) ||
                        Clear(ShipMission.East(x,z-offset),sign<0?0:180))return true;
                }
            for(int z=-27;z<=27;z+=2)
            for(int s=-1;s<=1;s+=2)
                if(Clear(P(s*17,0,z),s*90))return true;
            return false;
        }
        float Height(float z)=>map==2?KhepriRoute.Floor(z):ColonyTraversal.Height(z);
        bool Bank(float z)
        {
            float y=Height(z);
            if(Abs(Height(z-3.5f)-y)>.045f || Abs(Height(z+3.5f)-y)>.045f)return false;
            float centre=map==2?DuneWorld.Center(z):ColonyPath.Center(z);
            float width=map==2?DuneWorld.HalfWidth(z):ColonyPath.Width(z);
            for(int i=0;i<2;i++)
            {
                int s=(i+map)%2==0?1:-1;
                for(float x=width-4.25f;x>=9.3f;x-=1.25f)
                    if(Clear(P(centre+s*x,y,DuneWorld.Origin+z),90*s))return true;
            }
            return false;
        }
        int limit=map==2?182:ColonyPath.Final-10;
        int offsetStart=(map*37+limit/3)%(limit-18);
        for(int i=0;i<limit-18;i++)
        {
            int z=18+(offsetStart+i)%(limit-18);
            if(map>=3 && ColonyPath.Arena(1+z/50))continue;
            if(Bank(z))return true;
        }
        // Keep a reserve on the rear landing apron for dense future layouts.
        for(int z=-8;z<=8;z+=2)if(Bank(z))return true;
        return false;
    }

    BoxCollider Wall(Vector3 centre,Vector3 size)
    {
        // The pursuit grid samples at world y=1 even on raised crossings.
        var box=gameObject.AddComponent<BoxCollider>();
        float rise=transform.position.y;
        box.center=centre-Vector3.up*(rise*.5f);
        box.size=size+Vector3.up*rise;
        return box;
    }

    void Build()
    {
        gameObject.layer=LayerMask.NameToLayer("ArenaObstacle");
        bool indoor=CampaignRules.Indoor(map);
        Color32 darkPanel=indoor?new Color32(58,72,88,255):new Color32(115,81,62,255);
        Color32 paint=Color32.Lerp(darkPanel,MissionTravel.Accent(map),.38f);
        Color32 lamp=MissionTravel.Accent(map);lamp.a=36;
        metal=new Material(Resources.Load<Shader>("ColonyWorks")){name="Salvage lock"};
        metal.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        metal.SetColor("_Mist",darkPanel);
        var shell=new ColonyMesh(4096);
        shell.Box(P(0,.026f,0),P(4.44f,.052f,4.44f),Dark);
        for(int i=-2;i<=2;i++)
        {
            shell.Box(P(i*.79f,.054f,0),P(.76f,.023f,3.93f),darkPanel);
            shell.Box(P(i*.79f,1.71f,2),P(.74f,3.3f,.18f),paint);
        }
        Wall(P(0,1.73f,2.065f),P(4.4f,3.46f,.29f));
        shell.Box(P(0,1.73f,2.12f),P(4.4f,3.46f,.17f),Dark);
        for(int s=-1;s<=1;s+=2)
        {
            Wall(P(s*2.06f,1.73f,0),P(.28f,3.46f,4.4f));
            Wall(P(s*1.63f,1.73f,-2.05f),P(1.14f,3.46f,.3f));
            shell.Box(P(s*2.06f,1.73f,0),P(.25f,3.46f,4.4f),Dark);
            for(int j=-2;j<=2;j++)
            {
                shell.Box(P(s*2.06f,1.69f,j*.79f),P(.29f,2.99f,.74f),darkPanel);
                shell.Box(P(s*2.06f,1.69f,j*.79f),P(.307f,2.69f,.51f),paint);
                shell.Box(P(s*1.98f,3.46f,j*.79f),P(.44f,.13f,.72f),Steel);
            }
            for(int j=-1;j<=1;j+=2)
            {
                shell.Box(P(s*2,1.73f,j*2.03f),P(.42f,3.5f,.39f),Steel);
                for(int k=0;k<4;k++)
                    shell.Box(P(s*2,.24f+k*.28f,j*2.03f),P(.44f,.14f,.41f),k%2==0?Black:Amber);
            }
            shell.Box(P(s*1.61f,1.73f,-2.05f),P(1.07f,3.46f,.28f),darkPanel);
            shell.Box(P(s*1.21f,1.65f,-2.21f),P(.14f,2.99f,.14f),Black);
            shell.Box(P(s*1.21f,1.65f,-2.288f),P(.043f,1.64f,.023f),lamp);
            for(int j=0;j<7;j++)
                shell.Box(P(s*1.59f,1.02f+j*.14f,-2.22f),P(.40f,.07f,.04f),Steel);
            shell.Box(P(s*.92f,.077f,-1.34f),P(.056f,.016f,1.18f),Mint);
            for(int j=-1;j<=1;j++)
                shell.Beam(P(s*.57f,.061f,-2.86f+j*.27f),P(0,.061f,-2.6f+j*.27f),.085f,.018f,j==0?lamp:Amber);
            // Insulated tanks, cap collars and conduits behind the coffer.
            Wall(P(s*1.42f,.91f,1.32f),P(.61f,1.82f,.62f));
            shell.Drum(P(s*1.42f,.09f,1.32f),.32f,.32f,1.48f,Steel);
            shell.Drum(P(s*1.42f,1.57f,1.32f),.32f,.14f,.17f,Amber);
            shell.Pipe(P(s*1.42f,1.73f,1.32f),P(s*1.42f,1.97f,1.91f),.068f,Black);
            for(int j=0;j<=2;j++)shell.Drum(P(s*1.42f,.21f+j*.6f,1.32f),.33f,.33f,.08f,Black);
        }
        shell.Box(P(0,3.31f,-2.05f),P(2.4f,.3f,.32f),Dark);
        shell.Box(P(0,3.29f,-2.23f),P(.81f,.066f,.05f),lamp);
        shell.Bake(transform,"Service shed",metal);
        seal=Wall(P(0,1.73f,-2.05f),P(2.18f,3.46f,.29f));
        var lockMesh=new ColonyMesh(920);
        for(int i=0;i<13;i++)
        {
            lockMesh.Box(P(0,-.13f-.24f*i,0),P(2.16f,.234f,.23f),i%4==0?Steel:darkPanel);
            lockMesh.Box(P(0,-.20f-.24f*i,-.126f),P(2.13f,.041f,.04f),Dark);
        }
        lockMesh.Box(P(0,-1.55f,-.15f),P(.54f,.54f,.09f),Black,Quaternion.Euler(0,0,45));
        lockMesh.Box(P(0,-1.55f,-.22f),P(.17f,.17f,.053f),lamp,Quaternion.Euler(0,0,45));
        shutter=lockMesh.Bake(transform,"Shutter",metal);
        shutter.localPosition=P(0,3.18f,-2.05f);
        // A jumper arriving from a nearby crate must not drop into the closed vault.
        ceiling=gameObject.AddComponent<BoxCollider>();
        ceiling.center=P(0,3.37f,0);
        ceiling.size=P(4.14f,.18f,4.14f);
        var cover=new ColonyMesh(1040);
        for(int j=0;j<14;j++)
        {
            cover.Box(P(0,0,-.15f-j*.289f),P(3.98f,.15f,.28f),j%4==0?Steel:paint);
            cover.Box(P(0,.072f,-.17f-j*.289f),P(3.7f,.035f,.055f),Dark);
        }
        cover.Box(P(0,.09f,-2.05f),P(1.08f,.095f,1.08f),Black,Quaternion.Euler(0,45,0));
        cover.Box(P(0,.18f,-2.05f),P(.56f,.095f,.56f),paint,Quaternion.Euler(0,45,0));
        cover.Box(P(0,.24f,-2.05f),P(.17f,.045f,.17f),lamp,Quaternion.Euler(0,45,0));
        roof=cover.Bake(transform,"Retractable shield",metal);
        roof.localPosition=P(0,3.36f,2.03f);
        BuildChest();
    }

    void BuildChest()
    {
        var box=new ColonyMesh(1300);
        box.Box(P(0,.14f,.98f),P(1.95f,.16f,1.31f),Black);
        box.Box(P(0,.48f,.98f),P(1.69f,.59f,1.05f),Steel);
        box.Box(P(0,.49f,.98f),P(1.71f,.34f,1.09f),Dark);
        box.Box(P(0,.56f,.98f),P(1.73f,.074f,1.12f),Mint);
        box.Box(P(0,.77f,.98f),P(1.62f,.046f,.92f),Black);
        Wall(P(0,.45f,.98f),P(1.84f,.76f,1.18f));
        for(int s=-1;s<=1;s+=2)
        {
            box.Box(P(s*.59f,.48f,.98f),P(.18f,.69f,1.15f),Amber);
            box.Box(P(s*.59f,.55f,.39f),P(.22f,.21f,.048f),Dark);
            box.Box(P(s*.59f,.55f,.36f),P(.088f,.10f,.034f),Mint);
            box.Pipe(P(s*.92f,.33f,.76f),P(s*.92f,.64f,1.18f),.074f,Black);
        }
        box.Bake(transform,"Recovery case",metal);
        var cap=new ColonyMesh(600);
        cap.Box(P(0,.1f,-.53f),P(1.76f,.24f,1.11f),Dark);
        cap.Box(P(0,.19f,-.53f),P(1.6f,.14f,.96f),Steel);
        cap.Box(P(0,.27f,-.53f),P(.48f,.045f,.48f),Black,Quaternion.Euler(0,45,0));
        cap.Box(P(0,.303f,-.53f),P(.21f,.03f,.21f),Mint,Quaternion.Euler(0,45,0));
        for(int s=-1;s<=1;s+=2)
            cap.Box(P(s*.59f,.15f,-.53f),P(.18f,.304f,1.15f),Amber);
        lid=cap.Bake(transform,"Hinged lid",metal);
        lid.localPosition=P(0,.81f,1.51f);
        var payload=new ColonyMesh(920);
        for(int i=-2;i<=2;i++)
        {
            var p=P(i*.276f,0,0);
            payload.Drum(p,.107f,.107f,.25f,i%2==0?Steel:Amber,8);
            payload.Drum(p+P(0,.25f,0),.09f,.09f,.1f,Mint,8);
            payload.Drum(p+P(0,.35f,0),.07f,.07f,.055f,Dark,8);
        }
        cores=payload.Bake(transform,"Reserve cells",metal);
        cores.gameObject.SetActive(false);
    }

    bool Scan(Vector3 feet,float seconds)
    {
        if(opened)return false;
        Vector3 p=transform.InverseTransformPoint(feet);
        bool inRange=Abs(p.x)<=1.69f && Abs(p.y)<.8f && p.z>=-4.43f && p.z<=-2.27f;
        scan=inRange?Min(1,scan+seconds):0;
        if(scan>=1)opened=true;
        return inRange;
    }
    void Lift(float t)
    {
        lift=Clamp01(t);
        float k=SmoothStep(0,1,lift);
        shutter.localScale=P(1,1-.963f*k,1);
        roof.localScale=P(1,1,1-.938f*k);
        if(lift<1 || !seal.enabled)return;
        var bounds=seal.bounds;
        seal.enabled=ceiling.enabled=false;
        grid.RefreshArea(bounds);
    }
    bool Collect(Vector3 feet,PlayerProgression visitor)
    {
        if(!opened || lift<1 || claimed || !visitor)return false;
        var p=transform.InverseTransformPoint(feet);
        if(Abs(p.x)>1.24f || Abs(p.y)>.82f || p.z<-.98f || p.z>.74f)return false;
        claimed=true;
        visitor.CollectCache(Supply);
        return true;
    }

    void LateUpdate()
    {
        var jobs=FieldJobs.For(hero);
        if(!hero || hero.IsDead || !jobs || jobs.Talking || MissionTravel.Busy ||
           ShuttleFlight.Active || Time.timeScale<=0)
        {
            if(!opened)scan=0;
            Hide();
            return;
        }
        var feet=hero.transform.position-Vector3.up;
        bool nearby=(feet-transform.position).sqrMagnitude<49;
        if(!opened)
        {
            bool detecting=Scan(feet,Time.deltaTime);
            if(!opened)
            {
                if(detecting)Show(1);
                else if(nearby)Show(2);
                else Hide();
                return;
            }
            HangarSignals.Emit(HangarSignals.Cue.Gate);
        }
        if(lift<1)Lift(lift+Time.deltaTime*1.35f);
        if(Collect(feet,pilot))
        {
            ScoutMotion.Interact(pilot,transform.position,true);
            stamp=Time.time+4;
            RewardSound.Play(gameObject);
        }
        if(claimed && unlock<1)
        {
            unlock=Min(1,unlock+Time.deltaTime*.62f);
            lid.localRotation=Quaternion.Euler(106*SmoothStep(0,1,Clamp01(unlock*2.35f)),0,0);
            cores.gameObject.SetActive(unlock>.27f && unlock<1);
            cores.localPosition=P(0,.55f+unlock*1.36f,.98f);
            cores.localScale=Vector3.one*Clamp01((1-unlock)*4);
        }
        if(claimed && Time.time<stamp)Show(4);
        else if(nearby && !claimed)Show(3);
        else Hide();
        if(claimed && Time.time>=stamp && unlock>=1)enabled=false;
    }

    void Hide()
    {
        if(prompt && prompt.gameObject.activeSelf)prompt.gameObject.SetActive(false);
    }

    void Show(int line)
    {
        if(!prompt)
        {
            var hud=FindAnyObjectByType<PlayerHealthHud>();
            if(!hud)return;
            var safe=hud.transform.Find("HUD Safe Area");
            if(!safe)return;
            var bg=new GameObject("Hidden stockroom / discovery",typeof(RectTransform),typeof(Image)).GetComponent<Image>();
            bg.raycastTarget=false;
            bg.color=new Color32(9,24,36,235);
            prompt=bg.rectTransform;
            prompt.SetParent(safe,false);
            prompt.anchorMin=prompt.anchorMax=new Vector2(.48f,.355f);
            prompt.sizeDelta=new Vector2(446,52);
            label=new GameObject("Signal",typeof(RectTransform),typeof(TextMeshProUGUI)).GetComponent<TextMeshProUGUI>();
            var r=label.rectTransform;
            r.SetParent(prompt,false);
            r.anchorMin=Vector2.zero;
            r.anchorMax=Vector2.one;
            r.sizeDelta=new Vector2(-24,-8);
            label.raycastTarget=false;
            label.alignment=TextAlignmentOptions.Center;
            label.enableAutoSizing=true;
            label.fontSizeMin=14;
            label.fontSizeMax=23;
            label.fontStyle=FontStyles.Bold;
            label.color=new Color32(136,246,214,255);
        }
        if(!prompt.gameObject.activeSelf)prompt.gameObject.SetActive(true);
        int part=FloorToInt(scan*10);
        int key=line*100+part+(LocalGameSettings.English?1000:0);
        if(lastLine==key)return;
        lastLine=key;
        label.text=line switch {
            1=>T("Skanowanie zamka   ","Scanning lock   ")+(10*part)+"%",
            2=>T("Słaby sygnał. Podejdź do panelu z rombem","Weak signal. Approach the diamond panel"),
            3=>T("Ukryty magazyn. Podejdź do skrzyni","Hidden stockroom. Approach the chest"),
            _=>T("Tajna skrytka   +","Hidden cache   +")+Supply+T(" mat. do skrzyni"," supplies for extraction")
        };
    }

    void OnDestroy()
    {
        if(prompt)Destroy(prompt.gameObject);
        foreach(var part in GetComponentsInChildren<MeshFilter>(true))
            if(part.sharedMesh)Destroy(part.sharedMesh);
        if(metal)Destroy(metal);
    }

#if UNITY_EDITOR
    // Exercise the real scanner and payout boundaries without touching the
    // player's progress, the RNG stream, or the physical state after the probe.
    internal static void VerifyLive()
    {
        int id=MissionTravel.Map;
        var room=FindAnyObjectByType<SecretRoom>();
        void Require(bool good,string where)
        {
            if(!good)throw new System.InvalidOperationException("Frontier / Stockroom / "+id+" / "+where);
        }
        Require(room && room.map==id && room.hero && room.grid && room.pilot && room.seal.enabled,"missing");
        Require(MissionTravel.Busy && !room.claimed && !room.opened,"survey state");
        var oldRandom=Random.state;
        var test=new GameObject("Cache / isolated career");
        test.SetActive(false);
        try
        {
            var pilot=PlayerProgression.TestCareer(test);
            Physics.SyncTransforms();
            Vector3 Feet(float z)=>room.transform.TransformPoint(P(0,0,z));
            bool Free(float z)=>!Physics.CheckCapsule(Feet(z)+Vector3.up*.51f,Feet(z)+Vector3.up*1.48f,
                .46f,Obstacles,QueryTriggerInteraction.Ignore);
            Require(Free(-3.6f) && !Free(-2.05f) && !room.Collect(Feet(-.8f),pilot),"initial seal");
            Require(room.Scan(Feet(-3.3f),.3f) && !room.opened &&
                !room.Scan(Feet(-5),1) && room.scan==0 && !room.Scan(Feet(3),1),"front entry only");
            Require(room.Scan(Feet(-3.3f),1) && room.opened,"scan");
            room.Lift(1);
            Physics.SyncTransforms();
            for(int i=1;i<=13;i++)Require(Free(-.5f-i*.39f),"walkway "+i);
            Require(!room.Collect(Feet(-2.33f),pilot) && room.Collect(Feet(-.77f),pilot) &&
                !room.Collect(Feet(-.74f),pilot) && pilot.DropCount==room.Supply,"sealed reward");
            Debug.Log($"Frontier / Stockroom / OK / {id} / {room.transform.position} / scanner, reveal, {pilot.DropCount} supplies once");
        }
        finally
        {
            Random.state=oldRandom;
            Destroy(test);
            room.scan=0;
            room.claimed=room.opened=false;
            room.seal.enabled=room.ceiling.enabled=true;
            room.Lift(0);
            Physics.SyncTransforms();
            room.grid.RefreshArea(room.seal.bounds);
        }
    }
#endif
}
}
