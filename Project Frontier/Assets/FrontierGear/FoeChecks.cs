#if UNITY_EDITOR
using System.Collections;
using System.Collections.Generic;
using UnityEditor;
using UnityEngine;
using UnityEngine.EventSystems;
using C = Frontier.Campaign;

namespace Frontier.Campaign
{
    public sealed partial class SoloMenu
    {
        internal bool CanProbeFoes => launching && overlay && deckRoot && tab==0;
    }
}

// Editor only. No test actor has a profile, a spawner, or a link to the live hero.
public sealed class FoeChecks : MonoBehaviour
{
    const string Menu="Frontier/Test bestiariusza";
    const string Log="Frontier / Test bestiariusza / ";
    static FoeChecks current;
    readonly List<Behaviour> frozen=new();
    C.HangarCamera view;
    Transform pilot;
    float scale;
    Random.State random;
    bool running;

    [MenuItem(Menu,true)]
    static bool Available()
    {
        if(!EditorApplication.isPlaying || EditorApplication.isPaused || current || Time.timeScale!=0 ||
            C.MissionTravel.Map!=1 || C.MissionTravel.Busy || C.ShuttleFlight.Active) return false;
        var menu=FindAnyObjectByType<C.SoloMenu>();
        return menu && menu.CanProbeFoes;
    }

    [MenuItem(Menu)]
    static void Check()
    {
        if(!Available()) return;
        // An interrupted test from a previous editor domain can lose its
        // controller while its hidden dummies remain. Match their unique
        // off-map hierarchy and target, never a campaign enemy or prefab.
        foreach(var old in FindObjectsByType<FoeAgent>(FindObjectsSortMode.None))
        {
            if(!old || !old.gameObject.activeInHierarchy || old.BoundForPlay)continue;
            var root=old.transform.root;
            if(root.name!="Bestiary test" || !old.Target || old.Target.name!="Test dummy" ||
                old.Target.root!=root || old.transform.position.z>-400 || EditorUtility.IsPersistent(root))continue;
            Debug.Log(Log+"retiring interrupted fixture with "+root.GetComponentsInChildren<FoeAgent>(true).Length+" test enemies");
            root.gameObject.SetActive(false);
            Destroy(root.gameObject);
        }
        FoeMotor.VerifyCover();
        // Keep ordinary scene ownership so Stop and scene unload release the dummies.
        current=new GameObject("Bestiary test").AddComponent<FoeChecks>();
        current.StartCoroutine(current.Run());
    }

    static void VerifyAgents(string stage)
    {
        var agents=FindObjectsByType<FoeAgent>(FindObjectsSortMode.None);
        foreach(var agent in agents)
            Require(agent.BoundForPlay,stage+" / incomplete binding "+agent.name+" / "+agent.transform.root.name+" / "+agent.transform.position+" / "+agent.BindingState);
        Debug.Log(Log+stage+" / "+agents.Length+" bindings OK");
    }

    void Freeze()
    {
        scale=Time.timeScale;
        random=Random.state;
        running=true;
        foreach(var b in FindObjectsByType<MonoBehaviour>(FindObjectsSortMode.None))
            if(b.isActiveAndEnabled && (b is EventSystem or C.EnemySpawner or C.HangarRoutes or C.PlayerHealth
                or C.PlayerMovement or C.PlayerRotation or C.WeaponShooting or FoeAgent))
            {
                frozen.Add(b);
                b.enabled=false;
            }
        view=FindAnyObjectByType<C.HangarCamera>();
        if(view){pilot=view.player;view.player=null;}
        Time.timeScale=1;
    }

    void Restore()
    {
        if(current==this)current=null;
        if(!running)return;
        running=false;
        Time.timeScale=scale;
        if(view)view.player=pilot;
        foreach(var b in frozen)if(b)b.enabled=true;
        Random.state=random;
    }

    void OnDisable()=>Restore();

