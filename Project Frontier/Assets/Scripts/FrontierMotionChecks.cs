#if UNITY_EDITOR
using System;
using UnityEditor;
using UnityEngine;
using Campaign = Frontier.Campaign;

// Synchronous in Play mode. All fixtures are outside the playable area, exist
// for one call only and have no progression, input or save components.
internal static class FrontierMotionChecks
{
    const string Menu = "Frontier/Test ruchu";
    static readonly Vector3 Start = new(96, 1, 340);
    [MenuItem(Menu, true)]
    static bool Available() => EditorApplication.isPlaying && !EditorApplication.isPaused;

    [MenuItem(Menu)]
    static void Check()
    {
        var root = new GameObject("Frontier motion checks") { hideFlags = HideFlags.HideAndDontSave };
        try
        {
            int errors = 0;
            void Require(bool ok, string detail)
            {
                if (ok) return;
                errors++;
                if (errors <= 12) Debug.LogWarning("Frontier / Test ruchu / " + detail);
            }
            var block = root.AddComponent<BoxCollider>();
            var motor = new FrontierMotion();
            const double used = 42.25;
            Require(motor.Dodge(Vector3.right, 5, used), "initial dodge");
            Require(motor.Dodging(used) && motor.Remaining(used)==8, "cooldown starts on use");
            Require(motor.Progress(used+.5)==.5f && motor.Remaining(used+.5)==7.5f, "roll progress");
            Require(!motor.Dodge(Vector3.forward, 5, used+.5) && !motor.Jump(0, used+.5), "repeat while rolling");
            Require(motor.Dodging(used+.9999) && !motor.Dodging(used+1) && motor.Remaining(used+1)==7, "1s limit");
            var point = Start;
            for (int i=1; i<=30; i++) point = motor.Tick(point, Vector3.zero, 1, .7f, 600, null, used+i/30.0, 1f/30);
            Require(Mathf.Abs(point.x-Start.x-5)<.001f, "roll distance");
            Require(motor.Jump(0,used+1), "jump after dodge");
            motor.Stop();
            Require(!motor.Dodge(Vector3.right,5,used+7.9999) && motor.Dodge(Vector3.right,5,used+8), "8s from use");
            Require(motor.Dodging(used+8.9999) && !motor.Dodging(used+9) && motor.Remaining(used+9)==7, "next roll");

            int trials = 0;
            foreach (string layer in new[] {"ArenaObstacle", "Ground"})
            foreach (int fps in new[] {20, 30, 60, 90, 120})
            foreach (float height in new[] {1f, 2.12f, 3f, 3.21f})
            {
                root.layer = LayerMask.NameToLayer(layer);
                root.transform.position = Start + new Vector3(3.55f, height * .5f - 1, 0);
                block.size = new Vector3(4, height, 4);
                Physics.SyncTransforms();
                motor = new FrontierMotion();
                point = Start;
                float dt = 1f/fps, apex = 0;
                Require(motor.Jump(0, 0) && !motor.Jump(0, .1), "double jump");
                for (int i=1; i<=fps; i++)
                {
                    point = motor.Tick(point, Vector3.right*5, 1, .7f, 600, null, i*dt, dt);
                    apex = Mathf.Max(apex, point.y-1);
                }
                string id = $"{layer} / {fps} fps / {height} m / {point} / peak {apex}";
                Require(motor.Grounded && Mathf.Abs(apex-3)<.001f, id);
                if (height <= 3)
                {
                    Require(point.x>Start.x+1.55f && Mathf.Abs(point.y-1-height)<.002f, id);
                    Require(motor.Jump(point.y-1, 1), "immediate jump: "+id);
                    float high = point.y;
                    for (int i=1; i<=fps; i++)
                    {
                        point = motor.Tick(point, Vector3.zero, 1, .7f, 600, null, 1+i*dt, dt);
                        high = Mathf.Max(high, point.y);
                    }
                    Require(Mathf.Abs(high-4-height)<.002f && motor.Grounded, "relative height: "+id);
                    for (int i=1; i<=2*fps; i++)
                        point = motor.Tick(point, Vector3.right*5, 1, .7f, 600, null, 2+i*dt, dt);
                    Require(Mathf.Abs(point.y-1)<.002f && motor.Grounded, $"fall: {id} -> {point}, grounded {motor.Grounded}");
                }
                else Require(point.x<Start.x+1.55f && Mathf.Abs(point.y-1)<.001f, "too high: "+id);
                trials++;
            }
            block.enabled = false;
            var arena = root.AddComponent<PlayerMovement>();
            var hp = root.AddComponent<PlayerHealth>();
            var actor = new GameObject("Test pilot");
            actor.transform.SetParent(root.transform, false);
            var campaign = actor.AddComponent<Campaign.PlayerMovement>();
            var suit = actor.AddComponent<Campaign.PlayerHealth>();
            double now = Time.timeAsDouble;
            Require(arena.motion.Dodge(Vector3.right,5,now) && campaign.motion.Dodge(Vector3.right,5,now), "roll fixtures");
            Require(hp.IsInvulnerable && suit.IsInvulnerable, "dodge protection");
            hp.TakeDamage(2);
            suit.TakeDamage(2);
            Require(hp.CurrentHealth == hp.MaxHealth && suit.CurrentHealth == suit.MaxHealth, "damage in dodge");
            arena.motion.Tick(Start, Vector3.zero, 1, .7f, 600, null, now+1, .01f);
            campaign.motion.Tick(Start, Vector3.zero, 1, .7f, 600, null, now+1, .01f);
            hp.TakeDamage(2);
            suit.TakeDamage(2);
            Require(hp.CurrentHealth < hp.MaxHealth && suit.CurrentHealth < suit.MaxHealth, "damage after dodge");

            int clips = 0;
            foreach (string material in Enum.GetNames(typeof(GroundFootsteps.Surface)))
            for (int i=0; i<4; i++)
            {
                var clip = Resources.Load<AudioClip>("FrontierSteps/" + material + i);
                Require(clip && clip.samples>0 && clip.loadState!=AudioDataLoadState.Failed, material+i);
                clips++;
            }
            if (errors != 0) throw new InvalidOperationException($"Frontier / Test ruchu / błędy: {errors}");
            Debug.Log($"Frontier / Test ruchu OK / {trials} skoków / unik 1 s / odnowienie 8 s od użycia / obrażenia OK / {clips} kroków");
        }
        finally { UnityEngine.Object.DestroyImmediate(root); }
    }
}
#endif
