#version 440
layout(location=0) in vec3 position;
layout(location=1) in uint material;
layout(location=2) in uint shade;
layout(location=3) in vec3 meshOffset;
layout(std140,binding=0) uniform Scene {
    mat4 vp;
    mat4 hand;
    vec4 eye;
    vec4 target;
    vec4 handLight[2];
    vec4 atmosphere;
    vec4 fog;
} s;
layout(location=0) out vec2 uv;
layout(location=1) out vec3 relative;
layout(location=2) out vec3 local;
layout(location=3) flat out int layer;
layout(location=4) flat out int overlayLayer;
layout(location=5) flat out vec3 tint;
layout(location=6) flat out float light;
void main() {
    layer=int(material&511u);
    uv=vec2((material>>9u)&31u,(material>>14u)&31u);
    overlayLayer=int((material>>19u)&511u)-1;
    tint=vec3((shade>>16u)&255u,(shade>>8u)&255u,shade&255u)/255.;
    const float directionalLight[4]=float[4](.5,.6,.8,1.);
    light=directionalLight[shade>>24u]*((material&(1u<<28u))!=0u?1.:s.atmosphere.w);
    relative=position+(meshOffset-s.eye.xyz);
    local=position+(meshOffset-s.target.xyz);
    gl_Position=s.vp*vec4(relative,1.);
}