    static void Require(bool ok,string message)
    {
        if(!ok)throw new System.InvalidOperationException(Log+message);
    }

    sealed class Sample
    {
        public FoeAgent unit;
        public GameObject body;
        public Transform target;
        public Vector3 post;
        public System.Func<float> hero;
        public System.Action<float> hit;
        public float full, initial;
        public bool pursued, dodged, returned;
        public int deaths;
        public string Name=>body.name;
    }

    Sample Place(int id,int map,bool campaign,int x)
    {
        var prefab=AssetDatabase.LoadAssetAtPath<GameObject>(campaign ?
            "Assets/Campaign/Prefabs/Enemy.prefab" : "Assets/Prefabs/Enemy.prefab");
        Require(prefab,"Missing prefab");
        var s=new Sample{post=new Vector3(x,1,-500)};
        s.target=new GameObject("Test dummy").transform;
        s.target.SetParent(transform,false);
        s.target.SetPositionAndRotation(s.post+Vector3.forward*20,Quaternion.Euler(0,180,0));
        s.target.gameObject.SetActive(false);
        var obj=s.body=Instantiate(prefab,s.post,Quaternion.identity,transform);
        if(campaign)
        {
            obj.GetComponent<C.EnemySetup>().enabled=false;
            var hero=s.target.gameObject.AddComponent<C.PlayerHealth>();
            hero.maxHealth=10000;
            var motor=obj.GetComponent<C.EnemyMovement>();
            motor.target=s.target; motor.playerHealth=hero;
            motor.Configure(C.EnemyRole.Stalker);
            obj.GetComponent<C.EnemyAttack>().player=hero;
            var hp=obj.GetComponent<C.EnemyHealth>();
            s.hero=()=>hero.CurrentHealth; s.hit=hp.TakeDamage;
            hp.Died+=_=>s.deaths++;
        }
        else
        {
            obj.GetComponent<EnemySetup>().enabled=false;
            var hero=s.target.gameObject.AddComponent<PlayerHealth>();
            hero.maxHealth=10000;
            var motor=obj.GetComponent<EnemyMovement>();
            motor.target=s.target; motor.playerHealth=hero;
            obj.GetComponent<EnemyAttack>().player=hero;
            var hp=obj.GetComponent<EnemyHealth>();
            s.hero=()=>hero.CurrentHealth; s.hit=hp.TakeDamage;
            hp.Died+=_=>s.deaths++;
        }
        s.target.gameObject.SetActive(true);
        s.target.GetComponent<MonoBehaviour>().enabled=false; // Ignore the editor H hotkey.
        var foe=s.unit=FoeAgent.Bind(obj,s.target,id,map,campaign);
        if(campaign)obj.GetComponent<C.EnemyMovement>().SetAlert(true);
        s.full=s.unit.Life;s.initial=s.hero();
        Require(foe.Id==id && s.full==FoeCatalog.Durability(id,map).hp && s.initial>=10000,s.Name+" init");
        Require(obj.GetComponentInChildren<SkinnedMeshRenderer>(),s.Name+" skin");
        if(foe.Rank>=2)
        {
            Require(foe.MaxArmor>0 && foe.Armor==foe.MaxArmor,s.Name+" armor");
            s.hit(foe.MaxArmor*.5f);
            Require(foe.Armor>0 && foe.Armor<foe.MaxArmor && s.unit.Life==s.full,s.Name+" shield");
        }
        s.hit(foe.Armor+12);
        Require(foe.Wounded && foe.Armor==0 && s.unit.Life<s.full,s.Name+" damage");
        return s;
    }

    static void VerifyGround(GameObject obj,string label,float ground)
    {
        var skin=obj.GetComponentInChildren<SkinnedMeshRenderer>();
        Require(skin && !skin.enabled,label+" moving skin after death");
        var fallen=skin.transform.Find("Fallen");
        Require(fallen && fallen.GetComponent<MeshRenderer>().enabled,label+" missing body");
        var mesh=fallen.GetComponent<MeshFilter>().sharedMesh;
        float floor=fallen.TransformPoint(mesh.bounds.min).y;
        Require(mesh.vertexCount==skin.sharedMesh.vertexCount && Mathf.Abs(floor-ground)<.06f,
            label+" corpse elevation "+floor+" expected "+ground);
    }

