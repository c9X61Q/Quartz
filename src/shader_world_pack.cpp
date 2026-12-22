#include "shader_pack.hpp"
#include <QCryptographicHash>

namespace Post {
namespace {

QString preprocess(QString input,const QString &stage,std::stop_token stop) {
    // Includes have already been resolved within the ZIP. Invoke the system
    // preprocessor on stdin without an include search path or a shell.
    checkStop(stop);
    input.remove(QRegularExpression(R"((?m)^\h*#\h*version\b[^\n]*)"));
    const auto cpp=QStandardPaths::findExecutable("cpp");
    if(cpp.isEmpty()) fail("Mellow world shaders require the C preprocessor (cpp).");
    QProcess process;
    process.start(cpp,{"-P","-CC","-undef","-nostdinc","-x","c","-DMC_VERSION=10809","-"});
    if(!process.waitForStarted(3000)) fail("Could not start cpp for "+stage);
    process.write(input.toUtf8());
    process.closeWriteChannel();
    if(!waitForShaderProcess(process,QDeadlineTimer(5000),stop)) fail("Shader preprocessing timed out: "+stage);
    if(process.exitStatus()!=QProcess::NormalExit || process.exitCode()!=0)
        fail(stage+": "+QString::fromUtf8(process.readAllStandardError().left(8192)));
    return QString::fromUtf8(process.readAllStandardOutput());
}

void keepReachableFunctions(QString &source) {
    // GLSL needs definitions for every uniform in source, even when a helper
    // is unused. Drop unreachable helpers before assigning live pack inputs.
    static const QRegularExpression signature(R"((?m)^\h*\w+\h+(\w+)\h*\([^;{}]*\)\s*\{)");
    struct Function {qsizetype start,end;QString name;};
    QList<Function> funcs;
    QMultiHash<QString,qsizetype> byName;
    QString globals;
    qsizetype next=0;
    while(next<source.size()) {
        auto m=signature.match(source,next);
        if(!m.hasMatch()) break;
        auto end=m.capturedEnd();
        int braces=1;
        while(end<source.size() && braces) {
            const auto c=source[end++];
            braces+=int(c=='{')-int(c=='}');
        }
        globals+=source.sliced(next,m.capturedStart()-next);
        byName.insert(m.captured(1),funcs.size());
        funcs.append({m.capturedStart(),end,m.captured(1)});
        next=end;
    }
    globals+=source.sliced(next);
    static const QRegularExpression call(R"(\b(\w+)\s*\()");
    QStringList pending{"main"};
    auto enqueue=[&](const QString &code) {
        auto calls=call.globalMatch(code);
        while(calls.hasNext()) {
            auto name=calls.next().captured(1);
            if(byName.contains(name)) pending.append(name);
        }
    };
    enqueue(globals);
    QSet<QString> reached;
    while(!pending.isEmpty()) {
        auto name=pending.takeLast();
        if(reached.contains(name)) continue;
        reached.insert(name);
        for(auto index:byName.values(name)) {
            const auto &f=funcs[index];
            enqueue(source.sliced(f.start,f.end-f.start));
        }
    }
    for(auto it=funcs.crbegin();it!=funcs.crend();++it)
        if(!reached.contains(it->name)) source.remove(it->start,it->end-it->start);
}

struct Value { const char *name,*type,*expression; };
// Explicitly bind the active 1.8.9 Overworld ABI. No unknown uniform is
// silently replaced with zero. qz_frame layout is shared with WorldPipeline.
constexpr Value values[]{
    {"gbufferProjection","mat4","qz_projection"},
    {"gbufferProjectionInverse","mat4","qz_inverseProjection"},
    {"gbufferModelView","mat4","qz_modelView"},
    {"gbufferModelViewInverse","mat4","qz_inverseModelView"},
    {"gbufferPreviousProjection","mat4","qz_previousProjection"},
    {"gbufferPreviousModelView","mat4","qz_previousModelView"},
    // The no-mod profile cannot select a DH pixel; its shared helpers still
    // contain an IsDH matrix branch. Use the vanilla matrices in that branch.
    {"dhProjection","mat4","qz_projection"},
    {"dhProjectionInverse","mat4","qz_inverseProjection"},
    {"dhPreviousProjection","mat4","qz_previousProjection"},
    {"cameraPosition","vec3","qz_camera.xyz"},
    {"previousCameraPosition","vec3","qz_previousCamera.xyz"},
    {"sunPosN","vec3","qz_sun.xyz"},
    {"slpN","vec3","qz_shadow.xyz"},
    {"slpPlayerN","vec3","qz_shadowPlayer.xyz"},
    {"skyColor","vec3","qz_sky.xyz"},
    {"fogColor","vec3","qz_fog.xyz"},
    {"resolution","vec2","qz_view.xy"},
    {"resolutionInv","vec2","(1.0/qz_view.xy)"},
    {"aspectRatio","float","(qz_view.x/qz_view.y)"},
    {"viewWidth","float","qz_view.x"},{"viewHeight","float","qz_view.y"},
    {"frameTimeCounter","float","qz_clock.x"},
    {"frameTime","float","qz_clock.y"},
    {"frameCounter","int","int(qz_clock.z)"},
    {"worldDay","int","int(qz_clock.w)"},
    {"sunriseStrength","float","qz_day.x"},
    {"dayStrength","float","qz_day.y"},
    {"sunsetStrength","float","qz_day.z"},
    {"nightStrength","float","qz_day.w"},
    {"sunAngle","float","qz_misc.x"},{"sunAngleAtHome","float","qz_misc.x"},
    {"near","float","qz_misc.z"},{"far","float","qz_misc.w"},{"fogEnd","float","qz_misc.w"},
    {"rainStrength","float","qz_weather.x"},{"thunderStrength","float","qz_weather.y"},
    {"wetness","float","qz_weather.z"},{"precipitationSmooth","float","qz_weather.w"},
    {"screenBrightness","float","qz_light.x"},{"nightVision","float","qz_light.y"},
    {"darknessLightFactor","float","qz_light.z"},{"darknessFactor","float","qz_light.z"},
    {"blindness","float","qz_light.w"},
    {"heightSmooth","float","qz_state.x"},
    {"isOutdoorsSmooth","float","qz_state.y"},
    {"fogAmount","float","qz_state.z"},{"isEyeInWater","int","int(qz_state.w)"},
    {"heldBlockLightValue","int","int(qz_hands.x)"},
    {"heldItemId","int","int(qz_hands.y)"},{"heldItemId2","int","0"},
    {"blockEntityId","int","65535"},
    {"entityColor","vec4","qz_entityTint"},
    {"rainbowStrength","float","qz_misc.y"},
    {"alphaTestRef","float","QZ_ALPHA"},
};

struct Texture {const char *name,*type;int binding;};
constexpr Texture textures[]{
    {"colortex0","sampler2D",1},{"colortex1","sampler2D",2},
    {"gaux1","sampler2D",3},{"depthtex0","sampler2D",4},{"depthtex1","sampler2D",5},
    {"noisetex","sampler2D",6},{"gaux4","sampler2D",7},
    // gtexture is bound to Quartz's two texture arrays, not the packed atlas
    // coordinates exposed by Minecraft.
    {"gtexture","sampler2D",8},
};

QString translateWorld(QString code,bool vertex,bool geometry,bool water,bool ambient,bool weather,float cutoff,QHash<QString,int> &locations) {
    static const QRegularExpression comment(R"(//[^\n]*|/\*[\s\S]*?\*/)");
    code.remove(comment);
    keepReachableFunctions(code);
    QString declarations;
    static const QRegularExpression uniform(R"(\buniform\s+(\w+)\s+(\w+)\s*;)");
    auto un=uniform.globalMatch(code);
    QList<QRegularExpressionMatch> declared;
    while(un.hasNext()) declared.append(un.next());
    for(auto it=declared.crbegin();it!=declared.crend();++it) {
        const auto type=it->captured(1),name=it->captured(2);
        code.replace(it->capturedStart(),it->capturedLength(),QString(it->capturedLength(),' '));
        static const QRegularExpression layout(R"(\b(?:readonly|writeonly|buffer)\b)");
        if(layout.match(type).hasMatch()) fail("Unsupported world uniform: "+name);
    }
    for(const auto &decl:declared) {
        const auto type=decl.captured(1),name=decl.captured(2);
        if(!code.contains(QRegularExpression("\\b"+name+"\\b"))) continue;
        auto v=std::find_if(std::begin(values),std::end(values),[&](const auto &i){return name==i.name && type==i.type;});
        if(v!=std::end(values)) {
            declarations+="#define "+name+" ("+v->expression+")\n";
            continue;
        }
        auto t=std::find_if(std::begin(textures),std::end(textures),[&](const auto &i){return name==i.name && type==i.type;});
        if(t==std::end(textures)) fail("Unbound Mellow uniform: "+type+' '+name);
        if(name!="gtexture") declarations+=QString("layout(binding=%1) uniform %2 %3;\n").arg(t->binding).arg(type,name);
    }
    if(!vertex && (ambient || weather) && !declarations.contains("uniform sampler2D depthtex1;"))
        declarations+="layout(binding=5) uniform sampler2D depthtex1;\n";
    static const QRegularExpression varying(R"((?m)^\h*((?:(?:flat|noperspective|smooth|centroid)\h+)*)((?:in|out))\h+(\w+)\h+(\w+)\h*;)");
    auto vary=varying.globalMatch(code);
    qsizetype prev=0;
    QString body;
    while(vary.hasNext()) {
        auto m=vary.next();
        auto name=m.captured(4);
        body+=code.sliced(prev,m.capturedStart()-prev);
        prev=m.capturedEnd();
        if(!vertex && m.captured(2)=="out") fail("Mellow output lacks an explicit location: "+name);
        if(!vertex && !locations.contains(name)) {
            // Shared G-buffer headers declare inputs even for fullscreen
            // fragments. Removing an unmatched declaration lets GLSL reject
            // an actual reference without mistaking same-named local values.
            continue;
        }
        if(vertex && m.captured(2)=="in") fail("Unsupported Mellow vertex stream: "+name);
        if(vertex && !locations.contains(name)) {
            const int id=locations.size()+2;
            locations.insert(name,id);
        }
        body+=QString("layout(location=%1) %2%3 %4 %5;").arg(locations.value(name))
            .arg(m.captured(1),m.captured(2),m.captured(3),name);
    }
    body+=code.sliced(prev);
    body.remove(QRegularExpression(R"(\battribute\s+\w+\s+(?:mc_Entity|at_tangent|mc_midTexCoord)\s*;)"));
    body.replace(QRegularExpression(R"(\bgl_TextureMatrix\s*\[\s*[01]\s*\])"),"mat4(1.0)");
    body.replace(QRegularExpression(R"(\bvoid\s+main\s*\()"),"void qz_packMain(");
    if(!vertex) for(const auto &func:{"texture","textureLod","textureGrad","textureOffset","texelFetch"}) {
        body.replace(QRegularExpression(QString("\\b%1\\s*\\(\\s*gtexture\\s*,").arg(func)),
                     QString("qz_atlas_%1(").arg(func));
        // These pack images have the asset UV convention, unlike framebuffer textures.
        body.replace(QRegularExpression(QString("\\b%1\\s*\\(\\s*(noisetex|gaux4)\\s*,").arg(func)),
                     QString("qz_asset_%1(\\1,").arg(func));
        body.replace(QRegularExpression(QString("\\b%1\\s*\\(").arg(func)),QString("qz_screen_%1(").arg(func));
    }
    if(body.contains(QRegularExpression(R"(\bgtexture\b)"))) fail("Unsupported gtexture use in Mellow shader");
    for(const auto &[name,expr]:QList<std::pair<QString,QString>>{
        {"gl_VertexID","gl_VertexIndex"},{"gl_Vertex","qz_vertex()"},{"gl_MultiTexCoord0","qz_texcoord()"},
        {"gl_MultiTexCoord1","vec4(qz_lightmap,0,1)"},{"gl_Color","qz_vertexColor()"},{"gl_Normal","qz_normal"},
        {"gl_NormalMatrix","mat3(qz_drawModelView)"},{"gl_ModelViewMatrix","qz_drawModelView"},
        {"gl_ProjectionMatrix","qz_drawProjection"},{"ftransform","qz_transform"},
        {"mc_Entity","vec4(qz_material,0,0,0)"},{"mc_midTexCoord","vec2(.5)"},{"at_tangent","qz_tangent"},
        {"gl_FragCoord","qz_fragCoord()"}})
        body.replace(QRegularExpression("\\b"+name+"\\b"),expr);
    QString header=QString("#version 440\n#define QZ_ALPHA %1\n").arg(QString::number(cutoff,'f',3));
    header+=R"glsl(
layout(std140,binding=0) uniform QzWorld {
    mat4 qz_projection, qz_inverseProjection, qz_modelView, qz_inverseModelView;
    mat4 qz_previousProjection, qz_previousModelView, qz_drawProjection, qz_drawModelView;
    vec4 qz_view, qz_clock, qz_camera, qz_previousCamera, qz_eye;
    vec4 qz_sun, qz_shadow, qz_shadowPlayer, qz_sky, qz_fog;
    vec4 qz_weather, qz_light, qz_day, qz_state, qz_misc, qz_hands, qz_entityTint;
};
)glsl";
    if(vertex) {
        if(geometry) header+=R"glsl(
layout(location=0) in vec3 qz_pos;
layout(location=1) in vec3 qz_uvLayer;
layout(location=2) in vec3 qz_normal;
layout(location=3) in vec4 qz_tangent;
layout(location=4) in vec2 qz_lightmap;
layout(location=5) in vec4 qz_tint;
layout(location=6) in float qz_material;
layout(location=7) in float qz_overlay;
layout(location=8) in vec3 qz_meshOffset;
layout(location=0) flat out vec2 qz_tiles;
layout(location=1) flat out vec3 qz_overlayTint;
vec4 qz_vertex(){ return vec4(qz_pos+(qz_meshOffset-qz_eye.xyz),1); }
vec4 qz_texcoord(){ return vec4(qz_uvLayer.xy,0,1); }
vec4 qz_vertexColor(){return qz_overlay>=0. ? vec4(1) : qz_tint;}
vec4 qz_transform(){ return qz_drawProjection*qz_drawModelView*qz_vertex(); }
)glsl";
        else header+=R"glsl(
vec4 qz_vertex() {
    const vec2 xy[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1));
    return vec4(xy[gl_VertexIndex],0,1);
}
vec4 qz_texcoord(){return qz_vertex();}
vec4 qz_transform(){return vec4(qz_vertex().xy*2-1,0,1);}
)glsl";
        body+="\nvoid main(){\n";
        if(geometry) body+="qz_tiles=vec2(qz_uvLayer.z,qz_overlay); qz_overlayTint=qz_tint.rgb;\n";
        body+=R"glsl(
    qz_packMain();
    if(qz_view.w>0.5) {
        gl_Position.y=-gl_Position.y;
        gl_Position.z=(gl_Position.z+gl_Position.w)*0.5;
    }
}
)glsl";
    } else {
        header+=R"glsl(
vec4 qz_fragCoord(){vec4 p=gl_FragCoord;if(qz_view.z>0.5)p.y=qz_view.y-p.y;return p;}
vec2 qz_screenUv(vec2 p){if(qz_view.z>0.5)p.y=1.-p.y;return p;}
vec2 qz_screenGrad(vec2 p){if(qz_view.z>0.5)p.y=-p.y;return p;}
vec4 qz_screen_texture(sampler2D s,vec2 p){return texture(s,qz_screenUv(p));}
vec4 qz_screen_textureLod(sampler2D s,vec2 p,float lod){return textureLod(s,qz_screenUv(p),lod);}
vec4 qz_screen_textureGrad(sampler2D s,vec2 p,vec2 dx,vec2 dy){return textureGrad(s,qz_screenUv(p),qz_screenGrad(dx),qz_screenGrad(dy));}
vec4 qz_screen_texelFetch(sampler2D s,ivec2 p,int lod){if(qz_view.z>0.5)p.y=textureSize(s,lod).y-p.y-1;return texelFetch(s,p,lod);}
#define qz_screen_textureOffset(s,p,o) (qz_view.z>0.5 ? textureOffset(s,qz_screenUv(p),ivec2((o).x,-(o).y)) : textureOffset(s,p,o))
#define qz_asset_texture texture
#define qz_asset_textureLod textureLod
#define qz_asset_textureGrad textureGrad
#define qz_asset_textureOffset textureOffset
#define qz_asset_texelFetch texelFetch
)glsl";
        if(geometry) {
            header+=R"glsl(
layout(location=0) flat in vec2 qz_tiles;
layout(location=1) flat in vec3 qz_overlayTint;
layout(binding=8) uniform sampler2DArray qz_bank0;
layout(binding=9) uniform sampler2DArray qz_bank1;
vec4 qz_atlas_textureGrad(vec2 p,vec2 dx,vec2 dy){
    vec4 pix = qz_tiles.x<256.
        ?textureGrad(qz_bank0,vec3(p,qz_tiles.x),dx,dy)
        :textureGrad(qz_bank1,vec3(p,qz_tiles.x-256.),dx,dy);
    if(qz_tiles.y>=0.) {
        vec4 grass=textureGrad(qz_bank0,vec3(p,qz_tiles.y),dx,dy);
        pix.rgb=mix(pix.rgb,grass.rgb*qz_overlayTint,grass.a);
    }
    return pix;
}
vec4 qz_atlas_texture(vec2 p){return qz_atlas_textureGrad(p,dFdx(p),dFdy(p));}
layout(location=1) out vec4 qz_depth;
)glsl";
        }
        body+="\nvoid main(){";
        if(water || ambient || weather) {
            // Test the opaque window depth snapshot in native texel order.
            // Water still uses the hardware depth test for nearer water faces.
            body+="if(gl_FragCoord.z>texelFetch(depthtex1,ivec2(gl_FragCoord.xy),0).r) discard;";
        }
        body+="qz_packMain();";
        if(water || ambient || weather) body+="Color.rgb*=Color.a;";
        if(geometry) body+=(ambient || weather)?"qz_depth=vec4(0);":"qz_depth=vec4(gl_FragCoord.z,0,0,1);";
        body+="}\n";
    }
    if(weather && !vertex)
        header.replace("vec4 pix = qz_tiles.x<256.", "p=fract(p); vec4 pix = qz_tiles.x<256.");
    return header+declarations+"#line 1\n"+body;
}

} // namespace

