// Only the deck and bridge receive this soft contact shadow. Ankle height
// above the receiver fades each foot independently when walking or jumping.
float4 _FrontierFootL, _FrontierFootR;
half footContact(float3 world, float4 foot)
{
    float3 d = foot.xyz - world;
    float h = max(0, d.y - .175);
    float r2 = dot(d.xz, d.xz);
    half core = exp2(-r2 * 57.0) * saturate(1.0 - h * 4.0);
    half penumbra = saturate(1.0 - r2 * 2.25);
    return foot.w * (.72h * core + .22h * penumbra * penumbra) * saturate(1.0 - h);
}
half scoutContact(float3 world, float distanceToScout)
{
    UNITY_BRANCH if (distanceToScout > 1.4) return 1;
    return 1.0h - min(.9h, footContact(world, _FrontierFootL) + footContact(world, _FrontierFootR));
}