    void CheckAllPoses()
    {
        Mesh excavator=null,overseer=null,curator=null;
        void Pose(int i,int map)
        {
            var obj=new GameObject($"Specimen {i} / {map}");
            obj.transform.SetParent(transform,false);
            obj.transform.SetPositionAndRotation(new Vector3(700,3,-500),Quaternion.Euler(0,77,0));
            var rig=obj.AddComponent<FoeRig>();
            rig.Build(i,1.3f,defer:map>=11,map:map);
            var mesh=rig.GetComponentInChildren<SkinnedMeshRenderer>().sharedMesh;
            if(map==11)
            {
                Require(excavator && mesh!=excavator && mesh.vertexCount>excavator.vertexCount,"Overseer chassis");
                overseer=mesh;
            }
            else if(map==12)
            {
                Require(overseer && mesh!=excavator && mesh!=overseer && mesh.name=="Frontier / Curator","Curator chassis");
                curator=mesh;
            }
            else if(map==13)
            {
                Require(curator && mesh!=excavator && mesh!=overseer && mesh!=curator &&
                    mesh.name=="Frontier / Smelter" && mesh.vertexCount<6000,"Smelter chassis");
                rig.Tick(0,0,-1,0,0);
                var ladle=rig.transform.Find("Carapace 20/Body/Ladle");
                Require(ladle,"Smelter ladle");
                var ready=ladle.rotation;
                rig.Tick(0,0,1,0,0);
                Require(Quaternion.Angle(ready,ladle.rotation)>40,"Smelter pouring motion");
            }
            else if(map==14)
            {
                Require(mesh.name=="Frontier / Siren Keeper" && mesh.vertexCount<7600,"Siren Keeper chassis");
                rig.Tick(0,0,-1,0,0);
                var speaker=rig.transform.Find("Carapace 20/Body/Gun");
                Require(speaker,"Siren driver");
                var ready=speaker.localRotation;
                rig.Tick(0,0,1,0,0);
                Require(Quaternion.Angle(ready,speaker.localRotation)>7,"Siren recoil");
            }
            else if(map==15)
            {
                Require(mesh.name=="Frontier / Frost Warden" && mesh.vertexCount<7600,"Frost Warden chassis");
                rig.Tick(0,0,-1,0,0);
                var fin=rig.transform.Find("Carapace 20/Body/Fin");
                Require(fin,"Frost radiator");
                var ready=fin.localRotation;
                rig.Tick(0,0,1,0,0);
                Require(Quaternion.Angle(ready,fin.localRotation)>20,"Frost radiator opening");
            }
            else if(map==16)
            {
                Require(mesh.name=="Frontier / Commandant" && mesh.vertexCount<7600,"Commandant chassis");
                rig.Tick(0,0,-1,0,0);
                var cannon=rig.transform.Find("Carapace 20/Body/Gun");
                Require(cannon,"Commandant cannon");
                var ready=cannon.localRotation;
                rig.Tick(0,0,1,0,0);
                Require(Quaternion.Angle(ready,cannon.localRotation)>7,"Commandant recoil");
            }
            else if(i==20)excavator=mesh;
            rig.Tick(2,-.8f,.3f,0,0);
            rig.Tick(0,0,0,1,0);
            VerifyGround(obj,obj.name,2);
            Destroy(obj);
        }
        for(int i=0;i<FoeCatalog.Units.Length;i++)Pose(i,1);
        Pose(C.FoeEncounters.Boss(11),11);
        Pose(C.FoeEncounters.Boss(12),12);
        Pose(C.FoeEncounters.Boss(13),13);
        Pose(C.FoeEncounters.Boss(14),14);
        Pose(C.FoeEncounters.Boss(15),15);
        Pose(C.FoeEncounters.Boss(16),16);
        Debug.Log(Log+$"{FoeCatalog.Units.Length+6} poses on raised ground OK");
    }

