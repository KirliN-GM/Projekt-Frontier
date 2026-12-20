namespace Frontier.Campaign
{

using UnityEngine;

public class ControlSettings : MonoBehaviour
{
    [Header("Player References")]
    public PlayerMovement playerMovement;
    public PlayerRotation playerRotation;

    [Header("Joystick References")]
    public VirtualJoystick leftJoystick;
    public VirtualJoystick rightJoystick;

    [Header("Current Settings")]
    [SerializeField]
    private bool swapJoysticks = false;

    private const string SaveKey =
        "Frontier_SwapJoysticks";

    public bool JoysticksSwapped =>
        swapJoysticks;

    void Awake()
    {
        if (playerMovement == null ||
            playerRotation == null ||
            leftJoystick == null ||
            rightJoystick == null)
        {
            Debug.LogError(
                "ControlSettings: Missing references!",
                this
            );

            enabled = false;
            return;
        }

        swapJoysticks =
            PlayerPrefs.GetInt(SaveKey, 0) == 1;

        ApplySettings();
    }

    public void ToggleJoystickLayout()
    {
        SetJoystickLayout(!swapJoysticks);
    }

    public void SetJoystickLayout(bool swapped)
    {
        if (!isActiveAndEnabled)
            return;

        swapJoysticks = swapped;

        ApplySettings();

        PlayerPrefs.SetInt(
            SaveKey,
            swapJoysticks ? 1 : 0
        );

        PlayerPrefs.Save();
    }

    public void ResetToDefault()
    {
        SetJoystickLayout(false);
    }

    private void ApplySettings()
    {
        if (swapJoysticks)
        {
            playerMovement.movementJoystick =
                rightJoystick;

            playerRotation.rotationJoystick =
                leftJoystick;
        }
        else
        {
            playerMovement.movementJoystick =
                leftJoystick;

            playerRotation.rotationJoystick =
                rightJoystick;
        }

        Debug.Log(
            "Joystick layout: " +
            (swapJoysticks ? "Swapped" : "Standard")
        );
    }
}
}
