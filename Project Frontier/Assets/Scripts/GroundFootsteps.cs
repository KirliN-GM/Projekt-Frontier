using UnityEngine;
using Campaign = Frontier.Campaign;

// ScoutMotion poses both feet at order 40. Sample the resulting gait after the
// pose, not a keypad timer, so blocked movement and changes of speed stay quiet.
[DisallowMultipleComponent, DefaultExecutionOrder(75)]
public sealed class GroundFootsteps : MonoBehaviour
{
    internal enum Surface { Metal, Stone, Sand, Soil, Frost, Wet }

    // Shared baked mono bank, preloaded before the first contact. Boot choices
    // must not change the global random stream used for drops or enemy spawns.
    internal sealed class Boots
    {
        const int Variations = 4;
        static readonly string[] Names = { "Metal", "Stone", "Sand", "Soil", "Frost", "Wet" };
        static readonly AudioClip[] Clips = new AudioClip[Names.Length * Variations];
        readonly System.Random random = new();
        int last = -1;
        bool right;

        internal Boots()
        {
            for (int i = 0; i < Clips.Length; i++)
                if (!Clips[i]) Clips[i] = Resources.Load<AudioClip>("FrontierSteps/" + Names[i / Variations] + i % Variations);
        }

        internal void Prepare(AudioSource voice, Surface floor, bool heavy)
        {
            int first = (int)floor * Variations;
            bool same = last >= first && last < first + Variations;
            int k = first + random.Next(same ? Variations - 1 : Variations);
            if (same && k >= last) k++;
            last = k;
            right = !right;
            voice.clip = Clips[k];
            voice.pitch = (heavy ? .89f : .985f) + .048f * (float)random.NextDouble() + (right ? .013f : -.013f);
            voice.panStereo = right ? .052f : -.052f;
        }
    }

    PlayerMovement arena;
    ScoutMotion arenaRig;
    Campaign.PlayerMovement campaign;
    Campaign.ScoutMotion campaignRig;
    readonly AudioSource[] soles = new AudioSource[2];
    Boots boots;
    Vector3 previous;
    float height, path, lastBeat;
    bool airborne, hangar, muted;
    int mask, obstacles, foot, contact;

    public static void Bind(GameObject player, float groundHeight)
    {
        if (!player.TryGetComponent(out GroundFootsteps steps))
            steps = player.AddComponent<GroundFootsteps>();
        steps.height = groundHeight;
    }

    void Awake()
    {
        arena = GetComponent<PlayerMovement>();
        campaign = GetComponent<Campaign.PlayerMovement>();
        arenaRig = GetComponentInChildren<ScoutMotion>(true);
        campaignRig = GetComponentInChildren<Campaign.ScoutMotion>(true);
        hangar = gameObject.scene.name == "Arena_Hangar";
        obstacles = LayerMask.NameToLayer("ArenaObstacle");
        mask = LayerMask.GetMask("Ground", "ArenaObstacle");
        boots = new Boots();
        for (int i = 0; i < soles.Length; i++)
        {
            AudioSource voice = soles[i] = gameObject.AddComponent<AudioSource>();
            voice.playOnAwake = false;
            voice.spatialBlend = 0;
            voice.priority = 160;
        }
    }

    void OnEnable()
    {
        previous = transform.position;
        lastBeat = float.NegativeInfinity;
        airborne = false;
        path = 0;
    }

    void OnDisable()
    {
        foreach (var voice in soles) if (voice) voice.Stop();
    }

    // Prefer the actual support (cover, loading crates and elevated decks)
    // over the surrounding terrain. Only query physics on a foot contact.
    Surface Support(Vector3 sole)
    {
        if (Physics.Raycast(sole + Vector3.up * .19f, Vector3.down, out var hit, .42f, mask,
            QueryTriggerInteraction.Ignore) && hit.collider.gameObject.layer == obstacles)
        {
            if (arena && !hangar && hit.collider.name == "Low Cover") return Surface.Stone;
            return Surface.Metal;
        }
        if (campaign) return TerrainAt(sole);
        return hangar ? Surface.Metal : Surface.Stone;
    }

    internal static Surface TerrainAt(Vector3 sole)
    {
        int map = Campaign.MissionTravel.Map;
        if (map == 1) return Surface.Metal;
        if (map == 2) return Campaign.KhepriRoute.Slide(sole) ? Surface.Metal : Surface.Sand;
        // Shares the hydro station's live water test, including drained rooms.
        if (map == 3 && Campaign.NereidaWorld.IsWet(sole)) return Surface.Wet;
        float z = sole.z - Campaign.DuneWorld.Origin;
        if (Campaign.ColonyTraversal.Height(z) > .035f) return Surface.Metal;
        return map switch
        {
            5 => Surface.Soil,
            6 => Surface.Frost,
            7 or 9 => Surface.Stone,
            _ => Surface.Metal
        };
    }

    void LateUpdate()
    {
        var now = transform.position;
        var delta = now - previous;
        previous = now;
        delta.y = 0;
        bool useCampaign = campaign;
        bool active = useCampaign ? campaign.isActiveAndEnabled && !Campaign.ShuttleFlight.Active
                                  : arena && arena.isActiveAndEnabled;
        int previousContact = contact;
        bool hasPose = useCampaign ? campaignRig && campaignRig.isActiveAndEnabled
                                   : arenaRig && arenaRig.isActiveAndEnabled;
        if (hasPose) contact = useCampaign ? campaignRig.BootContact : arenaRig.BootContact;
        bool silent = !active || Time.timeScale <= 0 || LocalGameSettings.EffectsMuted;
        if (silent && !muted)
            foreach (var source in soles) source.Stop();
        muted = silent;
        if (silent || delta.sqrMagnitude > 2.25f || (useCampaign
                ? campaign.IsSliding || campaign.IsDodging || Campaign.HeavyPilot.Charging
                : arena.IsDodging))
        {
            path = 0;
            airborne = false;
            return;
        }

        bool grounded = useCampaign ? campaign.IsGrounded : arena.IsGrounded;
        bool landed = airborne && grounded;
        airborne = !grounded;
        if (airborne) { path = 0; return; }
        float travel = delta.magnitude;
        path += travel;
        if (!landed && (travel <= .00005f || (hasPose ? contact == previousContact : path < 1.36f))) return;
        if (Time.time - lastBeat < .145f) return;
        lastBeat = Time.time;
        path = 0;

        var voice = soles[foot];
        foot = 1 - foot;
        bool heavy = useCampaign && Campaign.HeavyPilot.Selected;
        Surface floor = Support(now - Vector3.up * height);
        boots.Prepare(voice, floor, heavy);
        float speed = travel / Mathf.Max(.001f, Time.deltaTime);
        float gain = landed ? .265f : Mathf.Lerp(.117f, .199f, Mathf.InverseLerp(.6f, 5f, speed));
        voice.volume = gain * (heavy ? 1.16f : 1f);
        if (voice.clip) voice.Play();
    }
}
