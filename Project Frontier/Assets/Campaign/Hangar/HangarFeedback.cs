namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;

// One overlay follows only the drone intersecting the current pulse path.
// The indicators are passive so both thumbs remain free to move and turn.
[DefaultExecutionOrder(95)]
public sealed class HangarFeedback : MonoBehaviour
{
    static readonly Color32 Cyan = new Color32(111, 254, 235, 255);
    static readonly Color32 Amber = new Color32(255, 190, 88, 255);
    static readonly Color32 Coral = new Color32(255, 103, 82, 255);
    static readonly Color32 Ink = new Color32(5, 15, 27, 235);
    HangarCamera rig;
    Camera lens;
    RectTransform shield, remaining, cross;
    CanvasGroup crossAlpha;
    readonly Image[] markers = new Image[4];
    EnemyHealth tracked;
    EnemyAttack attack;
    float lastHit = -10;
    float kickDuration;
    HangarCamera.View lastMode;
    Image bar;

    public void Connect(HangarCamera cameraRig)
    {
        rig = cameraRig;
        lens = rig.GetComponent<Camera>();
        shield = Part(transform, "Drone integrity", 106, 12, Ink).rectTransform;
        var track = Part(shield, "Track", 100, 6, new Color32(68, 43, 48, 248)).rectTransform;
        bar = Part(track, "Charge", 0, 0, Coral);
        remaining = bar.rectTransform;
        remaining.anchorMin = Vector2.zero;
        remaining.anchorMax = Vector2.one;
        for (int i = 1; i < 4; i++)
            Part(track, "Segment", 2, 6, Ink).rectTransform.anchoredPosition = new Vector2((i-2)*25,0);
        shield.gameObject.SetActive(false);

        cross = new GameObject("Contact", typeof(RectTransform)).GetComponent<RectTransform>();
        cross.SetParent(transform,false);
        cross.gameObject.layer = gameObject.layer;
        cross.sizeDelta = Vector2.zero;
        crossAlpha = cross.gameObject.AddComponent<CanvasGroup>();
        crossAlpha.blocksRaycasts = false;
        crossAlpha.interactable = false;
        for (int i=0; i<4; i++)
        {
            var edge = Part(cross, "Edge", 6, 14, Ink).rectTransform;
            edge.localRotation = Quaternion.Euler(0,0,i*90+45);
            edge.anchoredPosition = edge.localRotation * new Vector3(0,19,0);
            markers[i] = Part(edge, "Flash", 3, 11, Cyan);
        }
        cross.gameObject.SetActive(false);
    }

    void OnEnable() => PulseEffects.EnemyHit += OnHit;
    void OnDisable() => PulseEffects.EnemyHit -= OnHit;

    static Image Part(Transform parent, string title, float width, float height, Color32 color)
    {
        var o = new GameObject(title, typeof(RectTransform), typeof(CanvasRenderer), typeof(Image));
        o.layer = parent.gameObject.layer;
        var image = o.GetComponent<Image>();
        image.raycastTarget = false;
        image.color = color;
        var rt = image.rectTransform;
        rt.SetParent(parent,false);
        rt.sizeDelta = new Vector2(width,height);
        return image;
    }

    static bool Visible(Vector3 p) => p.z > 0 && p.x > .02f && p.x < .98f && p.y > .025f && p.y < .87f;

    void OnHit(bool destroyed)
    {
        if (!rig || !rig.CanChange) return;
        HangarSignals.Emit(destroyed ? HangarSignals.Cue.Cleared : HangarSignals.Cue.Hit);
        Vector3 point = rig.ReticleViewport;
        if (!Visible(point) || rig.Mode != lastMode || (!rig.ShowReticle && !rig.AimedEnemy)) return;
        lastHit = Time.time;
        kickDuration = destroyed ? .28f : .155f;
        foreach (var mark in markers) mark.color = destroyed ? Amber : Cyan;
        cross.anchorMin = cross.anchorMax = (Vector2)point;
        cross.gameObject.SetActive(true);
    }

    void LateUpdate()
    {
        if (!rig) return;
        if (cross.gameObject.activeSelf)
        {
            float t = (Time.time-lastHit)/kickDuration;
            if (!rig.CanChange || rig.Mode != lastMode || t >= 1) cross.gameObject.SetActive(false);
            else
            {
                if (rig.ShowReticle)
                    cross.anchorMin = cross.anchorMax = (Vector2)rig.ReticleViewport;
                crossAlpha.alpha = 1-t*t;
                cross.localScale = Vector3.one * Mathf.Lerp(1.42f, .83f, Mathf.SmoothStep(0,1,t));
            }
        }
        lastMode = rig.Mode;
        var current = rig.AimedEnemy;
        if (tracked != current)
        {
            tracked = current;
            attack = tracked ? tracked.GetComponent<EnemyAttack>() : null;
        }
        Vector3 p = current ? lens.WorldToViewportPoint(current.transform.position + Vector3.up * 1.01f) : Vector3.zero;
        if (current && rig.Mode == HangarCamera.View.Overhead) p.y += .035f;
        if (current && rig.InFirstPerson) p.y = Mathf.Min(.848f,p.y);
        bool show = current && Visible(p) && rig.CanChange;
        if (shield.gameObject.activeSelf != show) shield.gameObject.SetActive(show);
        if (!show) return;
        shield.anchorMin = shield.anchorMax = (Vector2)p;
        float fraction = current.Integrity;
        remaining.anchorMax = new Vector2(Mathf.Clamp01(fraction),1);
        bar.color = current.agent ? (current.agent.WindingUp ? Amber : current.agent.Armor>0 ? Cyan : Coral)
            : attack && attack.Charge > 0 ? Amber : Coral;
    }
}
}
