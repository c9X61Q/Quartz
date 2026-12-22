#pragma once

#include <rhi/qrhi.h>
#include <QtCore/private/qzipreader_p.h>
#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QLibraryInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <stop_token>

namespace Post {

struct Program {
    QString name;
    QShader vertex, fragment;
    bool usesDepth=false;
};

struct WorldProgram {
    QString name;
    QShader vertex, fragment;
    QList<int> targets;
};

struct WorldPack {
    QHash<QString,WorldProgram> programs;
    QImage noise, water;
};

struct Pack {
    QString path;
    QList<Program> programs;
    bool usesDepth=false;
    std::shared_ptr<const WorldPack> world;
};

[[noreturn]] inline void fail(const QString &message) {
    throw std::runtime_error(message.toStdString());
}

inline void checkStop(std::stop_token stop) {
    if(stop.stop_requested()) fail("Shader pack loading cancelled");
}

inline bool waitForShaderProcess(QProcess &process, const QDeadlineTimer &deadline, std::stop_token stop) {
    while(process.state()!=QProcess::NotRunning && !deadline.hasExpired() && !stop.stop_requested())
        if(process.waitForFinished(int(std::min<qint64>(30,deadline.remainingTime())))) return true;
    if(process.state()!=QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(1000);
        checkStop(stop);
        return false;
    }
    checkStop(stop);
    return true;
}

class Source {
    static constexpr int maxSource=256*1024;
    QString root;
    std::unique_ptr<QZipReader> zip;
    QHash<QString,qint64> entries;
    QSet<QString> zipDirectories;
    std::stop_token stop;
    bool exists(const QString &name) const {
        return zip?entries.contains(name):QFileInfo::exists(root+'/'+name);
    }
    QByteArray read(const QString &name) const {
        if(zip) {
            auto size=entries.value(name,-1);
            if(size<0 || size>maxSource) fail("Missing or oversized shader file: "+name);
            auto bytes=zip->fileData(name);
            if(bytes.size()!=size || bytes.isNull()) fail("Could not read shader file: "+name);
            return bytes;
        }
        QFileInfo file(root+'/'+name);
        const auto path=file.canonicalFilePath();
        QFile input(path);
        if(!path.startsWith(root+'/') || !file.isFile() || !input.open(QIODevice::ReadOnly))
            fail("Could not read shader file inside pack: "+name);
        auto bytes=input.read(maxSource+1);
        if(bytes.size()>maxSource || input.error()!=QFile::NoError)
            fail("Could not read shader file or size limit exceeded: "+name);
        return bytes;
    }
    QString expand(const QString &name,QSet<QString> &stack,int &budget,bool preserveDirectives=false) const {
        checkStop(stop);
        if(stack.size()>=16 || stack.contains(name)) fail("Recursive or too deeply nested shader include: "+name);
        stack.insert(name);
        auto bytes=read(name);
        budget-=bytes.size();
        if(budget<0) fail("Expanded shader exceeds the size limit: "+name);
        auto source=QString::fromUtf8(bytes);
        if(source.startsWith(QChar(0xfeff))) source.remove(0,1);
        source.replace("\r\n","\n");
        static const QRegularExpression comment(R"re(//[^\n]*|/\*[\s\S]*?\*/)re");
        // Preserve newlines so qsb diagnostics refer to the expanded source.
        auto matches=comment.globalMatch(source);
        QList<QRegularExpressionMatch> comments;
        while(matches.hasNext()) comments.append(matches.next());
        for(auto it=comments.crbegin();it!=comments.crend();++it) {
            auto stripped=it->captured();
            static const QRegularExpression targets(R"((?:DRAWBUFFERS|RENDERTARGETS)\s*:\s*([^*\r\n]+))");
            auto target=targets.match(stripped);
            if(preserveDirectives) continue;
            if(target.hasMatch() && target.captured(1).trimmed()!="0")
                fail("Only DRAWBUFFERS:0 or RENDERTARGETS:0 is supported: "+name);
            stripped.replace(QRegularExpression("[^\\n]")," ");
            source.replace(it->capturedStart(),it->capturedLength(),stripped);
        }
        static const QRegularExpression include(R"re(^\s*#\s*include\s+"([a-zA-Z0-9_./-]+)"\s*$)re");
        static const QRegularExpression directive(R"(^\s*#\s*include\b)");
        auto lines=source.split('\n');
        for(auto &line:lines) {
            auto match=include.match(line);
            if(!match.hasMatch()) {
                if(directive.match(line).hasMatch()) fail("Unsupported shader include in "+name);
                continue;
            }
            auto path=match.captured(1);
            auto entry=QDir::cleanPath(path.startsWith('/')?"shaders"+path:QFileInfo(name).path()+'/'+path);
            if(!entry.startsWith("shaders/")) fail("Shader include leaves shaders/: "+path);
            line=expand(entry,stack,budget,preserveDirectives);
        }
        stack.remove(name);
        return lines.join('\n');
    }
public:
    explicit Source(const QString &path,std::stop_token stopToken):stop(stopToken) {
        const QFileInfo info(path);
        if(info.isDir()) root=info.canonicalFilePath();
        else {
            if(!info.isFile() || info.size()>128*1024*1024) fail("Shader pack ZIP is missing or exceeds 128 MiB");
            zip=std::make_unique<QZipReader>(path);
            const auto files=zip->fileInfoList();
            if(!zip->isReadable() || zip->status()!=QZipReader::NoError || files.size()>8192)
                fail("Could not read shader pack ZIP");
            for(const auto &entry:files) if(entry.filePath.startsWith("shaders/")) {
                checkStop(stop);
                if(entry.isDir) {zipDirectories.insert(entry.filePath);continue;}
                if(!entry.isFile || entries.contains(entry.filePath)) fail("Invalid or duplicate ZIP entry: "+entry.filePath);
                entries.insert(entry.filePath,entry.size);
            }
        }
    }
    bool has(const QString &file) const {return exists("shaders/"+file);}
    QString shader(const QString &file,bool preserveDirectives=false) const {
        QSet<QString> stack;
        int budget=maxSource;
        return expand("shaders/"+file,stack,budget,preserveDirectives);
    }
    QImage image(const QString &file) const {
        auto image=QImage::fromData(read("shaders/"+file),"PNG");
        if(image.isNull() || image.width()>2048 || image.height()>2048) fail("Invalid shader texture: "+file);
        return image.convertToFormat(QImage::Format_RGBA8888);
    }
    void checkLayout() const {
        static const QRegularExpression world(R"(^world-?\d+$)");
        static const QRegularExpression stage(R"(^(gbuffers_|shadow|prepare|deferred|begin|setup)[^/]*\.(?:[vf]sh|csh|gsh)$)");
        QSet<QString> rootStages;
        QHash<QString,QSet<QString>> worldStages;
        const auto inspectStage=[&](const QString &name,QSet<QString> &stages) {
            const auto match=stage.match(name);
            if(match.hasMatch()) stages.insert(match.captured(1));
            if(name.endsWith(".csh")) stages.insert("compute");
            if(name.endsWith(".gsh")) stages.insert("geometry");
            if(name.endsWith(".tcs") || name.endsWith(".tes")) stages.insert("tessellation");
        };
        if(zip) {
            const auto inspectWorld=[&](const QString &path) {
                const auto name=path.section('/',1,1);
                if(world.match(name).hasMatch()) worldStages[name];
            };
            for(const auto &path:zipDirectories) inspectWorld(path);
            for(auto it=entries.keyBegin();it!=entries.keyEnd();++it) {
                const auto path=it->sliced(8); // "shaders/"
                const auto slash=path.indexOf('/');
                if(slash<0) {inspectStage(path,rootStages);continue;}
                const auto name=path.first(slash);
                if(!world.match(name).hasMatch()) continue;
                auto &stages=worldStages[name];
                const auto file=path.sliced(slash+1);
                if(!file.contains('/')) inspectStage(file,stages);
            }
        } else {
            const QDir dir(root+"/shaders");
            for(const auto &name:dir.entryList(QDir::Files)) inspectStage(name,rootStages);
            for(const auto &info:dir.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot)) {
                const auto name=info.fileName();
                if(!world.match(name).hasMatch()) continue;
                auto &stages=worldStages[name];
                const auto path=info.canonicalFilePath();
                if(path.startsWith(root+'/'))
                    for(const auto &file:QDir(path).entryList(QDir::Files)) inspectStage(file,stages);
            }
        }
        const bool dimensionMap=has("dimension.properties");
        const auto supported=QStringLiteral("Quartz supports only fullscreen composite*/final passes directly in shaders/.");
        if(!worldStages.isEmpty() || dimensionMap || !rootStages.isEmpty()) {
            QStringList layout;
            QString dimension;
            if(worldStages.contains("world0")) dimension="world0";
            else if(!worldStages.isEmpty()) {
                auto names=worldStages.keys();
                names.sort();
                dimension=names.constFirst();
            }
            if(!dimension.isEmpty()) layout.append("dimension directory shaders/"+dimension+'/');
            if(dimensionMap) layout.append("shaders/dimension.properties");
            QString message="Unsupported OptiFine shader pack";
            if(!layout.isEmpty()) message+=": "+layout.join(", ");
            message+=".\n"+supported;
            const auto appendStages=[&](const QString &path,const QSet<QString> &stages) {
                QStringList declared;
                for(const auto *family:{"gbuffers_","shadow","prepare","deferred","begin","setup","compute","geometry","tessellation"})
                    if(stages.contains(family)) declared.append(family==QLatin1String("gbuffers_")?"gbuffers_*":family);
                if(!declared.isEmpty()) message+="\nUnsupported stages declared in "+path+": "+declared.join(", ")+'.';
            };
            if(!dimension.isEmpty()) appendStages("shaders/"+dimension+'/',worldStages.value(dimension));
            appendStages("shaders/",rootStages);
            fail(message);
        }
        if(has("shaders.properties")) {
            const auto properties=QString::fromUtf8(read("shaders/shaders.properties")).split('\n');
            for(const auto &line:properties) {
                auto trimmed=line.trimmed();
                if(!trimmed.isEmpty() && !trimmed.startsWith('#') && !trimmed.startsWith('!'))
                    fail("Unsupported OptiFine shader pack: shaders/shaders.properties contains pack settings.\n"+supported);
            }
        }
    }
};

