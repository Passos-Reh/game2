#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 direcao;     // (espalhamento / largura, 0) ou (0, espalhamento / altura)
out vec4 finalColor;

void main() {
    const float pesos[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 cor = texture(texture0, fragTexCoord).rgb * pesos[0];
    for (int i = 1; i < 5; i++) {
        cor += texture(texture0, fragTexCoord + direcao * float(i)).rgb * pesos[i];
        cor += texture(texture0, fragTexCoord - direcao * float(i)).rgb * pesos[i];
    }
    finalColor = vec4(cor, 1.0);
}