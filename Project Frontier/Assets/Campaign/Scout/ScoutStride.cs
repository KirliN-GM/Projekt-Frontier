namespace Frontier.Campaign
{
using UnityEngine;

// Derived from KinemIQ / Quaternius, Free Game Animations GLB (CC0 1.0).
// https://huggingface.co/datasets/Kinemiq/free-game-animations
// Walk_forwards, Run_jog_forwards, Run_sprint, Jump_take_off, Jump_in_the_air, Jump_landing.
// FK positions in the source skeleton were converted to metres and sagittal angles.
// The contact paths and joint limits below are fitted to the Recon boots and rig.
// No source mannequin, Animator, or runtime GLTF importer is required.
internal static class ScoutStride
{
    internal struct Pose
    {
        public float depth, lift, pitch, shoulder, flex, dip;

        internal Pose(float z, float y, float foot, float arm, float elbow, float hips)
        {
            depth = z;
            lift = y;
            pitch = foot;
            shoulder = arm;
            flex = elbow;
            dip = hips;
        }

        public static Pose operator +(Pose a, Pose b) =>
            new Pose(a.depth+b.depth, a.lift+b.lift, a.pitch+b.pitch,
                a.shoulder+b.shoulder, a.flex+b.flex, a.dip+b.dip);
        public static Pose operator *(Pose a, float b) =>
            new Pose(a.depth*b, a.lift*b, a.pitch*b, a.shoulder*b, a.flex*b, a.dip*b);
    }

    // One gait cycle per table. Phase zero is heel strike. The other side
    // uses the same clean contact trace, offset by half a stride.
    internal const float WalkLength = 1.48f, JogLength = 2.32f, SprintLength = 3.14f;

    static Pose Cycle(Pose[] keys, float phase)
    {
        int n = keys.Length;
        float frame = Mathf.Repeat(phase, 1f) * n;
        int i = (int)frame;
        float t = frame - i, t2 = t*t, t3 = t2*t;
        // Cyclic Catmull-Rom interpolation also matches velocity at the seam.
        return keys[(i+n-1)%n] * (-.5f*t+t2-.5f*t3)
             + keys[i%n] * (1-2.5f*t2+1.5f*t3)
             + keys[(i+1)%n] * (.5f*t+2*t2-1.5f*t3)
             + keys[(i+2)%n] * (.5f*t3-.5f*t2);
    }

    internal static Pose Sample(float phase, float jog, float sprint)
    {
        if (sprint >= .999f) return Cycle(Sprint, phase);
        if (jog <= .001f) return Cycle(Walk, phase);
        Pose mid = Cycle(Jog, phase);
        if (jog < .999f) mid = Cycle(Walk, phase) * (1-jog) + mid * jog;
        return sprint <= .001f ? mid : mid * (1-sprint) + Cycle(Sprint, phase) * sprint;
    }

    internal static Pose Jump(float progress, bool leading)
    {
        Pose[] track = leading ? Front : Back;
        float f = Mathf.Clamp01(progress) * (track.Length-1);
        int i = Mathf.Min((int)f, track.Length-2);
        return track[i] * (1 - (f-i)) + track[i+1] * (f-i);
    }

    internal static float Impact(float progress)
    {
        float f = Mathf.Clamp01(progress) * (Landing.Length-1);
        int i = Mathf.Min((int)f, Landing.Length-2);
        return Mathf.Lerp(Landing[i], Landing[i+1], f-i);
    }

    // Support points of the heel, sole and toe in the ankle's local frame.
    internal static float Sole(float degrees)
    {
        float s = Mathf.Sin(degrees * Mathf.Deg2Rad), c = Mathf.Cos(degrees * Mathf.Deg2Rad);
        return .001f + Mathf.Max(.160194f*c + .068f*s + .00245f*Mathf.Abs(s),
            .150485f*c + (s >= 0 ? .243609f : -.106864f)*s);
    }

    // Forward offset, ankle lift, toe pitch, arm pitch, elbow flexion, pelvis dip.

    static readonly Pose[] Walk = {
        new Pose(0.3475f, 0.0017f, -12.2262f, 21.8893f, 32.2336f, 0.0642f),
        new Pose(0.3094f, 0.0001f, -10.3996f, 22.4069f, 31.9875f, 0.0686f),
        new Pose(0.2749f, 0, -6.3447f, 22.7947f, 31.8333f, 0.0694f),
        new Pose(0.2393f, 0, -2.5286f, 22.8637f, 31.806f, 0.0674f),
        new Pose(0.1985f, 0, -0.5553f, 22.4607f, 31.9594f, 0.0621f),
        new Pose(0.1536f, 0, -0.0445f, 21.5084f, 32.3164f, 0.0536f),
        new Pose(0.1075f, 0, 0, 19.9793f, 32.8416f, 0.0429f),
        new Pose(0.0613f, 0, 0, 17.887f, 33.4758f, 0.0318f),
        new Pose(0.015f, 0, 0.0029f, 15.289f, 34.1765f, 0.0228f),
        new Pose(-0.0311f, 0, 0.0592f, 12.2782f, 34.919f, 0.0178f),
        new Pose(-0.0765f, 0, 0.3735f, 8.9823f, 35.6827f, 0.0174f),
        new Pose(-0.1202f, 0, 1.309f, 5.5671f, 36.445f, 0.021f),
        new Pose(-0.1612f, 0, 3.1495f, 2.2163f, 37.1819f, 0.0277f),
        new Pose(-0.1995f, 0, 5.8069f, -0.9051f, 37.8741f, 0.0363f),
        new Pose(-0.2365f, 0, 8.7374f, -3.6784f, 38.5117f, 0.0459f),
        new Pose(-0.2748f, 0, 11.1858f, -6.033f, 39.0941f, 0.056f),
        new Pose(-0.3158f, 0.0003f, 12.7328f, -7.9176f, 39.624f, 0.0642f),
        new Pose(-0.3587f, 0.0023f, 13.6935f, -9.232f, 40.0963f, 0.0686f),
        new Pose(-0.3999f, 0.0084f, 14.9455f, -9.7595f, 40.491f, 0.0694f),
        new Pose(-0.4338f, 0.0225f, 17.4778f, -9.1736f, 40.7731f, 0.0674f),
        new Pose(-0.4503f, 0.0481f, 22.0261f, -7.125f, 40.8988f, 0.0621f),
        new Pose(-0.4343f, 0.0842f, 28.5581f, -3.4055f, 40.8042f, 0.0536f),
        new Pose(-0.3728f, 0.1221f, 35.6258f, 1.6876f, 40.3984f, 0.0429f),
        new Pose(-0.2698f, 0.1498f, 40.4753f, 7.1079f, 39.6284f, 0.0318f),
        new Pose(-0.1469f, 0.16f, 40.2957f, 11.631f, 38.5762f, 0.0228f),
        new Pose(-0.0201f, 0.153f, 34.003f, 14.7626f, 37.4247f, 0.0178f),
        new Pose(0.1089f, 0.1343f, 23.4449f, 16.7881f, 36.3187f, 0.0174f),
        new Pose(0.233f, 0.109f, 12.4634f, 18.1649f, 35.3133f, 0.021f),
        new Pose(0.3328f, 0.0801f, 3.9554f, 19.1868f, 34.4253f, 0.0277f),
        new Pose(0.3917f, 0.0506f, -2.0512f, 20.0125f, 33.6678f, 0.0363f),
        new Pose(0.4058f, 0.0251f, -6.9292f, 20.7205f, 33.0508f, 0.0459f),
        new Pose(0.3849f, 0.0086f, -10.7742f, 21.3352f, 32.578f, 0.056f),
    };

    static readonly Pose[] Jog = {
        new Pose(0.2802f, 0.0097f, -10.7708f, 64.2597f, 79.5162f, 0.1006f),
        new Pose(0.2227f, 0.0011f, -5.2995f, 61.793f, 79.6873f, 0.1159f),
        new Pose(0.1619f, 0, -1.0767f, 57.1466f, 80.099f, 0.1272f),
        new Pose(0.0935f, 0, 0.3672f, 50.5157f, 80.7291f, 0.131f),
        new Pose(0.0237f, 0, 1.3266f, 42.6437f, 81.6124f, 0.1247f),
        new Pose(-0.0413f, 0, 3.8548f, 34.5763f, 82.7917f, 0.1085f),
        new Pose(-0.0975f, 0, 8.8693f, 27.1202f, 84.2847f, 0.086f),
        new Pose(-0.1447f, 0.0008f, 16.0155f, 20.3333f, 86.0151f, 0.0633f),
        new Pose(-0.1887f, 0.0074f, 23.5426f, 13.9283f, 87.8118f, 0.0455f),
        new Pose(-0.2377f, 0.032f, 30.1147f, 7.9926f, 89.4848f, 0.0351f),
        new Pose(-0.3004f, 0.0851f, 35.6413f, 2.931f, 90.8969f, 0.0319f),
        new Pose(-0.3798f, 0.163f, 40.0691f, -1.0388f, 91.9948f, 0.0344f),
        new Pose(-0.4603f, 0.243f, 43.0542f, -4.0334f, 92.797f, 0.0413f),
        new Pose(-0.5096f, 0.292f, 44.5671f, -6.2437f, 93.3477f, 0.0523f),
        new Pose(-0.5031f, 0.2917f, 44.8555f, -7.6436f, 93.6824f, 0.067f),
        new Pose(-0.4452f, 0.2602f, 44.5198f, -7.7241f, 93.8425f, 0.0838f),
        new Pose(-0.359f, 0.2315f, 44.3781f, -5.2721f, 93.8931f, 0.1006f),
        new Pose(-0.2593f, 0.219f, 44.0226f, 1.0321f, 93.9008f, 0.1159f),
        new Pose(-0.153f, 0.2148f, 41.6136f, 11.2085f, 93.9008f, 0.1272f),
        new Pose(-0.0514f, 0.212f, 36.086f, 23.4743f, 93.9006f, 0.131f),
        new Pose(0.0361f, 0.2104f, 28.2512f, 35.2864f, 93.8975f, 0.1247f),
        new Pose(0.1104f, 0.2111f, 19.7454f, 44.7625f, 93.8553f, 0.1085f),
        new Pose(0.1767f, 0.2151f, 11.8188f, 51.425f, 93.6447f, 0.086f),
        new Pose(0.2368f, 0.222f, 4.9156f, 55.8868f, 93.0652f, 0.0633f),
        new Pose(0.2904f, 0.2294f, -0.8625f, 58.9717f, 91.9814f, 0.0455f),
        new Pose(0.3398f, 0.2339f, -5.1665f, 61.1967f, 90.4055f, 0.0351f),
        new Pose(0.3877f, 0.2303f, -7.4949f, 62.7983f, 88.4582f, 0.0319f),
        new Pose(0.43f, 0.2136f, -7.9115f, 63.899f, 86.3148f, 0.0344f),
        new Pose(0.4539f, 0.1822f, -7.7115f, 64.5979f, 84.1751f, 0.0413f),
        new Pose(0.4472f, 0.1371f, -8.6991f, 64.9871f, 82.2317f, 0.0523f),
        new Pose(0.4065f, 0.0838f, -11.2398f, 65.1592f, 80.6922f, 0.067f),
        new Pose(0.344f, 0.0367f, -13.0063f, 65.0846f, 79.7768f, 0.0838f),
    };

    static readonly Pose[] Sprint = {
        new Pose(0.3063f, 0.0039f, -10.5392f, 71.6201f, 79.7311f, 0.0644f),
        new Pose(0.2234f, 0.0004f, -5.8677f, 70.2621f, 79.7239f, 0.0837f),
        new Pose(0.1371f, 0, -1.6727f, 67.1682f, 80.0342f, 0.1039f),
        new Pose(0.0443f, 0, 0.2464f, 62.8384f, 80.5356f, 0.1197f),
        new Pose(-0.0501f, 0, 1.5754f, 57.7105f, 81.1871f, 0.1273f),
        new Pose(-0.141f, 0.0001f, 4.0471f, 52.162f, 81.974f, 0.1252f),
        new Pose(-0.2265f, 0.0012f, 8.0574f, 46.5174f, 82.8841f, 0.1137f),
        new Pose(-0.3067f, 0.0076f, 13.5078f, 41.0403f, 83.8993f, 0.0952f),
        new Pose(-0.3834f, 0.027f, 20.1784f, 35.8957f, 84.9996f, 0.0742f),
        new Pose(-0.4584f, 0.0688f, 27.4999f, 31.0925f, 86.1633f, 0.055f),
        new Pose(-0.5274f, 0.1364f, 34.5319f, 26.5403f, 87.3618f, 0.0396f),
        new Pose(-0.5794f, 0.2172f, 40.4838f, 22.1598f, 88.5615f, 0.03f),
        new Pose(-0.6041f, 0.2873f, 44.9925f, 17.9587f, 89.7239f, 0.0277f),
        new Pose(-0.6027f, 0.3338f, 48.0822f, 14.0286f, 90.8109f, 0.0314f),
        new Pose(-0.583f, 0.3603f, 50.0052f, 10.5038f, 91.7874f, 0.0388f),
        new Pose(-0.5452f, 0.3682f, 50.6901f, 7.5705f, 92.6084f, 0.0494f),
        new Pose(-0.4855f, 0.3503f, 49.5474f, 5.5342f, 93.2281f, 0.0644f),
        new Pose(-0.4079f, 0.3022f, 46.0824f, 4.9225f, 93.6227f, 0.0837f),
        new Pose(-0.32f, 0.234f, 40.8487f, 6.3414f, 93.8153f, 0.1039f),
        new Pose(-0.2239f, 0.1707f, 35.3792f, 10.0274f, 93.8816f, 0.1197f),
        new Pose(-0.1156f, 0.1353f, 30.5486f, 15.6119f, 93.8956f, 0.1273f),
        new Pose(0.0025f, 0.1331f, 26.1001f, 22.3247f, 93.8662f, 0.1252f),
        new Pose(0.1125f, 0.1535f, 21.7209f, 29.4101f, 93.7085f, 0.1137f),
        new Pose(0.2042f, 0.1786f, 16.8868f, 36.3965f, 93.2569f, 0.0952f),
        new Pose(0.2892f, 0.1917f, 10.7691f, 43.0275f, 92.3451f, 0.0742f),
        new Pose(0.373f, 0.1879f, 3.8664f, 49.117f, 90.9187f, 0.055f),
        new Pose(0.4438f, 0.1725f, -1.7746f, 54.5487f, 89.0829f, 0.0396f),
        new Pose(0.4923f, 0.1493f, -4.8007f, 59.286f, 87.0311f, 0.03f),
        new Pose(0.515f, 0.1178f, -6.0576f, 63.3308f, 84.948f, 0.0277f),
        new Pose(0.5062f, 0.0806f, -7.5602f, 66.681f, 82.9983f, 0.0314f),
        new Pose(0.4621f, 0.0441f, -10.1281f, 69.3218f, 81.3677f, 0.0388f),
        new Pose(0.3896f, 0.017f, -12.0406f, 71.1321f, 80.2478f, 0.0494f),
    };

    static readonly Pose[] Front = {
        new Pose(-0.0754f, 0.0328f, 2.5601f, 13.1782f, 46.9854f, 0),
        new Pose(-0.1338f, 0.0575f, 11.1863f, 14.8675f, 44.2088f, 0),
        new Pose(-0.0704f, 0.0754f, 33.7643f, 17.9682f, 56.3686f, 0),
        new Pose(0.0814f, 0.1485f, 35.7709f, 27.0061f, 69.6331f, 0),
        new Pose(0.2155f, 0.2936f, 26.9358f, 45.7308f, 72.6686f, 0),
        new Pose(0.2715f, 0.3709f, 18.6355f, 63.8027f, 70.2241f, 0),
        new Pose(0.2676f, 0.3547f, 12.5182f, 72.0072f, 66.1311f, 0),
        new Pose(0.257f, 0.3264f, 8.8747f, 77.0625f, 63.4569f, 0),
        new Pose(0.2422f, 0.293f, 7.1567f, 79.9435f, 62.2156f, 0),
        new Pose(0.2259f, 0.264f, 6.5756f, 81.4512f, 60.7339f, 0),
        new Pose(0.2004f, 0.2186f, 7.4088f, 81.3848f, 58.2718f, 0),
        new Pose(0.1627f, 0.1484f, 12.4686f, 79.2995f, 54.5698f, 0),
        new Pose(0.1303f, 0.0844f, 19.5843f, 75.5124f, 51.0828f, 0),
        new Pose(0.1188f, 0.0506f, 25.3008f, 70.3631f, 47.987f, 0),
        new Pose(0.1404f, 0.0479f, 29.3425f, 60.9071f, 44.4037f, 0),
        new Pose(0.1466f, 0.0487f, 30.2012f, 53.108f, 42.741f, 0),
        new Pose(0.0908f, 0.0487f, 30.1968f, 51.7587f, 42.9461f, 0),
        new Pose(0.0909f, 0.0487f, 30.1982f, 50.1977f, 44.1787f, 0),
        new Pose(0.091f, 0.0487f, 30.1971f, 48.7646f, 45.9919f, 0),
        new Pose(0.091f, 0.0487f, 30.1942f, 47.7727f, 47.9101f, 0),
        new Pose(0.0911f, 0.0487f, 30.1913f, 47.4785f, 49.458f, 0),
    };

    static readonly Pose[] Back = {
        new Pose(0.1058f, 0, 0.0105f, -18.1248f, 45.4299f, 0),
        new Pose(0.0261f, 0.037f, 6.618f, -17.7335f, 46.5161f, 0),
        new Pose(-0.0555f, 0.1341f, 30.8345f, -17.6817f, 51.6685f, 0),
        new Pose(-0.1423f, 0.2895f, 44.785f, -17.2629f, 57.1992f, 0),
        new Pose(-0.1964f, 0.3983f, 44.5246f, -16.2516f, 58.4075f, 0),
        new Pose(-0.2229f, 0.4378f, 42.9875f, -14.3299f, 57.0303f, 0),
        new Pose(-0.2373f, 0.4358f, 40.9763f, -9.7137f, 54.0778f, 0),
        new Pose(-0.2472f, 0.4284f, 38.5525f, -4.9989f, 51.0144f, 0),
        new Pose(-0.2529f, 0.4168f, 36.2433f, -1.9972f, 48.6254f, 0),
        new Pose(-0.2557f, 0.4024f, 34.4388f, 0.1377f, 47.0448f, 0),
        new Pose(-0.2551f, 0.3769f, 32.8657f, 2.1557f, 45.9032f, 0),
        new Pose(-0.2489f, 0.3373f, 31.8188f, 3.466f, 44.698f, 0),
        new Pose(-0.2421f, 0.3057f, 30.6509f, 3.4286f, 43.8289f, 0),
        new Pose(-0.2358f, 0.283f, 29.1069f, 2.6944f, 43.25f, 0),
        new Pose(-0.2281f, 0.2629f, 26.7231f, 1.1143f, 42.828f, 0),
        new Pose(-0.2243f, 0.2562f, 25.35f, 0.0072f, 42.7462f, 0),
        new Pose(-0.2214f, 0.2476f, 25.0946f, -1.343f, 41.5717f, 0),
        new Pose(-0.2217f, 0.2329f, 24.9249f, -0.69f, 39.8037f, 0),
        new Pose(-0.2224f, 0.2191f, 24.8391f, -0.1346f, 38.4717f, 0),
        new Pose(-0.2231f, 0.2098f, 24.8156f, 0.0739f, 38.0074f, 0),
        new Pose(-0.2234f, 0.2082f, 24.8444f, -0.2249f, 38.6784f, 0),
    };

    static readonly float[] Landing = {
        0, 0.6966f, 0.9744f, 0.9888f, 0.9045f, 0.7741f, 0.6254f, 0.4765f, 0.3399f, 0.2251f, 0.138f, 0.0807f, 0.0488f, 0.0263f, 0
    };
}
}
