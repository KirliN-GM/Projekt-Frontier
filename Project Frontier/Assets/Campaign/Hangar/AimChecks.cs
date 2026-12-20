#if UNITY_EDITOR
namespace Frontier.Campaign
{
using UnityEditor;
using UnityEngine.EventSystems;
using UnityEngine;

public sealed partial class HangarCamera
{
    const string AimTest = "Frontier/Test celowania";
    [MenuItem(AimTest,true)]
    static bool CanTestAim() => EditorApplication.isPlaying && !EditorApplication.isPaused &&
        Time.timeScale == 0 && !MissionTravel.Busy && !ShuttleFlight.Active;

    // Run synchronously on a private range far outside the map. No damage,
    // settings, UI, active class or player position is changed.
    [MenuItem(AimTest)]
    public static void VerifyAim()
    {
        if (!CanTestAim()) return;
        static void Expect(bool ok, string step)
        {
            if (!ok) throw new System.InvalidOperationException("Frontier / Aim / " + step);
        }
        var root = new GameObject("Aim checks") { hideFlags=HideFlags.DontSave };
        Transform Child(string name)
        {
            var obj = new GameObject(name).transform;
            obj.SetParent(root.transform, false);
            return obj;
        }
        try
        {
            var hero = root.transform;
            hero.position = new Vector3(0, 100, -500);
            var camera = Child("Sight").gameObject.AddComponent<Camera>();
            camera.enabled = false;
            camera.fieldOfView = 66;
            camera.aspect = 16f / 9f;
            Vector3 socket = hero.position + new Vector3(.35f,.15f,0);
            Vector3 eye = socket + Vector3.up*.56f;
            var target = Child("Sentry");
            var body = target.gameObject.AddComponent<CapsuleCollider>();
            body.height = 1.8f;
            body.radius = .45f;
            var motor = target.gameObject.AddComponent<EnemyMovement>();
            motor.target = hero;
            var hp = target.gameObject.AddComponent<EnemyHealth>();
            var check = new AimSweep();
            void Resolve(bool assisted, bool top=false, float pitch=0)
            {
                Physics.SyncTransforms();
                check.Resolve(camera,hero,socket,.95f,.075f,60,pitch,top,assisted);
            }
            void Hit(string step)
            {
                Expect(check.Clear && check.Target == hp, step);
                // Both Cyclone and the rigidbody use this ray after solving.
                Expect(Physics.SphereCast(check.Origin,.075f,check.Direction,out var hit,60) &&
                    hit.collider == body,step+" muzzle");
            }

            // Exercise the real pointer handlers without changing preferences.
            var pad = new GameObject("Test pad",typeof(RectTransform)).GetComponent<RectTransform>();
            pad.SetParent(root.transform,false);
            pad.position = new Vector3(320,180,0);
            pad.sizeDelta = new Vector2(200,200);
            var knob = new GameObject("Test knob",typeof(RectTransform)).GetComponent<RectTransform>();
            knob.SetParent(pad,false);
            var stick = pad.gameObject.AddComponent<VirtualJoystick>();
            stick.background = pad;
            stick.handle = knob;
            var input = new PointerEventData(EventSystem.current) {
                pointerId=17, position=new Vector2(420,180), button=PointerEventData.InputButton.Left
            };
            stick.OnInitializePotentialDrag(input);
            stick.OnPointerDown(input);
            float full = VirtualJoystick.GroundAxis(1,LocalGameSettings.LookX,LocalGameSettings.LookZone);
            Expect(!input.useDragThreshold && stick.Held && stick.GroundTurn == full && full > 0,"first touch");
            input.position=new Vector2(220,180);
            input.pointerId=18;
            stick.OnDrag(input);
            stick.OnPointerUp(input);
            Expect(stick.GroundTurn==full && stick.Held,"ignore other thumb");
            input.pointerId=17;
            stick.OnDrag(input);
            Expect(stick.GroundTurn==-full,"reverse without ramp");
            stick.OnPointerUp(input);
            Expect(!stick.Held && stick.GroundTurn==0 && knob.anchoredPosition==Vector2.zero,"release stops yaw");
            Expect(VirtualJoystick.GroundAxis(.08f,100,8)==0 &&
                   Mathf.Approximately(VirtualJoystick.GroundAxis(.54f,100,8),.625f) &&
                   Mathf.Approximately(VirtualJoystick.GroundAxis(-2,150,30),-1.875f),"linear yaw, gain and clamp");
            foreach(int fps in new[]{30,60,120})
            {
                float sum=0;
                for(int i=0;i<fps;i++)sum+=PlayerRotation.TurnStep(1.25f,120f,1f/fps);
                Expect(Mathf.Abs(sum-150f)<.001f,"yaw at "+fps);
            }
            Expect(PlayerRotation.TurnStep(1.25f,120f,.33f)<=7.501f,"hitch");
            var steering=hero.gameObject.AddComponent<PlayerRotation>();
            foreach(float sign in new[]{-1f,1f})
            {
                steering.SetOverhead(false);
                steering.ReadPitch(sign,1f,false);
                Expect(steering.Pitch==-84f*sign,"FPS limit");
                steering.SetOverhead(true);
                Expect(steering.Pitch==0,"TOP entry");
                for(int i=0;i<120;i++) steering.ReadPitch(sign,1f/30,true);
                Expect(steering.Pitch==0,"TOP auto ignores held elevation");
                PlaceOverhead(camera.transform,hero.position,hero.position.y-1,Quaternion.identity);
                Expect(Quaternion.Angle(camera.transform.rotation,Quaternion.Euler(55,0,0))<.05f,"fixed TOP");
                target.position=socket+Vector3.forward*18;
                Resolve(true,true,steering.Pitch);
                Hit("TOP after FPS");
                Expect(WeaponShooting.Trigger(true,check.Target!=null,false,false),"TOP trigger after FPS");
                var original=camera.WorldToViewportPoint(check.Impact);
                var mark=TopMarker(camera,socket,original);
                Expect(original.y>.84f && mark.y<=.84001f && mark.y>.5f && mark.z>0,"TOP HUD clearance");
                for(int i=0;i<120;i++) steering.ReadPitch(sign*.5f,1f/60,false);
                Expect(steering.Pitch==-20f*sign,"TOP manual no drift");
                steering.ReadPitch(0f,1f/60,false);
                Expect(steering.Pitch==0,"TOP manual thumb release");
                steering.ReadPitch(sign,1f/30,false);
                steering.SetOverhead(false);
                Expect(steering.Pitch==0,"TPP entry");
            }
            steering.SetOverhead(true);
            foreach (float height in new[]{3.5f,-3.5f})
            {
                target.position = socket + new Vector3(0,height,10);
                camera.transform.SetPositionAndRotation(eye, Quaternion.identity);
                Resolve(false);
                Expect(check.Clear && !check.Target && Mathf.Abs(check.Direction.y) < .02f,"manual free aim");
                Resolve(true);
                Hit("automatic vertical " + height);
                Expect(height * check.Direction.y > 0,"direction");
                camera.transform.LookAt(target);
                Resolve(false);
                Hit("manual FPS");
                camera.transform.position = eye + new Vector3(.53f,.53f,-3.05f);
                camera.transform.LookAt(target);
                Resolve(false);
                Hit("manual TPP");
                camera.transform.SetPositionAndRotation(hero.position + new Vector3(0,14,-8),Quaternion.Euler(55,0,0));
                steering.ReadPitch(-Mathf.Sign(height),1f/30,true);
                Resolve(true,true,steering.Pitch);
                Hit("automatic overhead");
                steering.ReadPitch(Mathf.Atan2(height,10)*Mathf.Rad2Deg/PlayerRotation.TopLimit,1f/30,false);
                Resolve(false,true,steering.Pitch);
                Hit("manual overhead");
            }
            camera.transform.SetPositionAndRotation(eye,Quaternion.identity);
            target.position = socket + new Vector3(0,3.5f,10);
            var cover = Child("Wall").gameObject.AddComponent<BoxCollider>();
            cover.gameObject.layer = LayerMask.NameToLayer("ArenaObstacle");
            cover.size = new Vector3(4,8,.1f);
            cover.transform.position = socket + Vector3.forward*3;
            Resolve(true);
            Expect(!check.Target && check.Impact.z < cover.transform.position.z,"solid cover");
            cover.transform.position = socket + Vector3.forward*.45f;
            Resolve(false);
            Expect(!check.Target && check.Origin.z < cover.transform.position.z,"shortened barrel");
            cover.enabled = false;
            target.position = socket + Vector3.forward*.91f;
            Resolve(true);
            Hit("point blank");
            Expect(!WeaponShooting.Trigger(false,true,false,false) && WeaponShooting.Trigger(false,false,true,false) &&
                   WeaponShooting.Trigger(false,false,false,true) && !WeaponShooting.Trigger(true,false,true,false) &&
                   WeaponShooting.Trigger(true,true,false,false),"trigger");
            Expect(PlayerRotation.AdjustPitch(0,1,1) == -84f && PlayerRotation.AdjustPitch(0,-1,1) == 84f,
                "look limits");
            Expect(!WeaponShooting.Trigger(false,true,true,false,true,false) &&
                   WeaponShooting.Trigger(false,false,false,false,true,true) &&
                   WeaponShooting.Trigger(false,false,false,true,true,false) &&
                   !WeaponShooting.Trigger(false,true,false,false,false,true) &&
                   !WeaponShooting.Trigger(true,false,true,false,true,true) &&
                   WeaponShooting.Trigger(true,true,false,false,true,false),"separate fire");
            Expect(VirtualJoystick.LookAxis(.07f,150,8)==0 &&
                   VirtualJoystick.LookAxis(-.28f,50,30)==0 &&
                   VirtualJoystick.LookAxis(.07f,100,0)>0,"dead zone");
            Expect(VirtualJoystick.LookAxis(1,150,30)==1.5f &&
                   VirtualJoystick.LookAxis(-1,50,8)==-.5f &&
                   VirtualJoystick.LookAxis(1,100,8,true)==-1 &&
                   VirtualJoystick.LookAxis(-2,100,8,true)==1,"stick gain and inversion");
            Debug.Log("Frontier / Aim / OK / TOP return after +/-84, 4s hold, HUD, 30/60/120, pointer reverse and release, 3 cameras, both elevations, cover, close range, auto, fire button, X/Y and inversion");
        }
        finally
        {
            DestroyImmediate(root);
            Physics.SyncTransforms();
        }
    }
}
}
#endif
