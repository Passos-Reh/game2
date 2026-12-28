#version 330
in vec3 dirCeu;
uniform samplerCube environmentMap;   // HDRI convertido em cubemap (unidade MATERIAL_MAP_CUBEMAP)
uniform vec3 dirSol;                  // direção da luz (do sol para a cena)
uniform int usaHdri;
uniform float giroCeu;
uniform float brilhoCeu;
uniform float tempo;
out vec4 finalColor;

float h21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float n2(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x),
               mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y);
}

float fbm2(vec2 p) {
    float a = 0.5, s = 0.0;
    for (int i = 0; i < 5; i++) {
        s += a * n2(p);
        p = p * 2.02 + vec2(5.2, 1.3);
        a *= 0.5;
    }
    return s;
}

vec3 ceuProcedural(vec3 d) {
    vec3 L = normalize(-dirSol);
    float y = d.y;
    vec3 horizonte = vec3(0.78, 0.84, 0.90);     // igual à cor da névoa do toon.fs
    vec3 zenite = vec3(0.16, 0.38, 0.82);
    vec3 cor = mix(horizonte, zenite, pow(clamp(y, 0.0, 1.0), 0.5));

    // Espalhamento: céu mais claro e quente perto do sol, mais o disco (HDR)
    float cs = clamp(dot(d, L), 0.0, 1.0);
    cor += vec3(1.0, 0.78, 0.50) * pow(cs, 8.0) * 0.22;
    cor += vec3(1.0, 0.85, 0.60) * pow(cs, 64.0) * 0.5;
    cor += vec3(1.0, 0.92, 0.75) * pow(cs, 2000.0) * 40.0;

    if (y > 0.0) {                               // nuvens numa camada projetada
        vec2 uv = d.xz / (y + 0.12) * 1.4 + vec2(tempo * 0.010, tempo * 0.004);
        float nuvem = smoothstep(0.52, 0.85, fbm2(uv)) * smoothstep(0.0, 0.18, y);
        vec3 corNuvem = mix(vec3(0.72, 0.76, 0.84), vec3(1.05, 1.0, 0.94), fbm2(uv * 1.7 + 3.0));
        cor = mix(cor, corNuvem, nuvem * 0.9);
    }
    return mix(cor, horizonte * 0.92, 1.0 - smoothstep(-0.08, 0.0, y));
}

vec3 ceuHdri(vec3 d) {
    // Gira o céu em torno de Y para o sol da imagem ficar na direção do sol do jogo
    float c = cos(giroCeu), s = sin(giroCeu);
    vec3 D = vec3(d.x * c - d.z * s, d.y, d.x * s + d.z * c);
    return min(texture(environmentMap, D).rgb, vec3(60.0)) * brilhoCeu;
}

void main() {
    vec3 d = normalize(dirCeu);
    vec3 cor = (usaHdri == 1) ? ceuHdri(d) : ceuProcedural(d);
    finalColor = vec4(cor, 1.0);
}