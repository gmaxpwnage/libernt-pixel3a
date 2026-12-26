#version 450
layout(location = 0) flat in uint Color;
layout(location = 0) out uint Out;
void main() { Out = Color; }