std::shared_ptr<const WorldPack> loadWorldPack(const QString &path,const Source &source,std::stop_token stop) {
    // This fixed profile was audited with the shipped options. Enable only
    // that exact archive until the broader properties/option ABI is supported.
    QFile file(path);
    QCryptographicHash digest(QCryptographicHash::Sha256);
    if(!file.open(QIODevice::ReadOnly)) return {};
    while(!file.atEnd()) {
        checkStop(stop);
        const auto bytes=file.read(256*1024);
        if(bytes.isEmpty()) return {};
        digest.addData(bytes);
    }
    if(digest.result().toHex()!="6bc01807b1b7792d9bbbebea33dae7d8ee7154d505e8209ae288246b8d9dcc81") return {};
    auto world=std::make_shared<WorldPack>();
    world->noise=source.image("img/cloud_noise+normal.png");
    world->water=source.image("img/water.png");
    const auto tool=compiler();
    QTemporaryDir temp;
    if(!temp.isValid()) fail("Could not stage Mellow world shaders");
    const QDeadlineTimer deadline(45000);
    for(const auto &name:QStringList{"gbuffers_terrain","gbuffers_water","gbuffers_entities",
                                    "gbuffers_textured_lit","quartz_ambient_particles","gbuffers_weather","gbuffers_hand","deferred1",
                                    "composite2","composite3","composite4","composite5","composite6",
                                    "composite7","composite8","final"}) {
        const bool ambient=name=="quartz_ambient_particles";
        const bool geometry=ambient || name.startsWith("gbuffers_");
        const QString sourceName=ambient?QString("gbuffers_textured_lit"):name;
        const auto vName="world0/"+sourceName+".vsh", fName="world0/"+sourceName+".fsh";
        auto v=preprocess(source.shader(vName,true),vName,stop);
        auto f=preprocess(source.shader(fName,true),fName,stop);
        WorldProgram program;
        program.name=name;
        static const QRegularExpression targets(R"(/\*\s*DRAWBUFFERS:([014]+)\s*\*/)");
        auto target=targets.match(f);
        if(target.hasMatch()) for(auto digit:target.captured(1)) program.targets.append(digit.digitValue());
        if(program.targets.isEmpty() && name!="final") fail("Missing Mellow output mappings: "+name);
        if(program.targets.size()>2 || (geometry && program.targets!=QList<int>{0})) fail("Unexpected Mellow output mappings: "+name);
        QHash<QString,int> varyings;
        const bool water=name=="gbuffers_water", weather=name=="gbuffers_weather";
        const float cutoff=water?.005f:.1f;
        qInfo()<<"Baking"<<name;
        auto vt=translateWorld(std::move(v),true,geometry,water,ambient,weather,cutoff,varyings);
        auto ft=translateWorld(std::move(f),false,geometry,water,ambient,weather,cutoff,varyings);
        program.vertex=bake(tool,name+".vert",vt,temp,deadline,stop);
        program.fragment=bake(tool,name+".frag",ft,temp,deadline,stop);
        const auto inputs=program.fragment.description().inputVariables();
        const auto outputs=program.vertex.description().outputVariables();
        for(const auto &input:inputs)
            if(!std::any_of(outputs.cbegin(),outputs.cend(),[&](const auto &out){
                return out.location==input.location && out.type==input.type;
            })) fail("Mellow varyings disagree: "+name+'/'+QString::fromUtf8(input.name));
        if(program.fragment.description().outputVariables().size()!=(geometry?2:std::max<qsizetype>(1,program.targets.size())))
            fail("Mellow fragment output count disagrees: "+name);
        world->programs.insert(name,std::move(program));
    }
    qInfo()<<"Mellow default Overworld shaders compiled:"<<world->programs.size()<<"programs";
    return world;
}

} // namespace Post
