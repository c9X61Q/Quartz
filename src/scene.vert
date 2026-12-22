#version 440
layout(location=0) in vec3 position;
layout(location=1) in vec3 texCoord;
layout(location=2) in float brightness;
layout(location=3) in float face;
layout(location=4) in float packedTint;
layout(location=5) in vec3 meshOffset;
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
layout(location=1) out float light;
layout(location=2) out vec3 relative;
layout(location=3) out vec3 local;
layout(location=4) flat out int layer;
layout(location=5) flat out int materialMode;
layout(location=6) flat out int overlayLayer;
layout(location=7) flat out vec3 tint;
layout(location=8) flat out float opacity;
layout(location=9) flat out float whiteFlash;
void main(){
    uv=texCoord.xy;
    layer=int(texCoord.z);
    light=brightness;
    // Blend liquids, mirror back faces of crossed plants, or switch the sunflower head tile.
    materialMode=face>=1024. ? 10 : face>=528. ? 14 : face>=520. ? 13 : face>=512. ? 7 : face==-12. ? 11 : face>=-14. && face<=-13. ? 12 : face==-7. ? 8 : face==-9. ? 9 : face<=-16. ? 6 : face==-2. ? 1 : face==-3. ? 2 : face==-4. ? 3 : face==-5. ? 4 : face==-6. ? 5 : 0;
    if(face==-15.) materialMode=15; // outward-facing baked block model
    whiteFlash=face<=-10. && face>-11.?-10.-face:0.;
    const int heldLayer=65536; // Item::heldLayer
    bool held=layer>=heldLayer;
    opacity=materialMode==10?face-1024.:materialMode==14?face-528.:materialMode==13?face-520.:materialMode==7?face-512.:1.;
    overlayLayer=materialMode==7 || materialMode==10 || materialMode>=13?-1:materialMode==6?-int(face)-16:!held && face>=0.?int(face):-1;
    int rgb=int(packedTint);
    tint=vec3((rgb>>16)&255,(rgb>>8)&255,rgb&255)/255.;
    relative=held?vec3(0):position+(meshOffset-s.eye.xyz);
    local=held?vec3(100):position+(meshOffset-s.target.xyz);
    if(held) {
        layer-=heldLayer;
        int faceIndex=int(face);
        if(faceIndex>=0 && faceIndex<6) light=s.handLight[faceIndex/4][faceIndex%4];
    }
    gl_Position=held?s.hand*vec4(position,1):s.vp*vec4(relative,1);
}
