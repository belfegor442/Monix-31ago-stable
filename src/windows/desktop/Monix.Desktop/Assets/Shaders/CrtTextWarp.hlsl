sampler2D TextTexture : register(s0);

float WarpPixels : register(c0);
float ShearPixels : register(c1);
float ScreenOriginX : register(c2);
float ElementWidth : register(c3);
float SurfaceWidth : register(c4);
float ElementHeight : register(c5);

float4 main(float2 uv : TEXCOORD0) : COLOR
{
    // Use the glyph's actual horizontal position in the complete monitor,
    // not its position inside an individual label. Every TextBlock therefore
    // follows the same optical curve while panels and graphs remain untouched.
    float screenX = ScreenOriginX + uv.x * ElementWidth;
    float normalizedX = (screenX / max(SurfaceWidth, 1.0) - 0.5) * 2.0;

    // Bend the text baseline and introduce a tiny position-dependent shear
    // so the glyphs themselves follow the curved CRT face.
    float arcPixels = WarpPixels * (normalizedX * normalizedX - 0.25);
    float shearPixels = ShearPixels * normalizedX * ((uv.y - 0.5) * 2.0);

    float2 sourceUv;
    sourceUv.x = uv.x + shearPixels / max(ElementWidth, 1.0);
    sourceUv.y = uv.y - arcPixels / max(ElementHeight, 1.0);

    // Sample only the TextBlock's transparent glyph surface.
    return tex2D(TextTexture, saturate(sourceUv));
}
