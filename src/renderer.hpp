#pragma once
#include "particles.hpp"
#include "immersion.hpp"
#include "weather.hpp"
#include "skin.hpp"
#include "item_glint.hpp"
#include <rhi/qrhi.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <bit>
#include <QFile>
#include "shader_world_mesh.hpp"

using Tiles=std::array<QImage,Skin::totalTiles>;
class Renderer {
    QRhi *gpu;
    struct Buffer {
        std::unique_ptr<QRhiBuffer> data;
        int count=0,capacity=0;
    };
    struct ChunkBuffers {Buffer solid,transparent;quint32 offset=0;};
    std::map<Chunk,ChunkBuffers> chunks;
    Buffer held,particles,ambientParticles,precipitation,drops,outline,avatar,shadow,debug;
    int model=-1;
    std::optional<Cell> outlined, meshOrigin;
    Item::Bounds outlinedBounds{};
    std::unique_ptr<QRhiBuffer> uniforms,meshOffsets;
    std::array<std::unique_ptr<QRhiTexture>,2> atlas;
    std::unique_ptr<QRhiSampler> sampler;
    std::unique_ptr<QRhiShaderResourceBindings> bindings,outlineBindings,shadowBindings,transparentBindings;
    std::unique_ptr<QRhiRenderPassDescriptor> scenePass;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline,outlinePipeline,shadowPipeline,transparentPipeline;
    std::unique_ptr<Post::WorldPipeline> worldPost;
    struct PackClock {float elapsed=0,delta=0;int frame=0,ticks=6000;};
    PackClock packClock;
    bool packedMeshes=false;
    bool uploaded=false;
    static QShader shader(QString stage) {
        QFile file(QCoreApplication::applicationDirPath()+"/scene."+stage+".qsb");
        if(!file.open(QIODevice::ReadOnly)) qFatal("Missing shader %s",qPrintable(file.fileName()));
        return QShader::fromSerialized(file.readAll());
    }
    void upload(Buffer &b,const std::vector<Vertex> &vertices,QRhiResourceUpdateBatch *updates,bool streaming=false,
                const World *world=nullptr,Cell origin={},bool hand=false) {
        b.count=int(vertices.size());
        if(!b.count) return;
        auto translated=packedMeshes?Post::sceneVertices(vertices,world,origin,hand):std::vector<Post::MeshInput>{};
        const void *data=packedMeshes?static_cast<const void*>(translated.data()):vertices.data();
        int size=b.count*(packedMeshes?sizeof(Post::MeshInput):sizeof(Vertex));
        if(!streaming || size>b.capacity) {
            b.capacity=streaming?int(std::bit_ceil(unsigned(size))):size;
            b.data.reset(gpu->newBuffer(streaming?QRhiBuffer::Dynamic:QRhiBuffer::Immutable,QRhiBuffer::VertexBuffer,b.capacity));
            if(!b.data->create()) qFatal("Vertex allocation failed");
        }
        if(streaming) updates->updateDynamicBuffer(b.data.get(),0,size,data);
        else updates->uploadStaticBuffer(b.data.get(),data);
    }
    static std::vector<Vertex> outlineVertices(Cell cell,Cell origin,Item::Bounds bounds) {
        // bfr.a(aug): the selection box extends 0.002 blocks beyond the faces.
        std::vector<Vertex> vertices;
        vertices.reserve(24);
        const auto [lo,hi]=bounds;
        QVector3D size(hi[0]-lo[0]+.004,hi[1]-lo[1]+.004,hi[2]-lo[2]+.004);
        for(int axis=0;axis<3;++axis) for(int corner=0;corner<4;++corner) {
            QVector3D p(cell[0]-origin[0]+lo[0]-.002,cell[1]-origin[1]+lo[1]-.002,cell[2]-origin[2]+lo[2]-.002);
            p[(axis+1)%3]+=(corner&1)*size[(axis+1)%3];
            p[(axis+2)%3]+=(corner>>1)*size[(axis+2)%3];
            vertices.push_back({p.x(),p.y(),p.z(),0,0,-1,1});
            p[axis]+=size[axis];
            vertices.push_back({p.x(),p.y(),p.z(),0,0,-1,1});
        }
        return vertices;
    }
public:
    Renderer(QRhi *rhi,int tileSize):gpu(rhi) {
        qInfo()<<"Graphics backend:"<<gpu->backendName()<<gpu->driverInfo().deviceName;
        uniforms.reset(gpu->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::UniformBuffer,224));
        // A Vulkan device is only required to support 256 layers per array.
        for(int bank=0;bank<int(atlas.size());++bank) {
            int layers=std::min(Item::atlasBankSize,Item::TotalTiles-bank*Item::atlasBankSize);
            atlas[bank].reset(gpu->newTextureArray(QRhiTexture::RGBA8,layers,{tileSize,tileSize},1,
                              QRhiTexture::MipMapped|QRhiTexture::UsedWithGenerateMips));
            if(!atlas[bank]->create()) qFatal("Texture bank %d unavailable",bank);
        }
        sampler.reset(gpu->newSampler(QRhiSampler::Nearest,QRhiSampler::Nearest,QRhiSampler::Linear,
                    QRhiSampler::ClampToEdge,QRhiSampler::ClampToEdge));
        if(!uniforms->create() || !sampler->create()) qFatal("Graphics resources unavailable");
        using B=QRhiShaderResourceBinding;
        auto makeBindings=[&] {
            std::unique_ptr<QRhiShaderResourceBindings> result(gpu->newShaderResourceBindings());
            result->setBindings({B::uniformBuffer(0,B::VertexStage|B::FragmentStage,uniforms.get()),
                B::sampledTexture(1,B::FragmentStage,atlas[0].get(),sampler.get()),
                B::sampledTexture(2,B::FragmentStage,atlas[1].get(),sampler.get())});
            if(!result->create()) qFatal("Shader bindings failed");
            return result;
        };
        bindings=makeBindings();
        // QRhi's OpenGL backend emulates uniform buffers with per-program
        // uniforms. Distinct bindings force it to upload the same frame data
        // when switching from the world program to the line program.
        outlineBindings=makeBindings();
        shadowBindings=makeBindings();
        transparentBindings=makeBindings();
    }
    static QColor clearColor(int effect=0,float sun=1,Immersion::Fog fog={},Weather::Strength weather={}) {
        // Use the same linear color mix as scene.frag at the fog limit.
        float r=std::lerp(9.f,143.f,sun)/255,g=std::lerp(12.f,188.f,sun)/255,b=std::lerp(23.f,248.f,sun)/255;
        const float thunder=1-weather.thunder*.5f, rain=1-weather.rain*.5f;
        r*=rain*thunder;g*=rain*thunder;b*=(1-weather.rain*.4f)*thunder;
        if(fog.density) {r=fog.color[0];g=fog.color[1];b=fog.color[2];}
        const float luma=.3f*r+.59f*g+.11f*b;
        if(effect==1) return QColor::fromRgbF(1-r,1-g,1-b);
        if(effect==2) return QColor::fromRgbF(std::lerp(luma,r,.2f),std::lerp(luma,g,.2f),std::lerp(luma,b,.2f));
        if(effect==3) return QColor::fromRgbF(.06f,luma,.06f);
        return QColor::fromRgbF(r,g,b);
    }
    bool prepareWorldPack(QRhiRenderTarget *output,const std::shared_ptr<const Post::Pack> &pack,
                          float time,float delta,int frame,int ticks) {
        if(!worldPost || !worldPost->matches(pack,output)) {
            auto next=std::make_unique<Post::WorldPipeline>(gpu,pack);
            if(!next->create(output,{atlas[0].get(),atlas[1].get()},sampler.get())) return false;
            worldPost=std::move(next);
            qInfo()<<"OptiFine shader pack applied:"<<gpu->backendName()<<output->pixelSize();
        }
        packClock={time,delta,frame,ticks};
        return true;
    }
    void clearWorldPack() {worldPost.reset();}
    void prepare(QRhiRenderTarget *target) {
        const auto descriptor=target->renderPassDescriptor();
        if(scenePass && scenePass->isCompatible(descriptor)) return;
        auto compatiblePass=std::unique_ptr<QRhiRenderPassDescriptor>(descriptor->newCompatibleRenderPassDescriptor());
        auto vertexShader=shader("vert"),fragmentShader=shader("frag");
        QRhiVertexInputLayout layout;
        using A=QRhiVertexInputAttribute;
        layout.setBindings({{sizeof(Vertex)},{3*sizeof(float),QRhiVertexInputBinding::PerInstance}});
        layout.setAttributes({{0,0,A::Float3,0},{0,1,A::Float3,12},{0,2,A::Float,24},{0,3,A::Float,28},{0,4,A::Float,32},{1,5,A::Float3,0}});
        const bool depthOutput=target->resourceType()==QRhiResource::TextureRenderTarget
            && static_cast<QRhiTextureRenderTarget*>(target)->description().colorAttachmentCount()>1;
        auto setBlends=[depthOutput](QRhiGraphicsPipeline &p,QRhiGraphicsPipeline::TargetBlend blend) {
            if(depthOutput) p.setTargetBlends({blend,blend});
            else p.setTargetBlends({blend});
        };
        auto configure=[&](QRhiGraphicsPipeline &p) {
            p.setShaderStages({{QRhiShaderStage::Vertex,vertexShader},{QRhiShaderStage::Fragment,fragmentShader}});
            p.setVertexInputLayout(layout);
            p.setShaderResourceBindings(bindings.get());
            p.setDepthTest(true);
            p.setRenderPassDescriptor(compatiblePass.get());
            p.setSampleCount(target->sampleCount());
        };
        pipeline.reset(gpu->newGraphicsPipeline());
        configure(*pipeline);
        pipeline->setDepthWrite(true);
        setBlends(*pipeline,{});
        if(!pipeline->create()) qFatal("Graphics pipeline failed");
        outlinePipeline.reset(gpu->newGraphicsPipeline());
        configure(*outlinePipeline);
        outlinePipeline->setShaderResourceBindings(outlineBindings.get());
        outlinePipeline->setDepthOp(QRhiGraphicsPipeline::LessOrEqual);
        outlinePipeline->setDepthWrite(false);
        outlinePipeline->setTopology(QRhiGraphicsPipeline::Lines);
        if(gpu->isFeatureSupported(QRhi::WideLines)) outlinePipeline->setLineWidth(2.f);
        QRhiGraphicsPipeline::TargetBlend blend;
        blend.enable=true;
        blend.srcColor=QRhiGraphicsPipeline::SrcAlpha;
        blend.dstColor=QRhiGraphicsPipeline::OneMinusSrcAlpha;
        setBlends(*outlinePipeline,blend);
        if(!outlinePipeline->create()) qFatal("Outline pipeline failed");
        shadowPipeline.reset(gpu->newGraphicsPipeline());
        configure(*shadowPipeline);
        shadowPipeline->setShaderResourceBindings(shadowBindings.get());
        shadowPipeline->setDepthWrite(false);
        setBlends(*shadowPipeline,blend);
        if(!shadowPipeline->create()) qFatal("Shadow pipeline failed");
        transparentPipeline.reset(gpu->newGraphicsPipeline());
        configure(*transparentPipeline);
        transparentPipeline->setShaderResourceBindings(transparentBindings.get());
        transparentPipeline->setDepthWrite(false);
        setBlends(*transparentPipeline,blend);
        if(!transparentPipeline->create()) qFatal("Transparent terrain pipeline failed");
        scenePass=std::move(compatiblePass);
    }
    void draw(QRhiCommandBuffer *cb,QRhiRenderTarget *rt,World &world,const Tiles &textures,Cell origin,QVector3D eye,
              const Camera::View &view,float yaw,float pitch,QVector3D target,float aspect,
              const Hand &hand,float partial,int stage,bool visible,std::optional<Cell> selection,
              const Particle::Batches &effects,const std::vector<Vertex> &dropMeshes,const std::vector<Vertex> &player,
              const std::vector<Vertex> &shadows,const std::vector<Vertex> &lines,
              int distance,int effect,bool firstPerson,std::span<const std::uint32_t> grassColors,
              std::span<const std::uint32_t> foliageColors,int dayTime,Immersion::Medium medium,Immersion::Fog fog,
              Weather::Strength weather,const std::vector<Vertex> &weatherMesh,const Tripwire::Models &tripwireModels) {
        const float sun=Daylight::sunlight(dayTime,weather.daylight(),partial);
        const float clearSun=Daylight::sunlight(dayTime,1,partial);
        if(packedMeshes!=bool(worldPost)) {
            chunks.clear();outlined.reset();model=-1;
            packedMeshes=bool(worldPost);
        }
        auto updates=gpu->nextResourceUpdateBatch();
        if(!uploaded) {
            for(int bank=0;bank<int(atlas.size());++bank) {
                QList<QRhiTextureUploadEntry> entries;
                int first=bank*Item::atlasBankSize;
                for(int i=first;i<std::min(first+Item::atlasBankSize,int(textures.size()));++i) if(!textures[i].isNull()) {
                    auto image=textures[i].scaled(atlas[bank]->pixelSize()).convertToFormat(QImage::Format_RGBA8888);
                    entries.append({i-first,0,QRhiTextureSubresourceUploadDescription(image)});
                }
                QRhiTextureUploadDescription desc;
                desc.setEntries(entries.begin(),entries.end());
                updates->uploadTexture(atlas[bank].get(),desc);
                updates->generateMips(atlas[bank].get());
            }
            uploaded=true;
        }
        const float farPlane=distance*16*std::sqrt(2.f);
        QMatrix4x4 projection,modelView,handProjection;
        const float mediumZoom=medium==Immersion::Water?60.f/70.f:1.f;
        projection.perspective(view.fov*mediumZoom,aspect,.05f,farPlane);
        modelView.translate(view.tx,view.ty,0);
        modelView.rotate(view.roll,0,0,1);
        modelView.rotate(view.nod,1,0,0);
        if(firstPerson) modelView.translate(0,0,-.1f);
        modelView.rotate(pitch,1,0,0);
        modelView.rotate(yaw+180.f,0,1,0);
        auto vp=gpu->clipSpaceCorrMatrix()*projection*modelView;
        handProjection.perspective(70*mediumZoom,aspect,.05f,160);
        auto handTransform=hand.transform(view,partial);
        QMatrix4x4 arm=gpu->clipSpaceCorrMatrix()*handProjection*handTransform;
        QMatrix4x4 lamps;
        // bfn rotates the light directions with the player's look, then
        // transforms the hand separately to interpolate the arm's lag.
        lamps.rotate(hand.lookPitch,1,0,0);
        lamps.rotate(hand.lookYaw,0,1,0);
        auto lampA=lamps.mapVector(QVector3D(.2f,1,-.7f).normalized());
        auto lampB=lamps.mapVector(QVector3D(-.2f,1,.7f).normalized());
        auto normals=handTransform.normalMatrix();
        float handLight[8]={};
        for(int face=0;face<6;++face) {
            int axis=face/2, sign=face%2?1:-1;
            QVector3D n(normals(0,axis)*sign,normals(1,axis)*sign,normals(2,axis)*sign);
            handLight[face]=Hand::lit(n.normalized(),lampA,lampB);
        }
        float vectors[]={eye.x(),eye.y(),eye.z(),float(effect)*1000+distance*16,target.x(),target.y(),target.z(),float(stage)};
        updates->updateDynamicBuffer(uniforms.get(),0,64,vp.constData());
        updates->updateDynamicBuffer(uniforms.get(),64,64,arm.constData());
        updates->updateDynamicBuffer(uniforms.get(),128,32,vectors);
        updates->updateDynamicBuffer(uniforms.get(),160,32,handLight);
        const auto sky=clearColor(0,clearSun,fog,weather);
        const float atmosphere[]={sky.redF(),sky.greenF(),sky.blueF(),sun};
        updates->updateDynamicBuffer(uniforms.get(),192,16,atmosphere);
        const float fogParams[4]={fog.density,Item::ExperienceBottle,Item::ItemGlintTile,float(ItemGlint::millis())};
        updates->updateDynamicBuffer(uniforms.get(),208,16,fogParams);
        const bool rebased=meshOrigin && meshOrigin!=origin;
        if(meshOrigin!=origin) {
            outlined.reset();
            meshOrigin=origin;
        }
        int cx=origin[0]/16+int(std::floor(eye.x()/16));
        int cz=origin[2]/16+int(std::floor(eye.z()/16));
        world.streamAround({cx,cz},distance+2);
        auto range=[&](Chunk key){return std::max(std::abs(cx-key.first),std::abs(cz-key.second));};
        std::erase_if(chunks,[&](const auto &e){
            // Keep the last ring ready when a player walks back across the
            // same chunk edge. Server unloads still invalidate immediately.
            return range(e.first)>distance+1 || !world.cached(e.first);
        });
        if(rebased && qEnvironmentVariableIsSet("QUARTZ_CHUNK_TRACE"))
            qInfo()<<"Camera origin changed; retained chunk meshes:"<<chunks.size();
        std::erase_if(world.dirty,[&](Chunk key){return !chunks.contains(key);});
        auto rebuild=[&](Chunk key) {
            auto &buffers=chunks[key];
            Cell anchor{key.first*16,0,key.second*16};
            std::vector<Vertex> transparent;
            upload(buffers.solid,mesh(world,key,anchor,&transparent,grassColors,foliageColors,&tripwireModels),updates,false,&world,anchor);
            upload(buffers.transparent,transparent,updates,false,&world,anchor);
            world.dirty.erase(key);
        };
        QElapsedTimer meshTime;
        meshTime.start();
        int built=0;
        auto budget=[&] {return built==0 || (built<4 && meshTime.nsecsElapsed()<4'000'000);};
        // Existing meshes remain visible until rebuilt. Give edits priority,
        // then fill new terrain from the player outward over multiple frames.
        for(int pass=0;pass<2 && budget();++pass)
            for(int r=0;r<=distance && budget();++r)
                for(int dx=-r;dx<=r && budget();++dx) for(int dz=-r;dz<=r && budget();++dz) {
                    if(std::max(std::abs(dx),std::abs(dz))!=r) continue;
                    Chunk key{cx+dx,cz+dz};
                    if((pass==0?world.dirty.contains(key):!chunks.contains(key)) && world.meshReady(key)) {
                        rebuild(key);++built;
                    }
                }
        // Only the chunk-to-frame translation changes when the camera rebases.
        using Offset=std::array<float,3>;
        std::vector<Offset> offsets{{0,0,0}};
        offsets.reserve(chunks.size()+1);
        for(auto &[pos,b]:chunks) {
            b.offset=quint32(offsets.size()*sizeof(Offset));
            offsets.push_back({float(pos.first*16-origin[0]),float(-origin[1]),float(pos.second*16-origin[2])});
        }
        auto offsetBytes=quint32(offsets.size()*sizeof(Offset));
        if(!meshOffsets || meshOffsets->size()<offsetBytes) {
            meshOffsets.reset(gpu->newBuffer(QRhiBuffer::Dynamic,QRhiBuffer::VertexBuffer,
                                             int(std::bit_ceil(unsigned(offsetBytes)))));
            if(!meshOffsets->create()) qFatal("Chunk offset allocation failed");
        }
        updates->updateDynamicBuffer(meshOffsets.get(),0,offsetBytes,offsets.data());
        upload(drops,dropMeshes,updates,true,&world,origin);
        upload(particles,effects.solid,updates,true,&world,origin);
        upload(ambientParticles,effects.translucent,updates,true,&world,origin);
        upload(precipitation,weatherMesh,updates,true,&world,origin);
        upload(avatar,player,updates,true,&world,origin);
        if(!worldPost) {
            upload(shadow,shadows,updates,true);
            upload(debug,lines,updates,true);
        }
        if(const int tile=hand.texture();model!=tile) {
            auto mesh=hand;
            mesh.item=tile;
            upload(held,hand.item && Item::sprite(hand.item)?mesh.tool(textures[tile]):hand.geometry(),
                   updates,true,nullptr,{},true);
            model=tile;
        }
        auto selectedBlock=selection?world.get(*selection):Block(0);
        auto bounds=selectedBlock==Item::OakFence?
            fenceBounds(*selection,[&](Cell c) {return world.get(c);}):Item::bounds(selectedBlock);
        if(!worldPost && (selection!=outlined || bounds!=outlinedBounds)) {
            if(selection) upload(outline,outlineVertices(*selection,origin,bounds),updates);
            outlined=selection;
            outlinedBounds=bounds;
        }
        auto size=rt->pixelSize();
        float w=size.width(),h=size.height();
        QString capture;
        QRhiTexture *referenceColor=nullptr,*referenceDepth=nullptr;
        if(!Post::sceneTraceDirectory().isEmpty() && !built && chunks.size()==size_t((2*distance+1)*(2*distance+1))) {
            if(!worldPost && rt->resourceType()==QRhiResource::TextureRenderTarget) {
                const auto desc=static_cast<QRhiTextureRenderTarget*>(rt)->description();
                if(desc.colorAttachmentCount()==2) {
                    referenceColor=desc.colorAttachmentAt(0)->texture();
                    referenceDepth=desc.colorAttachmentAt(1)->texture();
                }
            }
            capture=Post::claimSceneTrace();
            if(!capture.isEmpty())
                qInfo()<<"Scene capture"<<capture<<(worldPost?"mellow":referenceDepth?"reference":"plain")
                       <<size<<"chunks"<<chunks.size()<<"eye"<<eye+QVector3D(origin[0],origin[1],origin[2])
                       <<"yaw"<<yaw<<"pitch"<<pitch;
        }
        auto drawBuffer=[this,cb](const Buffer &b,quint32 offset=0){
            if(!b.count) return;
            QRhiCommandBuffer::VertexInput input[]={{b.data.get(),0},{meshOffsets.get(),offset}};
            cb->setVertexInput(0,2,input);
            cb->draw(b.count);
        };
        std::vector<std::pair<float,const ChunkBuffers*>> transparent;
        for(const auto &[pos,b]:chunks) if(range(pos)<=distance && b.transparent.count) {
            float dx=(pos.first*16+8-origin[0])-eye.x(),dz=(pos.second*16+8-origin[2])-eye.z();
            transparent.emplace_back(dx*dx+dz*dz,&b);
        }
        std::sort(transparent.begin(),transparent.end(),[](const auto &a,const auto &b){return a.first>b.first;});
        if(worldPost) {
            const auto eyeBlock=Post::blockAt(eye,origin);
            const float skyLight=world.cached({eyeBlock[0]>>4,eyeBlock[2]>>4}) &&
                eyeBlock[1]>=world.top(eyeBlock[0],eyeBlock[2])?1.f:medium==Immersion::Water?.75f:.2f;
            worldPost->begin(cb,updates,projection,modelView,handProjection,handTransform,
                eye+QVector3D(origin[0],origin[1],origin[2]),eye,farPlane,packClock.elapsed,packClock.delta,
                packClock.frame,packClock.ticks,medium,skyLight,Post::emissive(hand.item),hand.item,
                {sky.redF(),sky.greenF(),sky.blueF()},weather.rain,weather.thunder,
                float(Weather::fall(world.biomeId(eyeBlock[0],eyeBlock[2]),eyeBlock[0],eyeBlock[1],eyeBlock[2])));
            worldPost->use(cb,Post::WorldPipeline::Terrain);
            for(const auto &[key,chunk]:chunks) if(range(key)<=distance) drawBuffer(chunk.solid,chunk.offset);
            if(particles.count || drops.count) {
                worldPost->use(cb,Post::WorldPipeline::Particles);
                drawBuffer(drops);drawBuffer(particles);
            }
            if(avatar.count) {worldPost->use(cb,Post::WorldPipeline::Entities);drawBuffer(avatar);}
            if(visible) {worldPost->use(cb,Post::WorldPipeline::Hand);drawBuffer(held);}
            worldPost->beginTranslucent(cb,capture);
            if(!transparent.empty()) {
                worldPost->use(cb,Post::WorldPipeline::Water);
                for(const auto &[_,buffer]:transparent) drawBuffer(buffer->transparent,buffer->offset);
            }
            if(ambientParticles.count) {
                worldPost->use(cb,Post::WorldPipeline::AmbientParticles);
                drawBuffer(ambientParticles);
            }
            if(precipitation.count) {
                worldPost->use(cb,Post::WorldPipeline::Weather);
                drawBuffer(precipitation);
            }
            cb->endPass();
            worldPost->present(cb,rt,capture);
            return;
        }
        cb->beginPass(rt,clearColor(effect,clearSun,fog,weather),{1,0},updates);
        cb->setGraphicsPipeline(pipeline.get());
        cb->setShaderResources();
        cb->setViewport({0,0,w,h,.1f,1.f});
        for(const auto &[key,b]:chunks) if(range(key)<=distance) drawBuffer(b.solid,b.offset);
        drawBuffer(drops);
        drawBuffer(avatar);
        drawBuffer(particles);
        if(shadow.count) {
            cb->setGraphicsPipeline(shadowPipeline.get());
            cb->setShaderResources();
            drawBuffer(shadow);
        }
        if(!transparent.empty() || ambientParticles.count || precipitation.count) {
            cb->setGraphicsPipeline(transparentPipeline.get());
            cb->setShaderResources();
            for(auto &[_,b]:transparent) drawBuffer(b->transparent,b->offset);
            drawBuffer(ambientParticles);
            drawBuffer(precipitation);
        }
        if(selection || debug.count) {
            cb->setGraphicsPipeline(outlinePipeline.get());
            cb->setShaderResources();
            if(selection) drawBuffer(outline);
            drawBuffer(debug);
        }
        if(visible) {
            cb->setGraphicsPipeline(pipeline.get());
            cb->setShaderResources();
            cb->setViewport({0,0,w,h,0.f,.09f});
            drawBuffer(held);
        }
        cb->endPass();
        if(!capture.isEmpty() && referenceColor && referenceDepth) {
            Post::readSceneTexture(gpu,cb,referenceColor,capture+"/reference-color");
            Post::readSceneTexture(gpu,cb,referenceDepth,capture+"/reference-depth");
        }
    }
};
