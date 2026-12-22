#pragma once
#include "entity_light.hpp"
#include "weather.hpp"

namespace FrozenSurface {
inline bool cold(int biome,Cell c) {
    return worldgen::biomeTemperature(biome,c[0],c[1],c[2])<=.15f;
}
inline bool canFreeze(const World &world,EntityLight &light,Cell c,int biome,bool edgeOnly) {
    if(!LiquidTicks::inside(c) || !world.cached({c[0]>>4,c[2]>>4}) ||
       world.get(c)!=Item::Water || !cold(biome,c)) return false;
    if(edgeOnly) {
        bool edge=false;
        for(int i=0;i<4;++i) {
            const auto n=horizontalNeighbor(c,i);
            if(!world.cached({n[0]>>4,n[2]>>4})) return false;
            edge|=!Item::water(world.get(n));
        }
        if(!edge) return false;
    }
    return !light.blockAtLeast(c,10);
}
inline bool canSnow(const World &world,EntityLight &light,Cell c,int biome) {
    return LiquidTicks::inside(c) && world.cached({c[0]>>4,c[2]>>4}) &&
           world.get(c)==Item::Air && cold(biome,c) &&
           VanillaLight::supportsSnow(world.get({c[0],c[1]-1,c[2]})) && !light.blockAtLeast(c,10);
}
inline void column(World &world,EntityLight &light,int x,int z,float rain) {
    const auto y=world.precipitationHeight(x,z);
    if(!y || *y<=0) return;
    const int biome=world.biomeId(x,z);
    const Cell top{x,*y,z},below{x,*y-1,z};
    if(!cold(biome,top) && !cold(biome,below)) return;
    if(!world.liquidNeighborhoodReady(below)) return;
    if(canFreeze(world,light,below,biome,true)) world.editBlock(below,Item::Ice);
    if(rain>.2f && canSnow(world,light,top,biome)) world.editBlock(top,Item::SnowLayer1);
}

inline int meltThreshold(Block b) {return b==Item::Ice?12-VanillaLight::opacity(b):12;}
inline Block meltedBlock(Block b) {return b==Item::Ice?Block(Item::Water):Block(Item::Air);}
inline int meltedSnowballs(Block b) {return b==Item::Snow?4:0;}

inline void melt(World &world,EntityLight &light,Cell c,const auto &snowballs) {
    const auto b=world.get(c);
    if(!Item::meltsInBlockLight(b) || !world.liquidNeighborhoodReady(c) ||
       !light.blockAtLeast(c,meltThreshold(b))) return;
    if(meltedBlock(b)==Item::Water) world.meltIce(c);
    else world.editBlock(c,Item::Air);
    if(const int drops=meltedSnowballs(b)) snowballs(c,drops);
}

struct Ticks {
    // le.h uses separate random sources for selecting columns and cells.
    // Other block types and vanilla's shared world RNG are outside this pass.
    static constexpr int maxSpeed=4096;
    Weather::Random chance{0};
    std::uint32_t locations=0;
    int rate=3;
    explicit Ticks(std::uint64_t seed=0):chance(seed^0x66726f7a656eULL) {
        locations=std::uint32_t(chance.integer(1<<16))<<16;
        locations|=chance.integer(1<<16);
    }
    Cell next(Chunk chunk,int section) {
        locations=locations*3u+1013904223u;
        const unsigned p=locations>>2;
        return {chunk.first*16+int(p&15),section*16+int((p>>16)&15),chunk.second*16+int((p>>8)&15)};
    }
    void tick(World &world,Chunk player,int radius,float rain,const auto &snowballs) {
        if(world.remote()) return;
        EntityLight light(world);
        for(int x=player.first-radius;x<=player.first+radius;++x)
            for(int z=player.second-radius;z<=player.second+radius;++z) {
                const Chunk chunk{x,z};
                if(x<-1875000 || x>=1875000 || z<-1875000 || z>=1875000 || !world.cached(chunk)) continue;
                if(chance.integer(16)==0) {
                    const auto p=next(chunk,0);
                    column(world,light,p[0],p[2],rain);
                }
                if(rate==0) continue;
                for(auto sections=world.meltableSections(chunk);sections;sections&=sections-1) {
                    const int layer=std::countr_zero(sections);
                    for(int i=0;i<rate;++i) melt(world,light,next(chunk,layer),snowballs);
                }
            }
    }
};
}
