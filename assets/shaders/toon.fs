#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragCor;
flat in float fragMat;


uniform vec4 colDiffuse;
uniform vec3 dirSol;
uniform vec3 posCamera;
uniform vec3 corNevoa;
uniform vec4 luzes[8];   // xyz = posição, w = raio de alcance
uniform int nLuzes;

// Intensidade dos efeitos de superfície (0 desliga, 1 normal). Ajustados pelo main.cpp.
uniform float forcaNormal = 1.0;       // mapa de normais procedural
uniform float forcaRugosidade = 1.0;   // mapa de rugosidade (brilho especular)
uniform float forcaRuido = 1.0;        // variação de cor em grande escala (ruído fBm)


out vec4 finalColor;


// Saídas extras de aplicaMaterial: altura da superfície (m) e rugosidade (0 liso .. 1 fosco)
float gAltura = 0.0;
float gRug = 0.8;


float hash(vec3 p) {
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}


float ruido(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1,0,0)), f.x),
                   mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x),
                   mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z);
}


// Ruído fractal: três oitavas somadas, resultado entre 0 e 1
float fbm(vec3 p) {
    float a = 0.5, s = 0.0;
    for (int i = 0; i < 3; i++) {
        s += a * ruido(p);
        p = p * 2.03 + vec3(1.7, 9.2, 3.1);
        a *= 0.5;
    }
    return s / 0.875;
}


// Perturba a normal a partir de uma altura h (em metros), sem precisar de tangentes
// ("bump mapping em superfícies sem parametrização", Mikkelsen)
vec3 perturbaNormal(vec3 pos, vec3 N, float h) {
    vec3 sx = dFdx(pos), sy = dFdy(pos);
    float dBs = dFdx(h), dBt = dFdy(h);
    vec3 R1 = cross(sy, N);
    vec3 R2 = cross(N, sx);
    float det = dot(sx, R1);
    if (abs(det) < 1e-14) return N;
    vec3 gradSup = sign(det) * (dBs * R1 + dBt * R2);
    return normalize(abs(det) * N - gradSup);
}


// Mesma fórmula de world/Layout.h
float estrada(vec2 p) {
    float d = length(p);
    float praca = 1.0 - clamp((d - 4.5) / 1.2, 0.0, 1.0);
    float ex = 1.0 - clamp((abs(p.y) - 1.0) / 0.8, 0.0, 1.0);
    float ez = 1.0 - clamp((abs(p.x) - 1.0) / 0.8, 0.0, 1.0);
    float lim = 1.0 - clamp((d - 26.0) / 6.0, 0.0, 1.0);
    return max(praca, max(ex, ez) * lim);
}


// 0 Grama | 1 Madeira | 2 Muro de pedra | 3 Telhado | 4 Reboco | 5 Folhagem | 6 Rocha | 7 Neutro
vec3 aplicaMaterial(int mat, vec3 base, vec3 p, vec3 N) {
    float n1 = ruido(p * 1.7);
    float n2 = ruido(p * 5.0);
    float n3 = ruido(p * 14.0);
    float pincel = n1 * 0.6 + n2 * 0.4;

    gAltura = 0.0;
    gRug = 0.8;


    if (mat == 0) {
        float lamina = ruido(vec3(p.x * 8.0, p.y * 1.5, p.z * 8.0));
        float seco = smoothstep(0.55, 0.8, ruido(p * 0.35));
        base *= 0.84 + 0.32 * pincel;
        base = mix(base, base * vec3(1.14, 1.08, 0.78), seco * 0.7);
        base *= 0.92 + 0.16 * lamina;

        gAltura = (lamina * 0.5 + n3 * 0.5) * 0.045;   // pontas de grama
        gRug = 0.95;


        // Estrada de pedra irregular, com borda orgânica
        vec2 pj = p.xz + (vec2(ruido(p * 0.8), ruido(p * 0.8 + 7.0)) - 0.5) * 0.9;
        float k = smoothstep(0.45, 0.6, estrada(pj)) * smoothstep(0.6, 0.8, N.y);
        if (k > 0.0) {
            vec2 q = p.xz * 2.4;
            float linha = floor(q.y);
            q.x += mod(linha, 2.0) * 0.5;
            vec2 f = fract(q);
            vec2 id = floor(q);
            float borda = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));
            float junta = smoothstep(0.05, 0.16, borda);
            vec3 pedra = mix(vec3(0.46, 0.43, 0.41), vec3(0.68, 0.62, 0.53), hash(vec3(id, 3.0)));
            pedra = mix(vec3(0.24, 0.22, 0.23), pedra, junta);
            base = mix(base, pedra * (0.9 + 0.2 * n2), k);

            // Pedras do calçamento em relevo, juntas fundas e foscas
            gAltura = mix(gAltura, (junta * 0.7 + n2 * 0.3) * 0.05, k);
            gRug = mix(gRug, mix(1.0, 0.7, junta), k);
        }
    } else if (mat == 1) {
        float veio = 0.5 * (ruido(p * vec3(16.0, 1.6, 16.0)) + ruido(p * vec3(1.6, 16.0, 1.6)));
        base *= 0.74 + 0.42 * veio;

        gAltura = (veio * 0.7 + n3 * 0.3) * 0.03;      // veios em relevo
        gRug = mix(0.88, 0.6, veio);                   // o veio é mais liso que a fibra
    } else if (mat == 2) {
        float u = (p.x + p.z) * 1.15;
        float fileira = floor(p.y * 3.4);
        vec2 q = vec2(u + mod(fileira, 2.0) * 0.5, p.y * 3.4);
        vec2 f = fract(q);
        vec2 id = floor(q);
        float borda = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));
        float junta = smoothstep(0.03, 0.12, borda);
        float tom = hash(vec3(id, 1.0));
        base *= mix(0.78, 1.08, tom) * (0.92 + 0.16 * n2);
        base = mix(base * 0.42, base, junta);

        gAltura = (junta * 0.8 + n2 * 0.2) * 0.05;     // argamassa rebaixada
        gRug = mix(1.0, mix(0.6, 0.88, tom), junta);
    } else if (mat == 3) {
        float fila = fract(p.y * 2.7);
        vec2 id = floor(vec2((p.x + p.z) * 1.7, p.y * 2.7));
        base *= 0.9 + 0.2 * hash(vec3(id, 2.0));
        base *= mix(0.78, 1.0, smoothstep(0.0, 0.3, fila));
        base *= 0.92 + 0.16 * n2;

        gAltura = (smoothstep(0.0, 0.3, fila) * 0.6 + hash(vec3(id, 2.0)) * 0.2 + n2 * 0.2) * 0.05;
        gRug = mix(0.5, 0.75, hash(vec3(id, 5.0)));    // telha vitrificada, varia de uma para outra
    } else if (mat == 4) {
        base *= 0.9 + 0.2 * (n1 * 0.5 + n3 * 0.5);
        base *= mix(0.8, 1.0, smoothstep(0.0, 1.4, p.y));

        gAltura = (n1 * 0.4 + n3 * 0.6) * 0.03;
        gRug = 0.95;
    } else if (mat == 5) {
        base *= 0.78 + 0.44 * pincel;
        base = mix(base, base * vec3(1.15, 1.12, 0.8), smoothstep(0.6, 0.85, n3) * 0.5);

        gAltura = (pincel * 0.5 + n3 * 0.5) * 0.05;
        gRug = 0.9;
    } else if (mat == 6) {
        base *= 0.76 + 0.4 * (n2 * 0.6 + n3 * 0.4);
        float musgo = smoothstep(0.55, 0.8, N.y) * smoothstep(0.35, 0.65, n1);
        base = mix(base, vec3(0.34, 0.50, 0.26), musgo * 0.6);

        gAltura = (n1 * 0.5 + n2 * 0.35 + n3 * 0.15) * 0.12;
        gRug = mix(0.75, 0.95, musgo);
    } else {
        base *= 0.95 + 0.1 * n2;

        gAltura = n2 * 0.01;
        gRug = mix(0.35, 0.6, n2);                     // metal das cintas, pele, roupas
    }
    return base;
}


