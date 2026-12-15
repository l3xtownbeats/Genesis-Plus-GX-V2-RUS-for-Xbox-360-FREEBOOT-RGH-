#version 450
layout(set = 0, binding = 0) uniform sampler2D emuTex;

layout(push_constant) uniform Pre {
    vec2 texSize;
    vec2 outPre;
    float strength;
} P;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 fragColor;

void main()
{
    vec2 px = 1.0 / P.texSize;
    vec3 c = texture(emuTex, vUV).rgb * 0.36;
    c += texture(emuTex, vUV + vec2( px.x, 0.0)).rgb * 0.16;
    c += texture(emuTex, vUV + vec2(-px.x, 0.0)).rgb * 0.16;
    c += texture(emuTex, vUV + vec2(0.0,  px.y)).rgb * 0.16;
    c += texture(emuTex, vUV + vec2(0.0, -px.y)).rgb * 0.16;
    vec3 original = texture(emuTex, vUV).rgb;
    fragColor = vec4(mix(original, c, P.strength), 1.0);
}
