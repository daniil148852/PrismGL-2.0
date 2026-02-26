#version 300 es
precision mediump float;

uniform sampler2D u_tex;
uniform vec4      u_const0;

in  vec2 v_uv;
out vec4 frag_color;

vec4 bilinear_tap(sampler2D s, vec2 uv) {
    return texture(s, uv);
}

void main() {
    vec2 src_size = u_const0.xy;
    vec2 texel    = v_uv * src_size;
    vec2 f        = fract(texel);
    vec2 base     = (texel - f) / src_size;

    float one_x = 1.0 / src_size.x;
    float one_y = 1.0 / src_size.y;

    vec4 c00 = bilinear_tap(u_tex, base + vec2(0.0,  0.0));
    vec4 c10 = bilinear_tap(u_tex, base + vec2(one_x, 0.0));
    vec4 c01 = bilinear_tap(u_tex, base + vec2(0.0,  one_y));
    vec4 c11 = bilinear_tap(u_tex, base + vec2(one_x, one_y));

    vec4 row0 = mix(c00, c10, f.x);
    vec4 row1 = mix(c01, c11, f.x);
    frag_color = mix(row0, row1, f.y);
}
