#version 460

layout(location = 0) in vec3 InPosition;
layout(location = 1) in vec3 InNormal;
layout(location = 2) in vec2 TextureCoordinates;

layout(set = 0, binding = 0) uniform GlobalUniformObject {
    mat4 Projection;
    mat4 View;
    vec4 AmbientColor;
} GlobalUBO;

layout(push_constant) uniform PushConstants
{   // Guaranteed 128
    mat4 Model; // 64 Bytes
} PushConstant;

// layout(location = 0) out int Mode;

layout(location = 1) out struct DataTransferObject {
    vec4 Ambient;
    vec2 TextureCoordinates;
    vec3 Normal;
} OutDTO;

void main()
{
    OutDTO.TextureCoordinates = TextureCoordinates;
    OutDTO.Normal = mat3(PushConstant.Model) * InNormal;
    OutDTO.Ambient = GlobalUBO.AmbientColor;
    gl_Position = GlobalUBO.Projection * GlobalUBO.View * PushConstant.Model * vec4(InPosition, 1.0);
}