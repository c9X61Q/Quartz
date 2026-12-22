#pragma once

#include "shader_pack.hpp"
#include "shader_scene_trace.hpp"
#include <QMatrix4x4>
#include <QTimer>
#include <array>
#include <cmath>
#include <numbers>

namespace Post {

struct MeshInput {
    float position[3],uvLayer[3],normal[3],tangent[4],lightmap[2],tint[4],material,overlay;
    static QRhiVertexInputLayout layout() {
        QRhiVertexInputLayout layout;
        using A=QRhiVertexInputAttribute;
        layout.setBindings({{sizeof(MeshInput)},{3*sizeof(float),QRhiVertexInputBinding::PerInstance}});
        layout.setAttributes({
            {0,0,A::Float3,offsetof(MeshInput,position)}, {0,1,A::Float3,offsetof(MeshInput,uvLayer)},
            {0,2,A::Float3,offsetof(MeshInput,normal)}, {0,3,A::Float4,offsetof(MeshInput,tangent)},
            {0,4,A::Float2,offsetof(MeshInput,lightmap)}, {0,5,A::Float4,offsetof(MeshInput,tint)},
            {0,6,A::Float,offsetof(MeshInput,material)}, {0,7,A::Float,offsetof(MeshInput,overlay)},{1,8,A::Float3,0}
        });
        return layout;
    }
};

class WorldPipeline {
public:
    enum Draw {Terrain, Water, Entities, Particles, AmbientParticles, Weather, Hand, DrawCount};

private:
    using Binding=QRhiShaderResourceBinding;
    using P=QRhiGraphicsPipeline;
    using RT=QRhiTextureRenderTarget;
    using Tex=QRhiTexture;
    struct Target {
        std::unique_ptr<QRhiRenderPassDescriptor> descriptor;
        std::unique_ptr<RT> rt;
        bool create(QRhi *gpu,std::initializer_list<Tex*> textures,QRhiRenderBuffer *depth=nullptr,RT::Flags flags={}) {
            QList<QRhiColorAttachment> colors;
            for(auto *texture:textures) colors.append(QRhiColorAttachment(texture));
            QRhiTextureRenderTargetDescription desc;
            desc.setColorAttachments(colors.cbegin(),colors.cend());
            desc.setDepthStencilBuffer(depth);
            rt.reset(gpu->newTextureRenderTarget(desc,flags));
            descriptor.reset(rt->newCompatibleRenderPassDescriptor());
            rt->setRenderPassDescriptor(descriptor.get());
            return rt->create();
        }
    };
    struct Stage {
        std::unique_ptr<QRhiShaderResourceBindings> bindings;
        std::unique_ptr<P> pipeline;
        RT *target=nullptr;
    };
    struct Frame {
        // mat4 storage in QMatrix4x4::constData() is column-major std140.
        float projection[16],inverseProjection[16],model[16],inverseModel[16];
        float previousProjection[16],previousModel[16],drawProjection[16],drawModel[16];
        float view[4],clock[4],camera[4],previousCamera[4],eye[4];
        float sun[4],shadow[4],shadowPlayer[4],sky[4],fog[4];
        float weather[4],light[4],day[4],state[4],misc[4],hands[4],entityTint[4];
    };
    static_assert(sizeof(Frame)==16*(8*4+17));
    QRhi *gpu;
    std::shared_ptr<const Pack> pack;
    QSize size;
    std::unique_ptr<Tex> color0[2],color1[2],history,depthMain,depthOpaque,noise,water;
    std::unique_ptr<QRhiRenderBuffer> depth;
    std::unique_ptr<QRhiBuffer> frame,handFrame;
    std::unique_ptr<QRhiSampler> screenSampler,mipSampler,depthSampler,noiseSampler;
    Target clearColor,clearDepth,clearHistory,clearBloom[2];
    Target opaque,translucent,deferred,writeBloom[2],writeScene,tonemap;
    std::unique_ptr<QRhiRenderPassDescriptor> outputDescriptor;
    std::array<Stage,DrawCount> scenes;
    Stage deferredStage,finalStage;
    std::array<Stage,7> composites;
    QRhiTexture *banks[2]{};
    QRhiSampler *atlasSampler=nullptr;
    QMatrix4x4 prevProjection,prevView;
    QVector3D prevEye;
    float outdoors=1,height=0,wetness=0,precipitation=0;
    bool initialized=false,wasOutside=true;
    int submitted=0;
    QString tracePath=qEnvironmentVariable("QUARTZ_MELLOW_TRACE");
    inline static unsigned traceSerial=0;
    unsigned traceRun=tracePath.isEmpty()?0:++traceSerial;

