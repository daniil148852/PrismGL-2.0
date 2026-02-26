#version 300 es
precision mediump float;

uniform sampler2D u_tex;
uniform vec2      u_inv_size;
uniform float     u_sharpness;

in  vec2 v_uv;
out vec4 frag_color;

void main() {
    vec4 c = texture(u_tex, v_uv);
    vec4 n = texture(u_tex, v_uv + vec2(0.0,           u_inv_size.y));
    vec4 s = texture(u_tex, v_uv + vec2(0.0,          -u_inv_size.y));
    vec4 e = texture(u_tex, v_uv + vec2( u_inv_size.x,  0.0));
    vec4 w = texture(u_tex, v_uv + vec2(-u_inv_size.x,  0.0));

    float mn  = min(min(min(min(n.r, s.r), e.r), w.r), c.r);
    float mx  = max(max(max(max(n.r, s.r), e.r), w.r), c.r);
    float rcp = mx > 0.0 ? (1.0 / mx) : 0.0;
    float amp = clamp(min(mn, 1.0 - mx) * rcp, 0.0, 1.0);

    amp = inversesqrt(amp + 1e-5) * (-0.125 * u_sharpness);

    float w_sum = 4.0 * amp + 1.0;
    frag_color  = (amp * (n + s + e + w) + c) / w_sum;
}
