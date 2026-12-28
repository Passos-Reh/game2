#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec2 vertexTexCoord;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragCor;
flat out float fragMat;

void main() {
    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(mat3(matModel) * vertexNormal);
    fragCor = vertexColor;
    fragMat = vertexTexCoord.x;   // id do material, gravado pelo MalhaBuilder
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}