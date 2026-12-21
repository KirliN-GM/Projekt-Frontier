namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using System.Collections.Generic;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;
using static UnityEngine.Mathf;

// Part of the base menu, also safe while a live mission is paused.
public sealed partial class SoloMenu
{
    void RangePage()
    {
        var screen=Node("Range.Window",0,0,1880,904).gameObject.AddComponent<RawImage>();
        screen.raycastTarget=false;
        var range=screen.gameObject.AddComponent<TrainingRange>();
        Mark(S.Shade,0,-411,1880,262,Shadow,Faint);
        range.Build(screen,scout,progression,selectedMap,()=>Draw(7));
        Mark(S.Panel,0,387,1878,128,Ink,Trim);
        Press("Range.Return",T("DO BAZY","TO BASE"),-793,386,241,88,()=>Draw(7),false,false,31);
        Type(T("STRZELNICA","FIRING RANGE"),-490,409,321,42,35,White,A.Center,true,2);
        range.selection=Type("",-490,363,322,37,25,Aqua,A.Center,true,2);
        string[] columns={T("STRZAŁY","SHOTS"),T("TRAFIENIA","HITS"),T("CELNOŚĆ","ACCURACY"),T("OBRAŻENIA","DAMAGE"),T("DPS TESTU","TEST DPS")};
        for(int i=0;i<columns.Length;i++)
        {
            float x=-223+193*i;
            Bar(x-96,387,2,76,Trim);
            Type(columns[i],x,414,184,39,23,Pale,A.Center,true,1);
            range.stats[i]=Type("0",x,368,180,51,39,i==2?Aqua:i==3?Gold:White,A.Center);
        }
        Press("Range.Reset",T("WYZERUJ","RESET"),786,386,248,88,range.ResetRun,false,false,30);
        // Keep both selectors clear of the aiming joystick and the plate tracks.
        // Changing a specimen starts a clean run without assigning a loadout.
        void Selector(string key,float x,System.Action<int> step,bool available)
        {
            Mark(S.Panel,x,257,600,108,Ink,Trim);
            foreach(int sign in new[]{-1,1})
            {
                var button=Press(key+(sign<0?".Previous":".Next"),"",x+sign*247,257,95,96,()=>step(sign));
                button.interactable=available;
                Mark(sign<0?S.Back:S.Forward,x+sign*247,257,38,38,available?Aqua:Trim);
            }
        }
        Selector("Range.Weapon",-625,range.CycleWeapon,range.CanChangeWeapon);
        range.weapon=Type("",-625,277,385,49,32,White,A.Center);
        range.spec=Type("",-625,233,385,39,25,Pale,A.Center);
        Selector("Range.Target",625,range.CyclePlate,true);
        range.target=Type("",625,277,385,49,32,White,A.Center);
        range.health=Type("",625,233,385,39,25,Pale,A.Center);
        // Keep the main sight and assisted point distinct, even at full stick travel.
        Bar(0,0,5,5,White);
        for(int s=-1;s<=1;s+=2)
        {
            Bar(s*22,0,17,3,White);Bar(0,s*22,3,17,White);
        }
        range.lockMark=Type("+",0,0,68,68,62,Aqua,A.Center);
        range.hitMark=Type("×",0,0,93,93,76,Gold,A.Center);
        Mark(S.Panel,0,257,621,108,Glass,Trim);
        range.feedback=Type("",0,277,596,49,32,Gold,A.Center);
        range.readout=Type("",0,233,596,39,25,Aqua,A.Center);
        Mark(S.Panel,-160,-262,795,78,Ink,Trim);
        range.hint=Type("",-160,-262,766,71,29,White,A.Center);
        Press("Range.Motion","",402,-262,306,78,range.ToggleMotion);
        range.motion=Type("",402,-262,284,68,28,Aqua,A.Center);
        Press("Range.Mode","",-376,-372,336,101,range.ToggleMode);
        range.mode=Type("",-376,-372,302,78,29,Aqua,A.Center);
        Press("Range.Play","",0,-372,373,101,range.ToggleRun,false,true);
        range.play=Type("",0,-372,344,78,34,Shadow,A.Center,true,1);
        Press("Range.Centre",T("WYCENTRUJ","CENTER"),376,-372,336,101,range.Centre,false,false,28);

        var fire=Mark(S.Panel,range.FireX,-309,152,145,new Color32(101,39,22,241),Gold,"Range.Fire");
        fire.raycastTarget=true;
        var face=Type(T("OGIEŃ","FIRE"),range.FireX,-309,135,118,32,Gold,A.Center);
        face.transform.SetParent(fire.transform,false);
        face.rectTransform.anchoredPosition=Vector2.zero;
        range.AttachFire(fire.gameObject);
        range.ResetRun();
    }

#if UNITY_EDITOR
    const string RangeCapture="Frontier/Zrzut strzelnicy";
    [UnityEditor.MenuItem(RangeCapture,true)]
    static bool CanCaptureRange()=>CanCheck() && FindAnyObjectByType<SoloMenu>().tab==0;