    IEnumerator Run()
    {
        try
        {
            FoeCatalog.Verify();
            VerifyAgents("before");
            Freeze();
            Debug.Log(Log+"start");
            var gunner=Place(24,5,true,750);
            gunner.target.position=gunner.post+Vector3.forward*3;
            var actors=new[]{Place(4,3,true,450),Place(C.FoeEncounters.Boss(1),1,true,550),Place(25,1,false,650),gunner};
            float start=Time.time;
            bool closer=false,withdrew=false;
            while(Time.time-start<13)
            {
                yield return null;
                if(gunner.unit.AttacksStarted==0 && !gunner.unit.Evading)
                    withdrew|=gunner.body.transform.position.z<gunner.post.z-.25f;
                bool done=true;
                foreach(var s in actors)
                {
                    if(!closer)s.pursued|=s.body.transform.position.z>s.post.z+.3f;
                    if(!closer && Time.time-start>=2.4f)
                        s.target.position=s.body.transform.position+Vector3.forward*6;
                    s.dodged|=s.unit.Evading;
                    done&=s.dodged && s.unit.AttacksStarted>0 && s.hero()<s.initial;
                }
                closer|=Time.time-start>=2.4f;
                if(done && closer)break;
            }
            foreach(var s in actors)
            {
                Debug.Log(Log+$"{s.Name} pursuit={s.pursued} dodge={s.dodged} attacks={s.unit.AttacksStarted} damage={s.initial-s.hero()}");
                if(s==gunner)Require(withdrew,s.Name+" short retreat before opening fire");
                else Require(s.pursued || s.unit.Boss,s.Name+" pursuit");
                Require(s.dodged && s.unit.AttacksStarted>0 && s.hero()<s.initial,s.Name+" combat");
                s.target.position=s.post+Vector3.forward*90;
            }
            start=Time.time;
            while(Time.time-start<9)
            {
                yield return null;
                bool home=true;
                foreach(var s in actors)
                {
                    s.returned|=s.unit.Returning;
                    home&=s.returned && !s.unit.Returning && !s.unit.Wounded;
                }
                if(home)break;
            }
            foreach(var s in actors)
            {
                Require(s.returned && s.body.transform.position==s.post && s.unit.Life==s.full &&
                    s.unit.Armor==s.unit.MaxArmor,s.Name+" return/refill");
                if(s.body.TryGetComponent(out C.EnemyMovement motor))motor.SetAlert(true);
                s.hit(s.full+s.unit.MaxArmor+100);s.hit(1);
                Require(s.unit.Dead && s.deaths==1 && !s.body.GetComponent<Collider>().enabled,s.Name+" death");
            }
            Debug.Log(Log+"return + HP + armor OK, checking 10 s");
            start=Time.time;
            yield return new WaitForSeconds(1.1f);
            foreach(var s in actors)
            {
                VerifyGround(s.body,s.Name,s.post.y-1);
            }
            CheckAllPoses();
            while(Time.time-start<10.35f)
            {
                if(Time.time-start<9.96f)
                    foreach(var s in actors)Require(s.body && s.body.activeInHierarchy,"early corpse removal");
                yield return null;
            }
            foreach(var s in actors)Require(!s.body && s.deaths==1,"corpse timer / duplicate kill");
            // Resume the menu on a fresh frame, outside the test simulation.
            Time.timeScale=scale;
            yield return null;
            Restore();
            VerifyAgents("restored");
            Debug.Log(Log+$"OK / 4, {C.FoeEncounters.Boss(1)}, 25, 24 / HP + armor, combat, retreat, dodge, return, 10 s");
        }
        finally
        {
            Restore();
            Destroy(gameObject);
        }
    }
}
#endif
