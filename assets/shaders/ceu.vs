#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
out vec3 dirCeu;

void main() {
    dirCeu = vertexPosition;               // esfera unitária: posição = direção do olhar
    vec4 p = mvp * vec4(vertexPosition, 1.0);
    gl_Position = p.xyww;                  // sempre no fundo da cena
}