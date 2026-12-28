#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 texel;       // 1 / resolução da textura de origem
uniform float limiar;
out vec4 finalColor;

void main() {
    // Reduz 4x com 4 amostras bilineares
    vec3 c = texture(texture0, fragTexCoord + texel * vec2(-1.0, -1.0)).rgb
           + texture(texture0, fragTexCoord + texel * vec2( 1.0, -1.0)).rgb
           + texture(texture0, fragTexCoord + texel * vec2(-1.0,  1.0)).rgb
           + texture(texture0, fragTexCoord + texel * vec2( 1.0,  1.0)).rgb;
    c *= 0.25;

    // Limiar com joelho suave
    float br = max(max(c.r, c.g), c.b);
    float knee = 0.5;
    float suave = clamp(br - limiar + knee, 0.0, 2.0 * knee);
    suave = suave * suave / (4.0 * knee + 1e-4);
    float peso = max(suave, br - limiar) / max(br, 1e-4);

    finalColor = vec4(c * peso, 1.0);
}