inline QString compiler() {
    if(const auto path=qEnvironmentVariable("QUARTZ_QSB");!path.isEmpty()) return path;
    for(const auto &dir:{QCoreApplication::applicationDirPath(),QLibraryInfo::path(QLibraryInfo::LibraryExecutablesPath),
                         QLibraryInfo::path(QLibraryInfo::BinariesPath)}) {
        const auto path=QDir(dir).filePath("qsb");
        if(QFileInfo(path).isExecutable()) return path;
    }
    auto path=QStandardPaths::findExecutable("qsb");
    if(!path.isEmpty()) return path;
    const QDir app(QCoreApplication::applicationDirPath());
    for(const auto &relative:{"../.local/tools/qsb","tools/usr/lib/qt6/bin/qsb"}) {
        path=app.absoluteFilePath(relative);
        if(QFileInfo(path).isExecutable()) return path;
    }
    fail("Qt Shader Baker (qsb) is required. Set QUARTZ_QSB to its executable path.");
}

inline QShader bake(const QString &tool,const QString &name,const QString &source,const QTemporaryDir &temp,
                    const QDeadlineTimer &deadline,std::stop_token stop) {
    checkStop(stop);
    if(deadline.hasExpired()) fail("Shader compilation timed out: "+name);
    auto input=temp.filePath(name), output=input+".qsb";
    QFile file(input);
    const auto bytes=source.toUtf8();
    if(!file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size()) fail("Could not stage shader: "+name);
    file.close();
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(tool,{"--glsl","330,300es","-o",output,input});
    if(!process.waitForStarted(int(std::min<qint64>(3000,deadline.remainingTime())))) fail("Could not start Qt Shader Baker: "+process.errorString());
    if(!waitForShaderProcess(process,deadline,stop)) fail("Shader compilation timed out: "+name);
    QFile compiled(output);
    if(process.exitStatus()!=QProcess::NormalExit || process.exitCode()!=0 || !compiled.open(QIODevice::ReadOnly))
        fail(name+": "+QString::fromUtf8(process.readAll().left(8192)).trimmed());
    auto shader=QShader::fromSerialized(compiled.readAll());
    if(!shader.isValid()) fail("Invalid Qt shader output: "+name);
    return shader;
}

