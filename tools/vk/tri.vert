#version 450
layout(push_constant) uniform Push { float Angle, Aspect; };
layout(location = 0) out vec3 Color;
void main()
{
    const vec2 Corner[3] = vec2[](vec2(0.0, -0.8), vec2(0.8, 0.8), vec2(-0.8, 0.8));
    const vec3 Colors[3] = vec3[](vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1));
    vec2 p = Corner[gl_VertexIndex];
    float s = sin(Angle), c = cos(Angle);
    gl_Position = vec4((p.x * c - p.y * s) * Aspect, p.x * s + p.y * c, 0.5, 1.0);
    Color = Colors[gl_VertexIndex];
}
