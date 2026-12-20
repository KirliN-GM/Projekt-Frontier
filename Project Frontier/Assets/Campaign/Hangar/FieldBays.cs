namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

// Raised and ground-level margins are part of the continuous mission route.
// Present the supplies on the same floor as the surrounding deck, with no
// extra collision after a player destroys the contents of a bay.
[DisallowMultipleComponent]
public sealed class FieldBays : MonoBehaviour
{
    Material plate;
    readonly List<Mesh> decks=new(12);
    internal Vector3 Sample { get; private set; }

    internal static void Build(Transform world)
    {
        if(MissionTravel.Map<2 || world.TryGetComponent<FieldBays>(out _))return;
        var site=world.gameObject.AddComponent<FieldBays>();
        site.plate=new Material(Resources.Load<Shader>("FrontierShuttle")){name="Service bays / deck plates"};
        site.plate.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        // Include elbows, static cover and the service lift in the clearance
        // pass. The mission will sync again before positioning sentries.
        Physics.SyncTransforms();
        new Layout(site).Generate();
    }

    void OnDestroy()
    {
        foreach(var m in decks)if(m)Destroy(m);
        if(plate)Destroy(plate);
    }

    sealed class Layout
    {
        readonly FieldBays site;
        readonly int map=MissionTravel.Map;
        readonly int obstacles=LayerMask.GetMask("ArenaObstacle");
        readonly List<Vector3> pads=new(30);
        readonly Color32 livery;
        static readonly Color32 graphite=new(39,44,53,255), alloy=new(124,134,144,255),
            trim=new(217,222,213,255), amber=new(255,169,44,255), led=new(137,237,254,38);
        static readonly Vector3 up=Vector3.up, right=Vector3.right;
        ColonyMesh deck=new(1500);
        int fuel,plasma,cargo,barriers;

        internal Layout(FieldBays owner)
        {
            site=owner;
            livery=Color32.Lerp(graphite,MissionTravel.Accent(map),.38f);
        }

        float Lane(float z)=>map==2?DuneWorld.Center(z):ColonyPath.Center(z);
        float FloorAt(float z)=>map==2?KhepriRoute.Floor(z):ColonyTraversal.Height(z);
        float Before(float z)=>map==2?DuneWorld.LegacyWidth(z):ColonyPath.LegacyWidth(z);
        float Span(float z)=>map==2?DuneWorld.HalfWidth(z):ColonyPath.Width(z);

        internal void Generate()
        {
            if(map==2)
            {
                // Both terraces and the quarry floor. Avoid the chutes,
                // canopy supports, and the final approach to the mine.
                Stop(26,1,HazardKind.Fuel,true);
                Stop(36,-1,HazardKind.Crate);
                Stop(54,-1,HazardKind.Plasma);
                Stop(58,1,HazardKind.Barricade);
                Flush(1);
                Stop(91,1,HazardKind.Fuel);
                Stop(101,-1,HazardKind.Crate);
                Stop(106,1,HazardKind.Plasma);
                Stop(95,1,HazardKind.Fuel,inner:true);
                Flush(2);
                Stop(126,1,HazardKind.Fuel,true);
                Stop(131,-1,HazardKind.Barricade);
                Stop(149,-1,HazardKind.Plasma);
                Flush(3);
                Stop(165,1,HazardKind.Fuel);
                Stop(172,-1,HazardKind.Crate);
                Stop(181,1,HazardKind.Plasma);
                Stop(176,-1,HazardKind.Plasma,inner:true);
                Flush(4);
            }
            else
            {
                for(int n=1;n<ColonyPath.Count;n++)
                {
                    if(ColonyPath.Arena(n))continue;
                    float z=(n-1)*50;
                    bool linked=n==1 || n%4==0;
                    int sign=(map+n)%2==0?1:-1;
                    // Place explosives on the open side of a traffic baffle.
                    char hall=ColonyTraversal.Hall(n);
                    if(!ColonyPath.Fork(n))sign=hall=='L' || hall=='H' || hall=='S' ? -1:1;
                    HazardKind tank=(n+map)%2==0?HazardKind.Fuel:HazardKind.Plasma;
                    Stop(z+19+(n+map)%3,sign,linked?HazardKind.Fuel:tank,linked);
                    Stop(z+32-(n*map)%3,-sign,n%2==0?HazardKind.Barricade:HazardKind.Crate);
                    if(!linked && n%2==0)
                        Stop(z+32,sign,tank==HazardKind.Fuel?HazardKind.Plasma:HazardKind.Fuel);
                    // A forward supply point within reach of the cross-traffic
                    // patrol. Leave the rescue meeting on Eden undisturbed.
                    if(n%3==1 && !(map==5 && n==1))
                    {
                        int flank=ColonyPath.Side(n)*(((map+n*3)%5)%2==0?1:-1);
                        Stop(z+28.6f,flank,n%2==1?HazardKind.Plasma:HazardKind.Fuel,inner:true);
                    }
                    Flush(n);
                }
            }
#if UNITY_EDITOR
            Verify();
#endif
        }

