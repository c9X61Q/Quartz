#include "worldgen.hpp"
#include <numbers>

namespace worldgen {
using namespace detail;
namespace {
constexpr State Air=state(0),Stone=state(1),Grass=state(2),Dirt=state(3),CoarseDirt=state(3,1),Podzol=state(3,2),
    Bedrock=state(7),Water=state(9),Sand=state(12),RedSand=state(12,1),Gravel=state(13),Sandstone=state(24),
    Ice=state(79),Snow=state(80),Mycelium=state(110),Lily=state(111),OrangeClay=state(159,1),
    HardenedClay=state(172),RedSandstone=state(179);
constexpr int sea=Overworld::seaLevel;

Simplex seededSimplex(std::uint64_t seed) {
    JavaRandom random(seed);
    Simplex noise;
    noise.initialize(random);
    return noise;
}

}

float biomeTemperature(int id,int x,int y,int z) {
    auto temp=biome(id).temperature;
    if(y<=64) return temp;
    static const auto heights=seededSimplex(1234);
    return temp-(float(heights.sample(x/8.,z/8.)*4)+y-64.f)*.05f/30.f;
}

namespace {
// ady.b, with the top and filler selected by the biome's a(...) override.
State normalColumn(Primer &chunk,int x,int z,int id,double noise,JavaRandom &random) {
    auto at=[&](int y)->State&{return chunk.at(z&15,y,x&15);};
    State biomeTop=Grass,biomeFill=Dirt;
    const auto family=biome(id).family;
    if(family==Desert || family==Beach) biomeTop=biomeFill=Sand;
    else if(family==StoneBeach) biomeTop=biomeFill=Stone;
    else if(family==Mushroom) biomeTop=Mycelium;
    else if(id==140) biomeTop=Snow;
    else if(id==32 || id==33 || id==160 || id==161) {
        if(noise>1.75) biomeTop=CoarseDirt;
        else if(noise>-.95) biomeTop=Podzol;
    } else if(id==163 || id==164) {
        if(noise>1.75) biomeTop=biomeFill=Stone;
        else if(noise>-.5) biomeTop=CoarseDirt;
    } else if(family==Hills) {
        if((id==131 || id==162) && (noise<-1 || noise>2)) biomeTop=biomeFill=Gravel;
        else if((id==3 || id==131 || id==162) && noise>1) biomeTop=biomeFill=Stone;
    } else if(family==Swamp) {
        static const auto pools=seededSimplex(2345);
        double wet=pools.sample(x*.25,z*.25);
        if(wet>0) for(int y=255;y>=0;--y) if(at(y)!=Air) {
            if(y==62 && at(y)!=Water) {
                at(y)=Water;
                if(wet<.12) at(y+1)=Lily;
            }
            break;
        }
    }
    State top=biomeTop,fill=biomeFill;
    int remaining=-1,thickness=int(noise/3+3+random.unit()*.25);
    for(int y=255;y>=0;--y) {
        auto &block=at(y);
        if(y<=random.integer(5)) block=Bedrock;
        else if(block==Air) remaining=-1;
        else if(block==Stone) {
            if(remaining==-1) {
                if(thickness<=0) {top=Air;fill=Stone;}
                else if(y>=sea-4 && y<=sea+1) {top=biomeTop;fill=biomeFill;}
                if(y<sea && top==Air) top=biomeTemperature(id,x,y,z)<.15f?Ice:Water;
                remaining=thickness;
                if(y>=sea-1) block=top;
                else if(y<sea-7-thickness) {top=Air;fill=Stone;block=Gravel;}
                else block=fill;
            } else if(remaining>0) {
                --remaining;
                block=fill;
                if(remaining==0 && (fill==Sand || fill==RedSand)) {
                    remaining=random.integer(4)+std::max(0,y-63);
                    fill=fill==RedSand?RedSandstone:Sandstone;
                }
            }
        }
    }
    return biomeTop;
}
}

namespace {
std::uint32_t biomeColor(int id,int x,int y,int z,std::span<const std::uint32_t> colormap) {
    double warmth=std::clamp(biomeTemperature(id,x,y,z),0.f,1.f);
    double dampness=std::clamp(biome(id).rainfall,0.f,1.f)*warmth;
    int u=int((1-warmth)*255),v=int((1-dampness)*255);
    return colormap[v*256+u]&0xffffff;
}
}

std::uint32_t foliageColor(int id,int x,int y,int z,std::span<const std::uint32_t> colormap) {
    if(biome(id).family==Mesa) return 10387789;
    if(biome(id).family==Swamp) return 6975545;
    return biomeColor(id,x,y,z,colormap);
}

std::uint32_t grassColor(int id,int x,int y,int z,std::span<const std::uint32_t> colormap) {
    const auto &base=biome(id);
    if(base.family==Mesa) return 9470285;
    if(base.family==Swamp) {
        static const auto shade=seededSimplex(2345);
        return shade.sample(x*.0225,z*.0225)<-.1?5011004:6975545;
    }
    std::uint32_t color=biomeColor(id,x,y,z,colormap);
    if(id==Roofed || id==157) color=((color&16711422)+2634762)>>1;
    return color;
}

void Overworld::mesaColumn(Primer &chunk,int x,int z,int id,double noise,JavaRandom &random) const {
    int pillar=0;
    if(id==165) {
        int bx=(x&~15)+(z&15),bz=(z&~15)+(x&15);
        double rise=std::min(std::abs(noise),simplex(mesaPillars,bx*.25,bz*.25));
        if(rise>0) {
            double cap=std::abs(simplex(mesaPillarLimit,bx/512.,bz/512.));
            pillar=int(std::min(rise*rise*2.5,std::ceil(cap*50)+14)+64);
        }
    }
    auto at=[&](int y)->State&{return chunk.at(z&15,y,x&15);};
    int bandShift=int(std::floor(simplex(mesaBandOffset,x/512.,x/512.)*2+.5));
    auto band=[&](int y){return mesaBands[(y+bandShift)&63];};
    const bool forest=id==38 || id==166;
    int thickness=int(noise/3+3+random.unit()*.25);
    bool plainClay=std::cos(noise/3*std::numbers::pi)>0;
    int remaining=-1;
    bool underRedSand=false;
    State fill=state(159);
    for(int y=255;y>=0;--y) {
        auto &block=at(y);
        if(block==Air && y<pillar) block=Stone;
        if(y<=random.integer(5)) block=Bedrock;
        else if(block==Air) remaining=-1;
        else if(block==Stone) {
            if(remaining==-1) {
                underRedSand=false;
                if(thickness<=0) fill=Stone;
                else if(y>=sea-4 && y<=sea+1) fill=state(159);
                remaining=thickness+std::max(0,y-sea);
                if(y>=sea-1) {
                    if(forest && y>86+thickness*2) block=plainClay?CoarseDirt:Grass;
                    else if(y>sea+3+thickness) {
                        if(y<64 || y>127) block=OrangeClay;
                        else block=plainClay?HardenedClay:band(y);
                    } else {block=RedSand;underRedSand=true;}
                } else block=fill==state(159)?OrangeClay:fill;
            } else if(remaining>0) {
                --remaining;
                block=underRedSand?OrangeClay:band(y);
            }
        }
    }
}

SurfaceTops Overworld::cover(int chunkX,int chunkZ,Primer &chunk,const std::vector<int> &columns) const {
    JavaRandom random(std::uint64_t(chunkX)*341873128712ULL+std::uint64_t(chunkZ)*132897987541ULL);
    const auto noise=simplexSurface(surface,chunkX*16,chunkZ*16);
    SurfaceTops tops{};
    // aoa visits its surface in X/Z order, but ady writes local Z/X to
    // the primer. Keep the original arguments for swamp/mesa noise.
    for(int x=0;x<16;++x) for(int z=0;z<16;++z) {
        int index=z+x*16,id=columns[index];
        if(biome(id).family==Mesa) {
            mesaColumn(chunk,chunkX*16+x,chunkZ*16+z,id,noise[index],random);
            tops[id]=RedSand;
        } else tops[id]=normalColumn(chunk,chunkX*16+x,chunkZ*16+z,id,noise[index],random);
    }
    return tops;
}
}
