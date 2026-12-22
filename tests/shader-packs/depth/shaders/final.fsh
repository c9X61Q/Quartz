#version 130
uniform sampler2D depthtex0;
uniform float viewWidth;
uniform float viewHeight;

void main() {
    ivec2 pixel=ivec2(clamp(gl_FragCoord.xy,vec2(0.0),vec2(viewWidth-1.0,viewHeight-1.0)));
    float depth=texelFetch(depthtex0,pixel,0).r;
    gl_FragColor=depth<1.0 ? vec4(1,0,0,1) : vec4(0,0,1,1);
}
