#version 300 es

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in mat4 a_model;
layout(location = 6) in vec4 a_tint;
layout(location = 7) in int  a_tex_idx;

uniform mat4 u_view_proj;

out vec2      v_uv;
out vec4      v_tint;
flat out int  v_tex_idx;

void main() {
    gl_Position = u_view_proj * a_model * vec4(a_pos, 1.0);
    v_uv      = a_uv;
    v_tint    = a_tint;
    v_tex_idx = a_tex_idx;
}