inline QString translate(QString source,bool vertex,QHash<QString,int> &locations,bool &usesDepth) {
    static const QRegularExpression version(R"((?m)^\h*#\h*version\h+(120|130|140|150|330)(?:\h+compatibility)?\h*$)");
    source.remove(version);
    // Replace complete declarations only. Other uniforms are a load error so
    // packs cannot silently render using nonexistent Minecraft state.
    static const QRegularExpression uniform(R"(\buniform\s+(\w+)\s+(\w+)\s*;)");
    static const QHash<QString,QString> uniforms{
        {"float viewWidth","qz_view.x"},{"float viewHeight","qz_view.y"},
        {"float aspectRatio","(qz_view.x/qz_view.y)"},{"float frameTimeCounter","qz_frame.x"},
        {"float frameTime","qz_frame.y"},{"int frameCounter","int(qz_frame.z)"},
        {"sampler2D colortex0","qz_color"},{"sampler2D gcolor","qz_color"},
        {"sampler2D depthtex0","qz_depth"},{"sampler2D gdepthtex","qz_depth"},
    };
    auto matches=uniform.globalMatch(source);
    QString declarations;
    qsizetype previous=0;
    QString body;
    while(matches.hasNext()) {
        auto match=matches.next();
        auto name=match.captured(2);
        auto value=uniforms.value(match.captured(1)+' '+name);
        if(value.isEmpty()) fail("Unsupported OptiFine uniform: "+name);
        usesDepth|=value=="qz_depth";
        declarations+="#define "+name+' '+value+'\n';
        body+=source.sliced(previous,match.capturedStart()-previous);
        previous=match.capturedEnd();
    }
    body+=source.sliced(previous);
    // Explicit locations keep independent vertex/fragment bakes in agreement.
    static const QRegularExpression varying(R"(\b(varying|in|out)\s+(float|vec[234])\s+(\w+)\s*;)");
    matches=varying.globalMatch(body);
    previous=0;
    source.clear();
    while(matches.hasNext()) {
        auto match=matches.next();
        source+=body.sliced(previous,match.capturedStart()-previous);
        previous=match.capturedEnd();
        const auto direction=match.captured(1);
        if(!vertex && direction=="out") {
            // An explicit layout is left intact; qsb validates it and the
            // reflected output is checked after compilation.
            source+=match.captured(0);
            continue;
        }
        if(vertex && direction=="in")
            fail("Custom fullscreen vertex attributes are not supported");
        const auto name=match.captured(3);
        if(!vertex && !locations.contains(name)) fail("Missing vertex varying: "+name);
        if(!locations.contains(name)) {const int location=locations.size()+1;locations.insert(name,location);}
        source+=QString("layout(location=%1) %2 %3 %4;").arg(locations.value(name))
            .arg(vertex?"out":"in",match.captured(2),name);
    }
    source+=body.sliced(previous);
    source.replace(QRegularExpression(R"(\bgl_TexCoord\s*\[\s*0\s*\])"),"qz_texCoord");
    source.replace(QRegularExpression(R"(\bgl_TextureMatrix\s*\[\s*0\s*\])"),"mat4(1.0)");
    bool legacyOutput=source.contains(QRegularExpression(R"(\bgl_FragColor\b|\bgl_FragData\s*\[\s*0\s*\])"));
    source.replace(QRegularExpression(R"(\bgl_FragColor\b|\bgl_FragData\s*\[\s*0\s*\])"),"qz_result");
    const QList<std::pair<QString,QString>> replacements{
        {"gl_VertexID","gl_VertexIndex"},{"gl_Vertex","qz_vertex()"},{"gl_MultiTexCoord0","qz_vertex()"},{"gl_Color","vec4(1.0)"},
        {"gl_ModelViewProjectionMatrix","qz_projection"},{"gl_ProjectionMatrix","qz_projection"},
        {"gl_ModelViewMatrix","mat4(1.0)"},{"ftransform","qz_transform"},{"gl_FragCoord","qz_fragCoord()"},
        {"texture2D","qz_sample"},{"texture","qz_sample"},{"texture2DLod","qz_lod"},
        {"textureLod","qz_lod"},{"texelFetch","qz_fetch"},
    };
    for(const auto &[from,to]:replacements) source.replace(QRegularExpression("\\b"+from+"\\b"),to);
    QString header=R"glsl(#version 440
layout(std140,binding=0) uniform QzFrame {
    vec4 qz_view;
    vec4 qz_frame;
};
layout(binding=1) uniform sampler2D qz_color;
layout(binding=2) uniform sampler2D qz_depth;

vec2 qz_uv(vec2 uv) {
    return vec2(uv.x, qz_view.z > 0.5 ? 1.0-uv.y : uv.y);
}
vec4 qz_sample(sampler2D s, vec2 uv) { return texture(s,qz_uv(uv)); }
vec4 qz_lod(sampler2D s, vec2 uv, float lod) { return textureLod(s,qz_uv(uv),lod); }
vec4 qz_fetch(sampler2D s, ivec2 pixel, int lod) {
    if(qz_view.z > 0.5) pixel.y=textureSize(s,lod).y-1-pixel.y;
    return texelFetch(s,pixel,lod);
}
)glsl";
    if(vertex) {
        header+=R"glsl(
layout(location=0) out vec4 qz_texCoord;
const mat4 qz_projection=mat4(2,0,0,0, 0,2,0,0, 0,0,1,0, -1,-1,0,1);
vec4 qz_vertex() {
    const vec2 corners[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1));
    return vec4(corners[gl_VertexIndex],0,1);
}
vec4 qz_transform() { return qz_projection*qz_vertex(); }
)glsl";
        source.replace(QRegularExpression(R"(\bvoid\s+main\s*\()"),"void qz_main(");
        source+=R"glsl(
