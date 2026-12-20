// The same non-emissive finish at the end of the fall and on the static mesh.
half3 fallenFinish(half3 colour, half3 normal, half3 view, half lamp)
{
    half3 pigment = colour * colour;
    half value = dot(pigment,half3(.24,.65,.11));
    pigment = lerp(pigment,value.xxx,.37h) * (1-.87h*lamp);
    half key = saturate(dot(normal,half3(-.52,.77,.37)));
    half rim = 1-saturate(dot(normal,view));
    return pigment*(.26h+.44h*key) + half3(.025,.034,.048)
           * (.34h + key + rim*rim);
}
