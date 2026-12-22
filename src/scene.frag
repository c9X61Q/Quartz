#version 440
layout(location=0) in vec2 uv;
layout(location=1) in float light;
layout(location=2) in vec3 relative;
layout(location=3) in vec3 local;
layout(location=4) flat in int layer;
layout(location=5) flat in int materialMode;
layout(location=6) flat in int overlayLayer;
layout(location=7) flat in vec3 tint;
layout(location=8) flat in float opacity;
layout(location=9) flat in float whiteFlash;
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
vec3 glint(int tile,vec2 tex,vec2 dx,vec2 dy,float angle,float offset) {
    float c=cos(radians(angle)),s=sin(radians(angle));
    mat2 transform=mat2(c,s,-s,c)*.25;
    vec2 uv=transform*tex+vec2(offset,0.);
    vec3 stripe=textureGrad(extraTiles,vec3(fract(uv),float(tile-256)),transform*dx,transform*dy).rgb;
    return vec3(1.)+stripe*vec3(128.,64.,204.)/255.;
}
void main() {
    // Optional R32F attachment. Alpha zero preserves the existing depth on
    // blended passes, which also have writes to the hardware depth disabled.
    sceneDepth=vec4(gl_FragCoord.z,0.,0.,0.);
    if(layer==-8) {
        if(any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1)))) discard;
        vec4 pixel=texture(tiles,vec3(uv,112.0) /* Skin::shadowTile */);
        color=vec4(pixel.rgb,pixel.a*light);
        return;
    }
    if(layer<0) {
        color=layer==-2?vec4(1.):layer==-4?vec4(0.,0.,1.,1.):vec4(0.,0.,0.,.4);
        return;
    }
    vec2 tex=uv;
    int tile=layer;
    bool baked=materialMode==15;
    if(baked && !gl_FrontFacing) discard;
    if((materialMode==2 || materialMode==3) && !gl_FrontFacing) {
        tex.x=1.-tex.x;
        if(materialMode==3) tile+=1;
    }
    // Take derivatives of the original UV, before choosing a bank or mirroring.
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    if((materialMode==2 || materialMode==3) && !gl_FrontFacing) { dx.x=-dx.x;dy.x=-dy.x; }
    bool weather=materialMode==10;
    if(weather) tex=fract(tex);
    const int bankSize=256; // Item::atlasBankSize
    vec4 pixel=tile<bankSize?textureGrad(tiles,vec3(tex,float(tile)),dx,dy)
                             :textureGrad(extraTiles,vec3(tex,float(tile-bankSize)),dx,dy);
    bool particle=materialMode>=7 && !weather && !baked;
    if(weather?pixel.a*opacity<=.1:materialMode==11?pixel.a*(128./255.)<=.1:
       particle?pixel.a*opacity<=1./255.:pixel.a<(materialMode==1?.01:.5)) discard;
    vec3 texel=pixel.rgb*tint;
    if(overlayLayer>=0 && materialMode!=6) {
        vec4 grass=texture(tiles,vec3(uv,float(overlayLayer)));
        texel=mix(pixel.rgb,grass.rgb*tint,grass.a);
    }
    vec3 d=abs(local-.5);
    if(!weather && !particle && materialMode!=4 && materialMode!=6 && s.target.w>=0. && max(d.x,max(d.y,d.z))<=.50001) {
        vec4 cracks=textureLod(tiles,vec3(uv,19.+s.target.w),0.);
        if(cracks.a>.2) texel*=cracks.rgb*2.;
    }
    float effect=floor(s.eye.w/1000.);
    float distance=mod(s.eye.w,1000.);
    float fog=clamp((length(relative)/distance-.75)*4.,0.,1.);
    // bfk: GL_EXP uses eye-space depth. The held mesh is drawn after fog.
    if(s.fog.x>0. && any(notEqual(relative,vec3(0.))))
        fog=1.-exp(-s.fog.x/gl_FragCoord.w);
    float lit=materialMode==4 || materialMode==5 || materialMode==9 || (materialMode>=11 && !baked)?1.:s.atmosphere.w;
    // The primed TNT's white overlay is added with the destination alpha
    // as its blend factor; the underlying opaque TNT has alpha 1.
    vec3 shaded=texel*light*lit+vec3(whiteFlash);
    // blf reuses the model UVs and adds the eye texture at full brightness.
    if(materialMode==6) {
        vec4 eyes=overlayLayer<bankSize?textureGrad(tiles,vec3(tex,float(overlayLayer)),dx,dy)
                                     :textureGrad(extraTiles,vec3(tex,float(overlayLayer-bankSize)),dx,dy);
        shaded+=eyes.rgb*step(.5,eyes.a);
    }
    // Test the normal item material so iconcrack shards remain unenchanted.
    if(tile==int(s.fog.y) && materialMode==0) {
        shaded*=glint(int(s.fog.z),uv,dx,dy,-50.,mod(s.fog.w,3000.)/3000.);
        shaded*=glint(int(s.fog.z),uv,dx,dy,10.,-mod(s.fog.w,4873.)/4873.);
    }
    vec3 rgb=mix(shaded,s.atmosphere.rgb,fog);
    float luma=dot(rgb,vec3(.3,.59,.11));
    if(effect==1.) rgb=1.-rgb;
    if(effect==2.) rgb=mix(vec3(luma),rgb,.2);
    if(effect==3.) rgb=vec3(.06,luma,.06);
    color=vec4(rgb,(materialMode==1 || materialMode==7 || (materialMode>=13 && !baked) || weather)?pixel.a*opacity:1.);
}
