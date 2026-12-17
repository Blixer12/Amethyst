#version 450

layout(location = 0) in vec3 TextureCoordinates;

layout(location = 0) out vec4 OutColor;

// Samplers
const int SamplerDiffuse = 0;
layout(set = 1, binding = 0) uniform samplerCube Samplers[1];

void main() {
    OutColor = texture(Samplers[SamplerDiffuse], TextureCoordinates);
} 