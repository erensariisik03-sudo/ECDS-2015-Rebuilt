#version 300 es
precision highp float;
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat4 uLightVP;
uniform vec4 uUV;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec2 vRawUV;
out vec4 vLightPos;
void main(){
    vec4 p=uModel*vec4(aPosition,1.0);
    vWorld=p.xyz;
    vNormal=normalize(mat3(uModel)*aNormal);
    vUV=aUV*uUV.xy+uUV.zw;
    vRawUV=aUV;
    vLightPos=uLightVP*vec4(p.xyz+vNormal*0.08,1.0);
    gl_Position=uMVP*vec4(aPosition,1.0);
}
