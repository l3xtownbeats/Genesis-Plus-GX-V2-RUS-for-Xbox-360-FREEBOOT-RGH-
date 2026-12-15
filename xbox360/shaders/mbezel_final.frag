#version 450
layout(set = 0, binding = 0) uniform sampler2D preTex;

layout(push_constant) uniform Final {
    vec2  preSize;
    vec2  outSize;
    float glow;
    float mask;
    float reflect;
    float vignette;
    float gamma;
} P;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 fragColor;

const float PI = 3.14159265;

vec3 decodeGamma(vec3 c)
{
    return pow(max(c, vec3(0.0)), vec3(P.gamma));
}

vec3 encodeGamma(vec3 c)
{
    return pow(max(c, vec3(0.0)), vec3(1.0 / P.gamma));
}

vec3 screenReflection(vec2 uv)
{
    if (uv.y > 0.82) {
        vec2 ruv = vec2(uv.x, 1.64 - uv.y);
        vec3 reflected = decodeGamma(texture(preTex, ruv).rgb);
        float fade = 1.0 - smoothstep(0.82, 1.0, uv.y);
        return reflected * fade * P.reflect;
    }
    return vec3(0.0);
}

void main()
{
    vec2 uv = vUV;
    vec2 border = smoothstep(vec2(0.012), vec2(0.024), uv) *
                  (vec2(1.0) - smoothstep(vec2(0.976), vec2(0.988), uv));
    float frame = border.x * border.y;
    if (frame < 0.5) {
        fragColor = vec4(0.02, 0.02, 0.03, 1.0);
        return;
    }

    vec3 c = decodeGamma(texture(preTex, uv).rgb);
    vec2 px = 2.2 / P.preSize;
    vec3 g = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        float a = float(i) * PI / 4.0;
        g += decodeGamma(texture(preTex, uv + vec2(cos(a), sin(a)) * px).rgb);
    }
    g /= 8.0;
    c += max(g - 0.55, vec3(0.0)) * P.glow * 1.6;

    float fx = fract(uv.x * P.outSize.x / 3.0);
    vec3 m = vec3(
        exp(-pow((fx - 0.20) * 4.0, 2.0)),
        exp(-pow((fx - 0.50) * 4.0, 2.0)),
        exp(-pow((fx - 0.80) * 4.0, 2.0)));
    c *= mix(vec3(1.0), m * 1.22, P.mask);

    c += screenReflection(uv);
    float vig = 1.0 - smoothstep(0.35, 0.90, length(uv - 0.5));
    c *= mix(1.0, 0.82 + 0.18 * vig, P.vignette);

    fragColor = vec4(encodeGamma(c * 1.12) * frame, 1.0);
}
