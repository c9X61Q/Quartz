#pragma once
#include "particles.hpp"

namespace LiquidDisplay {
inline float fizzPitch(worldgen::detail::JavaRandom &rng) {
    const float a=rng.unitFloat(),b=rng.unitFloat();
    return 2.6f+(a-b)*.8f;
}
inline void fizz(Cell c,worldgen::detail::JavaRandom &rng,const auto &spawn,const auto &play) {
    play("random.fizz",Vec{c[0]+.5,c[1]+.5,c[2]+.5},.5f,fizzPitch(rng));
    for(int i=0;i<8;++i) {
        const double x=rng.unit(),z=rng.unit();
        spawn(Particle::LargeSmoke,Vec{c[0]+x,c[1]+1.2,c[2]+z},Vec{});
    }
}
inline bool cached(const World &world,Cell p) {return world.cached({p[0]>>4,p[2]>>4});}

// pk.W / adm.a(AABB, material, entity). This is the visual contact test;
// Quartz still computes movement with its existing fluid integration.
inline std::optional<bool> waterContact(const World &world,Particle::Body body) {
    auto box=Box::player(body.feet,body.width*.5);
    box.hi[1]=body.feet[1]+body.height;
    box.lo[1]+=.4f;box.hi[1]-=.4f;
    if(box.lo[1]>box.hi[1]) std::swap(box.lo[1],box.hi[1]); // aug normalizes short AABBs.
    auto lo=box.lo,hi=box.hi;
    for(int i=0;i<3;++i) {
        lo[i]+=.001;hi[i]-=.001;
        if(lo[i]>hi[i]) std::swap(lo[i],hi[i]);
        hi[i]+=1;
    }
    const auto min=blockAt(lo),max=blockAt(hi);
    for(int x=min[0]>>4;x<=max[0]>>4;++x)
        for(int z=min[2]>>4;z<=max[2]>>4;++z)
            if(!world.cached({x,z})) return std::nullopt;
    for(int x=min[0];x<max[0];++x)
        for(int y=min[1];y<max[1];++y)
            for(int z=min[2];z<max[2];++z) {
                const auto b=world.get({x,y,z});
                if(Item::water(b) && max[1]>=y+double(Item::liquidSurface(b))) return true;
            }
    return false;
}

struct Contact {
    std::optional<bool> wet;
    bool entered(std::optional<bool> next) {
        // No splash on the first tick, or on re-entering the loaded area
        // with no known previous dry state.
        const bool entry=wet==false && next==true;
        wet=next;
        return entry;
    }
};

inline float soundVolume(Vec v,float scale) {
    return std::min(1.f,float(std::sqrt(.2f*v[0]*v[0]+v[1]*v[1]+.2f*v[2]*v[2]))*scale);
}

// pk.X: body-width distributions are independent for bubbles and splashes.
inline void splash(Particle::Body body,Vec velocity,worldgen::detail::JavaRandom &random,
                   const auto &spawn,const auto &sound) {
    auto f=[&]{return random.unitFloat();};
    const float high=f(),low=f();
    sound(soundVolume(velocity,.2f),1.f+(high-low)*.4f);
    const float width=float(body.width);
    const double y=std::floor(body.feet[1])+1;
    for(int id:{Particle::Bubble,Particle::Splash}) for(int i=0;i<1.f+width*20.f;++i) {
        const double x=body.feet[0]+(f()*2-1)*width,z=body.feet[2]+(f()*2-1)*width;
        Vec v=velocity;
        if(id==Particle::Bubble) v[1]-=f()*.2f;
        spawn(id,{x,y,z},v);
    }
}

// ahv.c: deliberately use the logic block's max Y for the lava splash,
// rather than the mesh's smoothed fluid corners.
inline void sample(const World &world,Cell p,worldgen::detail::JavaRandom &random,
                   const auto &spawn,const auto &sound) {
    if(!cached(world,p)) return;
    const auto b=world.get(p);
    if(b==Item::Mycelium) { // aib: same random display loop as liquids.
        if(random.integer(10)==0) {
            const auto x=random.unitFloat(),z=random.unitFloat();
            spawn(Particle::TownAura,{p[0]+x,p[1]+1.1f,p[2]+z},{});
        }
        return;
    }
    if(const int power=Item::wirePower(b)) {
        // ajb's client display tick: use the raw float color (before the
        // packed block tint) and spawn just above a powered dust tile.
        const double x=p[0]+.5+(random.unitFloat()-.5)*.2;
        const double z=p[2]+.5+(random.unitFloat()-.5)*.2;
        const auto c=Circuit::color(power);
        spawn(Particle::RedDust,{x,p[1]+1/16.,z},{c[0],c[1],c[2]});
        return;
    }
    if(Item::litRedstoneTorch(b)) { // ajd: wall offset points back toward the mount.
        Vec at{p[0]+.5+(random.unit()-.5)*.2,p[1]+.7+(random.unit()-.5)*.2,p[2]+.5+(random.unit()-.5)*.2};
        const auto dir=Item::leverDirection(Item::torchMeta(b));
        if(!dir[1]) {at[0]-=.27*dir[0];at[1]+=.22;at[2]-=.27*dir[2];}
        spawn(Particle::RedDust,at,{});
        return;
    }
    if(Item::poweredRepeater(b)) { // ajf: sample one of the two torches.
        Vec at{(p[0]+.5f)+(random.unitFloat()-.5f)*.2,(p[1]+.4f)+(random.unitFloat()-.5f)*.2,
               (p[2]+.5f)+(random.unitFloat()-.5f)*.2};
        const float offset=(random.boolean()?Circuit::repeaterDelay(b)-1:-5)/16.f;
        const auto dir=Circuit::inputSide(b);
        at[0]+=offset*dir[0];at[2]+=offset*dir[2];
        spawn(Particle::RedDust,at,{});
        return;
    }
    if(!Item::liquid(b)) return;
    const auto [x,y,z]=p;
    auto f=[&]{return random.unitFloat();};
    if(Item::water(b)) {
        const int level=Item::liquidLevel(b);
        if(level>0 && level<8) {
            if(random.integer(64)==0) {
                const float volume=f()*.25f+.75f,pitch=f()+.5f;
                sound("liquid.water",{x+.5,y+.5,z+.5},volume,pitch);
            }
        } else if(random.integer(10)==0) {
            spawn(Particle::Suspended,{x+double(f()),y+double(f()),z+double(f())},{});
        }
    } else if(world.get({x,y+1,z})==Item::Air) {
        if(random.integer(100)==0) {
            Vec pos{x+double(f()),y+1.,z+double(f())};
            spawn(Particle::LavaPop,pos,{});
            const float volume=.2f+f()*.2f,pitch=.9f+f()*.15f;
            sound("liquid.lavapop",pos,volume,pitch);
        }
        if(random.integer(200)==0) {
            const float volume=.2f+f()*.2f,pitch=.9f+f()*.15f;
            sound("liquid.lava",{double(x),double(y),double(z)},volume,pitch);
        }
    }
    // adm.a(World, BlockPos): a full supporting top above open material.
    // Upper slabs/stairs and other special top states are not represented
    // by Quartz's current block catalog.
    if(random.integer(10)==0 && VanillaLight::normalCube(world.get({x,y-1,z}))) {
        const auto below=world.get({x,y-2,z});
        const bool blocksMovement=Particle::solidMaterial(below) && below!=Item::Cactus;
        if(!blocksMovement && !Item::liquid(below))
            spawn(Item::water(b)?Particle::DripWater:Particle::DripLava,{x+double(f()),y-1.05,z+double(f())},{});
    }
}

inline void tick(const World &world,Cell player,worldgen::detail::JavaRandom &positions,
                 worldgen::detail::JavaRandom &effects,const auto &spawn,const auto &sound) {
    // bdb.b: a triangular spatial distribution, sampled with replacement.
    for(int i=0;i<1000;++i) {
        auto p=player;
        for(auto &axis:p) {axis+=positions.integer(16);axis-=positions.integer(16);}
        sample(world,p,effects,spawn,sound);
    }
}
}
