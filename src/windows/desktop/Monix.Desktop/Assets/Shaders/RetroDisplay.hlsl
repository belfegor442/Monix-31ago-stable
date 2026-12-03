sampler2D ScreenTexture : register(s0);

float PresetId : register(c0);
float Intensity : register(c1);
float ScanlineCount : register(c2);
float SurfaceWidth : register(c3);
float SurfaceHeight : register(c4);
float4 PhosphorColor : register(c5);
float TimeSeconds : register(c6);

static const float PI = 3.14159265359;

float Luma(float3 c)
{
    return dot(c, float3(0.2126, 0.7152, 0.0722));
}

float3 SampleLinear(float2 uv)
{
    return pow(max(tex2D(ScreenTexture, saturate(uv)).rgb, 0.0), 2.2);
}

float Hash12(float2 p)
{
    float3 p3 = frac(float3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.x + p3.y) * p3.z);
}

float3 BrightPass(float3 c, float threshold)
{
    float y = Luma(c);
    return c * (saturate((y - threshold) / max(y, 0.0001)));
}

float4 main(float2 uv : TEXCOORD0) : COLOR
{
    float4 original = tex2D(ScreenTexture, uv);
    if (PresetId < 0.5 || Intensity <= 0.001)
        return original;

    float scanStrength = 0.13;
    float maskStrength = 0.05;
    float bloomStrength = 0.10;
    float halationStrength = 0.035;
    float vignetteStrength = 0.10;
    float curvature = 0.006;
    float convergence = 0.0;
    float focusSoftness = 0.085;
    float persistenceStrength = 0.10;
    float flickerStrength = 0.0035;
    float noiseStrength = 0.0022;
    float phosphorMode = 0.0;
    float compositeMode = 0.0;
    float arcadeMode = 0.0;

    // Display families have different beam, phosphor, mask and glass behaviour.
    if (PresetId < 1.5) // Green monochrome terminal
    {
        scanStrength = 0.115; maskStrength = 0.026; bloomStrength = 0.145;
        halationStrength = 0.028; vignetteStrength = 0.105; curvature = 0.0045;
        focusSoftness = 0.010; persistenceStrength = 0.20; phosphorMode = 1.0;
        flickerStrength = 0.024;
    }
    else if (PresetId < 2.5) // Amber monochrome terminal
    {
        scanStrength = 0.13; maskStrength = 0.038; bloomStrength = 0.21;
        halationStrength = 0.055; vignetteStrength = 0.105; curvature = 0.0045;
        focusSoftness = 0.025; persistenceStrength = 0.27; phosphorMode = 2.0;
        flickerStrength = 0.016;
    }
    else if (PresetId < 3.5) // Aperture grille / colour computer CRT
    {
        scanStrength = 0.13; maskStrength = 0.30; bloomStrength = 0.20;
        halationStrength = 0.07; vignetteStrength = 0.08; curvature = 0.006;
        convergence = 0.00045; focusSoftness = 0.035; persistenceStrength = 0.25;
        flickerStrength = 0.007;
    }
    else if (PresetId < 4.5) // Composite television
    {
        scanStrength = 0.10; maskStrength = 0.075; bloomStrength = 0.22;
        halationStrength = 0.085; vignetteStrength = 0.07; curvature = 0.007;
        convergence = 0.00065; focusSoftness = 0.08; persistenceStrength = 0.30;
        flickerStrength = 0.01; compositeMode = 1.0; noiseStrength = 0.0035;
    }
    else if (PresetId < 5.5) // VGA / DOS monitor
    {
        scanStrength = 0.075; maskStrength = 0.12; bloomStrength = 0.13;
        halationStrength = 0.04; vignetteStrength = 0.045; curvature = 0.002;
        focusSoftness = 0.025; persistenceStrength = 0.18; flickerStrength = 0.005;
    }
    else if (PresetId < 6.5) // Arcade shadow-mask CRT
    {
        scanStrength = 0.22; maskStrength = 0.27; bloomStrength = 0.32;
        halationStrength = 0.12; vignetteStrength = 0.18; curvature = 0.02;
        convergence = 0.0009; focusSoftness = 0.08; persistenceStrength = 0.32;
        arcadeMode = 1.0; flickerStrength = 0.024; noiseStrength = 0.003;
    }
    else // Professional broadcast monitor
    {
        scanStrength = 0.11; maskStrength = 0.16; bloomStrength = 0.17;
        halationStrength = 0.05; vignetteStrength = 0.05; curvature = 0.003;
        convergence = 0.00020; focusSoftness = 0.025; persistenceStrength = 0.20;
        flickerStrength = 0.004;
    }

    float2 centred = (uv - 0.5) * 2.0;
    float radiusSquared = dot(centred, centred);
    float2 warped = centred * (1.0 - curvature * radiusSquared * Intensity) * 0.5 + 0.5;
    float inside = step(0.0, warped.x) * step(warped.x, 1.0) *
                   step(0.0, warped.y) * step(warped.y, 1.0);
    float2 safeUv = saturate(warped);

    float2 texel = float2(1.0 / max(SurfaceWidth, 1.0),
                          1.0 / max(SurfaceHeight, 1.0));
    float edge = saturate(radiusSquared * 0.72);

    // Slight RGB gun mis-convergence grows towards the edge of the glass.
    float2 rgbOffset = centred * convergence * edge * Intensity;
    float3 raw;
    raw.r = pow(max(tex2D(ScreenTexture, saturate(safeUv + rgbOffset)).r, 0.0), 2.2);
    raw.g = pow(max(tex2D(ScreenTexture, safeUv).g, 0.0), 2.2);
    raw.b = pow(max(tex2D(ScreenTexture, saturate(safeUv - rgbOffset)).b, 0.0), 2.2);

    // Optical spot size: a restrained 3x3 Gaussian, not a generic box blur.
    float3 centre = SampleLinear(safeUv);
    float3 sampleLeft = SampleLinear(safeUv - float2(texel.x, 0.0));
    float3 sampleRight = SampleLinear(safeUv + float2(texel.x, 0.0));
    float3 sampleUp = SampleLinear(safeUv - float2(0.0, texel.y));
    float3 sampleDown = SampleLinear(safeUv + float2(0.0, texel.y));
    float3 soft =
        centre * 0.40 +
        (sampleLeft + sampleRight + sampleUp + sampleDown) * 0.10 +
        (SampleLinear(safeUv + texel) +
         SampleLinear(safeUv - texel) +
         SampleLinear(safeUv + float2(texel.x, -texel.y)) +
         SampleLinear(safeUv + float2(-texel.x, texel.y))) * 0.05;

    // Protect high-frequency glyph edges from optical softening. Bloom remains
    // around bright strokes, but the character core keeps its original detail.
    float edgeHorizontal = abs(Luma(sampleLeft) - Luma(sampleRight));
    float edgeVertical = abs(Luma(sampleUp) - Luma(sampleDown));
    float edgeStrength = saturate(max(edgeHorizontal, edgeVertical) * 2.8);
    float focusMix = focusSoftness * Intensity * (1.0 - edgeStrength * 0.78);
    float3 colour = lerp(raw, soft, focusMix);

    // Monochrome phosphor coating. The RGB phosphor colour remains a calibrated tint.
    if (phosphorMode > 0.5)
    {
        float3 tint = phosphorMode < 1.5
            ? max(pow(saturate(PhosphorColor.rgb), 2.2), float3(0.025, 0.025, 0.025))
            : float3(1.0, 0.43, 0.105);
        float luminance = Luma(colour);
        colour = lerp(colour, luminance * tint * 1.24, 0.93);
    }

    // Composite signal: horizontal chroma bandwidth loss, with luma retained.
    if (compositeMode > 0.5)
    {
        float2 chromaStep = float2(texel.x * 1.65, 0.0);
        float3 left = SampleLinear(safeUv - chromaStep);
        float3 right = SampleLinear(safeUv + chromaStep);
        float3 chromaAverage = (left + centre + right) / 3.0;
        float y = Luma(colour);
        float ySoft = Luma(chromaAverage);
        colour = lerp(colour, chromaAverage + (y - ySoft), 0.48 * Intensity);
    }

    // Phosphor spot mask: RGB grille for computer tubes, staggered slots for arcade.
    float pixelX = floor(safeUv.x * max(SurfaceWidth, 1.0));
    float pixelY = floor(safeUv.y * max(SurfaceHeight, 1.0));
    float triad = frac(pixelX / 3.0);
    float3 grille = triad < 0.3333 ? float3(1.0, 0.72, 0.72) :
                    triad < 0.6666 ? float3(0.72, 1.0, 0.72) :
                                     float3(0.72, 0.72, 1.0);
    float slotPhase = frac((pixelY + floor(pixelX / 3.0) * 0.5) / 2.0);
    float slot = arcadeMode > 0.5 && slotPhase > 0.52 ? 0.78 : 1.0;
    float3 mask = lerp(float3(1.0, 1.0, 1.0), grille * slot,
                       maskStrength * Intensity);
    colour *= mask;

    // Beam profile: a Gaussian-like line with slight interlace structure.
    float scanPhase = frac(safeUv.y * ScanlineCount - TimeSeconds * 0.42);
    float scanDistance = abs(scanPhase - 0.5) * 2.0;
    float beam = exp(-scanDistance * scanDistance * 4.8);
    float scanFactor = 1.0 - (1.0 - beam) * scanStrength * Intensity;
    float scanlineBreathing = 0.5 + 0.5 * sin(TimeSeconds * 6.2831853 * 0.37 + pixelY * 0.002);
    float interlace = 1.0 - 0.018 * Intensity * (0.5 + 0.5 * cos(PI * pixelY));
    scanFactor *= 1.0 - scanlineBreathing * 0.012 * Intensity;
    colour *= scanFactor * interlace;

    // Spatial phosphor afterglow: decaying energy below the active beam.
    // This is a per-frame spot/beam approximation, not temporal frame feedback.
    float3 tail1 = SampleLinear(safeUv - float2(0.0, texel.y * 1.35));
    float3 tail2 = SampleLinear(safeUv - float2(0.0, texel.y * 2.70));
    float3 tail3 = SampleLinear(safeUv - float2(0.0, texel.y * 4.05));
    float3 afterglow = tail1 * 0.55 + tail2 * 0.28 + tail3 * 0.14;
    colour += afterglow * persistenceStrength * Intensity * 0.22;

    // Multi-radius bright-pass approximation of phosphor bloom and glass halation.
    float3 bright = BrightPass(centre, 0.22);
    float3 bloom =
        bright * 0.28 +
        BrightPass(SampleLinear(safeUv + float2(texel.x * 2.0, 0.0)), 0.22) * 0.12 +
        BrightPass(SampleLinear(safeUv - float2(texel.x * 2.0, 0.0)), 0.22) * 0.12 +
        BrightPass(SampleLinear(safeUv + float2(0.0, texel.y * 2.0)), 0.22) * 0.12 +
        BrightPass(SampleLinear(safeUv - float2(0.0, texel.y * 2.0)), 0.22) * 0.12 +
        BrightPass(SampleLinear(safeUv + texel * 3.0), 0.22) * 0.06 +
        BrightPass(SampleLinear(safeUv - texel * 3.0), 0.22) * 0.06 +
        BrightPass(SampleLinear(safeUv + float2(texel.x * 3.0, -texel.y * 3.0)), 0.22) * 0.06 +
        BrightPass(SampleLinear(safeUv + float2(-texel.x * 3.0, texel.y * 3.0)), 0.22) * 0.06;

    // Wider halo radii separate phosphor bloom from a simple one-pixel blur.
    float3 broadHalo =
        BrightPass(SampleLinear(safeUv + float2(texel.x * 5.0, 0.0)), 0.18) * 0.055 +
        BrightPass(SampleLinear(safeUv - float2(texel.x * 5.0, 0.0)), 0.18) * 0.055 +
        BrightPass(SampleLinear(safeUv + float2(0.0, texel.y * 5.0)), 0.18) * 0.055 +
        BrightPass(SampleLinear(safeUv - float2(0.0, texel.y * 5.0)), 0.18) * 0.055 +
        BrightPass(SampleLinear(safeUv + float2(texel.x * 8.0, texel.y * 8.0)), 0.18) * 0.035 +
        BrightPass(SampleLinear(safeUv + float2(-texel.x * 8.0, texel.y * 8.0)), 0.18) * 0.035 +
        BrightPass(SampleLinear(safeUv + float2(texel.x * 8.0, -texel.y * 8.0)), 0.18) * 0.035 +
        BrightPass(SampleLinear(safeUv - texel * 8.0), 0.18) * 0.035;
    float3 totalBloom = bloom + broadHalo;
    colour += totalBloom * bloomStrength * Intensity;
    colour += totalBloom * halationStrength * Intensity * float3(1.0, 0.92, 0.82);

    // Slow tube brightness instability and a faint rolling refresh band.
    // The 11.3 Hz carrier avoids the near-static 29.97/60 Hz sampling beat.
    // It produces a subtle, perceptible modulation on a 60 Hz desktop.
    float mainsFlicker = sin(TimeSeconds * 6.2831853 * 11.3);
    float slowFlicker = sin(TimeSeconds * 6.2831853 * 2.1 + 1.7);
    float flicker = 1.0 + (mainsFlicker * 0.65 + slowFlicker * 0.35) *
                    flickerStrength * Intensity;
    float rollingPhase = frac(safeUv.y - TimeSeconds * 0.20);
    float rollingBar = exp(-pow((rollingPhase - 0.5) * 72.0, 2.0));
    float refreshBeam = exp(-pow((rollingPhase - 0.5) * 150.0, 2.0));

    // Analogue grain is extremely low amplitude; composite and arcade are noisier.
    float noise = (Hash12(floor(safeUv * float2(SurfaceWidth, SurfaceHeight)) +
                          floor(TimeSeconds * 24.0)) - 0.5) * 2.0;
    colour += noise * noiseStrength * Intensity;

    // Convex tube falloff; stronger at corners than at the centre.
    float vignette = saturate((radiusSquared - 0.10) * 0.78);
    colour *= 1.0 - vignette * vignetteStrength * Intensity;

    // Keep UI text legible: preserve a small amount of the original sharp signal.
    float3 originalLinear = pow(max(original.rgb, 0.0), 2.2);
    float effectBlend = Intensity * (1.0 - edgeStrength * 0.26);
    float3 result = lerp(originalLinear, colour, effectBlend);
    result = lerp(result, originalLinear, edgeStrength * 0.14);
    result = pow(max(result, 0.0), 1.0 / 2.2);
    result *= inside;

    return float4(saturate(result), original.a * inside);
}
