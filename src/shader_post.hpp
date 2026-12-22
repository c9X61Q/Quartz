#pragma once

#include "shader_pack.hpp"
#include "shader_scene_trace.hpp"
#include <array>
#include <cmath>
#include <vector>

namespace Post {

class Pipeline {
    struct Target {
        std::unique_ptr<QRhiRenderPassDescriptor> pass;
        std::unique_ptr<QRhiTextureRenderTarget> target;
        bool create(QRhi *gpu,const QRhiTextureRenderTargetDescription &desc,QRhiTextureRenderTarget::Flags flags={}) {
            target.reset(gpu->newTextureRenderTarget(desc,flags));
            pass.reset(target->newCompatibleRenderPassDescriptor());
            if(!pass) return false;
            target->setRenderPassDescriptor(pass.get());
            return target->create();
        }
    };
    struct Stage {
        std::unique_ptr<QRhiShaderResourceBindings> bindings;
        std::unique_ptr<QRhiGraphicsPipeline> pipeline;
        QRhiRenderTarget *target=nullptr;
    };

    QRhi *gpu;
    std::shared_ptr<const Pack> pack;
    QSize size;
    std::array<std::unique_ptr<QRhiTexture>,2> colors;
    std::unique_ptr<QRhiTexture> depth;
    std::unique_ptr<QRhiRenderBuffer> depthBuffer;
    Target capture,clearColor,clearDepth;
    std::array<Target,2> pingPong;
    std::unique_ptr<QRhiRenderPassDescriptor> outputPass;
    std::unique_ptr<QRhiBuffer> frame;
    std::unique_ptr<QRhiSampler> sampler;
    std::vector<Stage> stages;

public:
    Pipeline(QRhi *rhi,std::shared_ptr<const Pack> selected):gpu(rhi),pack(std::move(selected)) {}

    bool create(QRhiRenderTarget *output) {
        size=output->pixelSize();
        const bool composites=pack->programs.size()>1;
        auto captureFlags=QRhiTexture::Flags(QRhiTexture::RenderTarget);
        if(!sceneTraceDirectory().isEmpty()) captureFlags|=QRhiTexture::UsedAsTransferSource;
        for(int i=0;i<(composites?2:1);++i) {
            colors[i].reset(gpu->newTexture(QRhiTexture::RGBA8,size,1,captureFlags));
            if(!colors[i]->create()) return false;
            if(composites && !pingPong[i].create(gpu,QRhiColorAttachment(colors[i].get()))) return false;
        }
        const auto color=QRhiColorAttachment(colors[0].get());
        depthBuffer.reset(gpu->newRenderBuffer(QRhiRenderBuffer::DepthStencil,size));
        if(!depthBuffer->create()) return false;
        QRhiTextureRenderTargetDescription scene(color,depthBuffer.get());
        if(pack->usesDepth) {
            // Sample a color copy of window depth. Some Vulkan drivers
            // restrict sampling the device's depth/stencil attachments.
            depth.reset(gpu->newTexture(QRhiTexture::R32F,size,1,captureFlags));
            if(!depth->create() || !clearColor.create(gpu,color)
                || !clearDepth.create(gpu,QRhiColorAttachment(depth.get()))) return false;
            scene.setColorAttachments({color,QRhiColorAttachment(depth.get())});
        }
        if(!capture.create(gpu,scene,depth?QRhiTextureRenderTarget::PreserveColorContents
                                         :QRhiTextureRenderTarget::Flags{})) return false;
        frame.reset(gpu->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,32));
        sampler.reset(gpu->newSampler(QRhiSampler::Nearest,QRhiSampler::Nearest,QRhiSampler::None,
                                     QRhiSampler::ClampToEdge,QRhiSampler::ClampToEdge));
        if(!frame->create() || !sampler->create()) return false;
        outputPass.reset(output->renderPassDescriptor()->newCompatibleRenderPassDescriptor());
        if(!outputPass) return false;
        using Binding=QRhiShaderResourceBinding;
        const auto graphics=Binding::VertexStage|Binding::FragmentStage;
        for(int i=0;i<pack->programs.size();++i) {
            const auto &program=pack->programs[i];
            const bool final=i==pack->programs.size()-1;
            auto &stage=stages.emplace_back();
            stage.target=final?nullptr:pingPong[1-i%2].target.get();
            stage.bindings.reset(gpu->newShaderResourceBindings());
            auto input=colors[i%2].get();
            stage.bindings->setBindings({Binding::uniformBuffer(0,graphics,frame.get()),
                Binding::sampledTexture(1,graphics,input,sampler.get()),
                Binding::sampledTexture(2,graphics,depth?depth.get():input,sampler.get())});
            if(!stage.bindings->create()) return false;
            stage.pipeline.reset(gpu->newGraphicsPipeline());
            stage.pipeline->setShaderStages({{QRhiShaderStage::Vertex,program.vertex},
                                             {QRhiShaderStage::Fragment,program.fragment}});
            stage.pipeline->setShaderResourceBindings(stage.bindings.get());
            stage.pipeline->setRenderPassDescriptor(final?outputPass.get():stage.target->renderPassDescriptor());
            stage.pipeline->setSampleCount(final?output->sampleCount():1);
            if(!stage.pipeline->create()) {
                qWarning()<<"Could not create OptiFine pipeline for"<<program.name;
                return false;
            }
        }
        return true;
    }

    bool matches(const std::shared_ptr<const Pack> &selected,QRhiRenderTarget *output) const {
        return pack==selected && size==output->pixelSize() && outputPass->isCompatible(output->renderPassDescriptor());
    }
    QRhiRenderTarget *sceneTarget() const {return capture.target.get();}

    void clearSceneColors(QRhiCommandBuffer *cb,const QColor &sky) const {
        if(!depth) return;
        // QRhi uses one clear value per pass for all color attachments.
        cb->beginPass(clearColor.target.get(),sky,{1,0});
        cb->endPass();
        cb->beginPass(clearDepth.target.get(),Qt::white,{1,0});
        cb->endPass();
    }

    void draw(QRhiCommandBuffer *cb,QRhiRenderTarget *output,float seconds,float frameSeconds,int frameCounter) {
        auto updates=gpu->nextResourceUpdateBatch();
        const float frameData[]{float(size.width()),float(size.height()),
            gpu->isYUpInFramebuffer()?0.f:1.f,gpu->isYUpInNDC()?0.f:1.f,
            std::fmod(seconds,3600.f),frameSeconds,float(frameCounter),0.f};
        updates->updateDynamicBuffer(frame.get(),0,sizeof(frameData),frameData);
        cb->resourceUpdate(updates);
        for(const auto &stage:stages) {
            cb->beginPass(stage.target?stage.target:output,Qt::black,{1,0});
            cb->setGraphicsPipeline(stage.pipeline.get());
            cb->setShaderResources();
            cb->setViewport({0,0,float(size.width()),float(size.height())});
            cb->draw(6);
            cb->endPass();
        }
    }
};

} // namespace Post
