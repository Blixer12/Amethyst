#version 460

layout(location = 0) in vec3 InPosition;
layout(location = 1) in vec3 InNormal;
layout(location = 2) in vec2 TextureCoordinates;

layout(set = 0, binding = 0) uniform GlobalUniformObject {
    mat4 Projection;
    mat4 View;
    vec4 AmbientColor;
    vec3 ViewPosition;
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
    vec3 ViewPosition;
    vec3 FragmentPosition;
} OutDTO;

void main()
{
    OutDTO.TextureCoordinates = TextureCoordinates;
    OutDTO.FragmentPosition = (PushConstant.Model * vec4(InPosition, 1.0)).xyz;
    OutDTO.Normal = mat3(PushConstant.Model) * InNormal;
    OutDTO.Ambient = GlobalUBO.AmbientColor;
    OutDTO.ViewPosition = GlobalUBO.ViewPosition;
    gl_Position = GlobalUBO.Projection * GlobalUBO.View * PushConstant.Model * vec4(InPosition, 1.0);
}