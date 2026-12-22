#pragma once
#include "daylight.hpp"
#include "world.hpp"
#include <optional>

namespace Weather {
using Random=worldgen::detail::JavaRandom;

enum class Kind {Clear, Rain, Thunder};
struct Strength {
    float rain=0,thunder=0; // thunder already scaled by rain (adm.h).
    float daylight() const {return (1-rain*5.f/16)*(1-thunder*5.f/16);}
};
struct State {
    int clearTime=0,rainTime=0,thunderTime=0;
    bool raining=false,thundering=false;
    float rain=0,previousRain=0,thunder=0,previousThunder=0;
    int rainSound=0;
    Random rng{0};

    void restoreStrengths() {
        previousRain=rain=float(raining);
        previousThunder=thunder=float(raining && thundering);
    }
    Strength sample(float partial=1) const {
        const float r=previousRain+(rain-previousRain)*partial;
        return {r,r*(previousThunder+(thunder-previousThunder)*partial)};
    }
    void set(Kind kind,int seconds) {
        const int duration=20*seconds;
        clearTime=kind==Kind::Clear?duration:0;
        rainTime=thunderTime=kind==Kind::Clear?0:duration;
        raining=kind!=Kind::Clear;
        thundering=kind==Kind::Thunder;
    }
    void tick() {
        // adm.p processes thunder first, including when the clear timer expires.
        if(clearTime>0) {
            --clearTime;
            thunderTime=thundering?1:2;
            rainTime=raining?1:2;
        }
        if(thunderTime<=0) thunderTime=thundering?rng.integer(12000)+3600:rng.integer(168000)+12000;
        else if(!--thunderTime) thundering=!thundering;
        if(rainTime<=0) rainTime=raining?rng.integer(12000)+12000:rng.integer(168000)+12000;
        else if(!--rainTime) raining=!raining;
        previousRain=rain;
        previousThunder=thunder;
        auto approach=[](float value,bool target) {
            return std::clamp(float(double(value)+(target?.01:-.01)),0.f,1.f);
        };
        rain=approach(rain,raining);
        thunder=approach(thunder,thundering);
    }
    // bcy/gm replace both endpoints. WorldClient (bdb.p) does not advance
    // the atmospheric strengths locally, even between server packets.
    void packet(int reason,float value) {
        if(!std::isfinite(value)) return;
        switch(reason) {
        case 1:raining=true;previousRain=rain=0;break;
        case 2:raining=false;previousRain=rain=1;break;
        case 7:previousRain=rain=std::clamp(value,0.f,1.f);break;
        case 8:previousThunder=thunder=std::clamp(value,0.f,1.f);break;
        }
    }
};

enum class Fall {None, Rain, Snow};
inline bool allowsRain(int id) {
    const auto &b=worldgen::biome(id);
    using namespace worldgen;
    return !b.snowy && b.family!=Desert && b.family!=Nether && b.family!=End &&
        b.family!=Savanna && b.family!=Mesa;
}
inline Fall fall(int id,int x,int y,int z) {
    if(!allowsRain(id) && !worldgen::biome(id).snowy) return Fall::None;
    return worldgen::biomeTemperature(id,x,y,z)>=.15f?Fall::Rain:Fall::Snow;
}

// amy.h: material blocking movement or a liquid, not skylight height
// or the top of a collision box. Leaves and glass stop precipitation.
inline bool stops(Block b) {
    return VanillaLight::stopsPrecipitation(b);
}
inline std::optional<int> height(const World &world,int x,int z) {
    return world.precipitationHeight(x,z);
}
inline int attempts(float strength,bool fancy,int quality) {
    if(!fancy) strength*=.5f;
    const int count=int(100.f*strength*strength);
    return quality>=2?0:count>>quality;
}

template<class Spawn,class Play>
void impacts(const World &world,State &state,Cell player,int tick,bool fancy,int quality,Spawn spawn,Play play) {
    Random rng(std::uint64_t(tick)*312987231);
    int hits=0;
    Vec chosen{};
    for(int i=0,n=attempts(state.rain,fancy,quality);i<n;++i) {
        const int x0=rng.integer(10),x1=rng.integer(10),z0=rng.integer(10),z1=rng.integer(10);
        const int x=player[0]+x0-x1,z=player[2]+z0-z1;
        const auto top=height(world,x,z);
        if(!top || *top<0 || std::abs(*top-player[1])>10) continue;
        const int biome=world.biomeId(x,z);
        if(!allowsRain(biome) || fall(biome,x,*top,z)!=Fall::Rain) continue;
        const double dx=rng.unit(),dz=rng.unit();
        const Block b=world.get({x,*top-1,z});
        if(Item::lava(b)) spawn(true,{x+dx,*top+.1f,z+dz});
        else if(b) {
            // Liquid blocks use unit bounds for this display effect.
            const double y=*top-1+.1f+Item::bounds(b).hi[1];
            if(rng.integer(++hits)==0) chosen={x+dx,y-1,z+dz};
            spawn(false,{x+dx,y,z+dz});
        }
    }
    if(hits && rng.integer(3)<state.rainSound++) {
        state.rainSound=0;
        const bool overhead=chosen[1]>player[1]+1 && height(world,player[0],player[2]).value_or(-1)>player[1];
        play(chosen,overhead?.1f:.2f,overhead?.5f:1.f);
    }
}

inline std::vector<Vertex> geometry(const World &world,Vec feet,Cell viewer,Cell origin,int tick,float partial,
                                    float strength,bool fancy) {
    std::vector<Vertex> mesh;
    if(strength<=0) return mesh;
    const int r=fancy?10:5;
    mesh.reserve(6*(2*r+1)*(2*r+1));
    for(int dz=-r;dz<=r;++dz) for(int dx=-r;dx<=r;++dx) {
        // At the center vanilla's direction normalizes (0,0); skip
        // the degenerate quad rather than send NaNs into the vertex stream.
        if(!dx && !dz) continue;
        const int x=viewer[0]+dx,z=viewer[2]+dz;
        if(!world.cached({x>>4,z>>4})) continue;
        const int biome=world.biomeId(x,z);
        if(!allowsRain(biome) && !worldgen::biome(biome).snowy) continue;
        const auto top=height(world,x,z);
        const int lo=std::max(viewer[1]-r,top.value_or(-1)),hi=viewer[1]+r;
        if(lo>=hi) continue;
        const bool snow=fall(biome,x,lo,z)==Fall::Snow;
        const std::uint32_t ux=x,uz=z; // Java int multiplication wraps.
        const auto xSeed=ux*ux*3121u+ux*45238971u,zSeed=uz*uz*418711u+uz*13761u;
        Random random(std::bit_cast<std::int32_t>(xSeed^zSeed));
        double u=0,v;
        if(snow) {
            const float time=tick+partial;
            const double uPhase=random.unit();
            const double uDrift=random.gaussian();
            const double vPhase=random.unit();
            const double vDrift=random.gaussian();
            u=uPhase+time*.01*float(uDrift);
            v=((tick&511)+partial)/512.f+vPhase+time*float(vDrift)*.001;
        } else v=(((std::uint32_t(tick)+xSeed+zSeed)&31)+partial)/32.*(3+random.unit());
        // Shift the entire quad by whole texture periods to keep precision.
        u-=std::floor(u);
        v+=(lo&3)*.25;
        v-=std::floor(v);
        const double ex=x+.5-feet[0],ez=z+.5-feet[2];
        const float alpha=((1-float((ex*ex+ez*ez)/(r*r)))*(snow?.3f:.5f)+.5f)*strength;
        if(alpha<=.1f) continue;
        const float n=.5f/std::hypot(float(dx),float(dz)),nx=-dz*n,nz=dx*n;
        const float px=float(x-origin[0])+.5f,pz=float(z-origin[2])+.5f;
        const float tile=snow?Item::SnowWeatherTile:Item::RainWeatherTile;
        for(int corner:{0,1,2,2,1,3}) {
            const bool right=corner&1,upper=corner&2;
            const int y=upper?hi:lo;
            mesh.push_back({px+(right?nx:-nx),float(y-origin[1]),pz+(right?nz:-nz),
                float(u+right),float((y-lo)*.25+v),tile,1,1024.f+alpha});
        }
    }
    return mesh;
}
}
