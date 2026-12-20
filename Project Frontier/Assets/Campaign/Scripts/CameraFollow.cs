namespace Frontier.Campaign
{

using UnityEngine;

public class CameraFollow : MonoBehaviour
{
    public Transform target;
    public float followHeight = 1f;

    void LateUpdate()
    {
        if (target == null)
            return;

        Vector3 targetPosition = target.position;

        targetPosition.y = followHeight;

        transform.position = targetPosition;
    }
}
}
