using UnityEngine;

// One shared flood fill per player cell, on the static half-metre deck grid.
public sealed class HangarRoutes : MonoBehaviour
{
    const int Width = 97, Height = 145, Count = Width * Height;
    readonly bool[] free = new bool[Count];
    readonly int[] parent = new int[Count], queue = new int[Count];
    int goal = -1;
    int mask;

    static Vector3 Point(int i) => new Vector3(i % Width * .5f - 24, 1, i / Width * .5f - 36);

    void Awake() => Initialize();

    public void Initialize()
    {
        goal = -1;
        mask = LayerMask.GetMask("ArenaObstacle");
        for (int i = Width; i < Count - Width; i++)
            free[i] = i % Width != 0 && i % Width != Width - 1 &&
                !Physics.CheckSphere(Point(i), .55f, mask, QueryTriggerInteraction.Ignore);
    }

    public void RefreshArea(Bounds area)
    {
        // Recheck only cells within one clearance radius of the removed obstacle.
        goal = -1;
        area.Expand(1.1f);
        int x0 = Mathf.Max(1, Mathf.FloorToInt((area.min.x + 24) * 2));
        int x1 = Mathf.Min(Width - 2, Mathf.CeilToInt((area.max.x + 24) * 2));
        int z0 = Mathf.Max(1, Mathf.FloorToInt((area.min.z + 36) * 2));
        int z1 = Mathf.Min(Height - 2, Mathf.CeilToInt((area.max.z + 36) * 2));
        for (int z = z0; z <= z1; z++)
        for (int x = x0; x <= x1; x++)
        {
            int i = z * Width + x;
            free[i] = !Physics.CheckSphere(Point(i), .55f, mask, QueryTriggerInteraction.Ignore);
        }
    }

    int Nearest(Vector3 p)
    {
        int x = Mathf.Clamp(Mathf.RoundToInt((p.x + 24) * 2), 0, Width - 1);
        int z = Mathf.Clamp(Mathf.RoundToInt((p.z + 36) * 2), 0, Height - 1);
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
        for (int head = 0; head < tail; head++)
        {
            int i = queue[head];
            Visit(i-1); Visit(i+1); Visit(i-Width); Visit(i+Width);
            void Visit(int n)
            {
                if (!free[n] || parent[n] >= 0) return;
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
