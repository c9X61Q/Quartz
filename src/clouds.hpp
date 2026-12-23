#pragma once
#include "daylight.hpp"
#include "immersion.hpp"
#include "weather.hpp"
#include <QMatrix4x4>
#include <rhi/qrhi.h>

class Clouds {
    using Pipeline=QRhiGraphicsPipeline;
    struct Frame {
        float vp[16],offset[4],pattern[4],tintDistance[4],fog[4];
    };
    std::unique_ptr<QRhiBuffer> uniform;
    std::unique_ptr<QRhiTexture> texture;
    std::unique_ptr<QRhiSampler> sampler;
    std::unique_ptr<QRhiShaderResourceBindings> bindings;
    std::unique_ptr<Pipeline> fast,depth,shaded;
    bool uploaded=false;
public:
    void prepare(QRhi *gpu,QRhiRenderTarget *target,QRhiRenderPassDescriptor *descriptor,
                 const QImage &image,const QShader &vs,const QShader &fs,bool depthOutput) {
        if(!uniform) {
            uniform.reset(gpu->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,sizeof(Frame)));
            texture.reset(gpu->newTexture(QRhiTexture::RGBA8,image.size()));
            sampler.reset(gpu->newSampler(QRhiSampler::Nearest,QRhiSampler::Nearest,QRhiSampler::None,
                                          QRhiSampler::Repeat,QRhiSampler::Repeat));
            if(!uniform->create() || !texture->create() || !sampler->create()) qFatal("Cloud resources failed");
            using B=QRhiShaderResourceBinding;
            bindings.reset(gpu->newShaderResourceBindings());
            bindings->setBindings({B::uniformBuffer(0,B::VertexStage|B::FragmentStage,uniform.get()),
                B::sampledTexture(1,B::FragmentStage,texture.get(),sampler.get())});
            if(!bindings->create()) qFatal("Cloud bindings failed");
        }
        auto pipeline=[&](bool write,bool color) {
            std::unique_ptr<Pipeline> p(gpu->newGraphicsPipeline());
            p->setShaderStages({{QRhiShaderStage::Vertex,vs},{QRhiShaderStage::Fragment,fs}});
            p->setShaderResourceBindings(bindings.get());
            p->setDepthTest(true);
            p->setDepthWrite(write);
            p->setDepthOp(Pipeline::LessOrEqual);
            // Some GL drivers round depth differently when color writes are
            // disabled. Allow the color pass to recover the same surface.
            if(!write) p->setDepthBias(-2);
            p->setSampleCount(target->sampleCount());
            p->setRenderPassDescriptor(descriptor);
            Pipeline::TargetBlend blend;
            if(!color) blend.colorWrite={};
            blend.enable=color;
            blend.srcColor=Pipeline::SrcAlpha;
            if(depthOutput) p->setTargetBlends({blend,blend});
            else p->setTargetBlends({blend});
            if(!p->create()) qFatal("Cloud pipeline failed");
            return p;
        };
        fast=pipeline(true,true);
        depth=pipeline(true,false);
        shaded=pipeline(false,true);
    }
    void update(QRhiResourceUpdateBatch *updates,const QImage &image,const QMatrix4x4 &vp,Vec eye,
                double ticks,int dayTime,float partial,bool fancy,int distance,int effect,const QColor &sky,
                Immersion::Fog fog,Weather::Strength weather) {
        if(!uploaded) {
            updates->uploadTexture(texture.get(),image.convertToFormat(QImage::Format_RGBA8888));
            uploaded=true;
        }
        Frame data{};
        std::copy_n(vp.constData(),16,data.vp);
        // bfr: cloud time is a client tick counter, independent of /time set.
        const double scale=fancy?12.:8.;
        const double x=(eye[0]+ticks*.03)/scale,z=eye[2]/scale+(fancy?.33:0.);
        const auto wrap=[](double value){return value-std::floor(value/256.)*256.;};
        data.offset[1]=float(128.33-eye[1]);
        data.offset[0]=fancy?float(-(x-std::floor(x))*scale):0.f;
        data.offset[2]=fancy?float(-(z-std::floor(z))*scale):0.f;
        data.pattern[0]=float(wrap(fancy?std::floor(x):x));
        data.pattern[1]=float(wrap(fancy?std::floor(z):z));
        data.pattern[2]=float(effect);
        // adm.e(float): weather desaturates before the day/night multiplier.
        const float day=Daylight::skyFactor(dayTime,partial);
        const float rain=1.f-.95f*weather.rain,thunder=1.f-.95f*weather.thunder;
        const float gray=std::lerp(.6f,1.f,rain),rg=gray*(day*.9f+.1f),b=gray*(day*.85f+.15f);
        const float storm=(.89f*rg+.11f*b)*.2f;
        data.tintDistance[0]=data.tintDistance[1]=std::lerp(storm,rg,thunder);
        data.tintDistance[2]=std::lerp(storm,b,thunder);
        data.tintDistance[3]=float(distance*16);
        data.fog[0]=sky.redF();data.fog[1]=sky.greenF();data.fog[2]=sky.blueF();data.fog[3]=fog.density;
        updates->updateDynamicBuffer(uniform.get(),0,sizeof(data),&data);
    }
    void draw(QRhiCommandBuffer *cb,bool fancy,const QRhiViewport &viewport) const {
        auto pass=[&](Pipeline *p,int count,int first) {
            cb->setGraphicsPipeline(p);
            cb->setShaderResources();
            cb->setViewport(viewport);
            cb->draw(count,1,first);
        };
        if(fancy) {
            // The alpha-tested nearest surface is shaded once, even where
            // the four sides of a cloud overlap in screen space.
            constexpr int count=(2+4*64)*6;
            pass(depth.get(),count,6);
            pass(shaded.get(),count,6);
        } else pass(fast.get(),6,0);
    }
};
