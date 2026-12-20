namespace Frontier.Campaign
{
using UnityEngine;

// One shared flood fill per player cell. Index the active part of the world only.
public sealed class HangarRoutes : MonoBehaviour
{
    public int RoomNumber { get; private set; } = 1;
    internal float Difficulty => Mathf.Clamp01((RoomNumber - 1) * .25f);
    internal int DroneLimit => RoomNumber == 1 ? 1 : RoomNumber <= 3 ? 2 : 3;
    internal float NextWarning { get; set; }
    public void EnterRoom(int number) => RoomNumber = Mathf.Max(RoomNumber, number);
    void Update()=>EnemyMovement.Patrol(transform);

    // Populate each section once as the scout arrives. Retaining earlier
    // cells lets a pursuer follow a retreat back through an open connector.
    internal void IncludeSection(float start, float end, float halfWidth)
    {
        Physics.SyncTransforms();
        var cell = new Bounds(new Vector3(0, 1, (start+end)*.5f), new Vector3(2*halfWidth, 2, end-start));
        if(RoomNumber > 1)
            cell = new Bounds(ShipMission.East(0,(start+end)*.5f) + Vector3.up,
                new Vector3(end-start,2,2*halfWidth));
        RefreshArea(cell);
    }

    // The widened canyon reaches |x|=31.4 and colony banks reach 31.8.
    // Include a border of blocked cells around the rolling half-metre grid.
    internal const int PlanetRadius=34;
    int Width, Height;
    float x0world, z0world;
    bool[] free;
    int[] parent, queue;
    int goal = -1;
    int mask;

    Vector3 Point(int i) => new Vector3(i % Width * .5f + x0world, 1, i / Width * .5f + z0world);

    void Awake()
    {
        mask = LayerMask.GetMask("ArenaObstacle");
        bool sand = MissionTravel.Planet;
        x0world = sand ? -PlanetRadius : -25;
        z0world = sand ? DuneWorld.Origin-15 : -37;
        Width = sand ? 4*PlanetRadius+1 : 515;
        Height = MissionTravel.Map>=3 ? (ColonyPath.End+22)*2+1 : sand ? 561 : 149;
        int count = Width * Height;
        free = new bool[count];
        parent = new int[count];
        queue = new int[count];
    }

    // Populate the canyon just ahead of the explorer without querying the whole
    // planet in one frame. Earlier sections stay navigable on the way back.
    int scanned = -15;
    internal void FollowCanyon(float progress)
    {
        int end=MissionTravel.Map>=3 ? ColonyPath.End+1 : 265;
        if (progress + 45 < scanned || scanned >= end) return;
        int ahead = Mathf.Min(end, Mathf.Max(scanned + 15, Mathf.CeilToInt(progress) + 52));
        RefreshArea(new Bounds(new Vector3(0,1,DuneWorld.Origin+(ahead+scanned)*.5f), new Vector3(2*PlanetRadius,2,ahead-scanned)));
        scanned = ahead;
    }

    public void RefreshArea(Bounds area)
    {
        // Recheck only cells within one clearance radius of the removed obstacle.
        goal = -1;
        area.Expand(1.1f);
        int x0 = Mathf.Max(1, Mathf.FloorToInt((area.min.x - x0world) * 2));
        int x1 = Mathf.Min(Width - 2, Mathf.CeilToInt((area.max.x - x0world) * 2));
        int z0 = Mathf.Max(1, Mathf.FloorToInt((area.min.z - z0world) * 2));
        int z1 = Mathf.Min(Height - 2, Mathf.CeilToInt((area.max.z - z0world) * 2));
        for (int z = z0; z <= z1; z++)
        for (int x = x0; x <= x1; x++)
        {
            int i = z * Width + x;
            free[i] = !Physics.CheckSphere(Point(i), .55f, mask, QueryTriggerInteraction.Ignore);
        }
    }

    int Nearest(Vector3 p)
    {
        int x = Mathf.Clamp(Mathf.RoundToInt((p.x - x0world) * 2), 0, Width - 1);
        int z = Mathf.Clamp(Mathf.RoundToInt((p.z - z0world) * 2), 0, Height - 1);
        int best = -1;
        float min = float.MaxValue;
        for (int row = Mathf.Max(z-2,0); row <= Mathf.Min(z+2,Height-1); row++)
        for (int col = Mathf.Max(x-2,0); col <= Mathf.Min(x+2,Width-1); col++)
        {
            int i = row * Width + col;
            if (!free[i]) continue;
            float d = (Point(i) - p).sqrMagnitude;
            if (d < min) { min = d; best = i; }
        }
        return best;
    }

    void Flood(int end)
    {
        goal = end;
        System.Array.Fill(parent, -1);
        queue[0] = parent[end] = end;
        int tail = 1;
        // A chase breaks off at 36 m. Bound each flood to a wider window
        // around the target even when the scout has crossed the entire dam.
        int first = MissionTravel.Map>=3 ? Mathf.Max(0,end-Width*114) : 0;
        int last = MissionTravel.Map>=3 ? Mathf.Min(free.Length,end+Width*114) : free.Length;
        for (int head = 0; head < tail; head++)
        {
            int i = queue[head];
            Visit(i-1); Visit(i+1); Visit(i-Width); Visit(i+Width);
            void Visit(int n)
            {
                if (n<first || n>=last || !free[n] || parent[n] >= 0) return;
                parent[n] = i;
                queue[tail++] = n;
            }
        }
    }

    bool Clear(Vector3 a, Vector3 b) =>
        !Physics.SphereCast(a, .44f, b-a, out _, Vector3.Distance(a,b), mask, QueryTriggerInteraction.Ignore);

    public Vector3 Waypoint(Vector3 from, Vector3 to)
    {
        if (Clear(from,to)) return to;
        int end = Nearest(to), current = Nearest(from);
        if (end < 0 || current < 0) return to;
        if (goal != end) Flood(end);
        if (parent[current] < 0 || current == end) return to;
        for (int step = 0; step < 8 && current != end; step++)
        {
            int next = parent[current];
            if (!Clear(from,Point(next))) break;
            current = next;
        }
        return Point(current);
    }
}
}
