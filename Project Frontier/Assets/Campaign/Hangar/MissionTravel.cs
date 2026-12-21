namespace Frontier.Campaign
{
using System.Collections;
using TMPro;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

// All destinations share the player and UI in the launch scene. Reload only between
// worlds, never when crossing a sector, so the two sets of assets don't pile up.
public sealed partial class MissionTravel : MonoBehaviour
{
    public const int MapCount = 16;
    public static int Map {get; private set;} = 1;
    public static bool Planet => Map > 1;
    public static string Name(int map) => map switch {
        2 => "Khepri", 3 => "Nereida", 4 => "Stratos", 5 => "Eden-0",
        6 => "Borealis", 7 => "Vulcan", 8 => "Helix", 9 => "Lumen", 10 => "Nexus",
        11 => T("Rdzawy Azyl","Rusthaven"),
        12 => "Bastion Helios",
        16 => T("Czerwony Arsenał","Red Arsenal"),
        15 => T("Stacja Polarna","Polar Station"),
        14 => T("Nocny Pasaż","Night Arcade"),
        13 => T("Odlewnia Ferrum","Ferrum Foundry"),
        _ => "Frontier" };
    public static string Description(int map) => map switch {
        2 => T("Pustynna kolonia","Desert colony"),
        3 => T("Elektrownia","Hydro station"),
        4 => T("Miasto w chmurach","Sky city"),
        5 => T("Pierwsza kolonia","First colony"),
        6 => T("Stacja na lodowcu","Glacial research station"),
        7 => T("Wulkaniczna odlewnia","Volcanic foundry"),
        8 => T("Orbitalne wrakowisko","Orbital wreckyard"),
        9 => T("Świetliste jaskinie","Luminous caverns"),
        10 => T("Rdzeń obcych","Alien core"),
        11 => T("Osada złomiarzy","Salvage settlement"),
        12 => T("Dwupoziomowa stacja badawcza","Two-level research facility"),
        16 => T("Opuszczony magazyn broni","Abandoned weapons depot"),
        15 => T("Kompleks hibernacyjny pod lodem","Glacial cryostasis complex"),
        14 => T("Neonowa dzielnica handlowa","Neon market district"),
        13 => T("Podziemna fabryka dronów","Underground drone factory"),
        _ => T("Statek zwiadowczy","Scout ship") };
    public static Color32 Accent(int map) => map switch {
        2 => new Color32(255,185,111,255), 3 => new Color32(102,235,255,255),
        4 => new Color32(255,167,194,255), 5 => new Color32(178,242,135,255),
        6 => new Color32(144,253,228,255), 7 => new Color32(255,143,84,255),
        8 => new Color32(253,220,130,255), 9 => new Color32(204,166,255,255),
        10 => new Color32(255,116,146,255),
        11 => new Color32(250,173,105,255),
        12 => new Color32(129,212,255,255),
        16 => new Color32(252,90,64,255),
        15 => new Color32(104,248,241,255),
        14 => new Color32(255,109,204,255),
        13 => new Color32(255,195,55,255),
        _ => new Color32(150,207,255,255) };
    public static bool Busy {get; private set;}
    public static bool KeepProtection {get; private set;}
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    internal static void ResetDestination() { Map=1; Busy = KeepProtection = false; }

    public static void StartMap(bool planet, bool descent=false, bool protect=false)
    {
        StartMap(planet?2:1,descent,protect);
    }

    public static void StartMap(int map, bool descent=false, bool protect=false)
    {
        if (Busy || map<1 || map>MapCount) return;
        Busy=true;
        var go=new GameObject("Mission transfer",typeof(RectTransform),typeof(Canvas),typeof(CanvasGroup),typeof(GraphicRaycaster));
        DontDestroyOnLoad(go);
        var travel=go.AddComponent<MissionTravel>();
        travel.StartCoroutine(travel.Transfer(go,map,descent,protect));
    }
    static string T(string pl,string en) => LocalGameSettings.Text(pl,en);

    Material transit;
    float clock;
    void AttachSky(int map)
    {
        var image=gameObject.AddComponent<RawImage>();
        image.color=new Color32(9,18,28,255);
        if(map<=5) return;
        var sky=Resources.Load<Shader>("FlightTransit");
        var noise=Resources.Load<Texture2D>("DuneSandField");
        if(!sky || !sky.isSupported || !noise) return;
        transit=new Material(sky){ name="Orbit / "+Name(map) };
        transit.SetColor("_Accent",Accent(map));
        transit.SetFloat("_World",map);
        image.color=Color.white;
        image.texture=noise;
        image.material=transit;
    }

    void Update()
    {
        if(!transit) return;
        clock+=Mathf.Min(.067f,Time.unscaledDeltaTime);
        transit.SetFloat("_Clock",clock);
    }

    void OnDestroy() { if(transit) Destroy(transit); }

#if UNITY_EDITOR
    // Use the same frozen deployment as the full survey. Never launch the shuttle,
    // record a landing or award a contract while inspecting the scene.
    internal static void PreviewSettlement(int map=11)
    {
        if(Busy || Map!=1)return;
        Busy=true;
        Time.timeScale=0;
        MissionVariants.Survey=0;
        Map=map;
        var preview=new GameObject(Name(map)+" | Preview").AddComponent<MissionTravel>();
        DontDestroyOnLoad(preview.gameObject);
        preview.StartCoroutine(preview.SettlementPhotos());
    }

    IEnumerator SettlementPhotos()
    {
        yield return SceneManager.LoadSceneAsync(SceneManager.GetActiveScene().path);
        // The lobby restores its clock on unload. Freeze the newly loaded map too.
        Time.timeScale=0;
        yield return null;
        var rig=FindAnyObjectByType<HangarCamera>();
        if(!rig || !rig.player || !rig.TryGetComponent(out Camera lens))
            throw new System.InvalidOperationException("Frontier / Missing preview camera or pilot");
        rig.enabled=false;
        var output=System.IO.Path.Combine(System.IO.Path.GetDirectoryName(Application.dataPath),"Builds","Previews");
        System.IO.Directory.CreateDirectory(output);
        int width=2560,height=1440;
        var target=new RenderTexture(width,height,24,RenderTextureFormat.ARGB32) {antiAliasing=4};
        var frame=new Texture2D(width,height,TextureFormat.RGB24,false);
        var previous=lens.targetTexture;
        var ui=FindObjectsByType<Canvas>(FindObjectsSortMode.None);
        var enabledBefore=System.Array.ConvertAll(ui,c=>c.enabled);
        void Pose(float z,float yaw,float pitch,float size)
        {
            // The deck and interiors are culled around the pilot, the banks
            // around the camera. Keep both origins near this shot, pilot offscreen.
            rig.player.position=ColonyPath.Point(z+46);
            var rotation=Quaternion.Euler(pitch,yaw,0);
            // Pull the oblique shop view inside the elevated rail line.
            float lateral=Map==16 && yaw < -40 ? 5.2f : Map==14 && yaw < -45 ? -4.25f : 0;
            lens.transform.SetPositionAndRotation(ColonyPath.Point(z,lateral)-rotation*Vector3.forward*34,rotation);
            lens.orthographicSize=size;
            Physics.SyncTransforms();
        }
        IEnumerator Shoot(string name,float z,float yaw,float pitch,float size)
        {
            Pose(z,yaw,pitch,size);
            // Give the culling scripts two LateUpdates and let Unity's active
            // render pipeline resolve the multisampled target before readback.
            yield return null;
            yield return null;
            var old=RenderTexture.active;
            try
            {
                RenderTexture.active=target;
                frame.ReadPixels(new Rect(0,0,width,height),0,0,false);
                frame.Apply(false);
                // Keep the menu thumbnail tied to the actual district. Capture
                // a 2:1 crop once in the editor, never allocate this in play.
                if((Map==16 && name=="01-Arsenal") || (Map==14 && name=="01-Pasaz") || (Map==15 && name=="01-Stacja"))
                {
                    var small=RenderTexture.GetTemporary(1024,512,0,RenderTextureFormat.ARGB32);
                    var still=new Texture2D(1024,512,TextureFormat.RGB24,false);
                    try {
                        Graphics.Blit(frame,small,new Vector2(1,8f/9),new Vector2(0,1f/18));
                        RenderTexture.active=small;
                        still.ReadPixels(new Rect(0,0,1024,512),0,0,false);
                        still.Apply(false);
                        System.IO.File.WriteAllBytes(System.IO.Path.Combine(output,Map==16?"RedArsenal.png":Map==15?"PolarStation.png":"NeonArcade.png"),still.EncodeToPNG());
                    } finally {
                        RenderTexture.active=target;
                        RenderTexture.ReleaseTemporary(small);
                        Destroy(still);
                    }
                }
            }
            finally { RenderTexture.active=old; }
            System.IO.File.WriteAllBytes(System.IO.Path.Combine(output,(Map==16?"Arsenal-":Map==15?"Polarna-":Map==14?"Neon-":Map==13?"Ferrum-":Map==12?"Helios-":"Rusthaven-")+name+".png"),frame.EncodeToPNG());
        }
        try
        {
            foreach(var canvas in ui)canvas.enabled=false;
            lens.orthographic=true;
            lens.aspect=width/(float)height;
            lens.targetTexture=target;
            if(Map==16)
            {
                yield return Shoot("01-Arsenal",26,-9,67,13.2f);
                yield return Shoot("02-Kladka",74,-31,47,13.2f);
                yield return Shoot("03-Warsztat",18,-48,48,7.3f);
                // Portrait plan with the same framing as the reference floor plan.
                lens.targetTexture=previous;
                target.Release();Destroy(target);Destroy(frame);
                (width,height)=(height,width);
                target=new RenderTexture(width,height,24,RenderTextureFormat.ARGB32) {antiAliasing=4};
                frame=new Texture2D(width,height,TextureFormat.RGB24,false);
                lens.aspect=width/(float)height;
                lens.targetTexture=target;
                yield return Shoot("04-Plan",18,-2,77,25.9f);
            }
            else if(Map==15)
            {
                yield return Shoot("01-Stacja",21,-24,52,13.2f);
                yield return Shoot("02-Most",74,-31,47,13.2f);
                yield return Shoot("03-Reaktor",587,-22,50,18.2f);
            }
            else if(Map==14)
            {
                yield return Shoot("01-Pasaz",24,-7,68,14.2f);
                yield return Shoot("02-Kladka",74,-31,47,13.2f);
                yield return Shoot("03-Noc",34,-51,38,7.5f);
            }
            else if(Map==13)
            {
                yield return Shoot("01-Sluza",23,-14,69,16.9f);
                yield return Shoot("02-Zwrotnica",223,-18,56,15.8f);
                yield return Shoot("03-Piece",425,26,43,12.7f);
            }
            else if(Map==12)
            {
                yield return Shoot("01-Laboratorium",125,-9,73,16.9f);
                yield return Shoot("02-Pomost",224,-36,39,10.7f);
                yield return Shoot("03-Kantyna",476,25,55,14.4f);
            }
            else
            {
                yield return Shoot("01-Start",23,-21,63,16.9f);
                yield return Shoot("02-Road",126,13,66,16.0f);
                yield return Shoot("03-Garages",473,-18,42,13.8f);
            }
            Debug.Log($"Frontier / Podglądy mapy {Map} zapisano w {output}");
        }
        finally
        {
            if(lens)lens.targetTexture=previous;
            for(int i=0;i<ui.Length;i++)if(ui[i])ui[i].enabled=enabledBefore[i];
            target.Release();
            Destroy(target);
            Destroy(frame);
            Destroy(gameObject);
        }
        Pose(125,19,66,15.2f);
        var view=UnityEditor.EditorWindow.GetWindow<UnityEditor.SceneView>();
        view.LookAt(ColonyPath.Point(125),lens.transform.rotation,24,true,true);
        view.Focus();
        UnityEditor.EditorApplication.isPaused=true;
        Debug.Log($"Frontier / Podgląd mapy {Map} w oknie Scene. Zakończ Play, aby zamknąć podgląd.");
    }

    // Exercise campaign spawning under the actual terrain and scene colliders.
    // The game clock stays frozen and no mission or reward is completed.
    internal static void VerifyMaps(bool pictures=false)
    {
        if(Busy || Map!=1)return;
        FoeEncounters.VerifyPopulation();
        FieldJobs.Verify();
        FieldHazards.Verify();
        var test=new GameObject("Deployment test").AddComponent<MissionTravel>();
        DontDestroyOnLoad(test.gameObject);
        test.StartCoroutine(test.Survey(pictures));
    }

    IEnumerator Survey(bool pictures)
    {
        var path=SceneManager.GetActiveScene().path;
        Busy=true;
        if(pictures)yield return PhotographQuote();
        for(int pass=0;pass<3;pass++)
        for(int i=1;i<=MapCount;i++)
        {
            MissionVariants.Survey=pass;
            Time.timeScale=0;
            Map=i;
            var load=SceneManager.LoadSceneAsync(path);
            if(load==null)throw new System.InvalidOperationException("Frontier / Missing test scene "+path);
            yield return load;
            yield return null;
            yield return null;
            if(pass==0 && (i==3 || i>=8))
            {
                int deferred=0,joints=0;
                foreach(var unit in EnemyMovement.Units)
                {
                    if(!unit || !unit.TryGetComponent(out FoeRig rig) || rig.DeferredJoints<=0)continue;
                    deferred++;
                    joints+=rig.DeferredJoints;
                }
                // Compare identical idle scenes. No player progression or enemy simulation.
                for(int frame=0;frame<6;frame++)yield return null;
                double start=Time.realtimeSinceStartupAsDouble;
                for(int frame=0;frame<45;frame++)yield return null;
                double ms=(Time.realtimeSinceStartupAsDouble-start)*1000/45;
                long mb=UnityEngine.Profiling.Profiler.GetTotalAllocatedMemoryLong()/1048576;
                Debug.Log($"Frontier / Idle editor / map {i} / {EnemyMovement.Units.Count} actors / {deferred} deferred / {joints} bones saved / {ms:F1} ms / Unity {mb} MiB");
                // Exercise lazy activation and verify a single live renderer per foe.
                foreach(var unit in EnemyMovement.Units)
                {
                    if(!unit || !unit.TryGetComponent(out FoeRig rig))continue;
                    rig.Tick(0,0,0,0,0);
                    if(rig.DeferredJoints!=0 || !rig.GetComponentInChildren<SkinnedMeshRenderer>().enabled)
                        throw new System.InvalidOperationException("Frontier / LOD activation on "+i);
                }
            }
            if(FoeEncounters.LastCheckedMap!=i)
            {
                Debug.LogError("Frontier / Incomplete deployment on map "+i);
                Destroy(gameObject);
                MissionVariants.Survey=-1;
                SoloMenu.OpenCampaign();
                yield break;
            }
            FieldJobs.Current.VerifyLive();
            FieldHazards.VerifyLive();
            SecretRoom.VerifyLive();
            CampaignConditions.VerifyLive();
            if(pictures && pass==0)yield return PhotographBay(i);
            if(pass==0 && i==2)
            {
                FieldJobs.Current.VerifySettlement(pictures);
                if(pictures)
                {
                    yield return new WaitForSecondsRealtime(2.1f);
                    yield return Picture("Wyplata");
                }
            }
            if(i>=2)ServicePassage.VerifyLive();
        }
        MissionVariants.Survey=-1;
        Debug.Log($"Frontier / Survey / Completed {MapCount} maps x 3 variants");
        Destroy(gameObject);
        SoloMenu.OpenCampaign();
    }
#endif

    IEnumerator Transfer(GameObject go,int map,bool descent,bool protect)
    {
        var canvas=go.GetComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder=30000;
        var scaler=go.AddComponent<CanvasScaler>();
        scaler.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution=new Vector2(1920,1080);
        scaler.matchWidthOrHeight=.5f;
        var group=go.GetComponent<CanvasGroup>();
        AttachSky(map);
        var accent=Accent(map);
        void Caption(string text,int y,int size,Color color)
        {
            var label=new GameObject("Heading",typeof(RectTransform)).AddComponent<TextMeshProUGUI>();
            label.transform.SetParent(go.transform,false);
            label.rectTransform.sizeDelta=new Vector2(1250,96);
            label.rectTransform.anchoredPosition=new Vector2(0,y);
            label.color=color; label.alignment=TextAlignmentOptions.Center;
            label.fontSize=size; label.text=text;label.raycastTarget=false;
        }
        string goal = MissionContracts.Title(map,false);
        Caption($"{map:00}   /   {Name(map).ToUpperInvariant()}",64,30,accent);
        Caption(Description(map),0,58,Color.white);
        Caption(T("Główne   /   ","Main   /   ")+goal,-69,29,accent);
        Caption(T("Poboczne   /   ","Side   /   ")+MissionContracts.Title(map,true),-116,25,new Color32(255,199,108,255));
        // Extraction has already faded to black. Keep the deck hidden while loading.
        Time.timeScale=0;
        for(float t=descent?1:0;t<1;t+=Time.unscaledDeltaTime/.34f)
        {
            group.alpha=Mathf.SmoothStep(0,1,t);
            yield return null;
        }
        group.alpha=1;
        Map=map;
        if(!Application.isEditor) { PlayerPrefs.SetInt("Frontier_LastLanding",map);PlayerPrefs.Save(); }
        KeepProtection=protect;
        var scene=SceneManager.GetActiveScene();
        var op=SceneManager.LoadSceneAsync(scene.path);
        while(!op.isDone) yield return null;
        yield return null;
        yield return new WaitForSecondsRealtime(descent?1f:.22f);
        for(float t=0;t<1;t+=Time.unscaledDeltaTime/.48f)
        {
            group.alpha=Mathf.SmoothStep(1,0,t);
            yield return null;
        }
        Time.timeScale=1;
        Busy=KeepProtection=false;
        Destroy(go);
        var owner=FindAnyObjectByType<EnemySpawner>();
        if (owner && owner.player) ShuttleFlight.Arrive(owner.player);
    }
}
}
