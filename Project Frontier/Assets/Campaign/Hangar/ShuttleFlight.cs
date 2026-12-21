namespace Frontier.Campaign
{
using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

// The mission clock is frozen. Only the flight, hand and menu use unscaled time.
// Gameplay camera and scout stay where they were; no character teleports or
// navigation, progression or respawn updates are necessary during a cut.
[DisallowMultipleComponent]
public sealed class ShuttleFlight : MonoBehaviour
{
    static ShuttleFlight current;
    public static Vector3 PilotPosition {get; private set;}
    FlightBeacon beacon;
    float lookYaw, lookPitch, bodyYaw, gait, walked, nextStep;
    Vector3 local;
    Quaternion frame;
    Vector3 centre;
    bool manual;
    public static bool Active => current != null;
    public static string Phase { get; private set; } = "";
    PlayerHealth player;
    HangarCamera rig;
    Camera lens;
    Vector3 originalPosition, ground;
    Quaternion originalRotation;
    float fov, near, far;
    CameraClearFlags clear;
    Color sky;
    int map;
    bool planet => map > 1;
    bool colony => map >= 3;
    bool extracting, captured, restored;
    FlightOverlay ui;
    BoardingScout actor;
    WristConsole wrist;
    OrbitalDock dock;
    LandingDust dust;
    FrontierShuttle craft;
    readonly List<Canvas> canvases = new();
    readonly List<Renderer> hidden = new();
    static string T(string pl,string en) => LocalGameSettings.Text(pl,en);
    static float S(float a,float b,float t) => SmoothStep(0,1,InverseLerp(a,b,t));
    static float Frame
    {
        get
        {
#if UNITY_EDITOR
            if (Time.captureDeltaTime>0) return Time.captureDeltaTime;
#endif
            return Min(Time.unscaledDeltaTime,.0667f);
        }
    }
    static Vector3 P(float x,float y,float z) => new(x,y,z);
    static readonly Vector3 Station = new(0,2000,0);
    static readonly Vector3 WalkStart = new(0,.026f,-7.55f);

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Clear() { current=null;Phase="";PilotPosition=Vector3.zero; }

    public static void Arrive(PlayerHealth hero) => Begin(hero,false);
    public static void Extract(PlayerHealth hero) => Begin(hero,true);
    static void Begin(PlayerHealth hero,bool leaving)
    {
        if (Active || !hero) return;
        var view = FindAnyObjectByType<HangarCamera>();
        if (!view)
        {
            if (leaving) SoloMenu.OpenCampaign(MissionTravel.Map);
            return;
        }
        var flight=new GameObject("Shuttle sequence").AddComponent<ShuttleFlight>();
        current=flight;
        flight.player=hero;
        flight.rig=view;
        flight.map=MissionTravel.Map;
        flight.extracting=leaving;
        flight.StartCoroutine(flight.Sequence());
    }

#if UNITY_EDITOR
    bool preview;
    // Drive the real boarding sequences without kills, rewards or saved changes.
    internal static void Preview(PlayerHealth hero)
    {
        Arrive(hero);
        if(current)current.preview=true;
    }
#endif

    IEnumerator Sequence()
    {
        if (extracting)
        {
            // Let the last hit, collapse and camera shake finish before the wrist cut.
#if UNITY_EDITOR
            yield return null;
            if(!preview)
#endif
            yield return new WaitForSeconds(1.05f);
        }
        Time.timeScale=0;
        yield return null;
        Capture();
        if (extracting)
        {
            yield return ReachPad();
            yield return Call();
            craft.gameObject.SetActive(true);
            if(actor)actor.gameObject.SetActive(true);
            yield return Approach(true);
            Landed();
            yield return Walk(true);
            ui.Caption("");
            yield return Launch();
            yield return Orbit();
            int chosen=ui.Choice;
            bool protect=false;
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
            protect=player.TestImmortal;
#endif
            Restore(false);
            if(chosen==FlightOverlay.Base)
                SoloMenu.OpenCampaign(Min(map+1,MissionTravel.MapCount));
            else
                MissionTravel.StartMap(chosen,true,protect);
        }
        else
        {
            Stage();
            yield return Approach(false);
            Landed();
            yield return Walk(false);
            yield return EnterMap();
            Restore(true);
#if UNITY_EDITOR
            if(preview)
            {
                Debug.Log("Frontier / Flight / OK / landing, ramp and disembarkation");
                Extract(player);
                if(current)current.preview=true;
                Time.timeScale=0;
            }
#endif
        }
        Destroy(gameObject);
    }

    void Capture()
    {
        lens=rig.GetComponent<Camera>();
        originalPosition=lens.transform.position;
        originalRotation=lens.transform.rotation;
        fov=lens.fieldOfView; near=lens.nearClipPlane; far=lens.farClipPlane;
        clear=lens.clearFlags; sky=lens.backgroundColor;
        rig.enabled=false;
        lens.nearClipPlane=.03f;
        captured=true;
        foreach (var c in FindObjectsByType<Canvas>(FindObjectsSortMode.None))
            if (c.isRootCanvas && c.enabled && c.sortingOrder<30000)
            {
                canvases.Add(c); c.enabled=false;
            }
        foreach (var r in player.GetComponentsInChildren<Renderer>(true))
            if (!r.forceRenderingOff) { hidden.Add(r); r.forceRenderingOff=true; }
        ui=new FlightOverlay();
        ui.Bind(player);
        beacon=FlightBeacon.Create();
        beacon.gameObject.SetActive(false);
        actor=BoardingScout.Create(player.GetComponentInChildren<ScoutMotion>(true));
        if(actor)actor.gameObject.SetActive(false);
    }

    static void Remove(Component c)
    {
        if (!c) return;
        c.gameObject.SetActive(false);
        Destroy(c.gameObject);
    }
    void Restore(bool gameplay)
    {
        if (restored) return;
        restored=true;
        if (current==this) Clear();
        ui?.Remove();
        Remove(beacon);
        Remove(wrist); Remove(craft); Remove(dock); Remove(dust); Remove(actor);
        if (!captured || !lens) return;
        lens.transform.SetPositionAndRotation(originalPosition,originalRotation);
        lens.fieldOfView=fov; lens.nearClipPlane=near; lens.farClipPlane=far;
        lens.clearFlags=clear; lens.backgroundColor=sky;
        foreach (var r in hidden) if (r) r.forceRenderingOff=false;
        foreach (var c in canvases) if (c) c.enabled=true;
        if (ui!=null && ui.Skipping && lens.TryGetComponent(out HangarSignals audio)) audio.StopFlight();
        if (rig) rig.enabled=true;
        if (gameplay) Time.timeScale=1;
    }
    void OnDestroy() { if (current==this) Restore(true); }
    void Update() { ui?.Fit(); }

    void Landed()
    {
        if(ui.Skipping && lens.TryGetComponent(out HangarSignals audio)) audio.StopFlight();
        ui.ResetSkip();
        ui.Fade(0);
        craft.transform.SetPositionAndRotation(ground,PadRotation);
        craft.Pose(0,1,1);
        if(dust) dust.Pose(3.55f,0,0);
    }

    // One timing function shared by every stage. A slow frame cannot skip the
    // contact pose or instantly dismiss a button on an application resume.
    IEnumerator Animate(float duration,System.Action<float> pose,bool allowSkip=true)
    {
        for(float t=0;t<duration;t+=Frame)
        {
            if (allowSkip && ui.Skipping) yield break;
            pose(t);
            yield return null;
        }
        pose(duration);
    }
    void Look(Vector3 offset,Vector3 aim,float angle)
    {
        lens.transform.SetPositionAndRotation(ground+offset,Quaternion.LookRotation(aim-offset));
        lens.fieldOfView=angle;
    }

    // After the boss the player controls the last leg to the pickup beacon.
    // No elapsed-time fallback can call the shuttle or leave the map.
    IEnumerator ReachPad()
    {
        Phase="Exit";
        Stage();
        craft.gameObject.SetActive(false);
        if(dock)dock.OpenGate(1);
        ui.Caption(T("Podejdź do punktu odbioru","Reach the pickup beacon"),"",false);
        Vector3 target=WalkStart;
        if(colony)
        {
            // These arenas share the pickup deck with gameplay. Preserve the
            // scout's actual final position and face the extraction marker so
            // straight ahead is always a valid route, even after a side dodge.
            Vector3 spot=ground+WalkStart;
            Vector3 toPad=spot-DeckPoint(player.transform.position);
            toPad.y=0;
            var heading=toPad.sqrMagnitude>.0001f ? Quaternion.LookRotation(toPad) : Quaternion.identity;
            StartPilot(spot,heading,Vector3.back*toPad.magnitude);
            target=Vector3.zero;
        }
        else StartPilot(ground,Quaternion.identity,WalkStart-Vector3.forward*5.56f);
        float start=Time.unscaledTime;
        int previousDistance=-1,previousSide=0;
        while(true)
        {
            ui.Fade(1-S(0,.27f,Time.unscaledTime-start));
            if(colony)
            {
                Drive(-60,60,60,false);
                int metres=CeilToInt(local.magnitude);
                float bearing=DeltaAngle(lookYaw,Atan2(-local.x,-local.z)*Rad2Deg);
                int side=Abs(bearing)<42 ? 0 : bearing>0 ? 1 : -1;
                if(metres!=previousDistance || side!=previousSide)
                {
                    string hint=side==0 ? T("Punkt odbioru","Pickup beacon") :
                        side<0 ? T("Skręć w lewo","Turn left") : T("Skręć w prawo","Turn right");
                    ui.Caption(hint+"   /   "+metres+" m","",false);
                    previousDistance=metres;
                    previousSide=side;
                }
            }
            else Drive(-14.35f,-6.85f,planet?3.4f:2.48f,false);
            float radius=colony ? .46f : .78f;
            Target(target,radius+.08f);
            if ((local-target).sqrMagnitude<radius*radius) break;
            yield return null;
        }
        StopPilot();
        // Boarding is relative to the ship, independent of the direction
        // from which the beacon was approached. Preserve the physical point.
        if(colony) local=PilotPosition-ground;
        yield return Animate(.18f, t=>ui.Fade(t/.18f),false);
        if(actor)actor.gameObject.SetActive(false);
    }

    IEnumerator Call()
    {
        Phase="Wrist";
        var heading=Quaternion.identity;
        Vector3 eye=PilotPosition+Vector3.up*1.63f;
        // Keep the entire device in front of the nearest scenery if the
        // final hit was made with the scout looking into a wall.
        int mask=LayerMask.GetMask("ArenaObstacle");
        for (int i=0;i<4;i++)
        {
            if (!Physics.CheckSphere(eye+heading*P(0,-.21f,.4f),.39f,mask,QueryTriggerInteraction.Ignore)) break;
            heading*=Quaternion.Euler(0,90,0);
        }
        lens.fieldOfView=48;
        string secured=map switch {
            1 => T("REGENT POKONANY","REGENT DEFEATED"),
            2 => T("SZYB ZABEZPIECZONY","MINE SECURED"),
            3 => T("ZASILANIE PRZYWRÓCONE","POWER RESTORED"),
            4 => T("PRZEKAŹNIK AKTYWNY","RELAY ONLINE"),
            5 => T("BAZA ODZYSKANA","BASE RECLAIMED"),
            6 => T("STACJA ZABEZPIECZONA","STATION SECURED"),
            7 => T("ODLEWNIA PRZEJĘTA","FOUNDRY RECLAIMED"),
            8 => T("SZLAK OTWARTY","FLIGHT PATH CLEAR"),
            9 => T("PRZEJŚCIE ODKRYTE","PASSAGE FOUND"),
            12 => T("BASTION ODZYSKANY","BASTION RECLAIMED"),
            13 => T("ODLEWNIA PRZEJĘTA","FOUNDRY SECURED"),
            16 => T("KONWÓJ OCALONY","CONVOY SAVED"),
            15 => T("KOLONIŚCI OCALENI","COLONISTS SAVED"),
            14 => T("PASAŻ UCISZONY","ARCADE SILENCED"),
            11 => T("OSADA ZABEZPIECZONA","SETTLEMENT SECURED"),
            _ => T("RDZEŃ WYŁĄCZONY","CORE OFFLINE")
        };
        ui.Caption(secured,T("Wezwij transport do punktu odbioru","Request extraction at the landing pad"),false);
        wrist=WristConsole.Create(lens);
        yield return Animate(.72f,t=>{
            ui.Fade(1-S(0,.25f,t));
            lens.transform.SetPositionAndRotation(eye,heading*Quaternion.Euler(6+28*S(0,.64f,t),0,0));
            wrist.Pose(S(.04f,.69f,t),0,0);
        },false);
        Phase="Call";
        ui.Call(true);
        while (!ui.Called)
        {
#if UNITY_EDITOR
            if(preview)break;
#endif
            if (Input.GetKeyDown(KeyCode.Return)) break;
            yield return null;
        }
        Phase="Confirm";
        ui.Call(false);
        bool linked=false;
        yield return Animate(1.1f,t=>{
            float tap=S(.015f,.33f,t)*(1-S(.415f,.73f,t));
            if (!linked && t>=.33f)
            {
                linked=true;
                HangarSignals.Flight(HangarSignals.Cue.Uplink);
                ui.Caption(T("SYGNAŁ WYSŁANY","SIGNAL SENT"),"",false);
            }
            wrist.Pose(1-S(.84f,1.1f,t),tap,S(.31f,.85f,t));
            ui.Fade(S(.87f,1.1f,t));
        },false);
        Remove(wrist); wrist=null;
    }

    void Stage()
    {
        if (planet)
        {
            float pickupZ=map==2 ? 245.4f : ColonyPath.End-15;
            ground=P(extracting && map==2 ? 6.6f:0,0,DuneWorld.Origin+(extracting?pickupZ:WalkStart.z));
            dust=LandingDust.Create(ground);
            if(colony && dust.TryGetComponent(out MeshRenderer particles))
            {
                // LandingDust owns this unique material and the reusable jet mesh.
                // Every destination reacts to the same thrust in its own material.
                var plume=Resources.Load<Shader>("FlightWake");
                if(plume && plume.isSupported)
                {
                    var material=particles.sharedMaterial;
                    var field=material.GetTexture("_Field");
                    material.shader=plume;
                    material.SetTexture("_Field",field);
                    material.SetFloat("_World",map);
                    material.SetColor("_Tint",MissionTravel.Accent(map));
                }
                else dust.gameObject.SetActive(false);
            }
        }
        else
        {
            ground=Station;
            dock=OrbitalDock.Create(ground);
            lens.clearFlags=CameraClearFlags.SolidColor;
            lens.backgroundColor=Color.black;
        }
        lens.farClipPlane=520;
        craft=FrontierShuttle.Create();
        craft.GroundY=ground.y;
        if (actor && extracting)
        {
            actor.gameObject.SetActive(true);
            actor.Pose(ground+WalkStart,Quaternion.identity,0,0);
        }
    }

    IEnumerator Approach(bool pickup)
    {
        Phase=pickup ? "Pickup" : "Approach";
        ui.Caption(pickup ? T("PROM W DRODZE","SHUTTLE INBOUND") :
            $"{map:00}    /    {MissionTravel.Name(map).ToUpperInvariant()}");
        HangarSignals.Flight(HangarSignals.Cue.Arrival);
        yield return Animate(3.55f,t=>{
            float coast=1-S(0,2.4f,t);
            float drop=1-S(.12f,2.92f,t);
            float power=(.57f+.38f*S(1.46f,2.68f,t))*(1-S(2.84f,3.46f,t));
            Vector3 p=P(-11*coast,7.3f*drop+.24f*Sin(PI*coast)-.038f*Sin(PI*InverseLerp(2.84f,3f,t)),11f*coast);
            if (planet && pickup) p=P(-15*coast,p.y,2.4f*coast);
            // Dock within the open shaft. Keep the nose and wings inside the
            // corridor, including during the bank above the treeline.
            if (colony) p=P((pickup?-8:-7)*coast,p.y,(pickup?3f:7f)*coast);
            float yaw=(planet && pickup?96:129)*coast;
            // Alternate the approach side in the outer system. The cave
            // descent flattens out before the wing tips reach the portal.
            float side=map==6 || map==8 || map==10 ? -1 : 1;
            p.x*=side;
            if(map==9) p.y*=.67f;
            craft.transform.SetPositionAndRotation(ground+PadRotation*p,PadRotation*Quaternion.Euler(-6*coast,yaw*side,side*9*Sin(coast*PI)));
            // Deploy undercarriage before contact, ease through the short
            // compression stroke, then lower the ramp onto the landing pad.
            craft.Pose(power,S(.38f,2.03f,t),S(2.96f,3.55f,t));
            if (dust) dust.Pose(t,p.y,power);
            float ease=S(0,3.73f,t);
            var camera=Vector3.Lerp(P(5.1f,2.1f,-10.65f),P(5.8f,2.76f,-9.55f),ease);
            if (planet) camera.x-=2.2f;
            camera.x*=side;
            Look(PadRotation*camera,PadRotation*(p*.87f+P(0,1.42f,-.45f)),Lerp(44,42,ease));
            ui.Fade(1-S(0,.31f,t));
        });
    }

    Quaternion PadRotation => planet && !extracting ? Quaternion.Euler(0,180,0) : Quaternion.identity;
    void StartPilot(Vector3 origin,Quaternion orientation,Vector3 start)
    {
        centre=origin;frame=orientation;local=start;
        lookPitch=lookYaw=bodyYaw=gait=walked=0;
        nextStep=ScoutStride.WalkLength*(.5f-.145f);
        PilotPosition=centre+frame*local;
        if(!manual) ui.Piloting(true);
        manual=true;
        beacon.gameObject.SetActive(true);
    }

    void StopPilot()
    {
        ui.Piloting(false);
        manual=false;
        beacon.gameObject.SetActive(false);
    }

    void Target(Vector3 point,float radius)
    {
        beacon.Pose(centre+frame*point,Time.unscaledTime,radius);
    }

    // Local +Z points toward the current destination. The forward stick
    // always moves away from the camera, including the reversed descent.
    static float Ramp(float depth)
    {
        var toe=FrontierShuttle.RampFoot;
        var hinge=FrontierShuttle.RampHinge;
        return Lerp(toe.y,hinge.y,InverseLerp(toe.z,hinge.z,depth));
    }

    Vector3 DeckPoint(Vector3 world)
    {
        return P(Clamp(world.x,-17,17),ground.y+WalkStart.y,Clamp(world.z,ground.z-55,ground.z+12));
    }

    void Drive(float rear,float front,float width,bool onShip)
    {
        float dt=Frame;
        bool down = Phase=="Disembark";
        bool boarding = Phase=="Board";
        bool narrow = onShip && (down ? -local.z : local.z)>-5.31f;
        bool freeExit=colony && Phase=="Exit";
        float limit=narrow ? 28 : 77;
        lookYaw+=ui.Turn*112*dt;
        lookPitch=Clamp(lookPitch-ui.Tilt*82*dt,narrow?-42:-68,narrow?39:58);
        if(Input.GetKeyDown(KeyCode.Home)) lookPitch=0;
        lookYaw=freeExit ? DeltaAngle(0,lookYaw) : Clamp(lookYaw,-limit,limit);
        var heading=Quaternion.Euler(0,lookYaw,0);
        Vector2 input=Vector2.ClampMagnitude(ui.Move,1);
#if UNITY_EDITOR
        if(preview)input=Vector2.up;
#endif
        Vector3 travel=heading*P(input.x,0,input.y);
        float speed=narrow?2.36f:3.26f;
        var before=local;
        var next=local+travel*(dt*speed);
        next.z=Clamp(next.z,rear,front);
        if (onShip)
        {
            // A lateral approach cannot climb the side of the ramp or
            // walk through a thruster. Line up at the foot before ascending.
            float dir=down?-1f:1f;
            float depth=dir*next.z;
            float edge=FrontierShuttle.RampFoot.z-.18f;
            if (depth>edge && Abs(local.x)>.48f)
            {
                depth=edge;
                next.z=dir*depth;
            }
            if (depth>edge) width=.48f;
            next.y=Ramp(depth);
        }
        next.x=Clamp(next.x,-width,width);
        if(freeExit && travel.sqrMagnitude>0)
            next=Quaternion.Inverse(frame)*(DeckPoint(centre+frame*next)-centre);
        local=next;
        Vector3 delta=local-before;
        float step=delta.magnitude;
        bool moving=step>.00005f;
        walked+=step;
        PilotPosition=centre+frame*local;
        if(moving && walked>=nextStep)
        {
            // Same heel-strike phase and path length as BoardingScout.Pose.
            nextStep+=ScoutStride.WalkLength*.5f;
            bool ramp=onShip && (down?-local.z:local.z)>-5.06f;
            HangarSignals.FlightStep(PilotPosition,ramp);
        }
        gait=MoveTowards(gait,moving ? Clamp01(step/Max(.001f,dt*1.4f)) : 0,dt*11);
        float angle=moving ? Atan2(delta.x,delta.z)*Rad2Deg : lookYaw;
        bodyYaw=MoveTowardsAngle(bodyYaw,angle,dt*480);
        var facing=Quaternion.Euler(0,bodyYaw,0)*Vector3.forward;
        if(onShip)
        {
            float dir=down?-1:1;
            float z=dir*local.z;
            float span=dir*facing.z*.18f;
            facing.y=(Ramp(z+span)-Ramp(z-span))/.36f;
        }
        // Inside the small bay the view starts at eye height. Ease out to
        // a chase camera as soon as the rear bulkhead clears the lens.
        float extension=down ? Clamp((local.z-3.63f)*.96f,0,3.04f) : 3.04f;
        float k=extension/3.04f;
        float cameraHeight=Lerp(1.47f,2.18f,k);
        if (boarding) cameraHeight-=.42f*S(-4.84f,-2.14f,local.z);
        Vector3 offset=heading*P(.5f*k,cameraHeight,-extension);
        if(down) offset.x=Clamp(offset.x,-.43f,.43f);
        Vector3 cam=local+offset;
        if (freeExit)
        {
            // The camera is behind the scout when facing back from the edge.
            Vector3 world=centre+frame*cam;
            world.x=Clamp(world.x,-19.5f,19.5f);
            world.z=Clamp(world.z,ground.z-56.5f,ground.z+14);
            cam=Quaternion.Inverse(frame)*(world-centre);
        }
        else if (Phase=="Gate" || Phase=="Exit" && dock)
        {
            cam.x=Clamp(cam.x,-2.65f,2.65f);
            cam.z=Max(cam.z,-17.56f);
            if(Phase=="Exit") dock.OpenGate(1);
        }
        if(actor)
        {
            if(actor.gameObject.activeSelf!=(extension>1.17f))actor.gameObject.SetActive(extension>1.17f);
            actor.Pose(PilotPosition,frame*Quaternion.LookRotation(facing),walked,gait);
        }
        var focus=local+heading*P(.06f*k,Lerp(.66f,.89f,k),2.82f);
        lens.transform.SetPositionAndRotation(centre+frame*cam,frame*Quaternion.LookRotation(focus-cam)*Quaternion.Euler(lookPitch,0,0));
        lens.fieldOfView=Lerp(68,59,k);
    }

    IEnumerator Walk(bool boarding)
    {
        Phase=boarding ? "Board" : "Disembark";
        ui.Caption(boarding ? T("Wejdź po rampie do kabiny","Walk up the ramp into the cabin")
            : T("Zejdź po rampie","Walk down the ramp"),"",false);
        var start=boarding ? local : Quaternion.Euler(0,180,0)*FrontierShuttle.Cabin;
        StartPilot(ground,boarding?Quaternion.identity:PadRotation*Quaternion.Euler(0,180,0),start);
        for(;;)
        {
            if(boarding)
            {
                Drive(-10.45f,-1.85f,2.68f,true);
                Target(local.z< -5.42f ? FrontierShuttle.RampFoot-Vector3.forward*.27f : FrontierShuttle.Cabin,.44f);
                if (local.z<=-5.16f && Abs(local.x)>.48f)
                    ui.Caption(T("Stań na wprost rampy","Line up with the ramp"),"",false);
                else ui.Caption(T("Wejdź po rampie do kabiny","Walk up the ramp into the cabin"),"",false);
                if(local.z>=-2.04f && Abs(local.x)<=.48f)break;
            }
            else
            {
                Drive(1.85f,7.55f,1.8f,true);
                Target(P(0,.03f,7.55f),.78f);
                if(local.z>=7.54f) break;
            }
            yield return null;
        }
        if (boarding)
        {
            StopPilot();
            if(actor)actor.gameObject.SetActive(false);
        }
    }

    IEnumerator EnterMap()
    {
        if (!planet)
        {
            Phase="Gate";
            ui.Caption(T("Przejdź przez śluzę","Enter the airlock"),"",false);
            bool triggered=false;
            float aperture=0;
            while(true)
            {
                if(!triggered && local.z>=9.16f)
                {
                    triggered=true;
                    HangarSignals.Flight(HangarSignals.Cue.Gate);
                }
                if (triggered) aperture=Min(1,aperture+Frame/1.17f);
                dock.OpenGate(SmoothStep(0,1,aperture));
                Drive(6.6f,aperture<.81f?11.33f:15.15f,1.98f,false);
                Target(P(0,.03f,14.95f),.92f);
                if(local.z>=15.12f)break;
                yield return null;
            }
            yield return Animate(.19f,t=>ui.Fade(t/.19f),false);
            rig.GetComponent<HangarScenery>()?.SetOverhead(false);
            lens.clearFlags=clear;
            lens.backgroundColor=sky;
        }
        Phase="Entry";
        string approach=map switch {
            1 => T("Wejdź do hangaru","Enter the hangar"),
            2 => T("Podejdź do kolonii","Reach the colony"),
            3 => T("Wejdź do elektrowni","Enter the power station"),
            4 => T("Przejdź do doku","Reach the courier dock"),
            5 => T("Wejdź do osady","Enter the settlement"),
            6 => T("Podejdź do stacji polarnej","Approach the polar station"),
            7 => T("Wejdź do odlewni","Enter the foundry"),
            8 => T("Przejdź na pomost","Step onto the gantry"),
            9 => T("Wejdź do jaskiń","Enter the caves"),
            12 => T("Przejdź do stacji badawczej","Reach the research facility"),
            13 => T("Wejdź do śluzy odlewni","Enter the foundry airlock"),
            16 => T("Przechwyć rozkaz ataku na konwój","Intercept the convoy attack order"),
            15 => T("Odbierz sygnał ze Stacji Polarnej","Trace the polar distress call"),
            14 => T("Wejdź do nocnego pasażu","Enter the night arcade"),
            11 => T("Wejdź do osady złomiarzy","Enter the salvage settlement"),
            _ => T("Przekrocz próg rdzenia","Enter the core")
        };
        ui.Caption(approach,"",false);
        float distance=planet?DuneMission.ApproachLength:3.85f;
        var end=player.transform.position-Vector3.up*.985f;
        Quaternion yaw=Quaternion.Euler(0,player.transform.eulerAngles.y,0);
        centre=end-yaw*Vector3.forward*distance;
        frame=yaw;
        local=P(local.x,0,0);
        float start=Time.unscaledTime;
        for(;;)
        {
            if(!planet) ui.Fade(1-S(0,.19f,Time.unscaledTime-start));
            Drive(planet?-1.5f:0,distance,1.98f,false);
            Target(P(0,0,distance),1);
            if(local.z>=distance-.01f)break;
            yield return null;
        }
        player.transform.SetPositionAndRotation(PilotPosition+Vector3.up*.985f,yaw*Quaternion.Euler(0,lookYaw,0));
        var move=player.GetComponent<PlayerMovement>();
        if(move && move.cameraPivot)move.cameraPivot.rotation=player.transform.rotation;
        StopPilot();
        if (actor) actor.gameObject.SetActive(false);
    }

    IEnumerator Launch()
    {
        Phase="Launch";
        HangarSignals.Flight(HangarSignals.Cue.Liftoff);
        yield return Animate(2.84f,t=>{
            float lift=InverseLerp(.62f,2.84f,t);
            float rise=Pow(lift,1.56f);
            float rush=Pow(InverseLerp(.91f,2.84f,t),2.65f);
            float power=S(.09f,.69f,t);
            Vector3 p=planet ? P(-3*rush,27.5f*rise,(colony?6:33)*rush) : P(-5*rush,13.3f*rise,49*rush);
            craft.transform.SetPositionAndRotation(ground+p,Quaternion.Euler(-18*S(.58f,2.65f,t),-7*rise,7*rise));
            craft.Pose(power,1-S(1.05f,1.85f,t),1-S(0,.59f,t));
            if (dust) dust.Pose(6.5f+t,p.y,power);
            // Cut from the sealing door to the front quarter once the
            // skids clear the deck. Both shots track the same powered climb.
            if(t<.83f)
                Look(P(3.22f,1.59f,-8.21f-.46f*t),p+P(0,1.56f,-2.36f),53);
            else
            {
                float pan=S(.83f,2.65f,t);
                Vector3 lensPos=P(-8.14f+2.35f*pan,1.05f+1.4f*pan,6.45f+2.15f*pan);
                Look(lensPos,p+P(0,1.58f,0),Lerp(47,64,S(.93f,1.83f,t)));
            }
            ui.Fade(S(2.46f,2.81f,t));
        });
    }

    IEnumerator Orbit()
    {
        Phase="Orbit";
        Remove(dust); dust=null;
        if(!craft) craft=FrontierShuttle.Create();
        ground=Station;
        if(!dock)dock=OrbitalDock.Create(ground);
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=Color.black;
        lens.farClipPlane=500;
        craft.GroundY=ground.y;
        if(ui.Skipping && lens.TryGetComponent(out HangarSignals audio))audio.StopFlight();
        ui.ResetSkip();
        ui.Route(map);
#if UNITY_EDITOR
        if(preview)Debug.Log("Frontier / Flight / OK / pickup, boarding, takeoff and route selection");
#endif
        float t=0;
        while(ui.Choice==0)
        {
            ui.Fade(1-S(0,.52f,t));
            craft.transform.SetPositionAndRotation(ground+P(0,13f+.21f*Sin(1.4f*t),0),
                Quaternion.Euler(-3,122+8*Sin(.29f*t),-6+3*Cos(.52f*t)));
            craft.Pose(.52f,0,0);
            // Keep the cockpit, side engines and skids above the choice panel.
            Look(P(2.15f,17.4f,-11.2f),P(0,13.55f,0),Max(46,2*Atan(6.6f/(11.2f*Max(.55f,lens.aspect)))*Rad2Deg));
            t+=Frame;
            yield return null;
        }
        yield return Animate(.26f,elapsed=>ui.Fade(elapsed/.26f),false);
    }
}
}
