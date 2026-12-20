using UnityEngine;
using UnityEngine.UI;
using TMPro;

public sealed class ClassPower : MonoBehaviour
{
    public readonly struct Profile
    {
        public readonly int hp,speed,armor,duration,cooldown;
        internal readonly string pl,en;
        public string Name=>LocalGameSettings.Text(pl,en);
        public Profile(int hp,int speed,int armor,int duration,int cooldown,string pl,string en)
        {
            this.hp=hp;this.speed=speed;this.armor=armor;
            this.duration=duration;this.cooldown=cooldown;this.pl=pl;this.en=en;
        }
    }
    public static readonly Profile[] Specs={
        new(90,115,5,5,20,"Kamuflaż","Camouflage"),
        new(120,100,15,6,24,"Adrenalina","Adrenaline"),
        new(100,105,10,8,26,"Pole leczenia","Healing field"),
        new(110,90,20,10,30,"Dron wsparcia","Support drone")
    };
    public FrontierRole Role {get;private set;}
    public Profile Spec=>Specs[(int)Role];
    public bool Active {get;private set;}
    public float DamageFactor=>(1-Spec.armor*.01f)*(!Active?1:Role==FrontierRole.Technician?.5f:Role==FrontierRole.Assault?.75f:1);
    PlayerHealth hp;
    PlayerMovement movement;
    float baseSpeed,end,ready;
    Button button;
    TMP_Text title,status;
    GameObject effect,drone;
    Material glow;
    SkinnedMeshRenderer body;
    Renderer[] concealed;
    Vector3 center;
    int last=-1;
    public void Init(FrontierRole role)
    {
        Role=role;
        hp=GetComponent<PlayerHealth>();
        movement=GetComponent<PlayerMovement>();
        baseSpeed=movement.moveSpeed*Spec.speed*.01f;
        movement.moveSpeed=baseSpeed;
        hp.BeginClass(this);
        body=GetComponentInChildren<ScoutMotion>().GetComponent<SkinnedMeshRenderer>();
    }
    public void Bind(Button b,TMP_Text name,TMP_Text counter)
    {
        button=b;title=name;status=counter;
        Refresh();
    }
    void Refresh()
    {
        if(!button)return;
        int n=Mathf.CeilToInt(Mathf.Max(0,(Active?end:ready)-Time.time));
        bool can=!hp.IsDead && !Active && Time.time>=ready && Time.timeScale>0;
        button.interactable=can;
        if(n==last && title.text==Spec.Name)return;
        last=n; title.text=Spec.Name;
        status.color=Active?Color.yellow:Color.white;
        status.text=Active?LocalGameSettings.Text("Aktywna ","Active ")+n+" s":
            n>0?LocalGameSettings.Text("Odnowienie ","Cooldown ")+n+" s":LocalGameSettings.Text("Gotowa","Ready");
    }
    public void Activate()
    {
        if(!hp || hp.IsDead || Active || Time.time<ready || Time.timeScale<=0)return;
        Active=true;end=Time.time+Spec.duration;ready=Time.time+Spec.cooldown;
        if(Role==FrontierRole.Assault)movement.moveSpeed=baseSpeed*1.35f;
        if(Role==FrontierRole.Scout){
            concealed=System.Array.FindAll(body.GetComponentsInChildren<Renderer>(),r=>!r.forceRenderingOff);
            foreach(var r in concealed)r.forceRenderingOff=true;
        }
        effect=new GameObject("Class effect");
        center=transform.position;
        effect.transform.position=center;
        if(Role!=FrontierRole.Medic)effect.transform.SetParent(transform,true);
        Color tint=Role switch{
            FrontierRole.Scout=>Color.cyan,FrontierRole.Assault=>new Color(1,.32f,.06f),
            FrontierRole.Medic=>new Color(.14f,1,.48f),_=>new Color(.24f,.61f,1)};
        if(!glow){
            glow=new Material(body.sharedMaterial);
            glow.SetTexture("_BaseMap",Texture2D.whiteTexture);
            glow.SetColor("_BaseColor",tint);
            glow.EnableKeyword("_EMISSION");glow.SetColor("_EmissionColor",tint*2);
        }
        var ring=effect.AddComponent<LineRenderer>();
        ring.sharedMaterial=glow;ring.useWorldSpace=false;ring.loop=true;ring.positionCount=96;
        ring.widthMultiplier=.053f;
        float radius=Role==FrontierRole.Medic?3.5f:.78f;
        for(int i=0;i<96;i++){
            float a=i*Mathf.PI/48;
            ring.SetPosition(i,new Vector3(radius*Mathf.Cos(a),-.91f,radius*Mathf.Sin(a)));
        }
        if(Role==FrontierRole.Technician){
            drone=new GameObject("Guardian");
            drone.transform.SetParent(effect.transform,false);
            void Part(Vector3 p,Vector3 scale,bool lit){
                var g=GameObject.CreatePrimitive(PrimitiveType.Sphere);
                var col=g.GetComponent<Collider>();col.enabled=false;Destroy(col);
                g.transform.SetParent(drone.transform,false);g.transform.localPosition=p;
                g.transform.localScale=scale;
                g.GetComponent<Renderer>().sharedMaterial=lit?glow:body.sharedMaterial;
            }
            Part(Vector3.zero,new Vector3(.66f,.38f,.51f),false);
            Part(Vector3.forward*.22f,Vector3.one*.16f,true);
            foreach(int s in new[]{-1,1}){
                Part(Vector3.right*(.43f*s),new Vector3(.43f,.09f,.47f),true);
                Part(Vector3.right*(.43f*s),new Vector3(.39f,.17f,.42f),false);
            }
        }
        last=-1;Refresh();
    }
    void Update()
    {
        if(Active && Time.timeScale>0){
            if(hp.IsDead || Time.time>=end)Cancel();
            else if(Role==FrontierRole.Medic && (transform.position-center).sqrMagnitude<=12.25f)
                hp.Restore(hp.MaxHealth*.06f*Time.deltaTime);
            else if(drone)drone.transform.localPosition=new Vector3(1.05f,1.42f+.14f*Mathf.Sin(Time.time*4),-.48f);
        }
        Refresh();
    }
    public void Cancel()
    {
        if(!Active)return;
        if(concealed!=null)foreach(var r in concealed)if(r)r.forceRenderingOff=false;
        concealed=null;
        if(movement)movement.moveSpeed=baseSpeed;
        Active=false;last=-1;
        if(effect)Destroy(effect);
    }
    void OnDestroy(){Cancel();if(glow)Destroy(glow);}
}