#version 460

layout(location = 0) out vec4 OutColor;

layout(set = 1, binding = 0) uniform LocalUniformObject {
    vec4 DiffuseColor;
} ObjectUBO;

const int SamplerDiffuse = 0;

layout(set = 1, binding = 1) uniform sampler2D Samplers[1];

layout(location = 1) in struct DataTransferObject {
    vec2 TextureCoordinates;
} DTO;

void main()
{
    OutColor = ObjectUBO.DiffuseColor * texture(Samplers[SamplerDiffuse], DTO.TextureCoordinates);
}