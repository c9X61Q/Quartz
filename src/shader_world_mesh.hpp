#pragma once

#include "shader_world_post.hpp"
#include "particles.hpp"
#include <map>

namespace Post {

inline Cell blockAt(QVector3D p,const Cell &origin) {
    return {origin[0]+int(std::floor(p.x())),origin[1]+int(std::floor(p.y())),origin[2]+int(std::floor(p.z()))};
}
inline int legacyMaterial(Block block,int tile) {
    if(Item::water(block) || tile==Item::Water || tile==Item::WaterFlowTile) return 10001;
    if(Item::leaves(block) || tile==Item::OakLeavesWorld) return 10002;
    if(block==Item::Lily || block==Item::Reeds || Item::vine(block)) return 10003;
    if(block==Item::UpperPlant) return 10006;
    if(Item::doublePlant(block)) return 10005;
    if(Item::plant(block)) return 10004;
    return 0;
}
inline float emissive(Block block) {
    return Item::lava(block)?15.f:0.f;
}

// Convert the real Quartz triangle batches without changing the shared mesher.
// Normals and tangents come from positions and UV derivatives. Face signs for
// block meshes use the inside block on either side of a face; its winding is
// not consistently outward across the legacy mesh emitters.
inline std::vector<MeshInput> sceneVertices(const std::vector<Vertex> &vertices,const World *world,Cell origin,bool held) {
    std::vector<MeshInput> out;
    out.reserve(vertices.size());
    std::map<std::pair<int,int>,int> tops;
    auto cached=[&](const Cell &c){return world && world->cached({c[0]>>4,c[2]>>4});};
    auto get=[&](const Cell &c){return cached(c)?world->get(c):Block{};};
    auto sky=[&](const Cell &c){
        if(!cached(c)) return 15.f;
        auto col=std::pair(c[0],c[2]);
        auto [it,fresh]=tops.try_emplace(col,0);
        if(fresh) it->second=world->top(c[0],c[2]);
        if(c[1]>=it->second) return 15.f;
        if(Item::water(get(c))) return std::max(5.f,15.f-float(it->second-c[1]));
        if(Item::occludes(get(c))) return 4.f;
        // Probe adjacent columns so open faces under a one-block overhang
        // still get directional sky. Quartz has no propagated light field.
        for(int axis:{0,2}) for(int delta:{1,-1}) {
            auto neighbor=c;
            neighbor[axis]+=delta;
            auto [top,newColumn]=tops.try_emplace({neighbor[0],neighbor[2]},0);
            if(newColumn) top->second=cached(neighbor)?world->top(neighbor[0],neighbor[2]):0;
            if(neighbor[1]>=top->second) return 13.f;
        }
        return 5.f;
    };
    auto pos=[](const Vertex &v){return QVector3D(v.x,v.y,v.z);};
    for(size_t base=0;base<vertices.size();base+=3) {
        const auto &a=vertices[base],&b=vertices[std::min(base+1,vertices.size()-1)],&c=vertices[std::min(base+2,vertices.size()-1)];
        if(a.face>=1024.f) {
            const auto tangent=QVector3D{b.x-a.x,0,b.z-a.z}.normalized();
            const auto surface=blockAt(pos(a)*.5f+pos(b)*.5f,origin);
            const int light=world?world->receivedLight(surface,15).value_or(0):0;
            const bool snow=int(a.layer)==Item::SnowWeatherTile;
            const float block=(snow?(light*3+15)*.25f:light)*16;
            for(size_t index=base;index<std::min(base+3,vertices.size());++index) {
                const auto &v=vertices[index];
                out.push_back({{v.x,v.y,v.z},{v.u,v.v,v.layer},{0,1,0},
                               {tangent.x(),0,tangent.z(),1},{block,240},{1,1,1,v.face-1024.f},0,-1});
            }
            continue;
        }
        auto edge=pos(b)-pos(a),other=pos(c)-pos(a);
        auto normal=QVector3D::crossProduct(edge,other).normalized();
        if(normal.isNull()) normal={0,1,0};
        const auto center=(pos(a)+pos(b)+pos(c))/3;
        const auto sideA=blockAt(center+normal*.015f,origin),sideB=blockAt(center-normal*.015f,origin);
        const Block idA=get(sideA),idB=get(sideB);
        const int tile=int(a.layer)-(held?Item::heldLayer:0);
        auto materialScore=[&](Block id){
            if(!id) return 0;
            if(a.face==-2.f && Item::water(id)) return 4;
            const int axis=std::abs(normal.y())>.5f?1:std::abs(normal.x())>.5f?0:2;
            if(Item::tile(id,axis,normal[axis]>0?1:-1)==tile) return 3;
            return Item::solid(id)?2:1;
        };
        const bool flip=world && (materialScore(idA)>materialScore(idB) ||
            (idA==idB && std::abs(normal.y())>.5f && (a.light>.9f)!=(normal.y()>0)));
        if(flip) normal=-normal;
        const auto inside=world?(flip? idA:idB):Block{};
        const auto cell=blockAt(center,origin);
        const auto material=legacyMaterial(inside?inside:get(cell),tile);
        const float du=b.u-a.u,dv=b.v-a.v,eu=c.u-a.u,ev=c.v-a.v,det=du*ev-dv*eu;
        auto tangent=std::abs(det)>1e-6f?(edge*ev-other*dv)/det:edge;
        tangent=(tangent-normal*QVector3D::dotProduct(normal,tangent)).normalized();
        if(tangent.isNull()) tangent=std::abs(normal.x())<.9f?QVector3D(1,0,0):QVector3D(0,0,1);
        const auto bitangent=std::abs(det)>1e-6f?(other*du-edge*eu)/det:other;
        const float handedness=QVector3D::dotProduct(QVector3D::crossProduct(normal,tangent),bitangent)<0?-1.f:1.f;
        const float arcBoost=a.face>=Particle::arcFace && a.face<=Particle::arcFace+1.f?
            (a.face-Particle::arcFace)*240.f:0.f;
        const bool fullbright=a.face>=Particle::fullbrightAlphaFace && a.face<=Particle::fullbrightAlphaFace+1.f;
        const float skyValue=fullbright?240.f:std::min(240.f,sky(flip?sideB:sideA)*16.f+arcBoost);
        float blockValue=(a.face==-5.f || a.face==Particle::flameFace || fullbright?15.f:emissive(inside))*16.f;
        if(world) for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
            auto neighbor=cell;
            neighbor[axis]+=sign;
            blockValue=std::max(blockValue,std::max(0.f,emissive(get(neighbor))-1.f)*16.f);
        }
        if(tile==Item::ExperienceOrbTile) blockValue=std::min(240.f,blockValue+120.f);
        for(size_t index=base;index<std::min(base+3,vertices.size());++index) {
            const auto &v=vertices[index];
            const auto packed=unsigned(v.tint);
            const bool ambient=v.face>=Particle::alphaFace;
            out.push_back({
                {v.x,v.y,v.z},{v.u,v.v,v.layer-(held?Item::heldLayer:0)},
                {normal.x(),normal.y(),normal.z()},{tangent.x(),tangent.y(),tangent.z(),handedness},
                {blockValue,skyValue},{float((packed>>16)&255)/255.f,float((packed>>8)&255)/255.f,float(packed&255)/255.f,
                                     ambient?v.face-(fullbright?Particle::fullbrightAlphaFace:
                                             v.face>=Particle::footprintFace?Particle::footprintFace:Particle::alphaFace):1.f},
                float(material),held || ambient?-1.f:v.face
            });
        }
    }
    return out;
}

} // namespace Post
