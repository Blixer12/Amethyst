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

// TODO: Feed from CPU
DirectionalLight MainLight = {
    vec3(-0.57735, -0.57735, 0.57735),
    vec4(0.8, 0.8, 0.8, 1.0)
};

const int SamplerDiffuse = 0;
const int SamplerSpecular = 1;
const int SamplerNormal = 2;

layout(set = 1, binding = 1) uniform sampler2D Samplers[3];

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

void main()
{
    vec3 Normal = DTO.Normal;
    vec3 Tangent = DTO.Tangent.xyz;
    Tangent = (Tangent - dot(Tangent, Normal) * Normal);
    vec3 Bitangent = cross(DTO.Normal, DTO.Tangent.xyz) * DTO.Tangent.w;
    TBN = mat3(Tangent, Bitangent, Normal);

    // Update the normal to use a sample from the normal map.
    vec3 LocalNormal = 2.0 * texture(Samplers[SamplerNormal], DTO.TextureCoordinates).rgb - 1.0;
    Normal = normalize(TBN * LocalNormal);

    vec3 ViewDirection = normalize(DTO.ViewPosition - DTO.FragmentPosition);
    OutColor = CalculateDirectionalLight(MainLight, Normal, ViewDirection); // texture(Samplers[SamplerDiffuse], DTO.TextureCoordinates);
}

vec4 CalculateDirectionalLight(DirectionalLight Light, vec3 Normal, vec3 ViewDirection) {
    float DiffuseFactor = max(dot(Normal, -Light.Direction), 0.0);

    vec3 HalfDirection = normalize(ViewDirection - Light.Direction);
    float SpecularFactor = pow(max(dot(HalfDirection, Normal), 0.0), ObjectUBO.Shininess);

    vec4 TextureSampler = texture(Samplers[SamplerDiffuse], DTO.TextureCoordinates);
    vec4 Ambient = vec4(vec3(DTO.Ambient * ObjectUBO.DiffuseColor), TextureSampler.a);
    vec4 Diffuse = vec4(vec3(Light.Color * DiffuseFactor), TextureSampler.a);
    vec4 Specular = vec4(vec3(Light.Color * SpecularFactor), TextureSampler.a);
    
    Diffuse *= TextureSampler;
    Ambient *= TextureSampler;
    Specular *= vec4(texture(Samplers[SamplerSpecular], DTO.TextureCoordinates).rgb, Diffuse.a);

    return (Ambient + Diffuse + Specular);
}