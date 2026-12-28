#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;   // cena em HDR
uniform sampler2D brilho;     // bloom (1/4 da resolução)
uniform vec2 resolucao;
uniform float exposicao;
uniform float forcaBloom;
uniform int gradeAtiva;       // 1 = correção de cor cinematográfica
uniform float barras;         // 1 = faixas 2.39:1
uniform float tempo;
out vec4 finalColor;

// Curva filmica ACES (Narkowicz)
vec3 aces(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 uv = fragTexCoord;
    vec2 centro = uv - 0.5;
    float aspecto = resolucao.x / resolucao.y;
    vec3 cor;

    if (gradeAtiva == 1) {
        // Aberração cromática bem leve, mais forte nas bordas
        vec2 ca = centro * 0.004;
        cor = vec3(texture(texture0, uv + ca).r, texture(texture0, uv).g, texture(texture0, uv - ca).b);
    } else {
        cor = texture(texture0, uv).rgb;
    }

    cor += texture(brilho, uv).rgb * forcaBloom;   // dispersão de luz

    if (gradeAtiva == 1) {
        cor = aces(cor * exposicao * 0.8);
        float lum = dot(cor, vec3(0.2126, 0.7152, 0.0722));

        cor = (cor - 0.5) * 1.07 + 0.5;                       // contraste
        cor = mix(vec3(lum), cor, 1.12);                      // saturação
        // Sombras frias e luzes quentes
        cor *= mix(vec3(0.90, 1.00, 1.10), vec3(1.10, 1.01, 0.88), smoothstep(0.10, 0.80, lum));

        float r = length(centro * vec2(aspecto, 1.0));
        cor *= 1.0 - 0.45 * smoothstep(0.45, 1.05, r);        // vinheta

        float grao = hash(gl_FragCoord.xy + fract(tempo) * 311.0) - 0.5;   // grão de filme
        cor += grao * 0.03 * (1.0 - lum * 0.6);
    } else {
        cor = clamp(cor, 0.0, 1.0);
    }

    if (barras > 0.5) {                                       // cinema 2.39:1
        float visivel = (aspecto > 2.39) ? 1.0 : aspecto / 2.39;
        float margem = (1.0 - visivel) * 0.5;
        if (uv.y < margem || uv.y > 1.0 - margem) cor = vec3(0.0);
    }

    finalColor = vec4(clamp(cor, 0.0, 1.0), 1.0);
}