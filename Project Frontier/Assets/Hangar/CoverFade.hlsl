#ifndef FRONTIER_COVER_FADE
#define FRONTIER_COVER_FADE

float4 _FrontierDeckMarker; // x, z, TOP ring, y
float4 _FrontierCoverRay;   // actor to lens unit vector, signed distance

// Each sector contains walls, walkways and props in the same mesh. Only
// open the obstructing portion, keeping the deck under the actor intact.
// Shared screen-space thresholds make the holes line up through stacked
// faces (rail, grating and underside) without transparent sorting or extra draws.
void FrontierCoverFade(float3 world, float2 pixel, float width)
{
    float3 d = world - _FrontierDeckMarker.xwy;
    float depth = dot(d, _FrontierCoverRay.xyz);
    UNITY_BRANCH if (depth <= .12 || depth >= abs(_FrontierCoverRay.w) || d.y < -.40) return;

    float3 offset = d - depth * _FrontierCoverRay.xyz;
    float radius2 = dot(offset, offset);
    // Widen the window below a high gantry. Keep a narrower view from the
    // shoulder so a nearby wall still reads as cover on the aiming side.
    float reach = _FrontierCoverRay.w > 0
        ? width * (2.35 + .95 * saturate((d.y - .4) * .32))
        : width * 1.10;
    UNITY_BRANCH if (radius2 >= reach * reach) return;

    float aperture = 1 - smoothstep(.49 * reach, reach, sqrt(radius2));
    aperture *= smoothstep(.12, .32, depth) * smoothstep(-.40, -.14, d.y);
    float threshold = frac(52.982 * frac(dot(floor(pixel), float2(.06711, .005837))));
    clip(threshold - aperture);
}
#endif