void main() {
    vec3 N = normalize(fragNormal);
    vec3 L = normalize(-dirSol);
    vec3 V = normalize(posCamera - fragPos);
    float dCam = length(posCamera - fragPos);


    int mat = int(fragMat + 0.5);
    vec3 base = aplicaMaterial(mat, fragCor.rgb * colDiffuse.rgb, fragPos, N);

    // Ruído procedural em grande escala: variação de tom e manchas (não afeta o Neutro)
    if (mat != 7) {
        float macro = fbm(fragPos * 0.15);
        float manchas = fbm(fragPos * 0.9 + 11.0);
        base *= mix(1.0, 0.86 + 0.28 * macro, forcaRuido);
        base *= mix(1.0, 0.93 + 0.14 * manchas, forcaRuido);
    }

    // Mapa de normais procedural: o relevo some com a distância para não tremer
    float fadeRelevo = 1.0 - smoothstep(25.0, 60.0, dCam);
    vec3 Nb = perturbaNormal(fragPos, N, gAltura * forcaNormal * fadeRelevo);


    float ndl = dot(Nb, L) * 0.5 + 0.5;
    float faixa = smoothstep(0.30, 0.36, ndl) * 0.5 + smoothstep(0.62, 0.68, ndl) * 0.5;
    vec3 corSombra = vec3(0.45, 0.50, 0.78);
    vec3 corLuz    = vec3(1.10, 0.95, 0.78);
    vec3 luzSol = mix(corSombra, corLuz, faixa);


    vec3 pontual = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        if (i >= nLuzes) break;
        vec3 d = luzes[i].xyz - fragPos;
        float dist = length(d);
        float att = clamp(1.0 - dist / luzes[i].w, 0.0, 1.0);
        att *= att;
        float nl = clamp(dot(Nb, d / max(dist, 0.001)), 0.0, 1.0) * 0.65 + 0.35;
        pontual += vec3(1.0, 0.70, 0.36) * att * nl * 1.25;
    }


    vec3 cor = base * (luzSol + pontual);


    float emis = 1.0 - fragCor.a;
    cor = mix(cor, base * 1.55, emis);

    // Brilho especular em estilo toon: tamanho e força vêm do mapa de rugosidade
    vec3 H = normalize(L + V);
    float brilho = pow(max(dot(Nb, H), 0.0), mix(96.0, 12.0, gRug));
    float liso = 1.0 - gRug;
    float spec = smoothstep(0.45, 0.55, brilho) * liso * liso * 0.8 * forcaRugosidade;
    cor += spec * vec3(1.0, 0.95, 0.85) * smoothstep(0.3, 0.6, ndl) * (1.0 - emis);


    float rim = pow(1.0 - max(dot(Nb, V), 0.0), 3.0);
    cor += rim * vec3(1.0, 0.85, 0.65) * 0.25 * smoothstep(0.2, 0.6, ndl) * (1.0 - emis);


    float dist = length(posCamera - fragPos);
    float nevoa = 1.0 - exp(-pow(dist * 0.012, 1.6));
    cor = mix(cor, corNevoa, clamp(nevoa, 0.0, 1.0));


    finalColor = vec4(cor, colDiffuse.a);
}