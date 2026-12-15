#version 450
layout(set = 0, binding = 0) uniform sampler2D emuTex;

layout(push_constant) uniform Params {
    vec2  texSize;
    vec2  outSize;
    float curvature;
    float scanline;
    float mask;
    float bloom;
    float gamma;
    float brightBoost;
} P;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

vec2 crtCurve(vec2 uv)
{
    uv = uv * 2.0 - 1.0;
    vec2 offset = abs(uv.yx) / vec2(6.0, 4.5) * P.curvature;
    uv += uv * offset * offset;
    return uv * 0.5 + 0.5;
}

vec3 toLinear(vec3 c)
{
    return pow(max(c, vec3(0.0)), vec3(P.gamma));
}

vec3 toSRGB(vec3 c)
{
    return pow(max(c, vec3(0.0)), vec3(1.0 / P.gamma));
}

vec3 scanlines(vec3 color, vec2 uv)
{
    float pos = uv.y * P.texSize.y;
    float f = fract(pos) - 0.5;
    float beam = exp(-f * f * 14.0) * 0.85 + exp(-f * f * 2.0) * 0.35;
    beam = mix(1.0, beam, P.scanline);
    return color * beam;
}

vec3 apertureGrille(vec3 color, vec2 uv)
{
    float px = uv.x * P.outSize.x;
    float freq = max(P.outSize.x / (P.texSize.x * 3.0), 1.0);
    float x = fract(px / 3.0);
    vec3 maskC = vec3(
        exp(-pow((x - 0.17) * freq, 2.0)),
        exp(-pow((x - 0.50) * freq, 2.0)),
        exp(-pow((x - 0.83) * freq, 2.0)));
    return color * mix(vec3(1.0), maskC * 1.25, P.mask);
}

vec3 bloomPass(vec2 uv)
{
    vec2 stepUV = vec2(1.2) / P.texSize;
    vec3 acc = vec3(0.0);
    acc += toLinear(texture(emuTex, uv).rgb) * 0.30;
    acc += toLinear(texture(emuTex, uv + vec2( stepUV.x, 0.0)).rgb) * 0.15;
    acc += toLinear(texture(emuTex, uv + vec2(-stepUV.x, 0.0)).rgb) * 0.15;
    acc += toLinear(texture(emuTex, uv + vec2(0.0,  stepUV.y)).rgb) * 0.20;
    acc += toLinear(texture(emuTex, uv + vec2(0.0, -stepUV.y)).rgb) * 0.20;
    return max(acc - 0.65, vec3(0.0));
}

void main()
{
    vec2 uv = crtCurve(vUV);
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        outColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 color = toLinear(texture(emuTex, uv).rgb);
    color = scanlines(color, uv);
    color = apertureGrille(color, vUV);
    color += bloomPass(uv) * P.bloom;
    color = toSRGB(color * P.brightBoost);

    float vig = 1.0 - smoothstep(0.55, 1.15, length(vUV - 0.5));
    color *= mix(0.85, 1.0, vig);
    outColor = vec4(color, 1.0);
}
