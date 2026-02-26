#version 300 es
precision mediump float;

in vec2      v_uv;
in vec4      v_tint;
flat in int  v_tex_idx;

uniform sampler2D u_samplers[8];

out vec4 frag_color;

void main() {
    vec4 tex_color = texture(u_samplers[v_tex_idx], v_uv);
    frag_color     = tex_color * v_tint;
}
