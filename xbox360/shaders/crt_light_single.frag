#version 450
layout(set = 0, binding = 0) uniform sampler2D emuTex;

layout(push_constant) uniform Params {
    vec2 texSize;
    vec2 outSize;
    float scanline;
    float grille;
    float curvature;
} P;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

/*
 * Lightweight single-pass CRT treatment for Xenos.
 * Deliberately avoids pow/exp, multi-tap bloom and dynamic loops:
 * xost enforces the 64 pixel-register limit and heavy CRT-Royale
 * variants are not safe to compile into the mandatory XEX.
 */
void main()
{
    vec2 p = vUV * 2.0 - 1.0;
    p *= 1.0 + vec2(p.y * p.y, p.x * p.x) * (P.curvature * 0.045);
    vec2 uv = p * 0.5 + 0.5;

    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        outColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 color = texture(emuTex, uv).rgb;

    float row = mod(floor(vUV.y * P.texSize.y), 2.0);
    float scan = 1.0 - row * (0.20 * clamp(P.scanline, 0.0, 1.0));
    color *= scan;

    float triad = mod(floor(vUV.x * P.outSize.x), 3.0);
    vec3 grille = vec3(1.0);
    if (triad < 0.5)
        grille = vec3(1.0, 0.90, 0.90);
    else if (triad < 1.5)
        grille = vec3(0.90, 1.0, 0.90);
    else
        grille = vec3(0.90, 0.90, 1.0);
    color *= mix(vec3(1.0), grille, clamp(P.grille, 0.0, 1.0) * 0.20);

    float edge = max(dot(p, p), 0.0);
    color *= 1.0 - min(edge * 0.055, 0.16);
    outColor = vec4(color, 1.0);
}
