namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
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
        range.Build(screen,scout,()=>Draw(7));
        Mark(S.Panel,0,387,1878,128,Ink,Trim);
        Press("Range.Return",T("DO BAZY","TO BASE"),-793,386,241,88,()=>Draw(7),false,false,31);
        Type(T("STRZELNICA","FIRING RANGE"),-490,409,321,42,35,White,A.Center,true,2);
        Type(LootRules.WeaponLabel(progression.Gear.Current?.id??GearLibrary.Starter(HeavyPilot.Role)).ToUpperInvariant(),
            -490,363,322,37,25,Aqua,A.Center,true,2);
        string[] columns={T("STRZAŁY","SHOTS"),T("TRAFIENIA","HITS"),T("CELNOŚĆ","ACCURACY"),T("OBRAŻENIA","DAMAGE"),"DPS"};
        for(int i=0;i<columns.Length;i++)
        {
            float x=-223+193*i;
            Bar(x-96,387,2,76,Trim);
            Type(columns[i],x,414,184,39,23,Pale,A.Center,true,1);
            range.stats[i]=Type("0",x,368,180,51,39,i==2?Aqua:i==3?Gold:White,A.Center);
        }
        Press("Range.Reset",T("WYZERUJ","RESET"),786,386,248,88,range.ResetRun,false,false,30);
        // Keep the main sight and assisted point distinct, even at full stick travel.
        Bar(0,0,5,5,White);
        for(int s=-1;s<=1;s+=2)
        {
            Bar(s*22,0,17,3,White);Bar(0,s*22,3,17,White);
        }
        range.lockMark=Type("+",0,0,68,68,62,Aqua,A.Center);
        range.hitMark=Type("×",0,0,93,93,76,Gold,A.Center);
        range.feedback=Type("",0,260,660,66,34,Gold,A.Center);
        Mark(S.Panel,0,-265,1116,64,Ink,Trim);
        range.hint=Type("",0,-265,1090,62,28,White,A.Center);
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
    internal void VerifyRange()
    {
        var before=JsonUtility.ToJson(progression.Gear);
        int xp=progression.Experience,units=EnemyMovement.Units.Count;
        var origin=scout.transform.position;
        try
        {
            Draw(7);
            stage.Find("Base.Range").GetComponent<Button>().onClick.Invoke();
            var range=stage.GetComponentInChildren<TrainingRange>();
            if(!range)throw new System.InvalidOperationException("Frontier / Missing range from base");
            range.VerifyShots();
            stage.Find("Range.Reset").GetComponent<Button>().onClick.Invoke();
            range.VerifyReset();
            stage.Find("Range.Return").GetComponent<Button>().onClick.Invoke();
            if(tab!=7 || Time.timeScale!=0 || origin!=scout.transform.position || xp!=progression.Experience ||
               before!=JsonUtility.ToJson(progression.Gear) || units!=EnemyMovement.Units.Count)
                throw new System.InvalidOperationException("Frontier / Practice changed campaign state");
            Debug.Log("Frontier / Range / OK / movement, 3 heights, aim, shots, accuracy, damage, reset and base");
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
    Transform room,pilot;
    Camera sight;
    RenderTexture buffer;
    RangeBay bay;
    VirtualJoystick walk,look;
    GameObject trigger;
    System.Action leave;
    AudioSource sound;
    AudioClip shot,hit;
    bool automatic,heavy,running;
    float speed,radius,damage,interval,rotationSpeed,reach;
    float yaw,pitch,clock,readyAt,paintAt,feedbackUntil,soundAt,firstShot;
    int fired,hits,pressId=int.MinValue;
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

    internal void Build(RawImage output,PlayerHealth owner,System.Action onReturn)
    {
        leave=onReturn;
        aim=new AimSweep();
        var motor=owner.GetComponent<PlayerMovement>();
        var turning=owner.GetComponent<PlayerRotation>();
        var gun=owner.GetComponentInChildren<WeaponShooting>(true);
        var ammo=gun.projectilePrefab.GetComponent<ProjectileMovement>();
        rotationSpeed=turning.rotationSpeed;
        heavy=HeavyPilot.Selected;
        // Match the standard and Cyclone pulse cadence, including gear and
        // passive talents. The range represents unarmoured targets.
        interval=.5f/Max(.01f,gun.fireRate)/(heavy?2.5f:1);
        damage=ammo.damage*gun.WeaponDamageScale*(heavy?.55f:1);
        speed=gun.ShotSpeed;
        reach=gun.ShotRange;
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
        rounds=new Projectile[heavy?1:Clamp(CeilToInt(2.4f/interval)+2,16,96)];
        for(int i=0;i<rounds.Length;i++)
        {
            var pulse=bay.Model(room,bay.tracer).transform;
            pulse.gameObject.SetActive(false);
            rounds[i].model=pulse;
        }
        sound=gameObject.AddComponent<AudioSource>();
        sound.playOnAwake=false;sound.ignoreListenerPause=true;
        shot=Resources.Load<AudioClip>("FrontierAudio/Pulse");
        hit=Resources.Load<AudioClip>("FrontierAudio/Hit");
    }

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
                if(data is not PointerEventData pointer)return;
                if(down && pressId==int.MinValue){StartPractice();pressId=pointer.pointerId;}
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
        mode.text=automatic?T("CELOWANIE • AUTO","AIM • AUTO"):T("CELOWANIE • RĘCZNE","AIM • MANUAL");
        trigger.SetActive(!automatic && LocalGameSettings.SeparateFire);
        play.text=running?T("PAUZA","PAUSE"):clock>0?T("WZNÓW","RESUME"):"START";
        hint.text=!running
            ?T("Trening bez nagród    /    Zmień tryb celowania lub wybierz START",
               "Training only    /    Choose your aim mode or press START")
            :automatic?T("Skieruj widok na tarczę    /    Ogień automatyczny","Face any plate    /    Automatic fire")
            :LocalGameSettings.SeparateFire?T("Celuj drążkiem    /    OGIEŃ lub spacja","Aim with the stick    /    FIRE or Space")
            :T("Przytrzymaj drążek celowania lub spację, aby strzelać","Hold the aiming stick or Space to fire");
    }
    internal void ResetRun()
    {
        running=false;
        total=readyAt=clock=paintAt=feedbackUntil=soundAt=0;
        firstShot=-1;
        fired=hits=0;
        feedback.text="";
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
    void Pause(){running=false;Refresh();}
    void StartPractice()
    {
        if(running)return;
        running=true;Refresh();
    }

    void Targets()
    {
        for(int i=0;i<3;i++)
        {
            Vector3 p=i switch
            {
                0=>new Vector3(-5.4f+Sin(clock*1.14f)*2.1f,3.04f+.24f*Sin(clock*1.3f),10),
                1=>new Vector3(Sin(clock*.82f)*3.1f,4.5f+.68f*Sin(clock*1.41f),18),
                _=>new Vector3(7+Sin(clock*1.31f)*2.87f,7.5f+Sin(clock*.92f),14)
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

    void Score()
    {
        stats[0].SetText("{0}",fired);
        stats[1].SetText("{0}",hits);
        stats[2].SetText("{0:1}%",fired==0?0:100f*hits/fired);
        stats[3].SetText("{0:1}",total);
        stats[4].SetText("{0:1}",firstShot<0?0:total/Max(interval,clock-firstShot));
        paintAt=clock+.12f;
    }

    void Update()
    {
        if(Input.GetKeyDown(KeyCode.Escape)){leave();return;}
        if(Input.GetKeyDown(KeyCode.Return))ToggleRun();
        if(Input.GetKeyDown(KeyCode.R)){ResetRun();return;}
        if(!running)
        {
            if(clock<=0 && ((look && look.Held) || (walk && walk.Held) || Input.GetKeyDown(KeyCode.Space)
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
            feedbackUntil=0;feedback.text="";hitMark.enabled=false;
        }
        bool firing=aim.Clear && WeaponShooting.Trigger(automatic,aim.Target,look && look.Held,
            Input.GetKey(KeyCode.Space),LocalGameSettings.SeparateFire,pressId!=int.MinValue);
        if(!firing)readyAt=Max(clock,readyAt);
        else if(clock>=readyAt)
        {
            int count=Clamp(FloorToInt((clock-readyAt)/interval)+1,1,12);
            readyAt+=count*interval;
            if(shot && clock>=soundAt && !LocalGameSettings.EffectsMuted)
            {
                sound.PlayOneShot(shot,.21f);
                soundAt=clock+.082f;
            }
            for(int i=0;i<count;i++)Fire();
        }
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
        total+=damage;
        flash[i]=clock+.066f;
        feedback.SetText("0{0}   /   +{1:1}",i+1,damage);
        if(hit && !LocalGameSettings.EffectsMuted && clock>=feedbackUntil-.12f)sound.PlayOneShot(hit,.11f);
        feedbackUntil=clock+.2f;
        Place(hitMark,point);
        hitMark.enabled=true;
    }

#if UNITY_EDITOR
    internal void VerifyShots()
    {
        static void Check(bool test,string name)
        {
            if(!test)throw new System.InvalidOperationException("Frontier / Training / "+name);
        }
        Check(look && walk && look!=walk && buffer && damage>0 && interval>0,"bindings");
        var p=faces[0].transform.position;
        clock=.54f;Targets();
        Check(Vector3.Distance(faces[0].transform.position,p)>.15f,"lateral movement");
        ResetRun();
        bool original=automatic;
        automatic=false;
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

    internal void VerifyReset()
    {
        if(fired!=0 || hits!=0 || total!=0 || clock!=0 || running)
            throw new System.InvalidOperationException("Frontier / Training / reset");
    }
#endif
}
}
