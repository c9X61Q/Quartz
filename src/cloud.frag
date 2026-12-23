#version 440
layout(std140,binding=0) uniform Clouds {
    mat4 vp;
    vec4 offset;
    vec4 pattern;
    vec4 tintDistance;
    vec4 fog;
} u;
layout(binding=1) uniform sampler2D cloudTexture;
layout(location=0) in vec2 uv;
layout(location=1) in vec3 relative;
layout(location=2) flat in float shade;
layout(location=0) out vec4 color;
layout(location=1) out vec4 sceneDepth;
void main() {
    vec4 texel=texture(cloudTexture,uv);
    if(texel.a*.8<=.1) discard;
    float fog=clamp((length(relative)/u.tintDistance.w-.75)*4.,0.,1.);
    if(u.fog.w>0.) fog=1.-exp(-u.fog.w/gl_FragCoord.w);
    vec3 rgb=mix(texel.rgb*u.tintDistance.rgb*shade,u.fog.rgb,fog);
    float effect=u.pattern.z;
    if(effect!=0.) {
        float luma=dot(rgb,vec3(.3,.59,.11));
        if(effect==1.) rgb=1.-rgb;
        if(effect==2.) rgb=mix(vec3(luma),rgb,.2);
        if(effect==3.) rgb=vec3(.06,luma,.06);
    }
    color=vec4(rgb,.8*texel.a);
    // Preserve the opaque depth attachment used by legacy post passes.
    sceneDepth=vec4(0.);
}
