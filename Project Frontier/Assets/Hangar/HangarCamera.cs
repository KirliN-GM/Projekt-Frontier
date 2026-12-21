using UnityEngine;

// Same player-relative framing as Mapa_1, with a stable height during jumps.
[RequireComponent(typeof(Camera))]
public sealed class HangarCamera : MonoBehaviour
{
    public Transform player;
    PlayerMovement tracked;
    float Support(Vector3 p)
    {
        if (!tracked || tracked.transform != player) tracked = player.GetComponent<PlayerMovement>();
        return tracked ? tracked.SupportHeight : CommandBridge.Surface(p);
    }
    void OnDisable() => Frontier.Campaign.HangarCamera.ResetCover();

    float elevation;
    void LateUpdate() => Follow();

    public void Follow()
    {
        if (!player) { Frontier.Campaign.HangarCamera.ResetCover(); return; }
        Vector3 p = player.position;
        Quaternion yaw = Quaternion.Euler(0, player.eulerAngles.y, 0);
        elevation = Mathf.MoveTowards(elevation, Support(p), 4f * Time.deltaTime);
        transform.SetPositionAndRotation(new Vector3(p.x, 14f + elevation, p.z) + yaw * Vector3.back * 8f,
            yaw * Quaternion.Euler(55f, 0f, 0f));
        Frontier.Campaign.HangarCamera.SetCover(p, transform.position, true, isActiveAndEnabled && player.gameObject.activeInHierarchy);
    }
}
