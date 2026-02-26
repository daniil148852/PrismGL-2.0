#version 300 es
precision mediump float;

uniform sampler2D u_tex;

in  vec2 v_uv;
out vec4 frag_color;

void main() {
    frag_color = texture(u_tex, v_uv);
}
