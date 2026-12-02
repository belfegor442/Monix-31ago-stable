sampler2D ScreenTexture : register(s0);

float Curvature : register(c0);
float VignetteStrength : register(c1);
float ScanlineStrength : register(c2);
float ScanlineCount : register(c3);
float PhosphorBloom : register(c4);

float4 main(float2 uv : TEXCOORD0) : COLOR
{
    // Inverse mapping for a convex CRT face. Each output pixel samples
    // progressively farther inward toward the centre; source glyphs therefore
    // appear pushed outward and their baselines bow with the panel borders.
    // The effect is applied once to the complete screen Canvas, not to the
    // decorative overlay alone, so text and frame share one optical surface.
    float2 centred = (uv - 0.5) * 2.0;
    float radiusSquared = dot(centred, centred);
    float2 curved = centred * (1.0 - Curvature * radiusSquared);
    float2 sampleUv = curved * 0.5 + 0.5;

    float inside = step(0.0, sampleUv.x) * step(sampleUv.x, 1.0) *
                   step(0.0, sampleUv.y) * step(sampleUv.y, 1.0);
    float2 safeUv = saturate(sampleUv);
    float4 base = tex2D(ScreenTexture, safeUv);

    // A monochrome tube has horizontal raster lines, not an RGB aperture grille.
    float rasterPhase = frac(sampleUv.y * ScanlineCount);
    float darkLine = saturate((abs(rasterPhase - 0.5) - 0.40) * 10.0);
    base.rgb *= 1.0 - darkLine * ScanlineStrength;

    // Subtle phosphor bloom: a small optical halo around bright glyphs only.
    float3 nearby =
        tex2D(ScreenTexture, saturate(safeUv + float2(0.00060, 0.0))).rgb +
        tex2D(ScreenTexture, saturate(safeUv - float2(0.00060, 0.0))).rgb +
        tex2D(ScreenTexture, saturate(safeUv + float2(0.0, 0.00105))).rgb +
        tex2D(ScreenTexture, saturate(safeUv - float2(0.0, 0.00105))).rgb;
    nearby *= 0.25;
    float3 halo = max(nearby - base.rgb, 0.0);
    base.rgb += halo * PhosphorBloom;

    // Light falls off toward the curved glass perimeter, not as a heavy black frame.
    float edgeFalloff = saturate((radiusSquared - 0.18) * 0.58);
    base.rgb *= 1.0 - edgeFalloff * VignetteStrength;

    base.rgb *= inside;
    base.a *= inside;
    return base;
}