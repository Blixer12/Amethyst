#version 460

layout(location = 0) out vec4 OutColor;

layout(set = 1, binding = 0) uniform LocalUniformObject {
    vec4 IDColor;
} ObjectUBO;

void main() {
    OutColor =  vec4(ObjectUBO.IDColor.rgb, 1.0);
}