    [UnityEditor.MenuItem(RangeCapture)]
    static void CaptureRange()
    {
        if(!CanCaptureRange())return;
        var menu=FindAnyObjectByType<SoloMenu>();
        menu.StartCoroutine(menu.RangePhoto());
    }

    System.Collections.IEnumerator RangePhoto()
    {
        Draw(13);
        var window=stage;
        var bench=stage.GetComponentInChildren<TrainingRange>();
        try
        {
            bench.Pose();
            Mark(S.Panel,0,0,4200,2500,Color.clear).raycastTarget=true;
            yield return new WaitForSecondsRealtime(.55f);
            yield return new WaitForEndOfFrame();
            if(!window || window!=stage || !window.gameObject.activeInHierarchy)yield break;
            var path=System.IO.Path.Combine(System.IO.Path.GetTempPath(),"FrontierRange-"+System.Guid.NewGuid().ToString("N")+".png");
            var image=ScreenCapture.CaptureScreenshotAsTexture();
            try{System.IO.File.WriteAllBytes(path,image.EncodeToPNG());}
            finally{Destroy(image);}
            Debug.Log("Frontier / Range screenshot / "+path);
        }
        finally{if(deckRoot && window==stage)Draw(0);}
    }

    internal void VerifyRange()
    {
        var before=JsonUtility.ToJson(progression.Gear)+JsonUtility.ToJson(progression.Stock);
        int xp=progression.Experience,units=EnemyMovement.Units.Count;
        var origin=scout.transform.position;
        try
        {
            Draw(7);
            stage.Find("Base.Range").GetComponent<Button>().onClick.Invoke();
            var range=stage.GetComponentInChildren<TrainingRange>();
            if(!range)throw new System.InvalidOperationException("Frontier / Missing range from base");
            range.VerifyShots();
            stage.Find("Range.Target.Next").GetComponent<Button>().onClick.Invoke();
            stage.Find("Range.Motion").GetComponent<Button>().onClick.Invoke();
            range.VerifyBench();
            stage.Find("Range.Reset").GetComponent<Button>().onClick.Invoke();
            range.VerifyReset();
            stage.Find("Range.Return").GetComponent<Button>().onClick.Invoke();
            if(tab!=7 || Time.timeScale!=0 || origin!=scout.transform.position || xp!=progression.Experience ||
               before!=JsonUtility.ToJson(progression.Gear)+JsonUtility.ToJson(progression.Stock) || units!=EnemyMovement.Units.Count)
                throw new System.InvalidOperationException("Frontier / Practice changed campaign state");
            Debug.Log("Frontier / Range / OK / tap, hold, multi-touch, pause, 3 heights, movement, aim, damage, eligible weapons, armor, overkill, reset, no rewards");
        }
        finally { Draw(0); }
    }
#endif
}

