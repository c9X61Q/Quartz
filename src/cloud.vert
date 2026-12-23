#version 440
layout(std140,binding=0) uniform Clouds {
    mat4 vp;
    vec4 offset;
    vec4 pattern;
    vec4 tintDistance;
    vec4 fog;
} u;
layout(location=0) out vec2 uv;
layout(location=1) out vec3 relative;
layout(location=2) flat out float shade;
void main() {
    const int order[6]=int[](0,1,2,2,1,3);
    int corner=order[gl_VertexIndex%6], quad=gl_VertexIndex/6;
    float x=float(corner&1), y=float(corner>>1);
    vec3 p;
    vec2 tex;
    shade=1.;
    bool drawFace=true;
    if(quad==0) {
        // Fast: one plane, at eight blocks per texel.
        p=vec3(x*512.-256.,0.,y*512.-256.);
        tex=p.xz/8.;
    } else if(quad<=2) {
        // Fancy: twelve blocks per texel and four blocks of thickness.
        p=vec3(x*64.-24.,quad==2?4.-1./1024.:0.,y*64.-24.);
        tex=p.xz;
        drawFace=quad==1?u.offset.y>-5.:u.offset.y<=5.;
        shade=quad==1?.7:1.;
        p.xz*=12.;
    } else {
        // Collapse each row of the original tile strips into a single quad.
        int side=(quad-3)/64, cell=(quad-3)%64-24;
        bool positive=(side&1)!=0;
        float edge=float(cell)+(positive?1.-1./1024.:0.);
        p=vec3(edge,y*4.,x*64.-24.);
        tex=vec2(float(cell)+.5,p.z);
        if(side>=2) {p=p.zyx;tex=tex.yx;}
        shade=side>=2?.8:.9;
        drawFace=positive?cell<16:cell>=0;
        p.xz*=12.;
    }
    uv=(tex+u.pattern.xy)/256.;
    relative=p+u.offset.xyz;
    gl_Position=drawFace?u.vp*vec4(relative,1.):vec4(2.,0.,0.,1.);
}