    bool tex(std::unique_ptr<Tex> &texture,Tex::Format format,Tex::Flags flags,QSize dimensions) {
        texture.reset(gpu->newTexture(format,dimensions,1,flags));
        return texture->create();
    }
    bool sampler(std::unique_ptr<QRhiSampler> &result,QRhiSampler::Filter filter,QRhiSampler::Filter mip,QRhiSampler::AddressMode mode) {
        result.reset(gpu->newSampler(filter,filter,mip,mode,mode));
        return result->create();
    }
    static P::TargetBlend blend(bool additive=false) {
        P::TargetBlend b;
        b.enable=true;
        b.srcColor=P::One;
        b.dstColor=additive?P::One:P::OneMinusSrcAlpha;
        b.srcAlpha=P::One;
        b.dstAlpha=additive?P::One:P::OneMinusSrcAlpha;
        return b;
    }
    struct Inputs {
        Tex *color=nullptr,*bloom=nullptr,*depth0=nullptr,*depth1=nullptr;
        bool mip=false;
    };
    bool stage(Stage &s,const QString &name,QRhiRenderTarget *target,Inputs in,bool geometry=false,
               bool hand=false,bool transparent=false,bool additive=false) {
        const auto &program=pack->world->programs[name];
        QMap<int,Binding::StageFlags> active;
        auto addSamplers=[&](const QShader &shader,Binding::StageFlag stage) {
            for(const auto &sampler:shader.description().combinedImageSamplers()) active[sampler.binding]|=stage;
        };
        addSamplers(program.vertex,Binding::VertexStage);
        addSamplers(program.fragment,Binding::FragmentStage);
        QList<Binding> bindings{Binding::uniformBuffer(0,Binding::VertexStage|Binding::FragmentStage,
                                                       hand?handFrame.get():frame.get())};
        struct Sample {Tex *texture;QRhiSampler *sampler;};
        const Sample textureInputs[]{
            {nullptr,nullptr},{in.color,in.mip?mipSampler.get():screenSampler.get()},
            {in.bloom,screenSampler.get()},{history.get(),screenSampler.get()},
            {in.depth0,depthSampler.get()},{in.depth1,depthSampler.get()},
            {noise.get(),noiseSampler.get()},{water.get(),noiseSampler.get()},
            {banks[0],atlasSampler},{banks[1],atlasSampler}
        };
        for(auto i=active.cbegin();i!=active.cend();++i) {
            const int binding=i.key();
            if(binding<=0 || binding>=int(std::size(textureInputs)) || !textureInputs[binding].texture) {
                qWarning()<<"Mellow missing pass input"<<name<<binding;
                return false;
            }
            bindings.append(Binding::sampledTexture(binding,i.value(),textureInputs[binding].texture,textureInputs[binding].sampler));
        }
        s.bindings.reset(gpu->newShaderResourceBindings());
        s.bindings->setBindings(bindings.cbegin(),bindings.cend());
        if(!s.bindings->create()) return false;
        s.pipeline.reset(gpu->newGraphicsPipeline());
        s.pipeline->setShaderStages({{QRhiShaderStage::Vertex,program.vertex},{QRhiShaderStage::Fragment,program.fragment}});
        s.pipeline->setShaderResourceBindings(s.bindings.get());
        s.pipeline->setRenderPassDescriptor(target->renderPassDescriptor());
        s.pipeline->setSampleCount(target->sampleCount());
        if(geometry) {
            s.pipeline->setVertexInputLayout(MeshInput::layout());
            s.pipeline->setDepthTest(true);
            s.pipeline->setDepthWrite(name!="quartz_ambient_particles" && name!="gbuffers_weather");
            // Qt 6.8 OpenGL applies the first blend state to every attachment.
            // Water emits premultiplied color and a depth value with alpha 1.
            auto b=transparent?blend():P::TargetBlend{};
            s.pipeline->setTargetBlends({b,b});
        } else if(target->resourceType()==QRhiResource::TextureRenderTarget &&
                  static_cast<RT*>(target)->description().colorAttachmentCount()==2) {
            s.pipeline->setTargetBlends({P::TargetBlend{},P::TargetBlend{}});
        } else if(additive) s.pipeline->setTargetBlends({blend(true)});
        if(!s.pipeline->create()) {
            qWarning()<<"Mellow could not create graphics pipeline"<<name;
            return false;
        }
        if(target->resourceType()==QRhiResource::TextureRenderTarget) s.target=static_cast<RT*>(target);
        return true;
    }
    static void matrix(float *out,const QMatrix4x4 &m) {std::copy_n(m.constData(),16,out);}
    static void vector(float *out,QVector3D v) {out[0]=v.x();out[1]=v.y();out[2]=v.z();}

