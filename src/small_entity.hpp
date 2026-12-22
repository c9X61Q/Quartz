#pragma once
#include "water_current.hpp"

namespace SmallEntity {
inline Box bounds(Vec p,double size) {
    const auto r=size*.5;
    return {{p[0]-r,p[1],p[2]-r},{p[0]+r,p[1]+size,p[2]+r}};
}
inline Vec center(Box body) {
    return {(body.lo[0]+body.hi[0])*.5,(body.lo[1]+body.hi[1])*.5,(body.lo[2]+body.hi[2])*.5};
}
inline Vec feet(Box body) {
    return {(body.lo[0]+body.hi[0])*.5,body.lo[1],(body.lo[2]+body.hi[2])*.5};
}
inline Box expand(Box b,Vec amount) {
    for(int i=0;i<3;++i) {
        b.lo[i]-=amount[i];b.hi[i]+=amount[i];
        if(b.lo[i]>b.hi[i]) std::swap(b.lo[i],b.hi[i]); // aug sorts contracted bounds as well
    }
    return b;
}
inline Chunk column(Vec p) {const auto c=blockAt(p);return {c[0]>>4,c[2]>>4};}

// The pk geometry shared by ordinary item entities and experience orbs.
struct Terrain {
    const World &world;
    Block get(Cell c) const {
        return world.cached({c[0]>>4,c[2]>>4})?world.get(c):Block(Item::Air);
    }
    Block collision(Cell c) const {
        const auto b=get(c);return Item::hasSolidCollision(b)?b:Block(Item::Air);
    }
    bool across(Box b,auto match) const {
        const Cell lo=blockAt(b.lo),hi=blockAt(displacement(b.hi,{1,1,1}));
        for(int x=lo[0];x<hi[0];++x) for(int z=lo[2];z<hi[2];++z)
            for(int y=lo[1];y<hi[1];++y) if(match(get({x,y,z}))) return true;
        return false;
    }
    bool pushOut(Box body,Vec &velocity,auto random) const {
        const auto cell=blockAt(center(body));
        bool inside=VanillaLight::normalCube(get(cell));
        ::Motion::obstacles(body,{},[&](Cell c){return collision(c);},[&](Box b){inside|=b.overlap(body);});
        if(inside) {
            // pk.j: find the nearest open face. There is no downward push.
            const Vec point=center(body);
            int direction=1,sign=1;
            double best=2;
            for(int axis:{0,1,2}) for(int side:{-1,1}) {
                if(axis==1 && side<0) continue;
                auto next=cell;next[axis]+=side;
                double distance=(point[axis]-cell[axis]);
                if(side>0) distance=1-distance;
                if(distance<best && !VanillaLight::normalCube(get(next))) {
                    best=distance;direction=axis;sign=side;
                }
            }
            velocity[direction]=sign*(random()*.2f+.1f);
        }
        return inside;
    }
    Box move(Box body,Vec &velocity,bool &grounded,bool inside=false) const {
        grounded=false;
        if(inside) {
            body=body.shifted(velocity);
        } else {
            std::vector<Box> obstacles;
            ::Motion::obstacles(body,velocity,[&](Cell c){return collision(c);},[&](Box b){obstacles.push_back(b);});
            for(int axis:{1,0,2}) {
                double delta=velocity[axis];
                for(const auto &b:obstacles) delta=b.clip(body,axis,delta);
                body.lo[axis]+=delta;body.hi[axis]+=delta;
                if(delta!=velocity[axis]) {
                    if(axis==1) grounded=velocity[axis]<0;
                    velocity[axis]=0;
                }
            }
        }
        return body;
    }
    float drag(Vec pos,bool grounded) const {
        if(!grounded) return .98f;
        auto under=blockAt(pos);--under[1];
        auto block=get(under);
        return (block==Item::Ice || block==Item::PackedIce?.98f:.6f)*.98f;
    }
    Vec correct(Vec target,Box bounds) const {
        auto b=expand(bounds,{-.03125,0,-.03125});
        ::Motion::obstacles(b,{},[&](Cell c){return collision(c);},[&](Box solid){if(solid.overlap(b)) target[1]=std::max(target[1],solid.hi[1]);});
        return target;
    }
};
}
