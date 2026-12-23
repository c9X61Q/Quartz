#version 440
layout(location=0) in vec2 uv;
layout(location=1) in vec3 relative;
layout(location=2) in vec3 local;
layout(location=3) flat in int layer;
layout(location=4) flat in int overlayLayer;
layout(location=5) flat in vec3 tint;
layout(location=6) flat in float light;
layout(std140,binding=0) uniform Scene {
    mat4 vp;
    mat4 hand;
    vec4 eye;
    vec4 target;
    vec4 handLight[2];
    vec4 atmosphere;
    vec4 fog;
} s;
layout(binding=1) uniform sampler2DArray tiles;
layout(binding=2) uniform sampler2DArray extraTiles;
layout(location=0) out vec4 color;
layout(location=1) out vec4 sceneDepth;
void main() {
    // Same shading as scene.frag for the closed-cuboid terrain batch.
    // Take gradients before choosing the bank since tiles can vary per face.
    vec2 dx=dFdx(uv),dy=dFdy(uv),tex=fract(uv);
    const int bankSize=256;
    vec4 pixel=layer<bankSize?textureGrad(tiles,vec3(tex,float(layer)),dx,dy)
                             :textureGrad(extraTiles,vec3(tex,float(layer-bankSize)),dx,dy);
    if(pixel.a<.5) discard;
    vec3 texel=pixel.rgb*tint;
    if(overlayLayer>=0) {
        vec4 grass=textureGrad(tiles,vec3(tex,float(overlayLayer)),dx,dy);
        texel=mix(pixel.rgb,grass.rgb*tint,grass.a);
    }
    if(s.target.w>=0.) {
        vec3 d=abs(local-.5);
        if(max(d.x,max(d.y,d.z))<=.50001) {
            vec4 cracks=textureLod(tiles,vec3(tex,19.+s.target.w),0.);
            if(cracks.a>.2) texel*=cracks.rgb*2.;
        }
    }
    float effect=floor(s.eye.w/1000.);
    float distance=mod(s.eye.w,1000.);
    float fog=clamp((length(relative)/distance-.75)*4.,0.,1.);
    if(s.fog.x>0. && any(notEqual(relative,vec3(0.))))
        fog=1.-exp(-s.fog.x/gl_FragCoord.w);
    vec3 rgb=mix(texel*light,s.atmosphere.rgb,fog);
    if(effect!=0.) {
        float luma=dot(rgb,vec3(.3,.59,.11));
        if(effect==1.) rgb=1.-rgb;
        if(effect==2.) rgb=mix(vec3(luma),rgb,.2);
        if(effect==3.) rgb=vec3(.06,luma,.06);
    }
    color=vec4(rgb,1.);
    sceneDepth=vec4(gl_FragCoord.z,0.,0.,0.);
}