        // Try the same bank at nearby points, then the opposite verge.
        // Gaps remain on both sides for flanking and the returning patrol.
        void Stop(float station,int preferred,HazardKind kind,bool pair=false,bool inner=false)
        {
            for(int bank=0;bank<2;bank++)
            for(int attempt=0;attempt<11;attempt++)
            {
                float z=station+((attempt+1)/2)*(attempt%2==1?-1:1);
                float y=FloorAt(z);
                if(Abs(y-FloorAt(z-1.08f))>.02f || Abs(y-FloorAt(z+1.08f))>.02f)continue;
                int side=bank==0?preferred:-preferred;
                float gain=Span(z)-Before(z);
                if(gain<5.4f)continue;
                float offset=inner?12f:Before(z)+gain*(pair?.25f:.42f);
                float x=Lane(z)+side*offset;
                float rx=pair?2.36f:kind==HazardKind.Barricade?1.9f:1.22f;
                Vector3 p=new(x,y,DuneWorld.Origin+z);
                if(!Free(p,rx))continue;
                if(pair)
                {
                    Place(p-right*1.35f,HazardKind.Fuel);
                    Place(p+right*1.35f,HazardKind.Plasma);
                    if(site.Sample==Vector3.zero)site.Sample=p;
                }
                else Place(p,kind);
                pads.Add(p);
                Apron(p-site.transform.position,side,rx,kind,pair);
                return;
            }
        }

        bool Free(Vector3 p,float half)
        {
            if(Physics.CheckBox(p+up*1.15f,new Vector3(half+.43f,1.08f,1.46f),
                Quaternion.identity,obstacles,QueryTriggerInteraction.Ignore))return false;
            foreach(var q in pads)if((p-q).sqrMagnitude<36f)return false;
            if(map==2)
            {
                foreach(var post in AmbushLayout.Canyon)
                    if(Abs(post.x-p.x)<half+1.76f && Abs(post.y+DuneWorld.Origin-p.z)<2.78f)return false;
            }
            return true;
        }

        void Place(Vector3 point,HazardKind kind)
        {
            var prop=FieldHazards.Spawn(point,kind);
            if(!prop)return;
            switch(kind)
            {
                case HazardKind.Fuel:fuel++;break;
                case HazardKind.Plasma:plasma++;break;
                case HazardKind.Crate:cargo++;break;
                case HazardKind.Barricade:barriers++;break;
            }
        }