// The mission stays frozen. The isolated camera and unscaled pulses never
// fire live ammunition or deliver damage to a campaign actor.
[DefaultExecutionOrder(5)]
internal sealed class TrainingRange : MonoBehaviour
{
    const int Mask=1<<RangeBay.Layer;
    AimSweep aim;
    readonly MeshFilter[] faces=new MeshFilter[3];
    readonly Transform[] guides=new Transform[3];
    readonly EnemyHealth[] plates=new EnemyHealth[3];
    readonly float[] flash=new float[3];
    internal readonly TextMeshProUGUI[] stats=new TextMeshProUGUI[5];
    internal TextMeshProUGUI mode,play,feedback,hint,hitMark,lockMark;
    internal TextMeshProUGUI selection,weapon,spec,target,health,readout,motion;
    readonly List<GearCopy> choices=new();
    readonly PlateState[] shields=new PlateState[3];
    GearBag bag;
    WeaponShooting gun;
    int item,profile,map,lastPlate,destroyed;
    bool fixedPlates;
    PlateState full;
    internal bool CanChangeWeapon=>choices.Count>1;
    Transform room,pilot;
    Camera sight;
    RenderTexture buffer;
    RangeBay bay;
    VirtualJoystick walk,look;
    GameObject trigger;
    System.Action leave;
    AudioSource sound;
    AudioClip shot,hit;
    bool automatic,heavy,running,tracking;
    float speed,radius,damage,interval,rotationSpeed,reach;
    float yaw,pitch,clock,readyAt,paintAt,feedbackUntil,soundAt,firstShot;
    int fired,hits,pressId=int.MinValue;
    bool tappedFire;
    float total;
    Projectile[] rounds;
    internal float FireX=>look && look.background.anchoredPosition.x<0 ? -641 : 641;
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);

    struct Projectile
    {
        internal Transform model;
        internal Vector3 position,direction;
        internal float left;
    }

    // The catalog owns health scaling. Only the local plate loses armor or HP.
    // Use real damage after armor and cap overkill to measure useful output.
    struct PlateState
    {
        internal float hp,armor;
        internal (float hp,float plating) Hit(float power)
        {
            float loss=FoeAgent.DamageAfterArmor(power,ref armor);
            float wound=Min(hp,loss);
            hp-=wound;
            return (wound,power-loss);
        }
    }

    internal void Build(RawImage output,PlayerHealth owner,PlayerProgression career,int selectedMap,System.Action onReturn)
    {
        leave=onReturn;
        aim=new AimSweep();
        var motor=owner.GetComponent<PlayerMovement>();
        var turning=owner.GetComponent<PlayerRotation>();
        gun=owner.GetComponentInChildren<WeaponShooting>(true);
        rotationSpeed=turning.rotationSpeed;
        map=Clamp(selectedMap,1,MissionTravel.MapCount);
        SetChoices(career.Gear,career.Level);
        // All guns the current class can use share its projectile type.
        speed=gun.ShotSpeed;
        radius=gun.projectilePrefab.TryGetComponent(out SphereCollider collider)
            ? collider.radius*Abs(collider.transform.lossyScale.x):.075f;
        automatic=LocalGameSettings.AutoAim;
        walk=Stick(motor.movementJoystick,"Range.Move");
        look=Stick(turning.rotationJoystick,"Range.Aim");

        room=new GameObject("Frontier / training bay"){hideFlags=HideFlags.DontSave}.transform;
        room.position=new Vector3(510,510,-730);
        bay=new RangeBay(room);
        pilot=new GameObject("Training mount").transform;
        pilot.SetParent(room,false);
        sight=new GameObject("Range sight").AddComponent<Camera>();
        sight.transform.SetParent(pilot,false);
        sight.clearFlags=CameraClearFlags.SolidColor;
        sight.backgroundColor=new Color32(8,20,37,255);
        sight.fieldOfView=57;
        sight.nearClipPlane=.04f;
        sight.farClipPlane=50;
        sight.cullingMask=Mask;
        sight.allowHDR=false;
        sight.allowMSAA=false;
        sight.useOcclusionCulling=false;
        int w=LocalGameSettings.Quality==0?960:Min(1536,Max(960,Screen.width));
        buffer=new RenderTexture(w,RoundToInt(w*904f/1880),24,RenderTextureFormat.ARGB32)
            {name="Frontier / range",filterMode=FilterMode.Bilinear,wrapMode=TextureWrapMode.Clamp};
        sight.targetTexture=buffer;
        output.texture=buffer;
        for(int i=0;i<3;i++)
        {
            guides[i]=bay.Model(room,bay.rail).transform;
            faces[i]=bay.Model(room,bay.discs[i]);
            var target=faces[i].gameObject;
            target.AddComponent<SphereCollider>().radius=.89f;
            // AimSweep sees only units assigned to this mount. No spawner,
            // reward callback, player health or attack is attached.
            target.AddComponent<EnemyMovement>().target=pilot;
            plates[i]=target.AddComponent<EnemyHealth>();
        }
        sound=gameObject.AddComponent<AudioSource>();
        sound.playOnAwake=false;sound.ignoreListenerPause=true;
        shot=Resources.Load<AudioClip>("FrontierAudio/Pulse");
        hit=Resources.Load<AudioClip>("FrontierAudio/Hit");
    }

    void SetChoices(GearBag gear,int level)
    {
        bag=gear;
        heavy=bag.role==FrontierRole.Heavy;
        item=0;
        choices.Clear();
        choices.Add(bag.Current);
        var secondary=bag.Side;
        if(secondary!=null && secondary!=bag.Current && bag.RequiredLevel(secondary)<=level)
            choices.Add(secondary);
        foreach(var copy in bag.items)
            if(copy!=bag.Current && copy!=secondary && bag.CanWield(copy) && bag.RequiredLevel(copy)<=level)
                choices.Add(copy);
    }

    void SelectWeapon()
    {
        var copy=choices[item];
        var shot=gun.BaseFire(bag,copy);
        damage=shot.hit;
        interval=1f/Max(.01f,shot.rate);
        reach=Max(1f,bag.Stats(copy).range);
        // Grow the pool only if this weapon needs longer overlapping flights.
        int capacity=heavy?1:Clamp(CeilToInt(reach/(speed*interval))+2,16,128);
        int allocated=rounds?.Length??0;
        if(allocated<capacity)
        {
            System.Array.Resize(ref rounds,capacity);
            for(int i=allocated;i<capacity;i++)
            {
                var pulse=bay.Model(room,bay.tracer).transform;
                pulse.gameObject.SetActive(false);
                rounds[i].model=pulse;
            }
        }
        var slot=copy==bag.Current?T("GŁÓWNA","PRIMARY"):copy==bag.Side?T("DODATKOWA","SECONDARY"):T("MAGAZYN","STORAGE");
        selection.text=slot+"   /   "+(item+1)+"  /  "+choices.Count;
        weapon.text=LootRules.WeaponLabel(copy.id)+(copy.stars>0?"  +"+copy.stars:"");
        weapon.color=BaseStock.Colors[(int)copy.grade];
        spec.text=RoundChest.GradeName(copy.grade)+"    /    "+reach.ToString("0.#")+" m";
        readout.text=T("Trafienie ","Hit ")+damage.ToString("0.##")+"    /    "+shot.rate.ToString("0.##")+T(" strz./s"," shots/s");
    }

    void SelectPlate()
    {
        // Use the robot profiles for Executioner and Bastion. Boss durability
        // is selected from the actual deployment sector, including new maps.
        if(profile>0)
        {
            int id=profile switch { 1=>24,2=>19,_=>FoeCatalog.Bosses[map-1].id };
            (full.hp,full.armor)=FoeCatalog.Durability(id,map);
        }
        else full=default;
        for(int i=0;i<shields.Length;i++)shields[i]=full;
        string title=profile switch
        {
            1=>T("ELITA","ELITE"),2=>T("EPICKI","EPIC"),3=>"BOSS",_=>T("TARCZA","PLATE")
        };
        target.text=profile==0?title:title+T("    /    MAPA ","    /    MAP ")+map.ToString("00");
        lastPlate=1;
        destroyed=0;
    }

    internal void CycleWeapon(int step)
    {
        if(!CanChangeWeapon)return;
        item=(item+step+choices.Count)%choices.Count;
        ResetRun();
    }
    internal void CyclePlate(int step)
    {
        profile=(profile+step+4)%4;
        ResetRun();
    }
    internal void ToggleMotion(){fixedPlates=!fixedPlates;ResetRun();}

    VirtualJoystick Stick(VirtualJoystick source,string id)
    {
        if(!source || !source.background || !source.handle)return null;
        var copy=Instantiate(source,transform.parent,false);
        copy.gameObject.name=id;
        copy.enabled=true;
        var pad=copy.background;
        bool left=pad.anchorMin.x<.5f;
        pad.anchorMin=pad.anchorMax=pad.pivot=Vector2.one*.5f;
        pad.localScale=Vector3.one;
        pad.anchoredPosition=new Vector2(left?-828:828,-312);
        pad.sizeDelta=new Vector2(214,214);
        var plate=pad.GetComponent<Image>();
        plate.raycastTarget=true;plate.raycastPadding=Vector4.zero;
        copy.handle.anchoredPosition=Vector2.zero;
        copy.handle.sizeDelta=new Vector2(94,94);
        copy.handle.GetComponent<Image>().raycastTarget=false;
        copy.handleRange=69;
        copy.gameObject.SetActive(true);
        return copy;
    }

    internal void AttachFire(GameObject button)
    {
        trigger=button;
        var events=button.AddComponent<EventTrigger>();
        void Bind(EventTriggerType type,bool down)
        {
            var entry=new EventTrigger.Entry{eventID=type};
            entry.callback.AddListener(data=>{
                if(data is not PointerEventData pointer || pointer.button!=PointerEventData.InputButton.Left)return;
                if(down && pressId==int.MinValue)
                {
                    StartPractice();
                    pressId=pointer.pointerId;
                    tappedFire=true;
                }
                else if(!down && pressId==pointer.pointerId)pressId=int.MinValue;
            });
            events.triggers.Add(entry);
        }
        Bind(EventTriggerType.PointerDown,true);
        Bind(EventTriggerType.PointerUp,false);
        Bind(EventTriggerType.PointerExit,false);
    }

    void OnDisable()
    {
        if(room)room.gameObject.SetActive(false);
        if(sound)sound.Stop();
        pressId=int.MinValue;
        tappedFire=false;
    }
    void OnDestroy()
    {
        if(sight)sight.targetTexture=null;
        if(room)Destroy(room.gameObject);
        if(buffer){buffer.Release();Destroy(buffer);}
        bay?.Dispose();
    }
    void OnApplicationFocus(bool focus){if(!focus && running)Pause();}
    void OnApplicationPause(bool paused){if(paused && running)Pause();}

    internal void Centre()
    {
        yaw=pitch=0;
        pilot.localPosition=new Vector3(0,4.5f,0);
        SetView();
    }
    void SetView()
    {
        pilot.localRotation=Quaternion.Euler(0,yaw,0);
        sight.transform.localRotation=Quaternion.Euler(pitch,0,0);
    }
    void Refresh()
    {
        pressId=int.MinValue;
        tappedFire=false;
        mode.text=automatic?T("CELOWANIE • AUTO","AIM • AUTO"):T("CELOWANIE • RĘCZNE","AIM • MANUAL");
        motion.text=fixedPlates?T("CELE   /   STAŁE","TARGETS   /   STILL"):T("CELE   /   RUCH","TARGETS   /   MOVING");
        trigger.SetActive(!automatic && LocalGameSettings.SeparateFire);
        play.text=running?T("PAUZA","PAUSE"):clock>0?T("WZNÓW","RESUME"):"START";
        hint.text=!running
            ?T("Trening bez nagród    /    Zmiana broni tylko na próbę",
               "Practice only    /    No rewards or equipment changes")
            :automatic?T("Skieruj widok na cel    /    Ogień automatyczny","Face any plate    /    Automatic fire")
            :LocalGameSettings.SeparateFire?T("Celuj drążkiem    /    OGIEŃ lub spacja","Aim with the stick    /    FIRE or Space")
            :T("Przytrzymaj drążek celowania lub spację, aby strzelać","Hold the aiming stick or Space to fire");
    }
    internal void ResetRun()
    {
        if(sound)sound.Stop();
        SelectWeapon();
        SelectPlate();
        running=tracking=false;
        total=readyAt=clock=paintAt=feedbackUntil=soundAt=0;
        firstShot=-1;
        fired=hits=0;
        ReportBaseline();
        lockMark.enabled=hitMark.enabled=false;
        for(int i=0;i<rounds.Length;i++)
        {
            rounds[i].left=0;
            rounds[i].model.gameObject.SetActive(false);
        }
        System.Array.Clear(flash,0,flash.Length);
        Centre();Targets();Refresh();Score();
    }
    internal void ToggleMode(){automatic=!automatic;ResetRun();}
    internal void ToggleRun(){if(running)Pause();else StartPractice();}
    void Pause(){running=tracking=false;Score();Refresh();}
    void StartPractice()
    {
        if(running)return;
        running=true;Refresh();
    }

    void Targets()
    {
        float t=fixedPlates?0:clock;
        for(int i=0;i<3;i++)
        {
            Vector3 p=i switch
            {
                0=>new Vector3(-5.4f+Sin(t*1.14f)*2.1f,3.04f+.24f*Sin(t*1.3f),10),
                1=>new Vector3(Sin(t*.82f)*3.1f,4.5f+.68f*Sin(t*1.41f),18),
                _=>new Vector3(7+Sin(t*1.31f)*2.87f,7.5f+Sin(t*.92f),14)
            };
            var face=faces[i];
            face.transform.localPosition=p;
            face.transform.rotation=Quaternion.LookRotation(face.transform.position-sight.transform.position);
            Mesh desired=flash[i]>clock?bay.impact:bay.discs[i];
            if(face.sharedMesh!=desired)face.sharedMesh=desired;
            var rod=guides[i];
            rod.localPosition=new Vector3(p.x,11.5f,p.z);
            rod.localScale=new Vector3(1,11.5f-p.y,1);
        }
    }

    static float Axis(KeyCode plus,KeyCode minus)=>(Input.GetKey(plus)?1:0)-(Input.GetKey(minus)?1:0);
    void Steer(float dt)
    {
        float turn=PlayerRotation.ReadTurn(look),tilt=look?look.PitchInput:0;
        if(tilt==0)tilt=Axis(KeyCode.UpArrow,KeyCode.DownArrow);
        yaw=Mathf.DeltaAngle(0,yaw+PlayerRotation.TurnStep(turn,rotationSpeed,dt));
        pitch=PlayerRotation.AdjustPitch(pitch,tilt,dt);
        if(Input.GetKeyDown(KeyCode.Home))Centre();
        SetView();
        Vector2 input=walk?walk.InputDirection:Vector2.zero;
        if(input.sqrMagnitude<=0)
            input=Vector2.ClampMagnitude(new Vector2(Axis(KeyCode.D,KeyCode.A),Axis(KeyCode.W,KeyCode.S)),1);
        Vector3 p=pilot.localPosition+(pilot.right*input.x+pilot.forward*input.y)*(dt*4.5f);
        pilot.localPosition=new Vector3(Clamp(p.x,-5.7f,5.7f),4.5f,Clamp(p.z,-3,3));
    }

    void Resolve()
    {
        Physics.SyncTransforms();
        aim.Resolve(sight,pilot,pilot.position+pilot.right*.27f-Vector3.up*.29f,.95f,radius,reach,pitch,false,automatic);
        lockMark.enabled=automatic && aim.Target;
        if(lockMark.enabled)Place(lockMark,aim.Impact);
    }
    void Place(TextMeshProUGUI label,Vector3 position)
    {
        var uv=sight.WorldToViewportPoint(position);
        label.rectTransform.anchoredPosition=new Vector2((uv.x-.5f)*1880,(uv.y-.5f)*904);
    }

    void ReportBaseline()
    {
        feedback.SetText(T("BAZOWY DPS    /    {0:2}","BASE DPS    /    {0:2}"),damage/interval);
    }

    void Score()
    {
        stats[0].SetText("{0}",fired);
        stats[1].SetText("{0}",hits);
        stats[2].SetText("{0:1}%",fired==0?0:100f*hits/fired);
        stats[3].SetText("{0:1}",total);
        // Include each shot's firing interval, including the first one.
        // Otherwise two perfect hits one interval apart show twice the DPS.
        stats[4].SetText("{0:1}",firstShot<0?0:total/Max(fired*interval,clock-firstShot));
        if(clock>0 && aim.Target && clock>=feedbackUntil)
        {
            int current=System.Array.IndexOf(plates,aim.Target);
            if(current>=0)lastPlate=current;
        }
        float metres=Vector3.Distance(faces[lastPlate].transform.position,sight.transform.position);
        if(profile==0)
            health.SetText(T("0{0}   /   {1:1} m   /   Bez pancerza","0{0}   /   {1:1} m   /   Unarmored"),lastPlate+1,metres);
        else
            health.SetText(T("0{0}  /  {1:1} m   PANC. {2}   HP {3}","0{0}  /  {1:1} m   ARM. {2}   HP {3}"),
                lastPlate+1,metres,Ceil(shields[lastPlate].armor),Ceil(shields[lastPlate].hp));
        paintAt=clock+.12f;
    }

    // The UI can deliver down and up in the same frame. As in FollowAim,
    // consume a tap once, even if the muzzle is blocked or the gun is cooling down.
    bool ReadFire(bool space,bool separate)
    {
        bool button=tappedFire || pressId!=int.MinValue;
        tappedFire=false;
        return aim.Clear && WeaponShooting.Trigger(automatic,aim.Target,look && look.Held,
            space,separate,button);
    }

    void Update()
    {
        if(Input.GetKeyDown(KeyCode.Escape)){leave();return;}
        if(Input.GetKeyDown(KeyCode.Return))ToggleRun();
        if(Input.GetKeyDown(KeyCode.R)){ResetRun();return;}
        if(Input.GetKeyDown(KeyCode.Tab)){CycleWeapon(1);return;}
        if(!running)
        {
            if(clock<=0 && ((look && look.Held) || (walk && walk.Held) || Input.GetKeyDown(KeyCode.Space)
                || Input.GetKeyDown(KeyCode.W) || Input.GetKeyDown(KeyCode.S)
                || Input.GetKeyDown(KeyCode.A) || Input.GetKeyDown(KeyCode.D)
                || Input.GetKeyDown(KeyCode.UpArrow) || Input.GetKeyDown(KeyCode.DownArrow)
                || Input.GetKeyDown(KeyCode.E) || Input.GetKeyDown(KeyCode.Q)))
                StartPractice();
            else return;
        }
        float dt=Min(Time.unscaledDeltaTime,.1f);
        clock+=dt;
        Steer(dt);
        Targets();
        Resolve();
        Advance(dt);
        if(feedbackUntil>0 && clock>feedbackUntil)
        {
            feedbackUntil=0;ReportBaseline();hitMark.enabled=false;
        }
        bool firing=ReadFire(Input.GetKey(KeyCode.Space),LocalGameSettings.SeparateFire);
        if(firing && clock+.00001f>=readyAt)
        {
            // Same cadence as FollowAim and CycloneLaser. Only the heavy
            // emitter can squeeze multiple pulses into one rendered frame.
            if(!tracking || clock-readyAt>=(heavy?.125f:interval*.55f))readyAt=clock;
            int count=heavy?Clamp(FloorToInt((clock-readyAt+.00001f)/interval)+1,1,12):1;
            readyAt+=count*interval;
            if(shot && clock>=soundAt && !LocalGameSettings.EffectsMuted)
            {
                sound.PlayOneShot(shot,.21f);
                soundAt=clock+.082f;
            }
            for(int i=0;i<count;i++)Fire();
        }
        tracking=firing;
        if(clock>=paintAt)Score();
    }

    void Fire()
    {
        if(firstShot<0)firstShot=clock;
        int idx=fired++%rounds.Length;
        ref var round=ref rounds[idx];
        round.direction=aim.Direction;
        round.position=aim.Origin;
        round.left=heavy?.044f:reach/speed;
        round.model.gameObject.SetActive(true);
        round.model.rotation=Quaternion.LookRotation(aim.Direction);
        if(heavy)
        {
            round.model.position=aim.Impact;
            round.model.localScale=new Vector3(.045f,.045f,Vector3.Distance(aim.Impact,aim.Origin));
            if(aim.Target)Register(aim.Target,aim.Impact);
        }
        else
        {
            round.model.position=round.position;
            round.model.localScale=new Vector3(.064f,.064f,.55f);
        }
    }

    void Advance(float dt)
    {
        for(int i=0;i<rounds.Length;i++)
        {
            ref var pulse=ref rounds[i];
            if(pulse.left<=0)continue;
            float step=Min(pulse.left,dt);
            pulse.left-=dt;
            if(!heavy)
            {
                float distance=speed*step;
                if(Physics.SphereCast(pulse.position,radius,pulse.direction,out var touch,distance,Mask,
                                      QueryTriggerInteraction.Ignore))
                {
                    if(touch.collider.TryGetComponent(out EnemyHealth plate))Register(plate,touch.point);
                    pulse.left=0;
                }
                else
                {
                    pulse.position+=pulse.direction*distance;
                    pulse.model.position=pulse.position;
                }
            }
            if(pulse.left<=0)pulse.model.gameObject.SetActive(false);
        }
    }

    void Register(EnemyHealth plate,Vector3 point)
    {
        int i=System.Array.IndexOf(plates,plate);
        if(i<0)return;
        hits++;
        lastPlate=i;
        flash[i]=clock+.066f;
        if(profile==0)
        {
            total+=damage;
            feedback.SetText("0{0}   /   +{1:2}",i+1,damage);
        }
        else
        {
            var applied=shields[i].Hit(damage);
            total+=applied.hp+applied.plating;
            bool down=shields[i].hp<=0;
            if(down){destroyed++;shields[i]=full;}
            feedback.SetText(T("PANC. {0:1}   /   HP {1:1}    /    Cele {2}","ARM. {0:1}   /   HP {1:1}    /    Cleared {2}"),
                applied.plating,applied.hp,destroyed);
            if(down)flash[i]=clock+.22f;
        }
        if(hit && !LocalGameSettings.EffectsMuted && clock>=feedbackUntil-.12f)sound.PlayOneShot(hit,.11f);
        feedbackUntil=clock+.2f;
        Place(hitMark,point);
        hitMark.enabled=true;
    }

