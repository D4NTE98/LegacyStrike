#version 120
varying vec3 position;
varying vec3 normal;
varying vec3 sun;
varying vec3 worldPosition;
void main() {
    worldPosition = gl_Vertex.xyz;
    position = (gl_ModelViewMatrix * gl_Vertex).xyz;
    normal = gl_NormalMatrix * gl_Normal;
    sun = mat3(gl_ModelViewMatrix) * normalize(vec3(-0.42,0.64,-0.58));
    gl_TexCoord[0] = gl_MultiTexCoord0;
    gl_FrontColor = gl_Color;
    gl_BackColor = gl_Color;
    gl_Position = ftransform();
}
