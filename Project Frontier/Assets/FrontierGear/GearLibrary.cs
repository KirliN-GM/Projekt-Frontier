using System;
using UnityEngine;

public enum GearKind { SMG, Rifle, Sniper, Shotgun, Pistol, Heavy, Launcher, Laser, Plasma, Module, Utility }
public enum GearSlot { None, Sight, Barrel, Magazine, Grip, Silencer, Support, LaserSight, Stock, Light, Rail, Blade, Payload, Cell, Charm, Supply }
public enum Grade { Common, Uncommon, Rare, Epic, Legendary, Mythic }
public enum FrontierRole { Scout, Assault, Medic, Technician }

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
        FrontierRole.Technician => "Atlas", _ => "Horizon"
    };
    public static GearKind Specialty(FrontierRole role) => role switch {
        FrontierRole.Assault => GearKind.Rifle, FrontierRole.Medic => GearKind.SMG,
        FrontierRole.Technician => GearKind.Heavy, _ => GearKind.Sniper
    };
}
