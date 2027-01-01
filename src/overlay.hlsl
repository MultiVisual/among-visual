// Text, HUD and cosmetics: one vertex format, the shape is computed per pixel.
Texture2D atlas : register(t0);
Texture2D tiles : register(t1);   // Materials() of texture.cpp
SamplerState smp : register(s0);
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 col : COLOR; float3 m : TEXCOORD1; };

V vs(float2 pos : POSITION, float2 uv : TEXCOORD0, float4 col : COLOR, float3 m : TEXCOORD1) {
    V o; o.pos = float4(pos, 0, 1); o.uv = uv; o.col = col; o.m = m; return o;
}

float box(float2 p, float2 c, float2 h, float r) {
    float2 q = abs(p - c) - h + r;
    return length(max(q, 0)) + min(max(q.x, q.y), 0) - r;
}
// The crewmate silhouette in body heights, the same numbers as BodyDistance in paint.h.
float body(float2 p) {
    return min(box(p, float2(0.04, -0.06), float2(0.305, 0.44), 0.27),
           min(box(p, float2(0.04, 0.30), float2(0.305, 0.20), 0.08), box(p, float2(-0.31, 0.01), float2(0.10, 0.28), 0.09)));
}

float4 ps(V i) : SV_Target {
    float a = i.col.a, r = length(i.uv), w = fwidth(r);
    float text = atlas.Sample(smp, i.uv).r;
    float4 tile = tiles.Sample(smp, i.uv);
    if (i.m.z > 3.5) a *= tile.a;
    else if (i.m.z < 0.5) a *= text;
    else if (i.m.z > 2.5) { float t = saturate(1 - r); a *= t * t; }
    else if (i.m.z > 1.5) a *= saturate((1 - r) / max(w, 1e-4));
    if (i.m.x < 900) a *= smoothstep(-0.012, 0.012, body(i.m.xy));
    return float4(i.m.z > 3.5 ? i.col.rgb * tile.rgb : i.col.rgb, a);
}
