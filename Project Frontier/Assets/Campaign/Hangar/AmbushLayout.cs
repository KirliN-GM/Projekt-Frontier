namespace Frontier.Campaign
{
using UnityEngine;

// Hand-placed X/Z posts verified against the hull, cargo, reactor equipment
// and colony structures. Keep them independent of frame rate, quality and
// the player's view. The unit is already part of the level when it wakes.
internal static class AmbushLayout
{
    // One entry per deck. The last point is the Regent's command platform.
    internal static readonly Vector2[][] Decks = {
        null,
        new Vector2[] {
            new(-6.48f,19.10f), new(4.95f,21.50f), new(14.46f,16.69f),
        },
        new Vector2[] {
            new(39.00f,17.48f), new(42.63f,0.51f), new(50.91f,15.62f),
            new(52.75f,0.48f), new(61.02f,15.22f),
        },
        new Vector2[] {
            new(82.27f,16.07f), new(84.74f,-0.23f), new(91.35f,18.01f),
            new(96.21f,0.06f), new(93.31f,15.38f), new(107.22f,0.26f),
            new(103.86f,15.67f),
        },
        new Vector2[] {
            new(128.87f,17.32f), new(128.87f,-1.32f), new(141.53f,20.09f),
            new(141.53f,-4.09f), new(144.05f,17.27f), new(144.05f,-1.26f),
            new(144.05f,13.76f), new(155.72f,-0.44f), new(155.72f,16.44f),
        },
        new Vector2[] { new(202,8) }
    };

    // Khepri uses local depth along the canyon, before adding DuneWorld.Origin.
    internal static readonly Vector2[] Canyon = {
        new(10.41f,10.18f), new(1.10f,30.50f), new(13.31f,36.98f), new(-4.80f,38.67f),
        new(5.29f,48.86f), new(-11.46f,54.86f), new(14.98f,70.64f), new(-3.35f,80.25f),
        new(7.50f,92.10f), new(-17.86f,97.64f), new(3.10f,106.24f), new(-8.76f,115.64f),
        new(5.37f,115.11f), new(-1.42f,121.43f), new(13.97f,123.67f), new(-8.26f,134.25f),
        new(10.55f,135.37f), new(-15.46f,152.79f), new(2.62f,152.57f), new(-2.80f,164.41f),
        new(17.45f,165.17f), new(-10.57f,173.43f), new(7.36f,185.91f), new(-16.09f,180.95f),
        new(10.26f,184.65f), new(-10.00f,194.77f), new(11.41f,203.25f), new(-13.36f,192.70f),
    };
}
}
