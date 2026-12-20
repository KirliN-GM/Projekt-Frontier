namespace Frontier.Campaign
{
using System;
using System.Collections.Generic;
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.UI;
using UnityEngine.Rendering;
using UnityEngine.UI;

[DisallowMultipleComponent]
public sealed partial class ColonyViewport : MonoBehaviour, IDragHandler, IPointerClickHandler, IScrollHandler, IPointerDownHandler, IPointerUpHandler
{
    const int Layer=27;
    Transform scene,model;
    Camera lens;
    RenderTexture film;
    float nextFrame;
    AresOrbit orbit;
    Action<Facility> select;
    int[] ranks;
    BastionGuns battery;
    FortStats fort;
    FoeRig raider;
    TMP_Text report;
    int wave,integrity,hull,shot;
    float age,volley,impact,hit,pause;

    static Transform Child(string id,Transform parent)
    {
        var node=new GameObject(id){layer=Layer};
        node.transform.SetParent(parent,false);
        return node.transform;
    }

    internal void Build(RawImage view,int[] levels,AresOrbit state,Action<Facility> choose,
        Facility site,TMP_Text drill,bool large=false)
    {
        orbit=state;
        scene=Child("Ares / diorama",null);
        scene.position=new Vector3(300,1200,-620);
        model=Child("Structures",scene);
        ColonyModel.Build(model,levels,site);
        battery=model.GetComponentInChildren<BastionGuns>();
        ranks=levels;select=choose;
        lens=Child("Survey",scene).gameObject.AddComponent<Camera>();
        lens.enabled=false;
        lens.orthographic=true;
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=new Color32(104,51,36,255);
        lens.cullingMask=1<<Layer;
        lens.nearClipPlane=.1f;lens.farClipPlane=275;
        lens.allowHDR=lens.allowMSAA=lens.useOcclusionCulling=false;
        int w=Mathf.Clamp((int)(Screen.width*(large?1f:.74f)),960,large?2048:1584);
        int h=Mathf.RoundToInt(w*view.rectTransform.sizeDelta.y/view.rectTransform.sizeDelta.x);
        film=new RenderTexture(w,h,24,RenderTextureFormat.ARGB32){name="Ares / camera"};
        lens.targetTexture=film;view.texture=film;
        if(drill && battery)
        {
            report=drill;
            orbit=new AresOrbit();
            orbit.Place(Approach*28.5f,10.6f,45,32);
            fort=new FortStats(levels[0],levels[5]);
            integrity=fort.Health;
            raider=Child("Training drone",scene).gameObject.AddComponent<FoeRig>();
            raider.Build(20,1.52f);
            foreach(var t in raider.GetComponentsInChildren<Transform>(true))t.gameObject.layer=Layer;
            NextWave();
        }
        Frame();
    }
    static readonly Vector3 Approach=new Vector3(-1,0,-1).normalized;
    void Frame()
    {
        var rotation=Quaternion.Euler(orbit.Elevation,orbit.Heading,0);
        lens.transform.SetLocalPositionAndRotation(orbit.Centre-rotation*Vector3.forward*130,rotation);
        lens.orthographicSize=orbit.Size;
        lens.enabled=true;
    }
    internal void Magnify(float factor)
    {
        orbit.Motion(AresOrbit.Middle,AresOrbit.Middle,factor,lens.aspect);
        Frame();
    }
    internal void Home(){orbit.Reset();Frame();}
    internal void Airport()
    {
        orbit.Place(Approach*19,7.8f,62,39);
        Frame();
    }
    internal void Inspect(Facility site){orbit.Focus(site);Frame();}

    const int Free=int.MinValue;
    int primary=Free,secondary=Free;
    bool preventTap;
    Vector2 one,two;
    bool Point(PointerEventData e,out Vector2 uv)=>Point(e,e.position,out uv);
    bool Point(PointerEventData e,Vector2 position,out Vector2 uv)
    {
        var rt=(RectTransform)transform;
        uv=Vector2.zero;
        if(!lens || !RectTransformUtility.ScreenPointToLocalPointInRectangle(rt,position,
            e.pressEventCamera?e.pressEventCamera:e.enterEventCamera,out var screen))return false;
        Rect bounds=rt.rect;
        uv=new Vector2((screen.x-bounds.xMin)/bounds.width,(screen.y-bounds.yMin)/bounds.height);
        return true;
    }
    // The Input System can batch a mouse down, movement and up in one UI
    // update. In that case the module reports the end position for both
    // events. Preserve the actual edge without polling or replacing touch UI.
    InputAction leftClick,rightClick;
    int mouseFrame=-1;
    Vector2 mouseStart;
    Mouse mouse;
    PointerEventData.InputButton mouseButton;
    void CapturePress(InputAction.CallbackContext ctx)
    {
        if(ctx.control.device is not Mouse source || !ctx.ReadValueAsButton())return;
        mouseFrame=Time.frameCount;
        mouse=source;
        mouseButton=ctx.action==leftClick?PointerEventData.InputButton.Left:PointerEventData.InputButton.Right;
        mouseStart=source.position.ReadValue();
    }
    void QuickDrag(PointerEventData e)
    {
        if(mouseFrame!=Time.frameCount || mouseButton!=e.button || e is not ExtendedPointerEventData data ||
           data.device!=mouse || (mouseStart-e.position).sqrMagnitude<=100 || !Point(e,mouseStart,out var start) ||
           start.x<0 || start.y<0 || start.x>1 || start.y>1)return;
        // A press on an overlay button belongs to the button, not the map.
        var system=EventSystem.current;
        if(!system)return;
        var hits=new List<RaycastResult>();
        system.RaycastAll(new PointerEventData(system){position=mouseStart},hits);
        if(hits.Count==0 || hits[0].gameObject!=gameObject)return;
        one=start;
        OnDrag(e);
    }
    public void OnPointerDown(PointerEventData e)
    {
        if(!Point(e,out var pt))return;
        if(primary==Free)
        {
            primary=e.pointerId;one=pt;preventTap=false;
            QuickDrag(e);
        }
        else if(secondary==Free && primary!=e.pointerId)
        {
            secondary=e.pointerId;two=pt;preventTap=true;
        }
    }
    public void OnPointerUp(PointerEventData e)
    {
        // A touch or a fast flick can end before the UI module runs its
        // next drag pass. Consume the last position here as well. A repeated
        // sample is a no-op, and motion under tap slop still selects a plot.
        if(e.dragging || (e.position-e.pressPosition).sqrMagnitude>100)
            OnDrag(e);
        if(e.pointerId==primary){primary=secondary;one=two;secondary=Free;}
        else if(e.pointerId==secondary)secondary=Free;
    }
    public void OnDrag(PointerEventData e)
    {
        if((e.pointerId!=primary && e.pointerId!=secondary) || !Point(e,out var point))return;
        preventTap=true;
        if(secondary!=Free)
        {
            Vector2 delta=one-two,centre=(one+two)*.5f;
            if(e.pointerId==primary)one=point;else two=point;
            float Span(Vector2 v)=>new Vector2(v.x*lens.aspect,v.y).magnitude;
            float old=Span(delta),current=Span(one-two);
            if(old<.025f || current<.025f)return;
            orbit.Motion(centre,(one+two)*.5f,old/current,lens.aspect);
        }
        else
        {
            if(orbit.Rotate || e.button==PointerEventData.InputButton.Right)orbit.Aim(point-one);
            else orbit.Motion(one,point,1,lens.aspect);
            one=point;
        }
        Frame();
    }
    public void OnScroll(PointerEventData e)
    {
        if(!Point(e,out var point) || e.scrollDelta.y==0)return;
        float amount=Mathf.Clamp(e.scrollDelta.y,-3,3);
        orbit.Motion(point,point,Mathf.Pow(.82f,amount),lens.aspect);
        Frame();
    }
    public void OnPointerClick(PointerEventData e)
    {
        if(preventTap || e.dragging || e.button!=PointerEventData.InputButton.Left ||
           (e.position-e.pressPosition).sqrMagnitude>100 || !Point(e,out var p))return;
        if(e.clickCount>1)
        {
            orbit.Motion(p,AresOrbit.Middle,orbit.Size<5?2.3f:.55f,lens.aspect);
            Frame();return;
        }
        if(report || select==null)return;
        int target=-1;
        float best=4.7f*4.7f;
        for(int i=0;i<5;i++)
        {
            Vector3 point=ColonyModel.Plot((Facility)i)+Vector3.up*(ranks[i]>0?1.75f:.26f);
            Vector2 uv=lens.WorldToViewportPoint(scene.TransformPoint(point));
            Vector2 delta=uv-p;
            delta.x*=lens.aspect;
            float amount=(delta*2*lens.orthographicSize).sqrMagnitude;
            if(amount<best){best=amount;target=i;}
        }
        var ground=orbit.Ground(p,lens.aspect);
        float x=Mathf.Abs(ground.x),z=Mathf.Abs(ground.z);
        float wall=Mathf.Max(Mathf.Max(x,z),.7071068f*(x+z));
        if(target<0 && Mathf.Abs(wall-ColonyModel.Rampart)<2.7f)target=5;
        if(target>=0)select((Facility)target);
    }
    void OnApplicationFocus(bool value)
    {
        if(!value){primary=secondary=Free;preventTap=true;}
    }

    // Only the two mounts with a clear approach engage the breach.
    // Damage is local to this drill. It never writes to the campaign save.
    int first,second;
    void NextWave()
    {
        wave++;age=0;volley=.4f;impact=1.35f;hit=pause=0;shot=0;
        hull=(4+2*wave)*(18+ranks[0]*2+wave*5);
        raider.gameObject.SetActive(true);
        raider.transform.localRotation=Quaternion.LookRotation(-Approach);
        raider.transform.localPosition=Approach*(ColonyModel.Rampart+10)+Vector3.up;
        first=second=-1;
        for(int i=0;i<battery.Count;i++)
        {
            float Dist(int j)=>(raider.transform.position-battery.Pivot(j)).sqrMagnitude;
            if(first<0 || Dist(i)<Dist(first)){second=first;first=i;}
            else if(second<0 || Dist(i)<Dist(second))second=i;
        }
        Readout();
    }
    void Readout()
    {
        string status=integrity<=0?LocalGameSettings.Text("WYŁOM","BREACH"):
            hull<=0 && wave==3?LocalGameSettings.Text("OBRONA UDANA","DEFENSE HELD"):
            LocalGameSettings.Text("FALA  ","WAVE  ")+wave+" / 3";
        report.text=status+"      "+LocalGameSettings.Text("MUR  ","WALL  ")+integrity+" / "+fort.Health+
            "      "+LocalGameSettings.Text("CEL  ","TARGET  ")+hull;
    }
    void Simulate(float dt)
    {
        if(integrity<=0)return;
        if(hull<=0)
        {
            if(wave<3 && (pause-=dt)<=0)NextWave();
            return;
        }
        age+=dt;
        float range=ColonyModel.Rampart+Mathf.Max(3,10-1.6f*age);
        raider.transform.localPosition=Approach*range+Vector3.up;
        Vector3 aim=raider.transform.position+Vector3.up*1.1f;
        battery.Aim(aim);
        bool fired=(volley-=dt)<=0;
        bool struck=(impact-=dt)<=0;
        if(fired)
        {
            volley+=.39f-.009f*fort.Guns;
            battery.Fire(shot++%2==0?first:second,aim);
            hit=1;
            hull=Mathf.Max(0,hull-fort.Attack);
        }
        if(struck && hull>0)
        {
            impact+=1.17f;
            integrity=Mathf.Max(0,integrity-fort.Incoming(74+wave*32+4*ranks[0]));
        }
        raider.Tick(range>ColonyModel.Rampart+3?.9f:0,0,struck?1:0,0,hit,dt);
        hit=Mathf.Max(0,hit-6*dt);
        if(fired || struck)Readout();
        if(integrity==0 || hull==0)
        {
            if(hull==0)raider.gameObject.SetActive(false);
            battery.StandDown();
            pause=.85f;
        }
    }

    void LateUpdate()
    {
        if(!lens)return;
        if(report)Simulate(Mathf.Min(.08f,Time.unscaledDeltaTime));
        if(raid!=null && !raid.Finished)AdvanceRaid(Mathf.Min(.15f,Time.unscaledDeltaTime));
        if(Time.unscaledTime>=nextFrame)
        {
            lens.enabled=true;
            nextFrame=Time.unscaledTime+1f/(LocalGameSettings.Quality==0?24:30);
        }
    }
    void OnEnable()
    {
        if(EventSystem.current && EventSystem.current.currentInputModule is InputSystemUIInputModule input)
        {
            leftClick=input.leftClick?.action;
            rightClick=input.rightClick?.action;
            if(leftClick!=null)leftClick.performed+=CapturePress;
            if(rightClick!=null)rightClick.performed+=CapturePress;
        }
        RenderPipelineManager.endCameraRendering+=FinishFrame;
        if(scene)scene.gameObject.SetActive(true);
        if(lens)lens.enabled=true;
    }
    void FinishFrame(ScriptableRenderContext context,Camera rendered)
    {
        if(lens && lens==rendered)lens.enabled=false;
    }
    void OnDisable()
    {
        primary=secondary=Free;preventTap=true;
        if(leftClick!=null)leftClick.performed-=CapturePress;
        if(rightClick!=null)rightClick.performed-=CapturePress;
        mouseFrame=-1;
        mouse=null;
        RenderPipelineManager.endCameraRendering-=FinishFrame;
        if(scene)scene.gameObject.SetActive(false);
    }
    void OnDestroy()
    {
        if(lens)lens.targetTexture=null;
        if(film){film.Release();Destroy(film);}
        if(model)
        {
            var meshes=new HashSet<Mesh>();
            var materials=new HashSet<Material>();
            foreach(var m in model.GetComponentsInChildren<MeshFilter>(true))
                if(m.sharedMesh && meshes.Add(m.sharedMesh))Destroy(m.sharedMesh);
            foreach(var r in model.GetComponentsInChildren<Renderer>(true))
                foreach(var mat in r.sharedMaterials)if(mat && materials.Add(mat))Destroy(mat);
        }
        if(scene)Destroy(scene.gameObject);
    }
#if UNITY_EDITOR
    internal void ApplyShot()=>Frame();
    internal void PreparePhoto(int w=1920,int h=1080)
    {
        lens.targetTexture=null;
        film.Release();
        film.width=w;film.height=h;
        lens.targetTexture=film;
        Frame();
    }
    internal void VerifyGestures()
    {
        var rt=(RectTransform)transform;
        var centre=RectTransformUtility.WorldToScreenPoint(null,rt.TransformPoint(rt.rect.center));
        PointerEventData Touch(int id, Vector2 position)=>new(EventSystem.current)
        {
            pointerId=id,position=position,pressPosition=position
        };
        Vector2 d=Vector2.right*Screen.width*.10f;
        void Require(bool ok,string gesture)
        {
            if(!ok)throw new InvalidOperationException("Frontier / Gesture / "+gesture);
        }
        try
        {
            var a=Touch(-1,centre);
            OnPointerDown(a);
            a.position+=d;
            OnPointerUp(a);
            Require(orbit.Centre.magnitude>1 && preventTap && primary==Free,"single frame flick");
            Home();
            a=Touch(12,centre-d);
            var b=Touch(15,centre+d);
            OnPointerDown(a);OnPointerDown(b);
            a.position-=d;b.position+=d;
            float size=orbit.Size;
            OnDrag(a);OnDrag(b);
            Require(orbit.Centre.magnitude<.01f && Mathf.Abs(orbit.Size-size*.5f)<.01f,"pinch");
            OnPointerUp(a);
            b.position-=d;
            OnDrag(b);OnPointerUp(b);
            Require(orbit.Centre.magnitude>1 && primary==Free && secondary==Free,"one finger remaining");
            a=Touch(-2,centre);a.button=PointerEventData.InputButton.Right;
            OnPointerDown(a);a.position+=d;OnDrag(a);OnPointerUp(a);
            Require(Mathf.Abs(orbit.Heading-45)>1,"right drag");
            Debug.Log("Frontier / Gesture / OK / quick flick, pinch, handoff and orbit");
        }
        finally{Home();}
    }
    internal void VerifyDrill()
    {
        if(!battery || battery.Count!=12 || !raider)throw new InvalidOperationException("Drill / missing actors");
        battery.Verify();
        for(int i=0;i<1800;i++)Simulate(1f/60);
        if(wave!=3 || hull!=0 || integrity<=0 || integrity>=fort.Health)throw new InvalidOperationException("Drill / outcome");
    }
#endif
}
}
