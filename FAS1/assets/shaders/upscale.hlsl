// FAS1 v1.0 spatial reconstruction shader.
// The Quality path uses a compact Lanczos-2 reconstruction filter.
// The Performance path uses hardware bilinear filtering.
// This is an external spatial upscaler; it does not have game motion vectors or depth.

Texture2D<float4> SourceTexture : register(t0);
SamplerState LinearClamp : register(s0);

cbuffer UpscaleConstants : register(b0)
{
    float4 CropRect;       // x, y, width, height in desktop pixels
    float2 DesktopSize;    // captured desktop texture dimensions
    float Sharpness;       // 0..1
    uint FilterMode;       // 0 = Performance, 1 = Quality
};

struct VSOutput
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

VSOutput VSMain(uint vertexId : SV_VertexID)
{
    VSOutput output;
    // Full-screen triangle; viewport performs aspect-ratio fitting.
    const float2 positions[3] = {
        float2(-1.0,  1.0),
        float2( 3.0,  1.0),
        float2(-1.0, -3.0)
    };
    const float2 uvs[3] = {
        float2(0.0, 0.0),
        float2(2.0, 0.0),
        float2(0.0, 2.0)
    };
    output.position = float4(positions[vertexId], 0.0, 1.0);
    output.uv = uvs[vertexId];
    return output;
}

float Sinc(float x)
{
    if (abs(x) < 0.0001)
        return 1.0;
    const float pix = 3.14159265358979323846 * x;
    return sin(pix) / pix;
}

float Lanczos2(float x)
{
    x = abs(x);
    return x < 2.0 ? Sinc(x) * Sinc(x * 0.5) : 0.0;
}

float4 SampleAtDesktopPixel(float2 pixel)
{
    const float2 minPixel = CropRect.xy;
    const float2 maxPixel = CropRect.xy + CropRect.zw - 1.0;
    pixel = clamp(pixel, minPixel, maxPixel);
    const float2 uv = (pixel + 0.5) / DesktopSize;
    return SourceTexture.SampleLevel(LinearClamp, uv, 0.0);
}

float Luma(float3 color)
{
    return dot(color, float3(0.2126, 0.7152, 0.0722));
}

float4 PSMain(VSOutput input) : SV_Target
{
    const float2 sourcePosition = CropRect.xy + input.uv * CropRect.zw - 0.5;
    float4 reconstructed = 0.0;

    if (FilterMode == 1)
    {
        // Separable 4x4 Lanczos-2 sampling. Samples are clamped to the selected game window.
        const float2 basePixel = floor(sourcePosition);
        const float2 fraction = sourcePosition - basePixel;
        float totalWeight = 0.0;
        [unroll]
        for (int y = -1; y <= 2; ++y)
        {
            [unroll]
            for (int x = -1; x <= 2; ++x)
            {
                const float weight = Lanczos2((float)x - fraction.x) * Lanczos2((float)y - fraction.y);
                reconstructed += SampleAtDesktopPixel(basePixel + float2((float)x, (float)y)) * weight;
                totalWeight += weight;
            }
        }
        reconstructed /= max(totalWeight, 0.0001);
    }
    else
    {
        reconstructed = SampleAtDesktopPixel(sourcePosition);
    }

    // Edge-aware mild sharpening: reduce sharpening around strong local transitions
    // to avoid halos. It does not synthesize missing source detail.
    const float2 texel = float2(1.0, 1.0);
    const float4 leftSample  = SampleAtDesktopPixel(sourcePosition + float2(-texel.x, 0.0));
    const float4 rightSample = SampleAtDesktopPixel(sourcePosition + float2( texel.x, 0.0));
    const float4 upSample    = SampleAtDesktopPixel(sourcePosition + float2(0.0, -texel.y));
    const float4 downSample  = SampleAtDesktopPixel(sourcePosition + float2(0.0,  texel.y));
    const float4 crossBlur = (leftSample + rightSample + upSample + downSample) * 0.25;

    const float edge = max(
        max(abs(Luma(leftSample.rgb) - Luma(reconstructed.rgb)), abs(Luma(rightSample.rgb) - Luma(reconstructed.rgb))),
        max(abs(Luma(upSample.rgb) - Luma(reconstructed.rgb)), abs(Luma(downSample.rgb) - Luma(reconstructed.rgb)))
    );
    const float edgeProtection = 1.0 - saturate(edge * 2.2);
    const float profileScale = FilterMode == 1 ? 0.72 : 0.48;
    const float adaptiveSharpness = saturate(Sharpness) * profileScale * edgeProtection;
    reconstructed.rgb += (reconstructed.rgb - crossBlur.rgb) * adaptiveSharpness;

    return float4(saturate(reconstructed.rgb), 1.0);
}
