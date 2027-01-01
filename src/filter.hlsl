// "Vibes": gain, contrast, saturation, tint, glow and vignette in one pass over a copy of the frame.
// Gain and contrast never lift black, so nothing hidden by the game's darkness can be brought out.
Texture2D frame : register(t0);
SamplerState smp : register(s0);
cbuffer P : register(b0) {
    float4 tone;    // gain, contrast, saturation, glow
    float4 more;    // vignette, tint strength, aspect, unused
    float4 low;     // tint of the shadows
    float4 high;    // tint of the highlights
};
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; };

V vs(uint id : SV_VertexID) {
    V o; o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

float3 bright(float2 uv, float lod) {
    float3 c = frame.SampleLevel(smp, uv, lod).rgb;
    float l = max(c.r, max(c.g, c.b));
    return c * smoothstep(0.55, 1.0, l);
}

float4 ps(V i) : SV_Target {
    float4 src = frame.SampleLevel(smp, i.uv, 0);
    float3 c = src.rgb;
    if (tone.w > 0.001) {
        float3 g = 0;
        float2 px = float2(1, more.z) * 0.0042;
        [unroll] for (int k = 0; k < 8; k++) {
            float a = k * 0.7853982;
            float2 d = float2(cos(a), sin(a)) * px;
            g += bright(i.uv + d, 2) * 0.55 + bright(i.uv + d * 2.6, 3) * 0.30 + bright(i.uv + d * 5.5, 4) * 0.15;
        }
        c = 1 - (1 - c) * (1 - saturate(g / 8 * tone.w * 1.3));
    }
    float dark = dot(src.rgb, float3(0.3, 0.59, 0.11));
    c *= tone.x;
    float3 curved = pow(saturate(c), 1 + (tone.y - 1) * 0.9);            // through zero: black stays black
    c = lerp(curved, saturate((curved - 0.5) * tone.y + 0.5), saturate(dark * 4));
    float l = dot(c, float3(0.3, 0.59, 0.11));
    c = lerp(l.xxx, c, tone.z);
    float3 t = lerp(low.rgb, high.rgb, smoothstep(0.0, 0.9, l));
    c = lerp(c, c * t * 1.12, more.y);
    float2 v = (i.uv - 0.5) * 2;
    c *= 1 - more.x * smoothstep(0.45, 1.65, dot(v, v)) * 0.85;
    return float4(saturate(c), src.a);
}
