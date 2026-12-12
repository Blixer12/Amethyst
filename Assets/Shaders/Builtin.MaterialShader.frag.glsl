#version 460

layout(location = 0) out vec4 OutColor;

layout(set = 1, binding = 0) uniform LocalUniformObject {
    vec4 DiffuseColor;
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

layout(set = 1, binding = 1) uniform sampler2D DiffuseSampler;

layout(location = 1) in struct DataTransferObject {
    vec4 Ambient;
    vec2 TextureCoordinates;
    vec3 Normal;
} DTO;

vec4 CalculateDirectionalLight(DirectionalLight Light, vec3 Normal);

void main()
{
    OutColor = CalculateDirectionalLight(MainLight, DTO.Normal);
}

vec4 CalculateDirectionalLight(DirectionalLight Light, vec3 Normal) {
    float DiffuseFactor = max(dot(Normal, -Light.Direction), 0.0);

    vec4 TextureSampler = texture(DiffuseSampler, DTO.TextureCoordinates);
    vec4 Ambient = vec4(vec3(DTO.Ambient * ObjectUBO.DiffuseColor), TextureSampler.a);
    vec4 Diffuse = vec4(vec3(Light.Color * DiffuseFactor), TextureSampler.a);
    
    Diffuse *= TextureSampler;
    Ambient *= TextureSampler;

    return (Ambient + Diffuse);
}