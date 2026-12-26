#version 450
#extension GL_ARB_shader_draw_parameters : require
layout(location = 0) in vec2 Position;
layout(push_constant) uniform Constants { vec4 Unused; vec2 Scale; uint Color; };
layout(location = 0) flat out uint Out;
void main() { gl_Position = vec4(Position * Scale - 1.0, 0.0, 1.0); Out = Color + gl_BaseInstanceARB * 256; }
