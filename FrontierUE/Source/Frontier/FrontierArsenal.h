#pragma once

// Shared by UE, the GLB exporter and the catalogue tests. Id is also the save
// key. Never address a weapon by array index or by its current display order.
namespace FrontierArsenal
{
struct FStats
{
    int Capacity;
    float Damage, Rate, Range, Reload, Accuracy;
};
struct FDesign
{
    const char* Id;
    int Kind;       // Campaign category
    int Style;      // Local silhouette index in that category
    int Grade;      // Featured finish for standalone previews only
    bool IsNew;
    FStats Stats{}; // Original models read their stats directly from Campaign.json
};

// New designs enter the same grade rolls as the imported ones. A weapon's
// actual grade always comes from the item, never this display preset.
inline constexpr FDesign Designs[] =
{
    // SMG                                  capacity, damage, rate, range, reload, accuracy
    {"Pacer",       0, 0, 1, true, {29, 10, 13.8f, 18, 1.36f, 94}},
    {"Crux",        0, 1, 2, true, {34, 11, 12.6f, 20, 1.68f, 92}},
    {"Slipstream",  0, 2, 3, true, {42,  9, 14.2f, 17, 1.94f, 91}},
    {"Nettle",      0, 3, 4, true, {27, 12, 12.2f, 21, 1.42f, 95}},
    {"Kite",        0, 4, 0, false},
    {"Mica",        0, 5, 0, false},
    {"Flicker",     0, 6, 1, false},
    {"Volt",        0, 7, 2, false},
    {"Swift",       0, 8, 1, false},
    {"Quark",       0, 9, 3, false},
    {"Zip",         0,10, 4, false},
    {"Vesper",      0,11, 5, false},

    // Rifle
    {"Harrier",     1, 0, 1, true, {28, 21, 6.55f, 25, 1.87f, 89}},
    {"Kestrel",     1, 1, 2, true, {32, 24, 5.85f, 27, 2.24f, 90}},
    {"Axiom",       1, 2, 3, true, {40, 21, 6.45f, 26, 2.68f, 86}},
    {"Tempest",     1, 3, 5, true, {25, 26, 5.70f, 29, 1.96f, 91}},
    {"Vektor",      1, 4, 0, false},
    {"Juno",        1, 5, 0, false},
    {"Lynx",        1, 6, 1, false},
    {"Strix",       1, 7, 2, false},
    {"Comet",       1, 8, 1, false},
    {"Vega",        1, 9, 2, false},
    {"Ariel",       1,10, 3, false},
    {"Astra",       1,11, 3, false},
    {"Drift",       1,12, 4, false},
    {"Falcon",      1,13, 5, false},

    // Sniper
    {"Sextant",     2, 0, 2, true, {5, 76, 1.04f, 44, 2.99f, 99}},
    {"Parallax",    2, 1, 3, true, {6, 82, 0.96f, 47, 3.48f,100}},
    {"Zenith",      2, 2, 4, true, {7, 74, 1.07f, 46, 3.98f, 99}},
    {"Perihelion",  2, 3, 5, true, {4, 91, 0.90f, 50, 2.73f,100}},
    {"Horizon",     2, 4, 0, false},
    {"Polaris",     2, 5, 1, false},
    {"Boreal",      2, 6, 2, false},
    {"Solstice",    2, 7, 3, false},
    {"Eclipse",     2, 8, 5, false},
    {"Nimbus",      2, 9, 4, false},

    // Shotgun
    {"Breach",      3, 0, 1, true, {5, 63, 2.40f,  9, 1.83f, 77}},
    {"Tremor",      3, 1, 2, true, {7, 70, 2.08f, 10, 2.34f, 78}},
    {"Rift",        3, 2, 4, true, {9, 62, 2.35f,  9, 2.89f, 75}},
    {"Thunderhead", 3, 3, 5, true, {6, 73, 2.01f, 12, 2.24f, 79}},
    {"Basil",       3, 4, 0, false},
    {"Cinder",      3, 5, 2, false},
    {"Rook",        3, 6, 3, false},

    // Pistol
    {"Wisp",        4, 0, 1, true, { 8, 16, 1.92f, 12, 0.98f, 90}},
    {"Oriole",      4, 1, 2, true, {10, 18, 1.74f, 14, 1.32f, 91}},
    {"Talon",       4, 2, 3, true, { 6, 24, 1.47f, 15, 1.05f, 93}},
    {"Vigil",       4, 3, 4, true, { 8, 21, 1.68f, 16, 1.17f, 94}},
    {"Pip",         4, 4, 0, false},
    {"Iris",        4, 5, 0, false},
    {"Argo",        4, 6, 1, false},
    {"Nova",        4, 7, 2, false},
    {"Zeta",        4, 8, 1, false},
    {"Clio",        4, 9, 3, false},
    {"Echo",        4,10, 3, false},
    {"Ion",         4,11, 4, false},
    {"Emberling",   4,12, 5, false},

    // Heavy
    {"Bulwark",     5, 0, 1, true, { 84, 36,  9.18f, 29, 3.52f, 67}},
    {"Colossus",    5, 1, 3, true, {104, 39,  8.82f, 32, 4.31f, 68}},
    {"Torque",      5, 2, 4, true, {124, 32, 10.32f, 28, 4.88f, 64}},
    {"Maelstrom",   5, 3, 5, true, { 92, 38,  9.02f, 33, 3.91f, 69}},
    {"Atlas",       5, 4, 0, false},
    {"Hydra",       5, 5, 2, false},
    {"Rampart",     5, 6, 3, false},
    {"Cyclone",     5, 7, 0, false},

    // Launcher
    {"Spire",       6, 0, 1, true, {2, 68, 1.18f, 31, 3.61f, 82}},
    {"Meteor",      6, 1, 2, true, {3, 72, 1.15f, 33, 4.02f, 84}},
    {"Coma",        6, 2, 4, true, {4, 64, 1.25f, 30, 4.70f, 80}},
    {"Cataclysm",   6, 3, 5, true, {2, 81, 1.02f, 35, 3.96f, 86}},
    {"Caldera",     6, 4, 0, false},
    {"Aurora",      6, 5, 2, false},
    {"Titan",       6, 6, 3, false},

    // Laser
    {"Shard",       7, 0, 2, true, {46, 12, 11.74f, 21, 1.78f,100}},
    {"Lattice",     7, 1, 3, true, {54, 14, 10.66f, 23, 2.16f,100}},
    {"Zenon",       7, 2, 4, true, {65, 11, 12.16f, 22, 2.51f,100}},
    {"Daybreak",    7, 3, 5, true, {44, 15, 10.42f, 25, 1.86f,100}},
    {"Spectra",     7, 4, 0, false},
    {"Lucent",      7, 5, 1, false},
    {"Prism",       7, 6, 2, false},
    {"Pulse",       7, 7, 3, false},
    {"Halo",        7, 8, 4, false},

    // Plasma
    {"Vortex",      8, 0, 1, true, {14, 102, 1.41f, 21, 1.98f, 93}},
    {"Arcus",       8, 1, 2, true, {17, 111, 1.31f, 23, 2.39f, 94}},
    {"Corona",      8, 2, 4, true, {21,  98, 1.46f, 22, 2.96f, 91}},
    {"Quasar",      8, 3, 5, true, {15, 118, 1.23f, 25, 2.18f, 95}},
    {"Ember",       8, 4, 0, false},
    {"Solaris",     8, 5, 1, false},
    {"Singularity", 8, 6, 5, false},
    {"Flux",        8, 7, 2, false},
    {"Helix",       8, 8, 3, false},
};

inline constexpr const FDesign* Find(const char* Id)
{
    if (!Id) return nullptr;
    for (const FDesign& Row : Designs)
    {
        const char* A=Id;
        const char* B=Row.Id;
        while (*A && *A==*B) { ++A; ++B; }
        if (*A==*B) return &Row;
    }
    return nullptr;
}
}
