
using UnityEngine;

public class PlayerRotation : MonoBehaviour
{
    public Transform cameraPivot;
    public VirtualJoystick rotationJoystick;
    public float rotationSpeed = 120f;

    private PlayerMovement movement;

    void Awake()
    {
        movement = GetComponent<PlayerMovement>();
    }

    void Update()
    {
        if (Time.timeScale == 0f)
            return;

        if (movement != null && movement.IsDodging)
            return;

        float rotationInput = 0f;

        if (Input.GetKey(KeyCode.Q))
            rotationInput = -1f;

        if (Input.GetKey(KeyCode.E))
            rotationInput = 1f;

        if (rotationJoystick != null &&
            Mathf.Abs(rotationJoystick.InputDirection.x) > 0.1f)
        {
            rotationInput =
                rotationJoystick.InputDirection.x;
        }

        if (rotationInput != 0f)
        {
            float rotationAmount =
                rotationInput *
                rotationSpeed *
                Time.deltaTime;

            transform.Rotate(
                0f, rotationAmount, 0f
            );

            if (cameraPivot != null)
            {
                cameraPivot.Rotate(
                    0f, rotationAmount, 0f
                );
            }
        }
    }
}