void main() {
    qz_texCoord=qz_vertex();
    qz_main();
    if(qz_view.w > 0.5) {
        gl_Position.y=-gl_Position.y;
        gl_Position.z=(gl_Position.z+gl_Position.w)*0.5;
    }
}
)glsl";
    } else {
        header+=R"glsl(
layout(location=0) in vec4 qz_texCoord;
vec4 qz_fragCoord() {
    vec4 coord=gl_FragCoord;
    if(qz_view.z > 0.5) coord.y=qz_view.y-coord.y;
    return coord;
}
)glsl";
        if(legacyOutput) header+="layout(location=0) out vec4 qz_result;\n";
    }
    return header+declarations+"#line 1\n"+source;
}

std::shared_ptr<const WorldPack> loadWorldPack(const QString &path,const Source &source,std::stop_token stop);

inline std::shared_ptr<const Pack> load(const QString &path,std::stop_token stop={}) {
    checkStop(stop);
    Source source(path,stop);
    if(source.has("world0/final.fsh")) if(auto world=loadWorldPack(path,source,stop)) {
        auto pack=std::make_shared<Pack>();
        pack->path=QFileInfo(path).absoluteFilePath();
        pack->world=std::move(world);
        return pack;
    }
    source.checkLayout();
    QStringList programs;
    for(int i=0;i<100;++i) {
        auto name=i==0?QString("composite"):"composite"+QString::number(i);
        if(source.has(name+".vsh") || source.has(name+".fsh")) programs.append(name);
    }
    if(!source.has("final.vsh") || !source.has("final.fsh")) fail("Shader pack needs shaders/final.vsh and shaders/final.fsh");
    programs.append("final");
    if(programs.size()>8) fail("Shader pack supports at most seven composite passes and final");
    auto tool=compiler();
    QTemporaryDir temp;
    if(!temp.isValid()) fail("Could not create shader compilation directory");
    auto pack=std::make_shared<Pack>();
    pack->path=QFileInfo(path).absoluteFilePath();
    static const QRegularExpression settings(
        R"(\bconst\s+(?:bool|int|float|vec[234])\s+\w*(?:MipmapEnabled|Clear|ClearColor|Format|Resolution|Distance)\s*=)");
    const QDeadlineTimer deadline(10000);
    for(const auto &name:programs) {
        checkStop(stop);
        Program program{name,{},{}};
        // Nonzero outputs are also rejected from reflection after compilation.
        if(!source.has(name+".vsh") || !source.has(name+".fsh")) fail("Missing stage for "+name);
        auto fragment=source.shader(name+".fsh");
        auto vertex=source.shader(name+".vsh");
        if(settings.match(fragment).hasMatch() || settings.match(vertex).hasMatch())
            fail("Unsupported OptiFine buffer or shadow setting in "+name);
        QHash<QString,int> locations;
        vertex=translate(vertex,true,locations,program.usesDepth);
        fragment=translate(fragment,false,locations,program.usesDepth);
        program.vertex=bake(tool,name+".vert",vertex,temp,deadline,stop);
        program.fragment=bake(tool,name+".frag",fragment,temp,deadline,stop);
        auto outputs=program.fragment.description().outputVariables();
        if(outputs.size()!=1 || outputs.constFirst().location!=0 || outputs.constFirst().type!=QShaderDescription::Vec4)
            fail("Only one vec4 fragment output at location zero is supported: "+name);
        auto vertexOutputs=program.vertex.description().outputVariables();
        for(const auto &input:program.fragment.description().inputVariables()) {
            if(!std::any_of(vertexOutputs.cbegin(),vertexOutputs.cend(),[&](const auto &out){
                return out.location==input.location && out.type==input.type;
            })) fail("Vertex and fragment varyings disagree in "+name+": "+QString::fromUtf8(input.name));
        }
        pack->usesDepth|=program.usesDepth;
        pack->programs.append(std::move(program));
    }
    return pack;
}

} // namespace Post
