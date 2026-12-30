#version 460

layout(location = 0) in vec2 InPosition;
layout(location = 1) in vec2 InTextureCoordinates;

layout(set = 0, binding = 0) uniform GlobalUniformObject {
    mat4 Projection;
	mat4 View;
} GlobalUBO;

layout(push_constant) uniform PushConstants {

	// Only guaranteed a total of 128 bytes.
	mat4 Model; // 64 bytes
} PushConstant;

void main() {
	gl_Position = GlobalUBO.Projection * GlobalUBO.View * PushConstant.Model * vec4(InPosition, 0.0, 1.0);
}