#include "worldgen.hpp"
#include <memory>

namespace worldgen {
using detail::JavaRandom;

JavaRandom populationRandom(std::int64_t seed,int chunkX,int chunkZ) {
    JavaRandom world(seed);
    // aoa.populate uses Java's signed truncation toward zero, including for
    // negative even values. Keep the coordinate products modulo 2^64.
    auto odd=[](std::uint64_t bits) {
        return std::uint64_t(std::bit_cast<std::int64_t>(bits)/2*2+1);
    };
    auto xFactor=odd(world.longBits()),zFactor=odd(world.longBits());
    return JavaRandom((std::uint64_t(chunkX)*xFactor+std::uint64_t(chunkZ)*zFactor)^std::uint64_t(seed));
}

namespace {
using Candidates=std::array<Primer,4>;
constexpr bool stone(State block) {return (block&4095)==1;}

// apj: Java rounds the initial horizontal endpoints in float, then
// interpolates in double. Both details affect exact block selection.
void vein(Candidates &candidates,JavaRandom &random,int x,int y,int z,int originX,int originZ,int size,State block) {
    constexpr float pi=std::numbers::pi_v<float>;
    float angle=random.unitFloat()*pi;
    float dx=detail::wave(angle)*size/8.f,dz=detail::wave(angle,true)*size/8.f;
    double x0=float(x+8)+dx,x1=float(x+8)-dx,z0=float(z+8)+dz,z1=float(z+8)-dz;
    double y0=y+random.integer(3)-2,y1=y+random.integer(3)-2;
    auto floor=[](double v){return int(std::floor(v));};
    for(int i=0;i<size;++i) {
        float t=float(i)/size;
        double cx=x0+(x1-x0)*t,cy=y0+(y1-y0)*t,cz=z0+(z1-z0)*t;
        double spread=random.unit()*size/16.0;
        double radius=((detail::wave(pi*t)+1.f)*spread+1.0)/2;
        int minY=std::max(0,floor(cy-radius)),maxY=std::min(255,floor(cy+radius));
        int maxX=floor(cx+radius),maxZ=floor(cz+radius);
        for(int px=floor(cx-radius);px<=maxX;++px) {
            double nx=(px+.5-cx)/radius,xx=nx*nx;
            if(xx>=1) continue;
            for(int py=minY;py<=maxY;++py) {
                double ny=(py+.5-cy)/radius,xy=xx+ny*ny;
                if(xy>=1) continue;
                for(int pz=floor(cz-radius);pz<=maxZ;++pz) {
                    double nz=(pz+.5-cz)/radius;
                    if(xy+nz*nz>=1) continue;
                    int lx=px-originX,lz=pz-originZ;
                    auto &target=candidates[(lx>>4)*2+(lz>>4)].at(lx&15,py,lz&15);
                    // amg tests the block, ignoring metadata. An ore can
                    // replace diorite, but a later vein cannot replace ore.
                    if(!target || stone(target)) target=block;
                }
            }
        }
    }
}
}

OrePatch orePatch(JavaRandom &random,int chunkX,int chunkZ) {
    // aeb.a() order and ant.a defaults (the three stone variants are
    // deliberately diorite, granite, andesite).
    static constexpr struct {State block;int size,count,height;} ores[]={
        {state(3),33,10,256},{state(13),33,8,256},
        {state(1,3),33,10,80},{state(1,1),33,10,80},{state(1,5),33,10,80},
        {state(16),17,20,128},{state(15),9,20,64},{state(14),9,2,32},
        {state(73),8,8,16},{state(56),8,1,16}
    };
    auto candidates=std::make_unique<Candidates>();
    int originX=chunkX*16,originZ=chunkZ*16;
    for(const auto &ore:ores) for(int i=0;i<ore.count;++i) {
        int x=originX+random.integer(16),y=random.integer(ore.height),z=originZ+random.integer(16);
        vein(*candidates,random,x,y,z,originX,originZ,ore.size,ore.block);
    }
    // One lapis attempt, with a triangular height distribution centered at 16.
    int x=originX+random.integer(16);
    int y=random.integer(16);
    y+=random.integer(16);
    int z=originZ+random.integer(16);
    vein(*candidates,random,x,y,z,originX,originZ,7,state(21));
    OrePatch patch;
    for(unsigned quadrant=0;quadrant<patch.size();++quadrant) {
        const auto &blocks=(*candidates)[quadrant].blocks;
        for(unsigned i=0;i<blocks.size();++i)
            if(blocks[i]) patch[quadrant].push_back({std::uint16_t(i),blocks[i]});
    }
    return patch;
}

void applyOres(Primer &chunk,std::span<const OrePlacement> patch) {
    for(const auto &placement:patch)
        if(stone(chunk.blocks[placement.index])) chunk.blocks[placement.index]=placement.block;
}

Primer Overworld::baseChunk(int chunkX,int chunkZ,const std::vector<int> &columns) const {
    auto chunk=stoneAndWater(density(chunkX,chunkZ));
    auto tops=cover(chunkX,chunkZ,chunk,columns);
    carve(Carver::Caves,chunkX,chunkZ,chunk,columns,tops);
    carve(Carver::Ravines,chunkX,chunkZ,chunk,columns,tops);
    return chunk;
}

OrePatch Overworld::oreOnlyPopulation(int chunkX,int chunkZ) const {
    auto random=populationRandom(std::bit_cast<std::int64_t>(seedBits),chunkX,chunkZ);
    // aoa still draws the lava lake chance when useLavaLakes is false:
    // the chance check comes before the settings flag in the condition.
    random.integer(8);
    return orePatch(random,chunkX,chunkZ);
}
}
