//---------------------------------------------------------------------------
// Vehicle - opaque, Lambert diffuse + Phong specular with normal mapping.
//
// The shading below mirrors Renderer::PixelShading on the software side and the
// constants mirror dae::Shading in DataTypes.h. Both techniques must produce the
// same image, so any change here needs the same change there.
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
// Global variables
//---------------------------------------------------------------------------
float4x4 gWorldViewProj  : WorldViewProjection;
float4x4 gWorldMatrix    : World;
float4x4 gViewInverse    : ViewInverse;

Texture2D gDiffuseMap  : DiffuseMap;
Texture2D gNormalMap   : NormalMap;
Texture2D gSpecularMap : SpecularMap;
Texture2D gGlossMap    : GlossMap;

static const float3 gLightDirection = float3(0.577f, -0.577f, 0.577f);
static const float3 gLightColor = float3(1.f, 1.f, 1.f);
static const float3 gAmbient = float3(0.03f, 0.03f, 0.03f);
static const float gDiffuseReflectance = 7.f;
static const float gShininess = 25.f;
static const float gPI = 3.14159265358979323846f;

//---------------------------------------------------------------------------
// States
//---------------------------------------------------------------------------
// The rasterizer state is not declared here on purpose: the cull mode is switched at
// runtime (F9) and is bound from C++ via RSSetState, shared with the software path.
BlendState gBlendState
{
    BlendEnable[0] = false;
    RenderTargetWriteMask[0] = 0x0F;
};

DepthStencilState gDepthStencilState
{
    DepthEnable = true;
    DepthWriteMask = all;
    DepthFunc = less;
    StencilEnable = false;
};

SamplerState gPointSampler
{
    Filter = MIN_MAG_MIP_POINT;
    AddressU = Wrap;
    AddressV = Wrap;
};

SamplerState gLinearSampler
{
    Filter = MIN_MAG_MIP_LINEAR;
    AddressU = Wrap;
    AddressV = Wrap;
};

SamplerState gAnisotropicSampler
{
    Filter = ANISOTROPIC;
    MaxAnisotropy = 16;
    AddressU = Wrap;
    AddressV = Wrap;
};

//---------------------------------------------------------------------------
// Input/Output structs
//---------------------------------------------------------------------------
struct VS_INPUT
{
    float3 Position : POSITION;
    float2 UV       : TEXCOORD;
    float3 Normal   : NORMAL;
    float3 Tangent  : TANGENT;
};

struct VS_OUTPUT
{
    float4 Position      : SV_POSITION;
    float4 WorldPosition : WORLDPOSITION;
    float2 UV            : TEXCOORD;
    float3 Normal        : NORMAL;
    float3 Tangent       : TANGENT;
};

//---------------------------------------------------------------------------
// Vertex Shader
//---------------------------------------------------------------------------
VS_OUTPUT VS(VS_INPUT input)
{
    VS_OUTPUT output = (VS_OUTPUT)0;

    output.Position = mul(float4(input.Position, 1.f), gWorldViewProj);
    output.WorldPosition = mul(float4(input.Position, 1.f), gWorldMatrix);
    output.UV = input.UV;
    output.Normal = normalize(mul(input.Normal, (float3x3)gWorldMatrix));
    output.Tangent = normalize(mul(input.Tangent, (float3x3)gWorldMatrix));

    return output;
}

//---------------------------------------------------------------------------
// Shading
//---------------------------------------------------------------------------
float3 Shade(VS_OUTPUT input, SamplerState samplerState)
{
    // View direction points from the camera towards the surface, the same convention
    // the software rasterizer uses. Both it and gLightDirection point "into" the
    // surface, which is what the Phong reflection below expects.
    const float3 viewDirection = normalize(input.WorldPosition.xyz - gViewInverse[3].xyz);

    // Tangent space normal mapping
    const float3 binormal = cross(input.Normal, input.Tangent);
    const float3x3 tangentSpaceAxis = float3x3(input.Tangent, binormal, input.Normal);

    const float3 sampledNormal = 2.f * gNormalMap.Sample(samplerState, input.UV).rgb - 1.f;
    const float3 normal = normalize(mul(normalize(sampledNormal), tangentSpaceAxis));

    const float observedArea = dot(normal, -gLightDirection);
    if (observedArea <= 0.f)
        return float3(0.f, 0.f, 0.f);

    // Lambert diffuse BRDF
    const float3 diffuse = gDiffuseMap.Sample(samplerState, input.UV).rgb * gDiffuseReflectance / gPI;

    // Phong specular BRDF
    const float3 reflected = 2.f * dot(normal, gLightDirection) * normal - gLightDirection;
    const float cosAlpha = max(0.f, dot(reflected, viewDirection));
    const float exponent = gGlossMap.Sample(samplerState, input.UV).r * gShininess;
    const float3 specular = gSpecularMap.Sample(samplerState, input.UV).rgb * pow(cosAlpha, exponent);

    return (gLightColor * diffuse + gAmbient + specular) * observedArea;
}

//---------------------------------------------------------------------------
// Pixel Shaders
//---------------------------------------------------------------------------
float4 PS_Point(VS_OUTPUT input) : SV_TARGET
{
    return float4(Shade(input, gPointSampler), 1.f);
}

float4 PS_Linear(VS_OUTPUT input) : SV_TARGET
{
    return float4(Shade(input, gLinearSampler), 1.f);
}

float4 PS_Anisotropic(VS_OUTPUT input) : SV_TARGET
{
    return float4(Shade(input, gAnisotropicSampler), 1.f);
}

//---------------------------------------------------------------------------
// Techniques - one per texture sampling state (F4)
//---------------------------------------------------------------------------
technique11 PointTechnique
{
    pass P0
    {
        SetBlendState(gBlendState, float4(0.f, 0.f, 0.f, 0.f), 0xFFFFFFFF);
        SetDepthStencilState(gDepthStencilState, 0);
        SetVertexShader(CompileShader(vs_5_0, VS()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_Point()));
    }
}

technique11 LinearTechnique
{
    pass P0
    {
        SetBlendState(gBlendState, float4(0.f, 0.f, 0.f, 0.f), 0xFFFFFFFF);
        SetDepthStencilState(gDepthStencilState, 0);
        SetVertexShader(CompileShader(vs_5_0, VS()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_Linear()));
    }
}

technique11 AnisotropicTechnique
{
    pass P0
    {
        SetBlendState(gBlendState, float4(0.f, 0.f, 0.f, 0.f), 0xFFFFFFFF);
        SetDepthStencilState(gDepthStencilState, 0);
        SetVertexShader(CompileShader(vs_5_0, VS()));
        SetGeometryShader(NULL);
        SetPixelShader(CompileShader(ps_5_0, PS_Anisotropic()));
    }
}