    void clear(QRhiCommandBuffer *cb,Target &t,const QColor &color) {
        cb->beginPass(t.rt.get(),color,{1,0});
        cb->endPass();
    }
    void fullscreen(QRhiCommandBuffer *cb,Stage &s,QRhiRenderTarget *target=nullptr) {
        cb->beginPass(target?target:s.target,Qt::black,{1,0});
        cb->setGraphicsPipeline(s.pipeline.get());
        cb->setShaderResources(s.bindings.get());
        cb->setViewport({0,0,float(size.width()),float(size.height())});
        cb->draw(6);
        cb->endPass();
    }

    void trace(QRhiCommandBuffer *cb,Tex *texture,const QString &name,int frameIndex=7) const {
        if(!traceRun || submitted!=frameIndex) return;
        const QString stem=QDir(tracePath).filePath(QString::number(traceRun)+'-'+name);
        readSceneTexture(gpu,cb,texture,stem);
    }

public:
    WorldPipeline(QRhi *rhi,std::shared_ptr<const Pack> selection):gpu(rhi),pack(std::move(selection)) {}
    bool matches(const std::shared_ptr<const Pack> &selection,QRhiRenderTarget *output) const {
        return pack==selection && size==output->pixelSize() && outputDescriptor->isCompatible(output->renderPassDescriptor());
    }
    bool create(QRhiRenderTarget *output,const std::array<Tex*,2> &atlas,QRhiSampler *atlasSampling) {
        size=output->pixelSize();
        banks[0]=atlas[0];banks[1]=atlas[1];atlasSampler=atlasSampling;
        auto colorFlags=Tex::RenderTarget|Tex::UsedAsTransferSource;
        for(int i=0;i<2;++i) {
            if(!tex(color0[i],Tex::RGBA16F,colorFlags|Tex::MipMapped|Tex::UsedWithGenerateMips,size) ||
               !tex(color1[i],Tex::RGBA16F,colorFlags,size)) return false;
        }
        if(!tex(history,Tex::RGBA16F,colorFlags,size) || !tex(depthMain,Tex::R32F,colorFlags,size) ||
           !tex(depthOpaque,Tex::R32F,Tex::UsedAsTransferSource,size) ||
           !tex(noise,Tex::RGBA8,{},pack->world->noise.size()) ||
           !tex(water,Tex::RGBA8,{},pack->world->water.size())) return false;
        // Both passes clear native depth. Water explicitly tests the opaque
        // R32F snapshot; native depth rejects water behind other water faces.
        depth.reset(gpu->newRenderBuffer(QRhiRenderBuffer::DepthStencil,size));
        frame.reset(gpu->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,sizeof(Frame)));
        handFrame.reset(gpu->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,sizeof(Frame)));
        if(!depth->create() || !frame->create() || !handFrame->create()) return false;
        if(!sampler(screenSampler,QRhiSampler::Linear,QRhiSampler::None,QRhiSampler::ClampToEdge) ||
           !sampler(mipSampler,QRhiSampler::Linear,QRhiSampler::Linear,QRhiSampler::ClampToEdge) ||
           !sampler(depthSampler,QRhiSampler::Nearest,QRhiSampler::None,QRhiSampler::ClampToEdge) ||
           !sampler(noiseSampler,QRhiSampler::Linear,QRhiSampler::None,QRhiSampler::Repeat)) return false;
        for(int i=0;i<2;++i)
            if(!clearBloom[i].create(gpu,{color1[i].get()}) ||
               !writeBloom[i].create(gpu,{color1[i].get()},nullptr,RT::PreserveColorContents)) return false;
        if(!clearColor.create(gpu,{color0[0].get()}) || !clearDepth.create(gpu,{depthMain.get()}) ||
           !clearHistory.create(gpu,{history.get()}) ||
           !opaque.create(gpu,{color0[0].get(),depthMain.get()},depth.get(),RT::PreserveColorContents) ||
           !translucent.create(gpu,{color0[1].get(),depthMain.get()},depth.get(),RT::PreserveColorContents) ||
           !deferred.create(gpu,{color0[1].get()}) || !writeScene.create(gpu,{color0[0].get()}) ||
           !tonemap.create(gpu,{color0[1].get(),history.get()})) return false;
        outputDescriptor.reset(output->renderPassDescriptor()->newCompatibleRenderPassDescriptor());
        if(!outputDescriptor) return false;
        const Inputs mesh{nullptr,nullptr,depthOpaque.get(),depthOpaque.get()};
        if(!stage(scenes[Terrain],"gbuffers_terrain",opaque.rt.get(),mesh,true) ||
           !stage(scenes[Entities],"gbuffers_entities",opaque.rt.get(),mesh,true) ||
           !stage(scenes[Particles],"gbuffers_textured_lit",opaque.rt.get(),mesh,true) ||
           !stage(scenes[AmbientParticles],"quartz_ambient_particles",translucent.rt.get(),mesh,true,false,true) ||
           !stage(scenes[Hand],"gbuffers_hand",opaque.rt.get(),mesh,true,true) ||
           !stage(scenes[Weather],"gbuffers_weather",translucent.rt.get(),mesh,true,false,true) ||
           !stage(scenes[Water],"gbuffers_water",translucent.rt.get(),mesh,true,false,true) ||
           !stage(deferredStage,"deferred1",deferred.rt.get(),{color0[0].get(),nullptr,depthMain.get(),depthOpaque.get()})) return false;
        Tex *main=color0[1].get(),*lastBloom=nullptr;
        for(int index=0;index<5;++index) {
            int layer=index%2;
            if(!stage(composites[index],"composite"+QString::number(index+2),writeBloom[layer].rt.get(),
                      {main,lastBloom,depthMain.get(),depthOpaque.get(),index==0},false,false,false,index>=3)) return false;
            lastBloom=color1[layer].get();
        }
        if(!stage(composites[5],"composite7",writeScene.rt.get(),{main,lastBloom,depthMain.get(),depthOpaque.get()}) ||
           !stage(composites[6],"composite8",tonemap.rt.get(),{color0[0].get(),lastBloom,depthMain.get(),depthOpaque.get()}) ||
           !stage(finalStage,"final",output,{color0[1].get(),lastBloom,depthMain.get(),depthOpaque.get()})) return false;
        return true;
    }

    void begin(QRhiCommandBuffer *cb,QRhiResourceUpdateBatch *updates,const QMatrix4x4 &projection,
               const QMatrix4x4 &view,const QMatrix4x4 &handProjection,const QMatrix4x4 &handView,
               QVector3D camera,QVector3D localEye,float farPlane,float elapsed,float frameTime,int frameCounter,
               int ticks,int medium,float skyLight,float heldLight,int heldItem,QVector3D fogColor,float rain,float thunder,float biomePrecipitation) {
        if(!initialized) {
            prevEye=camera;prevProjection=projection;prevView=view;height=camera.y();
            precipitation=biomePrecipitation;
            wasOutside=skyLight>.21f;
            outdoors=float(wasOutside);
            updates->uploadTexture(noise.get(),pack->world->noise);
            updates->uploadTexture(water.get(),pack->world->water);
            clear(cb,clearHistory,Qt::black);
            trace(cb,history.get(),"history-reset",0);
            for(auto &t:clearBloom) clear(cb,t,Qt::black);
            // Prior to the first opaque render there is no earlier depth.
            clear(cb,clearDepth,Qt::white);
            auto copy=gpu->nextResourceUpdateBatch();
            copy->copyTexture(depthOpaque.get(),depthMain.get());
            cb->resourceUpdate(copy);
            initialized=true;
        }
        const float time=float(ticks%24000), t=time/24000.f, d=t-.25f;
        const float raw=(d*2.f+.5f-.5f*std::cos(std::numbers::pi_v<float>*d))/3.f;
        const float angle=raw<.75f?raw+.25f:raw-.75f;
        const float rad=angle*2*std::numbers::pi_v<float>;
        auto sun=QVector3D(-std::sin(rad),std::cos(rad),0).normalized();
        const auto shadow=sun*(sun.y()>=0?1.f:-1.f);
        const float rest=std::clamp(std::abs(std::sin(t*2*std::numbers::pi_v<float>))*2.f,0.f,1.f);
        const float night=time>=12000?rest:0.f,day=time<12000?rest:0.f;
        float sunset=(1-night-day)*float(int(time/8000)%2),sunrise=(1-night-day)*(1-std::ceil(sunset));
        wasOutside=skyLight>.21f;
        const float dt=std::clamp(frameTime,0.f,.25f);
        outdoors=std::lerp(outdoors,float(wasOutside),1.f-std::exp(-dt*2.f));
        height=std::lerp(height,camera.y(),1.f-std::exp(-dt));
        Frame data{};
        matrix(data.projection,projection);matrix(data.inverseProjection,projection.inverted());
        matrix(data.model,view);matrix(data.inverseModel,view.inverted());
        matrix(data.previousProjection,prevProjection);matrix(data.previousModel,prevView);
        matrix(data.drawProjection,projection);matrix(data.drawModel,view);
        vector(data.camera,camera);vector(data.previousCamera,prevEye);vector(data.eye,localEye);
        vector(data.sun,view.mapVector(sun));vector(data.shadow,view.mapVector(shadow));vector(data.shadowPlayer,shadow);
        const QVector3D skyColor{143/255.f,188/255.f,248/255.f};
        vector(data.sky,skyColor);vector(data.fog,medium || rain>0?fogColor:skyColor);
        wetness=std::lerp(wetness,rain,1.f-std::exp2(-dt/(rain>wetness?30.f:100.f)));
        precipitation=std::lerp(precipitation,biomePrecipitation,1.f-std::exp2(-dt/150.f));
        data.weather[0]=rain;data.weather[1]=thunder;data.weather[2]=wetness;data.weather[3]=precipitation;
        data.view[0]=size.width();data.view[1]=size.height();
        data.view[2]=gpu->isYUpInFramebuffer()?0:1;data.view[3]=gpu->isYUpInNDC()?0:1;
        data.clock[0]=std::fmod(elapsed,3600.f);data.clock[1]=std::max(frameTime,.00001f);
        data.clock[2]=frameCounter;data.clock[3]=ticks/24000;
        data.light[0]=.5f;
        data.day[0]=sunrise;data.day[1]=day;data.day[2]=sunset;data.day[3]=night;
        data.state[0]=height;data.state[1]=outdoors;data.state[3]=medium;
        data.state[2]=(sunrise+night+1.f+rain+float(medium*30))*(medium==1?1.f:outdoors);
        data.misc[0]=angle;data.misc[2]=.05f;data.misc[3]=farPlane;
        data.hands[0]=heldLight;data.hands[1]=heldItem;
        updates->updateDynamicBuffer(frame.get(),0,sizeof(data),&data);
        matrix(data.drawProjection,handProjection);matrix(data.drawModel,handView);
        vector(data.eye,{});
        updates->updateDynamicBuffer(handFrame.get(),0,sizeof(data),&data);
        prevEye=camera;prevProjection=projection;prevView=view;
        clear(cb,clearColor,Qt::transparent);
        clear(cb,clearDepth,Qt::white);
        cb->beginPass(opaque.rt.get(),Qt::black,{1,0},updates);
    }
    void use(QRhiCommandBuffer *cb,Draw draw) {
        const auto &s=scenes[draw];
        cb->setGraphicsPipeline(s.pipeline.get());
        cb->setShaderResources(s.bindings.get());
        cb->setViewport({0,0,float(size.width()),float(size.height()),0.f,draw==Hand?.09f:1.f});
    }
    void beginTranslucent(QRhiCommandBuffer *cb,const QString &capture) {
        cb->endPass();
        if(!capture.isEmpty()) {
            readSceneTexture(gpu,cb,color0[0].get(),capture+"/opaque-color");
            readSceneTexture(gpu,cb,depthMain.get(),capture+"/opaque-depth");
        }
        trace(cb,history.get(),"history-in");
        auto copy=gpu->nextResourceUpdateBatch();
        copy->copyTexture(depthOpaque.get(),depthMain.get());
        cb->resourceUpdate(copy);
        trace(cb,depthOpaque.get(),"depth-opaque");
        fullscreen(cb,deferredStage);
        if(!capture.isEmpty()) readSceneTexture(gpu,cb,color0[1].get(),capture+"/deferred-color");
        trace(cb,color0[1].get(),"deferred1");
        cb->beginPass(translucent.rt.get(),Qt::black,{1,0});
    }
    void present(QRhiCommandBuffer *cb,QRhiRenderTarget *output,const QString &capture) {
        if(!capture.isEmpty()) {
            readSceneTexture(gpu,cb,depthMain.get(),capture+"/world-depth");
            readSceneTexture(gpu,cb,color0[1].get(),capture+"/world-color");
        }
        trace(cb,depthMain.get(),"depth-world");
        trace(cb,color0[1].get(),"scene-color0");
        auto updates=gpu->nextResourceUpdateBatch();
        updates->generateMips(color0[1].get());
        cb->resourceUpdate(updates);
        for(size_t i=0;i<composites.size();++i) {
            fullscreen(cb,composites[i]);
            if(i<5) trace(cb,color1[i%2].get(),"bloom"+QString::number(i+2));
            if(i==5) trace(cb,color0[0].get(),"composite7");
        }
        trace(cb,history.get(),"history-prev",6);
        trace(cb,history.get(),"history-color4");
        fullscreen(cb,finalStage,output);
        if(++submitted==1 || submitted==8) qInfo()<<"Mellow Overworld scene and post passes submitted:"<<submitted
                                                  <<"frames;"<<gpu->backendName()<<size;
    }
};

} // namespace Post