#if UNITY_EDITOR
    internal void Pose()
    {
        automatic=true;fixedPlates=true;
        CyclePlate(2);
        Resolve();
        for(int i=0;i<9;i++)
        {
            Fire();Advance(interval);clock+=interval;
        }
        clock+=heavy?0:Vector3.Distance(aim.Origin,aim.Impact)/speed;
        Advance(2);Targets();Refresh();Score();
    }
    static void Check(bool test,string name)
    {
        if(!test)throw new System.InvalidOperationException("Frontier / Training / "+name);
    }

    void VerifyTrigger()
    {
        var events=trigger.GetComponent<EventTrigger>();
        var finger=new PointerEventData(EventSystem.current){pointerId=8};
        var other=new PointerEventData(EventSystem.current){pointerId=9};
        bool Sample()=>ReadFire(false,true);
        Resolve();
        events.OnPointerDown(finger);
        events.OnPointerUp(finger);
        Check(running && Sample() && !Sample(),"one short tap");
        events.OnPointerDown(finger);
        events.OnPointerDown(other);
        events.OnPointerUp(other);
        Check(Sample() && Sample(),"held fire and second finger");
        events.OnPointerExit(finger);
        Check(!Sample(),"drag away");
        events.OnPointerDown(finger);
        Pause();
        Check(!Sample(),"no fire after pause");
        events.OnPointerDown(finger);
        ResetRun();
        Check(!Sample(),"no fire after reset");
    }

    // One stationary target, uninterrupted fire, direct hits on cooldown.
    // Strip the saved pilot's talents. A dash interrupts fire and is optional.
    void VerifyBalance()
    {
        float low=float.MaxValue,high=0;
        int starters=0;
        for(int i=0;i<PlayerProgression.ClassCount;i++)
        {
            var role=(FrontierRole)i;
            var kit=new GearBag{library=bag.library,role=role};
            kit.Restore(1);
            float talents=PilotTalents.Power(role)*PilotTalents.Cadence(role);
            foreach(var entry in kit.library.entries)
            {
                if(!GearLibrary.CanWield(role,entry.category))continue;
                bool starter=entry.id==kit.Current.id;
                var copy=starter?kit.Current:kit.Add(entry.id,Grade.Common);
                var shot=gun.BaseFire(kit,copy);
                float dps=shot.hit*shot.rate/talents;
                float sustained=role==FrontierRole.Heavy
                    ? dps*(1+(CycloneLaser.BurstMultiplier-1)*HeavyPilot.Duration/WeaponShooting.OrbCooldown)
                    : dps+FrontierAbilities.WaveDamage/WeaponShooting.WaveCooldown+
                        FrontierAbilities.OrbDamage/WeaponShooting.OrbCooldown;
                Check(sustained>=260 && sustained<=300,"sustained DPS "+role+"/"+entry.id+" = "+sustained);
                if(!starter)continue;
                starters++;
                Check(dps>=235 && dps<=260,"base DPS "+role+" = "+dps);
                low=Min(low,sustained);
                high=Max(high,sustained);
            }
        }
        Check(starters==PlayerProgression.ClassCount,"missing class starter");
        Check(high<=low*1.08f,"starter DPS spread "+low+" / "+high);
    }

    internal void VerifyShots()
    {
        Check(look && walk && look!=walk && buffer && damage>0 && interval>0,"bindings");
        VerifyBalance();
        var ammo=gun.projectilePrefab.GetComponent<ProjectileMovement>();
        Check(Abs(damage-ammo.damage*gun.WeaponDamageScale*(heavy?CycloneLaser.Power:1))<.001f &&
            Abs(1/interval-gun.fireRate*2f*(heavy?CycloneLaser.SpeedMultiplier:1))<.001f &&
            Abs(reach-gun.ShotRange)<.001f,"campaign output");
        var p=faces[0].transform.position;
        clock=.54f;Targets();
        Check(Vector3.Distance(faces[0].transform.position,p)>.15f,"lateral movement");
        ResetRun();
        bool original=automatic;
        automatic=false;
        VerifyTrigger();
        for(int i=0;i<3;i++)
        {
            var vector=plates[i].transform.position-pilot.position;
            yaw=Atan2(vector.x,vector.z)*Rad2Deg;
            pitch=-Asin(vector.normalized.y)*Rad2Deg;
            SetView();Resolve();
            Check(aim.Target==plates[i],"manual plate "+i);
            Fire();Advance(2f);
            Check(hits==i+1,"physical pulse "+i);
        }
        Centre();yaw=150;SetView();Resolve();
        Check(!aim.Target,"free aim");Fire();Advance(2f);
        Check(fired==4 && hits==3 && Abs(total-3*damage)<.01f,"score");
        Centre();pitch=15;automatic=true;SetView();Resolve();
        Check(aim.Target==plates[1],"automatic vertical correction");
        automatic=original;
    }

    internal void VerifyBench()
    {
        Check(profile==1 && fixedPlates,"test toggles");
        var anchor=plates[0].transform.position;
        clock=1.3f;Targets();
        var elite=FoeCatalog.Durability(24,map);
        Check(anchor==plates[0].transform.position && full.hp==elite.hp && full.armor==elite.plating,"static elite target");
        Resolve();Fire();Advance(2);
        Check(hits==1 && lastPlate==1 && shields[1].armor<full.armor && shields[0].armor==full.armor &&
            Abs(total-damage)<.001f,"independent shields");
        shields[1]=new PlateState {hp=1,armor=2};
        Fire();Advance(2);
        Check(destroyed==1 && shields[1].hp==full.hp && shields[1].armor==full.armor &&
            Abs(total-damage-3)<.001f,"overkill and rearm");
        CyclePlate(1);
        Check(full.hp==FoeCatalog.Durability(19,map).hp && total==0,"epic");
        CyclePlate(1);
        Check(full.hp==FoeCatalog.Durability(FoeCatalog.Bosses[map-1].id,map).hp,"boss");
        CyclePlate(1);
        Check(profile==0 && full.armor==0,"practice");

        var sample=new GearBag{library=bag.library,role=FrontierRole.Heavy,stock=new BaseStock()};
        var equipped=sample.Add("Cyclone",Grade.Common);
        sample.Add("Mica",Grade.Common);
        sample.Add("Hydra",Grade.Mythic);
        var laser=sample.Add("Spectra",Grade.Epic);
        sample.Assign(laser,true,20);
        sample.Add("Atlas",Grade.Rare);
        var original=JsonUtility.ToJson(sample);
        SetChoices(sample,20);
        Check(choices.Count==3 && choices[0]==equipped && choices[1]==laser,"eligible secondary");
        CycleWeapon(1);
        Check(damage==gun.BaseFire(sample,laser).hit && reach==sample.Stats(laser).range,"laser profile");
        Resolve();Fire();
        Check(fired==1 && hits==1 && total==damage,"laser damage");
        CycleWeapon(1);
        Check(fired==0 && total==0 && choices[item].id=="Atlas","reserve weapon");
        CycleWeapon(1);
        Check(item==0 && JsonUtility.ToJson(sample)==original,"selection never equips");
    }

    internal void VerifyReset()
    {
        if(fired!=0 || hits!=0 || total!=0 || clock!=0 || running)
            throw new System.InvalidOperationException("Frontier / Training / reset");
    }
#endif
}
}
