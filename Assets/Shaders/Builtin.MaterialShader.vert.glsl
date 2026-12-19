#version 460

layout(location = 0) in vec3 InPosition;
layout(location = 1) in vec3 InNormal;
layout(location = 2) in vec2 TextureCoordinates;
layout(location = 3) in vec4 InColor;
layout(location = 4) in vec3 InTangent;
layout(location = 5) in float Padding;

layout(set = 0, binding = 0) uniform GlobalUniformObject {
    mat4 Projection;
    mat4 View;
    vec4 AmbientColor;
    vec3 ViewPosition;
    int RenderMode;
} GlobalUBO;

layout(push_constant) uniform PushConstants
{   // Guaranteed 128
    mat4 Model; // 64 Bytes
} PushConstant;

layout(location = 0) out int OutRenderMode;

layout(location = 1) out struct DataTransferObject {
    vec4 Ambient;
    vec2 TextureCoordinates;
    vec3 Normal;
    vec3 ViewPosition;
    vec3 FragmentPosition;
    vec4 Color;
    vec3 Tangent;
} OutDTO;

void main()
{
    OutDTO.TextureCoordinates = TextureCoordinates;
    OutDTO.Color = InColor;
    OutDTO.FragmentPosition = vec3(PushConstant.Model * vec4(InPosition, 1.0));
    
    mat3 M3Model = mat3(PushConstant.Model);
    OutDTO.Normal = normalize(M3Model * InNormal);
    OutDTO.Tangent = normalize(M3Model * InTangent);
    OutDTO.Ambient = GlobalUBO.AmbientColor;
    OutDTO.ViewPosition = GlobalUBO.ViewPosition;
    gl_Position = GlobalUBO.Projection * GlobalUBO.View * PushConstant.Model * vec4(InPosition, 1.0);

    OutRenderMode = GlobalUBO.RenderMode;
}