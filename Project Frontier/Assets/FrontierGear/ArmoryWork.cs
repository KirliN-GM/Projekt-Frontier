using UnityEngine;

// A value type keeps old saves, newly dropped copies and starter gear at
// factory settings. Presets point to the same copy without sharing its parts
// with other copies of the same model.
[System.Serializable]
public struct ArmoryWork
{
    public int rank, fitting, livery;
    public const int Limit = 20;
    public bool Modified => rank != 0 || fitting != 0 || livery != 0;
    public float Power => (1f + .015f * Mathf.Clamp(rank, 0, Limit)) *
        (fitting == 1 ? 1.075f : fitting == 3 ? 1.04f : 1f);
    public float Rate => fitting == 2 ? 1.09f : fitting == 3 ? 1.04f : 1f;
    public float Defense => .1f * Mathf.Clamp(rank, 0, Limit) + (fitting == 1 ? .8f : 0f);
    public float Health => fitting == 2 ? .02f : 0f;
    public float Interval => fitting == 3 ? -1f : 0f;
}
