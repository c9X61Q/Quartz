#pragma once
#include "camera.hpp"
#include <optional>

struct BlockHit {
    Cell cell, previous;
    int axis;
    Vec point;
};

inline Cell blockAt(Vec pos) {
    return {int(std::floor(pos[0])),int(std::floor(pos[1])),int(std::floor(pos[2]))};
}

inline Vec lookDirection(float yaw,float pitch) {
    double y=yaw*std::numbers::pi/180, p=pitch*std::numbers::pi/180;
    return {-std::sin(y)*std::cos(p),-std::sin(p),std::cos(y)*std::cos(p)};
}

inline Vec displacement(Vec start,Vec delta,double length=1) {
    for(int i=0;i<3;++i) start[i]+=delta[i]*length;
    return start;
}

// bfk: use the living entity's expanded collision box and keep the
// closest intersection in front of the targeted block.
inline std::optional<double> pickEntity(Box bounds,Vec start,Vec direction,double limit) {
    double enter=0,leave=limit;
    for(int i=0;i<3;++i) {
        const double lo=bounds.lo[i]-.1,hi=bounds.hi[i]+.1;
        if(std::abs(direction[i])<1.e-9) {
            if(start[i]<lo || start[i]>hi) return {};
        } else {
            const double a=(lo-start[i])/direction[i],b=(hi-start[i])/direction[i];
            enter=std::max(enter,std::min(a,b));leave=std::min(leave,std::max(a,b));
        }
    }
    if(enter>leave) return {};
    return enter;
}

// adm.a(aui,aui,...), afh.a(...,aui,aui): traverse the block ray as a segment.
// Include the first cell and keep the intersected face for placement.
enum class BlockPick { Normal, WaterSource, LiquidSources, BucketPlacement, LineOfSight, Projectile };
inline std::optional<BlockHit> pickBlock(const World &world,Vec start,Vec end,BlockPick mode=BlockPick::Normal) {
    if(!std::all_of(start.begin(),start.end(),[](double x){return std::isfinite(x);}) ||
       !std::all_of(end.begin(),end.end(),[](double x){return std::isfinite(x);})) return {};
    const Cell last=blockAt(end);
    Cell cell=blockAt(start);
    for(int steps=0;steps<=201;++steps) {
        if(mode==BlockPick::LineOfSight && !world.cached({cell[0]>>4,cell[2]>>4}))
            return BlockHit{cell,cell,1,start};
        Block block=world.get(cell);
        bool solidTarget=block && !Item::liquid(block) &&
                         (mode!=BlockPick::Projectile || Item::solid(block) || block==Item::Lily) &&
                         (mode!=BlockPick::BucketPlacement || Item::solid(block) || block==Item::Lily);
        bool sourceTarget=(mode==BlockPick::WaterSource && block==Item::Water) ||
                          (mode==BlockPick::LiquidSources && Item::liquidSource(block));
        if(solidTarget || sourceTarget) {
            double first=2;
            std::optional<BlockHit> hit;
            auto intersect=[&](Item::Bounds bounds) {
              const auto [lo,hi]=bounds;
              for(int axis=0;axis<3;++axis) {
                double delta=end[axis]-start[axis];
                if(delta*delta<1.0000000116860974e-7) continue; // aui.a/b/c(aui,double)
                for(int face:{0,1}) {
                    double plane=double(cell[axis])+(face?hi[axis]:lo[axis]),t=(plane-start[axis])/delta;
                    if(t<0 || t>1 || t>=first) continue;
                    Vec point;
                    for(int i=0;i<3;++i) point[i]=std::lerp(start[i],end[i],t);
                    point[axis]=plane;
                    bool inside=true;
                    for(int i=0;i<3;++i)
                        if(i!=axis && (point[i]<double(cell[i])+lo[i] || point[i]>double(cell[i])+hi[i])) inside=false;
                    if(!inside) continue;
                    auto previous=cell;
                    previous[axis]+=face?1:-1;
                    hit=BlockHit{cell,previous,axis,point};
                    first=t;
                }
              }
            };
            auto get=[&](Cell c) -> Block {
                if(mode==BlockPick::LineOfSight && !world.cached({c[0]>>4,c[2]>>4})) return Item::Air;
                return world.get(c);
            };
            if(Item::stairs(block)) stairBoxes(cell,block,get,intersect);
            else intersect(block==Item::OakFence?fenceBounds(cell,get):Item::bounds(block));
            if(hit) return hit;
        }
        if(cell==last) return {};
        Vec cross{999,999,999},plane{};
        for(int i=0;i<3;++i) if(cell[i]!=last[i] && start[i]!=end[i]) {
            plane[i]=double(cell[i])+(last[i]>cell[i]);
            cross[i]=(plane[i]-start[i])/(end[i]-start[i]);
            if(cross[i]==0) cross[i]=-1.e-4;
        }
        int axis=cross[0]<cross[1] && cross[0]<cross[2]?0:cross[1]<cross[2]?1:2;
        if(cross[axis]==999) break;
        bool negative=last[axis]<cell[axis];
        for(int i=0;i<3;++i) start[i]+=(end[i]-start[i])*cross[axis];
        start[axis]=plane[axis];
        cell=blockAt(start);
        if(negative) --cell[axis];
    }
    return {};
}

inline std::optional<BlockHit> pickBlock(const World &world,Vec start,Vec end,bool includeWater) {
    return pickBlock(world,start,end,includeWater?BlockPick::WaterSource:BlockPick::Normal);
}

struct Viewpoint {
    Vec eye;
    float yaw,pitch;
};

// bfk.f(float): third-person distance and eight corner rays. Picking still
// originates at the player's eyes, even when this camera is behind/in front.
inline Viewpoint worldView(const World &world,Vec eye,float yaw,float pitch,int perspective) {
    if(!perspective) return {eye,yaw,pitch};
    double distance=4;
    Vec direction=lookDirection(yaw,pitch);
    if(perspective==1) for(double &v:direction) v=-v;
    for(int corner=0;corner<8;++corner) {
        Vec offset{(corner&1)?.1f:-.1f,(corner&2)?.1f:-.1f,(corner&4)?.1f:-.1f};
        auto end=displacement(displacement(eye,direction,distance),offset);
        end[0]+=offset[2]; // 1.8.9 also adds Z's corner offset to the end X.
        if(auto hit=pickBlock(world,displacement(eye,offset),end)) {
            auto [x,y,z]=hit->point;
            distance=std::min(distance,std::hypot(x-eye[0],y-eye[1],z-eye[2]));
        }
    }
    return {displacement(eye,direction,distance),yaw+(perspective==2?180.f:0.f),
            perspective==2?-pitch:pitch};
}
