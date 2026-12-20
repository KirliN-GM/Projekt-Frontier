using UnityEngine;

// Kept as a redirect for old serialized scene references in the editor.
// This component no longer owns a second game mode, career, or round timer.
[DefaultExecutionOrder(-200)]
public sealed class SoloRound : MonoBehaviour
{
    void Start() => Frontier.Campaign.SoloMenu.OpenCampaign();
}
