namespace Frontier.Campaign
{
using UnityEngine;

// The scene clock is paused during base management.
internal sealed class OutpostScanner : MonoBehaviour
{
    void OnEnable()=>Update();
    void Update()
    {
        float t=AresTime.Now;
        transform.localRotation=Quaternion.Euler(0,225+68*Mathf.Sin(t*.53f),0);
    }
}
}
