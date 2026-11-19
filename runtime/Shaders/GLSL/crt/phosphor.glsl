/*
    MONIX CRT Phosphor Mask Shader
    Based on CRT-Royale's aperture grille / slot mask model
    License: GPL-2.0 (based on crt-royale by TroggleMonkey)
    Reference: https://github.com/libretro/slang-shaders
*/

#pragma parameter phosphor_mask_type "Mask Type (0=Grille 1=Slot 2=Shadow)" 0.0 0.0 2.0 1.0
#pragma parameter phosphor_strength "Phosphor Strength" 0.18 0.0 1.0 0.02
#pragma parameter phosphor_triad_size "Triad Size" 3.0 1.0 8.0 1.0

#if defined(VERTEX)

#if __VERSION__ >= 130
#define COMPAT_VARYING out
#define COMPAT_ATTRIBUTE in
#define COMPAT_TEXTURE texture
#else
#define COMPAT_VARYING varying
#define COMPAT_ATTRIBUTE attribute
#define COMPAT_TEXTURE texture2D
#endif

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
#define COMPAT_PRECISION highp
#else
#define COMPAT_PRECISION mediump
#endif
#else
#define COMPAT_PRECISION
#endif

COMPAT_ATTRIBUTE vec4 VertexCoord;
COMPAT_ATTRIBUTE vec4 COLOR;
COMPAT_ATTRIBUTE vec4 TexCoord;
COMPAT_VARYING vec4 TEX0;

uniform mat4 MVPMatrix;
uniform COMPAT_PRECISION int FrameDirection;
uniform COMPAT_PRECISION int FrameCount;
uniform COMPAT_PRECISION vec2 OutputSize;
uniform COMPAT_PRECISION vec2 TextureSize;
uniform COMPAT_PRECISION vec2 InputSize;

#define vTexCoord TEX0.xy

#ifdef PARAMETER_UNIFORM
uniform COMPAT_PRECISION float phosphor_mask_type;
uniform COMPAT_PRECISION float phosphor_strength;
uniform COMPAT_PRECISION float phosphor_triad_size;
#else
#define phosphor_mask_type 0.0
#define phosphor_strength 0.18
#define phosphor_triad_size 3.0
#endif

void main()
{
    gl_Position = MVPMatrix * VertexCoord;
    TEX0.xy = TexCoord.xy;
}

#elif defined(FRAGMENT)

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#ifdef GL_FRAGMENT_PRECISION_HIGH
#define COMPAT_PRECISION highp
#else
#define COMPAT_PRECISION mediump
#endif
#else
#define COMPAT_PRECISION
#endif

#if __VERSION__ >= 130
#define COMPAT_VARYING in
#define COMPAT_TEXTURE texture
out COMPAT_PRECISION vec4 FragColor;
#else
#define COMPAT_VARYING varying
#define COMPAT_TEXTURE texture2D
#endif

COMPAT_VARYING vec4 TEX0;
#define vTexCoord TEX0.xy

uniform COMPAT_PRECISION int FrameDirection;
uniform COMPAT_PRECISION int FrameCount;
uniform COMPAT_PRECISION vec2 OutputSize;
uniform COMPAT_PRECISION vec2 TextureSize;
uniform COMPAT_PRECISION vec2 InputSize;
uniform sampler2D Texture;

#define SourceSize vec4(TextureSize, 1.0 / TextureSize)

#ifdef PARAMETER_UNIFORM
uniform COMPAT_PRECISION float phosphor_mask_type;
uniform COMPAT_PRECISION float phosphor_strength;
uniform COMPAT_PRECISION float phosphor_triad_size;
#else
#define phosphor_mask_type 0.0
#define phosphor_strength 0.18
#define phosphor_triad_size 3.0
#endif

float apertureGrille(vec2 coord, float triadWidth) {
    float phase = mod(coord.x * triadWidth, 3.0);
    return phase < 1.0 ? 0.82 : phase < 2.0 ? 1.0 : 0.88;
}

float slotMask(vec2 coord, float triadWidth) {
    float row = floor(coord.y * OutputSize.y / 2.0);
    float phase = mod(coord.x * triadWidth + mod(row, 2.0) * 1.5, 3.0);
    return phase < 1.0 ? 0.84 : phase < 2.0 ? 1.0 : 0.88;
}

float shadowMask(vec2 coord, float triadWidth) {
    vec2 cell = vec2(coord.x * triadWidth, coord.y * OutputSize.y / 2.0);
    vec2 phase = mod(cell, vec2(3.0, 1.0)) - vec2(1.5, 0.5);
    float dotShape = 1.0 - smoothstep(0.45, 1.15, length(phase));
    return mix(0.78, 1.0, dotShape);
}

void main()
{
    vec4 color = COMPAT_TEXTURE(Texture, vTexCoord);

    float triadWidth = OutputSize.x / phosphor_triad_size;
    float mask = 1.0;

    if (phosphor_mask_type < 0.5) {
        mask = apertureGrille(vTexCoord, triadWidth);
    } else if (phosphor_mask_type < 1.5) {
        mask = slotMask(vTexCoord, triadWidth);
    } else {
        mask = shadowMask(vTexCoord, triadWidth);
    }

    float phosphor = mix(1.0, mask, phosphor_strength);
    FragColor = vec4(color.rgb * phosphor, color.a);
}

#endif
