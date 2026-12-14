using UnityEngine;

[RequireComponent(typeof(Camera))]
public sealed class HangarCamera : MonoBehaviour
{
    public Transform player;
    Camera view;
    static readonly int Marker = Shader.PropertyToID("_FrontierDeckMarker");
    void OnDisable() => Shader.SetGlobalVector(Marker, Vector4.zero);

    void LateUpdate()
    {
        if (!player) return;
        if (!view) view = GetComponent<Camera>();
        float halfHeight = Mathf.Min(8.5f, 16f / view.aspect);
        view.orthographicSize = halfHeight;
        float limit = Mathf.Max(0, 16f - halfHeight * view.aspect);
        Vector3 p = player.position;
        Shader.SetGlobalVector(Marker, new Vector4(p.x, p.z, player.gameObject.activeInHierarchy ? 1f : 0f, 0));
        transform.position = new Vector3(Mathf.Clamp(p.x, -limit, limit), 32,
            Mathf.Clamp(p.z, -24 + halfHeight, 24 - halfHeight));
    }
}
