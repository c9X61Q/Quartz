#pragma once
#include "water_current.hpp"
#include "worldgen_noise.hpp"
#include <set>

namespace Tnt {
struct Primed {
    static constexpr float extent=.98f;
    Vec pos{},previous{},velocity{};
    int fuse=80;
    bool gone=false;
    bool playerIgnited=false;

    static Primed launch(Vec pos,float angle,int fuse=80) {
        return {pos,pos,{-std::sin(angle)*.02f,.2f,-std::cos(angle)*.02f},fuse};
    }
    static Box bounds(Vec at) {
        return {{at[0]-extent/2,at[1],at[2]-extent/2},
                {at[0]+extent/2,at[1]+extent,at[2]+extent/2}};
    }
    void correct(Vec at,bool spawn) {
        if(spawn) previous=at;
        pos=at;
    }
    bool tick(const World &world,const auto &smoke) {
        previous=pos;
        if(gone) return false;
        if(pos[1]<-64.) {gone=true;return false;}
        // vj.t_: pk.d clips movement in Y, X, Z order. Ordinary ground
        // also zeroes vertical momentum in the block's onLanded callback.
        Motion movement;
        movement.body=bounds(pos);
        movement.velocity=velocity;
        movement.velocity[1]-=.04f;
        movement.move([&](Cell c) -> Block {
            if(!world.cached({c[0]>>4,c[2]>>4})) return Item::Air;
            const auto b=world.get(c);
            return Item::hasSolidCollision(b)?b:Block(Item::Air);
        },false);
        pos=movement.feet();
        velocity=movement.velocity;
        for(auto &v:velocity) v*=.98f;
        if(movement.grounded) {velocity[0]*=.7f;velocity[2]*=.7f;velocity[1]*=-.5;}
        if(fuse--<=0) {gone=true;return true;}
        auto water=bounds(pos);
        for(int axis=0;axis<3;++axis) {water.lo[axis]+=.001;water.hi[axis]-=.001;}
        water.lo[1]+=.4f;water.hi[1]-=.4f;
        WaterCurrent::apply(world,water,velocity);
        smoke(displacement(pos,{0,.5,0}));
        return false;
    }
    Vec center() const {return displacement(pos,{0,extent/16.f,0});}
    float scale(float partial) const {
        const float t=std::clamp(1.f-(fuse-partial+1.f)/10.f,0.f,1.f);
        return 1.f+.3f*(t*t)*(t*t);
    }
    float blink(float partial) const {
        return fuse/5%2==0?(1.f-(fuse-partial+1.f)/100.f)*.8f:0.f;
    }
};

// Block.getExplosionResistance for the original numeric block registry.
// Block variants and oriented forms share their base block's resistance.
inline float resistance(Block b) {
    static constexpr float vanilla[]{
        0,6,.6f,.5f,6,3,0,3600000,100,100,
        100,100,.5f,.6f,3,3,3,2,.2f,.6f,
        .3f,3,3,3.5f,.8f,.8f,.2f,.7f,.7f,.5f,
        4,0,0,.5f,.5f,.8f,0,0,0,0,
        0,6,6,6,6,6,0,1.5f,6,1200,
        0,0,5,3,2.5f,0,3,6,2.5f,0,
        .6f,3.5f,3.5f,1,3,.4f,.7f,6,1,.5f,
        .5f,5,.5f,3,3,0,0,.5f,.1f,.5f,
        .2f,.4f,.6f,0,6,3,1,.4f,.5f,.3f,
        0,1,.5f,0,0,.3f,3,.75f,6,.2f,
        .2f,6,.3f,1,0,0,.2f,3,6,6,
        .6f,0,6,6,6,0,1200,.5f,2,3600000,
        3600000,9,9,.3f,.3f,3,3,3,.8f,3,
        600,0,0,6,3,3,3,3600000,3,6,
        0,0,0,.5f,1,1200,2.5f,.5f,.5f,0,
        0,.2f,6,3,4.8f,.8f,.8f,.7f,3.5f,4.2f,
        .3f,.2f,2,3,3,0,3600000.8f,5,6,.3f,
        .5f,.1f,4.2f,6,.5f,0,1,1,.2f,.8f,
        .8f,6,6,3,3,3,3,3,3,3,
        3,3,3,3,3,3,3,3
    };
    if(Item::liquid(b)) return 100;
    if(b==Item::UpperPlant) return 0;
    const int id=Item::get(Item::asItem(b)).vanilla;
    return id>0 && id<int(std::size(vanilla))?vanilla[id]:0;
}
inline std::set<Cell> affected(const World &world,Vec center,float strength,worldgen::detail::JavaRandom &random) {
    // adi.a traces only the shell of the 16^3 direction cube.
    std::set<Cell> cells;
    for(int x=0;x<16;++x) for(int y=0;y<16;++y) for(int z=0;z<16;++z) {
        if(x!=0 && x!=15 && y!=0 && y!=15 && z!=0 && z!=15) continue;
        Vec direction{x/15.f*2.f-1.f,y/15.f*2.f-1.f,z/15.f*2.f-1.f};
        const double len=std::sqrt(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
        for(auto &axis:direction) axis=axis/len*.3f;
        auto point=center;
        for(float energy=strength*(.7f+random.unitFloat()*.6f);energy>0;energy-=.22500001f) {
            const auto cell=blockAt(point);
            if(!world.cached({cell[0]>>4,cell[2]>>4})) break;
            if(const auto b=world.get(cell)) energy-=(resistance(b)+.3f)*.3f;
            if(energy>0) cells.insert(cell);
            point=displacement(point,direction);
        }
    }
    return cells;
}
inline float exposure(const World &world,Vec center,Box bounds) {
    // adm.a(Vec3, AABB) samples the receiver, against pre-explosion terrain.
    Vec step;
    for(int i=0;i<3;++i) step[i]=1./((bounds.hi[i]-bounds.lo[i])*2.+1.);
    const double dx=(1.-std::floor(1./step[0])*step[0])/2.,
                 dz=(1.-std::floor(1./step[2])*step[2])/2.;
    int clear=0,total=0;
    auto coordinate=[&](int i,float t){return bounds.lo[i]+(bounds.hi[i]-bounds.lo[i])*t;};
    for(float x=0;x<=1;x=float(x+step[0])) for(float y=0;y<=1;y=float(y+step[1]))
        for(float z=0;z<=1;z=float(z+step[2])) {
            const Vec from{coordinate(0,x)+dx,coordinate(1,y),coordinate(2,z)+dz};
            ++total;
            if(!pickBlock(world,from,center,BlockPick::LineOfSight)) ++clear;
        }
    return float(clear)/total;
}
struct Impact {int damage;Vec impulse;};
inline std::optional<Impact> impact(const World &world,Vec center,float strength,Box bounds,Vec feet,float eyeHeight) {
    const double diameter=strength*2.f;
    auto delta=displacement(feet,center,-1);
    const auto length=[](Vec v){return float(std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]));};
    const double range=length(delta)/diameter;
    if(range>1.) return {};
    delta[1]+=eyeHeight;
    const double len=length(delta);
    if(len==0) return {};
    const double factor=(1.-range)*exposure(world,center,bounds);
    for(auto &axis:delta) axis=axis/len*factor;
    return Impact{int((factor*factor+factor)/2.*8.*diameter+1.),delta};
}
}