        void Apron(Vector3 p,int side,float rx,HazardKind kind,bool linked)
        {
            // Deck strips and low beacons are painted on the service bay,
            // not parented to the barrels. The empty sockets remain visible.
            deck.Frame(p);
            void Plate(float x,float y,float z,float w,float h,float d,Color32 paint)=>
                deck.Box(new Vector3(x,y,z),new Vector3(w,h,d),paint);
            Plate(0,.01f,0,2*rx+.32f,.11f,2.38f,graphite);
            Plate(0,.07f,0,2*rx,.028f,2.14f,livery);
            for(int s=-1;s<=1;s+=2)
            {
                Plate(0,.069f,1.1f*s,rx*2,.021f,.076f,alloy);
                Plate(rx*s,.078f,0,.19f,.044f,1.85f,graphite);
                Plate((rx+.02f)*s,.104f,0,.083f,.018f,.67f,led);
                for(int k=-1;k<=1;k+=2)
                {
                    Plate(rx*s,.103f,k*.94f,.31f,.066f,.33f,alloy);
                    Plate(rx*s,.144f,k*.94f,.106f,.024f,.105f,graphite);
                }
            }
            if(linked || kind is HazardKind.Fuel or HazardKind.Plasma)
            {
                void Socket(float x,Color32 mark)
                {
                    deck.Ring(new Vector3(x,.088f,0),.55f,.81f,graphite,16);
                    for(int i=0;i<4;i++)deck.Stripe(new Vector3(x,.092f,0),.73f,.79f,mark,i*90+6,i*90+71,4);
                }
                if(linked){Socket(-1.35f,amber);Socket(1.35f,led);}
                else Socket(0,kind==HazardKind.Fuel?amber:led);
            }
            else
                for(int i=-3;i<=3;i++)
                    deck.Box(new Vector3(i*rx*.245f,.09f,-.882f),new Vector3(.134f,.014f,.28f),
                        i%2==0?amber:graphite,Quaternion.Euler(0,34,0));
            for(int i=0;i<2;i++)
            for(int s=-1;s<=1;s+=2)
            {
                var a=new Vector3(-side*(rx+.46f+.58f*i),.071f,0);
                deck.Beam(a,a+new Vector3(-side*.29f,0,s*.49f),.13f,.018f,i==0?trim:amber);
            }
        }

        void Flush(int n)
        {
            if(deck.Vertices==0)return;
            var t=deck.Bake(site.transform,"Freight bays / "+n,site.plate);
            site.decks.Add(t.GetComponent<MeshFilter>().sharedMesh);
            deck=new ColonyMesh(1500);
        }

#if UNITY_EDITOR
        void Verify()
        {
            int end=map==2?264:ColonyPath.End;
            int start=map==2?-14:-18;
            float oldArea=0,newArea=0;
            for(float z=start+.25f;z<end;z+=.5f)
            {
                float w=Span(z),prior=Before(z);
                if(w<prior || Abs(Lane(z))+w>HangarRoutes.PlanetRadius-1 ||
                    ((map==2?z>=207:z>=ColonyPath.Final-1 || map==3 && z>=200 && z<=250) && w!=prior))
                    throw new System.InvalidOperationException("Frontier / Flank bounds / "+map+" at "+z);
                oldArea+=prior;
                newArea+=w;
            }
            if(newArea<=oldArea*1.1f || fuel<1 || plasma<1 || barriers<1 || cargo<1 || site.Sample==Vector3.zero)
                throw new System.InvalidOperationException($"Frontier / Missing bays / {map} / {fuel},{plasma},{cargo},{barriers}");
            Physics.SyncTransforms();
            int floors=LayerMask.GetMask("Ground");
            foreach(var point in pads)
            {
                if(!Physics.Raycast(point+up*.4f,Vector3.down,out var hit,.8f,floors,QueryTriggerInteraction.Ignore) ||
                   Abs(point.y-hit.point.y)>.16f)
                    throw new System.InvalidOperationException($"Frontier / Unsupported pad / {map} / {point}");
            }
            Debug.Log($"Frontier / Bays / OK / map {map} / route {oldArea:F0} -> {newArea:F0} m2 / {fuel} fuel, {plasma} plasma, {cargo} crates, {barriers} barricades");
        }
#endif
    }
}
}

