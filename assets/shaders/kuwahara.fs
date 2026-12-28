#version 330
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec2 resolucao;
uniform int raio;

out vec4 finalColor;

void main() {
    vec2 px = 1.0 / resolucao;
    float n = float((raio + 1) * (raio + 1));

    vec3 media[4];
    vec3 quad[4];
    for (int k = 0; k < 4; k++) { media[k] = vec3(0.0); quad[k] = vec3(0.0); }

    // Setor 0: superior esquerdo
    for (int j = -raio; j <= 0; j++)
        for (int i = -raio; i <= 0; i++) {
            vec3 c = texture(texture0, fragTexCoord + vec2(i, j) * px).rgb;
            media[0] += c; quad[0] += c * c;
        }
    // Setor 1: superior direito
    for (int j = -raio; j <= 0; j++)
        for (int i = 0; i <= raio; i++) {
            vec3 c = texture(texture0, fragTexCoord + vec2(i, j) * px).rgb;
            media[1] += c; quad[1] += c * c;
        }
    // Setor 2: inferior direito
    for (int j = 0; j <= raio; j++)
        for (int i = 0; i <= raio; i++) {
            vec3 c = texture(texture0, fragTexCoord + vec2(i, j) * px).rgb;
            media[2] += c; quad[2] += c * c;
        }
    // Setor 3: inferior esquerdo
    for (int j = 0; j <= raio; j++)
        for (int i = -raio; i <= 0; i++) {
            vec3 c = texture(texture0, fragTexCoord + vec2(i, j) * px).rgb;
            media[3] += c; quad[3] += c * c;
        }

    // Escolhe o setor de menor variância
    float menor = 1e9;
    vec3 cor = vec3(0.0);
    for (int k = 0; k < 4; k++) {
        media[k] /= n;
        vec3 v = abs(quad[k] / n - media[k] * media[k]);
        float s = v.r + v.g + v.b;
        if (s < menor) { menor = s; cor = media[k]; }
    }

    finalColor = vec4(cor, 1.0);
}