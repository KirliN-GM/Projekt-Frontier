using System;
using UnityEngine;

public enum GearKind { SMG, Rifle, Sniper, Shotgun, Pistol, Heavy, Launcher, Laser, Plasma, Module, Utility }
public enum GearSlot { None, Sight, Barrel, Magazine, Grip, Silencer, Support, LaserSight, Stock, Light, Rail, Blade, Payload, Cell, Charm, Supply }
public enum Grade { Common, Uncommon, Rare, Epic, Legendary, Mythic }
public enum FrontierRole { Scout=0, Assault=1, Medic=2, Technician=3, Heavy=4 }

[Serializable]
public struct GearStats
{
    public float range, damage, rate, accuracy, reload;
    public int capacity;
}

[Serializable]
public class GearDefinition
{
    public string id;
    public GearKind category;
    public GearSlot slot;
    public GearStats stats;
    public GameObject model;
    public int level = 1;
    public bool IsWeapon => category < GearKind.Module;
}

public sealed class GearLibrary : ScriptableObject
{
    public GearDefinition[] entries;
    public GearDefinition Find(string id) => Array.Find(entries, d => d.id == id);
    public static string Starter(FrontierRole role) => role switch {
        FrontierRole.Assault => "Vektor", FrontierRole.Medic => "Mica",
        FrontierRole.Technician => "Atlas", FrontierRole.Heavy => "Cyclone", _ => "Horizon"
    };
    // Persisted role 4 is Titan. Its rotating heavy lasers and machine guns
    // share a mount. Only Titan has the power supply for the laser models.
    public static bool CanWield(FrontierRole role, GearKind? category) =>
        category == Specialty(role) || (role == FrontierRole.Heavy && category == GearKind.Laser);

    public static ArmorWeight ArmorClass(FrontierRole role) => role switch {
        FrontierRole.Scout or FrontierRole.Medic => ArmorWeight.Light,
        FrontierRole.Technician or FrontierRole.Heavy => ArmorWeight.Heavy,
        _ => ArmorWeight.Medium
    };
    public static bool Playable(GearKind category) =>
        category is GearKind.Sniper or GearKind.Rifle or GearKind.SMG or GearKind.Heavy or GearKind.Laser;

    public static float RateScale(GearKind category) => category switch {
        GearKind.Rifle => .8f, GearKind.SMG => .75f, _ => 1f
    };

    public static GearKind Specialty(FrontierRole role) => role switch {
        FrontierRole.Assault => GearKind.Rifle, FrontierRole.Medic => GearKind.SMG,
        FrontierRole.Technician or FrontierRole.Heavy => GearKind.Heavy, _ => GearKind.Sniper
    };
}
