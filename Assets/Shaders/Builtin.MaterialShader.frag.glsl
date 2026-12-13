#version 460

layout(location = 0) out vec4 OutColor;

layout(set = 1, binding = 0) uniform LocalUniformObject {
    vec4 DiffuseColor;
    float Shininess;
} ObjectUBO;

struct DirectionalLight {
    vec3 Direction;
    vec4 Color;
};

struct PointLight {
    vec3 Position;
    // Alpha is used as Intensity
    vec4 Color;
    // Usually 1, make sure denominator never gets smaller than 1
    float Constant;
    // Reduces light intensity linearly
    float Linear;
    // Makes the light fall off slower at longer distances.
    float Quadratic;
};

// TODO: Feed from CPU
DirectionalLight MainLight = {
    vec3(-0.57735, -0.57735, 0.57735),
    // vec4(0.6, 0.6, 0.6, 1.0)
    vec4(0.4, 0.4, 0.2, 1.0)
};

// TODO: feed in from cpu
PointLight PointLight0 = {
    vec3(-5.5, 0.0, -5.5),
    vec4(0.0, 1.0, 0.0, 1.0),
    1.0, // Constant
    0.35, // Linear
    0.44  // Quadratic
};

// TODO: feed in from cpu
PointLight PointLight1 = {
    vec3(5.5, 0.0, -5.5),
    vec4(1.0, 0.0, 0.0, 1.0),
    1.0, // Constant
    0.35, // Linear
    0.44  // Quadratic
};

const int SamplerDiffuse = 0;
const int SamplerSpecular = 1;
const int SamplerNormal = 2;

layout(set = 1, binding = 1) uniform sampler2D Samplers[3];

layout(location = 0) flat in int RenderMode;

layout(location = 1) in struct DataTransferObject {
    vec4 Ambient;
    vec2 TextureCoordinates;
    vec3 Normal;
    vec3 ViewPosition;
    vec3 FragmentPosition;
    vec4 Color;
    vec4 Tangent;
} DTO;

mat3 TBN;

vec4 CalculateDirectionalLight(DirectionalLight Light, vec3 Normal, vec3 ViewDirection);
vec4 CalculatePointLight(PointLight Light, vec3 Normal, vec3 FragmentPosition, vec3 ViewDirection);

void main()
{
    vec3 Normal = DTO.Normal;
    vec3 Tangent = DTO.Tangent.xyz;
    Tangent = normalize(Tangent - dot(Tangent, Normal) * Normal);
    vec3 Bitangent = cross(DTO.Normal, DTO.Tangent.xyz) * DTO.Tangent.w;
    TBN = mat3(Tangent, Bitangent, Normal);

    // Update the normal to use a sample from the normal map.
    vec3 LocalNormal = 2.0 * texture(Samplers[SamplerNormal], DTO.TextureCoordinates).rgb - 1.0;
    Normal = normalize(TBN * LocalNormal);
    

    if (RenderMode == 0 || RenderMode == 1) {
        vec3 ViewDirection = normalize(DTO.ViewPosition - DTO.FragmentPosition);

        vec4 Result = CalculateDirectionalLight(MainLight, Normal, ViewDirection);
        Result += CalculatePointLight(PointLight0, Normal, DTO.FragmentPosition, ViewDirection);
        Result += CalculatePointLight(PointLight1, Normal, DTO.FragmentPosition, ViewDirection);
        Result.a = (RenderMode == 0) ? Result.a : 1.0;
        OutColor = Result;
    } else if (RenderMode == 2) {
        OutColor = vec4(abs(Normal), 1.0);
    }
}

vec4 CalculateDirectionalLight(DirectionalLight Light, vec3 Normal, vec3 ViewDirection)
{
    float DiffuseFactor = max(dot(Normal, -Light.Direction), 0.0);

    vec3 HalfDirection = normalize(ViewDirection - Light.Direction);
    float SpecularFactor = pow(max(dot(HalfDirection, Normal), 0.0), max(ObjectUBO.Shininess, 1.0));

    vec3 LightRGB = Light.Color.rgb * Light.Color.a;

    vec4 TextureSampler = texture(Samplers[SamplerDiffuse], DTO.TextureCoordinates);
    vec3 Ambient = DTO.Ambient.rgb * ObjectUBO.DiffuseColor.rgb;
    vec3 Diffuse = LightRGB * DiffuseFactor;
    vec3 Specular = LightRGB * SpecularFactor;

    if (RenderMode == 0) {
        Diffuse *= TextureSampler.rgb;
        Ambient *= TextureSampler.rgb;
        Specular *= texture(Samplers[SamplerSpecular], DTO.TextureCoordinates).rgb;
    }

    float Alpha = (RenderMode == 0) ? TextureSampler.a : 1.0;
    return vec4(Ambient + Diffuse + Specular, Alpha);
}

vec4 CalculatePointLight(PointLight Light, vec3 Normal, vec3 FragmentPosition, vec3 ViewDirection)
{
    vec3 LightPosition = Light.Position - FragmentPosition;
    float Distance = length(LightPosition);
    vec3 LightDirection = (Distance > 0.0) ? (LightPosition / Distance) : vec3(0.0, 0.0, 1.0);

    float DiffuseFactor = max(dot(Normal, LightDirection), 0.0);

    vec3 ReflectDirection = reflect(-LightDirection, Normal);
    float SpecularFactor = pow(max(dot(ViewDirection, ReflectDirection), 0.0), max(ObjectUBO.Shininess, 1.0));

    float Denom = max(Light.Constant + Light.Linear * Distance + Light.Quadratic * Distance * Distance, 0.0001);
    float Attenuation = 1.0 / Denom;

    vec3 LightRGB = Light.Color.rgb * Light.Color.a * Attenuation;
    vec3 Diffuse = LightRGB * DiffuseFactor;
    vec3 Specular = LightRGB * SpecularFactor;

    if (RenderMode == 0) {
        vec4 DiffuseSampler = texture(Samplers[SamplerDiffuse], DTO.TextureCoordinates);
        Diffuse *= DiffuseSampler.rgb;
        Specular *= texture(Samplers[SamplerSpecular], DTO.TextureCoordinates).rgb;
    }

    return vec4(Diffuse + Specular, 0.0);
}