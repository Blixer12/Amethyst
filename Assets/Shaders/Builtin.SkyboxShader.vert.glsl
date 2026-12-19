#version 460

layout(location = 0) in vec3 InPosition;
layout(location = 1) in vec3 InNormal;
layout(location = 2) in vec2 InTextureCoordinates;
layout(location = 3) in vec4 InColor;
layout(location = 4) in vec3 InTangent;
layout(location = 5) in float Padding;

layout(set = 0, binding = 0) uniform GlobalUniformObject {
    mat4 Projection;
	mat4 View;
} GlobalUBO;

layout(location = 0) out vec3 TextureCoordinates;

void main() {
	TextureCoordinates = InPosition;
	gl_Position = GlobalUBO.Projection * GlobalUBO.View * vec4(InPosition, 1.0);
} 