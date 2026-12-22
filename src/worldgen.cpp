#include "worldgen.hpp"

namespace worldgen {
using namespace detail;

Overworld::Overworld(std::int64_t seed,Preset type,int version,bool structures)
    :preset(type),populationVersion(version),mapFeatures(structures),seedBits(seed),biomes(seed,type) {
    JavaRandom random(seed);
    minLimit.initialize(random);
    maxLimit.initialize(random);
    blend.initialize(random);
    surface.initialize(random);
    // aoa constructs the scale noise before the depth noise even though
    // the default generator never samples the former.
    Octaves<10> scale;
    scale.initialize(random);
    depth.initialize(random);

    // aek builds its colored bands from the world seed. Its Bryce noise
    // takes the cached seed, which starts at zero in a fresh instance.
    JavaRandom bands(seed),pillars(0);
    mesaBandOffset.initialize(bands);
    mesaPillars.initialize(pillars);
    mesaPillarLimit.initialize(pillars);
    mesaBands.fill(state(172));
    for(int y=0;y<64;++y) {
        y+=bands.integer(5)+1;
        if(y<64) mesaBands[y]=state(159,1);
    }
    auto colorBands=[&](int color,int minWidth) {
        int count=bands.integer(4)+2;
        for(int i=0;i<count;++i) {
            int width=bands.integer(3)+minWidth;
            int start=bands.integer(64);
            for(int y=start;y<64 && y<start+width;++y) mesaBands[y]=state(159,color);
        }
    };
    colorBands(4,1);colorBands(12,2);colorBands(14,1);
    int whites=bands.integer(3)+3;
    for(int i=0,y=0;i<whites;++i) {
        y+=bands.integer(16)+4;
        if(y>=64) continue;
        mesaBands[y]=state(159,0);
        if(y>1 && bands.boolean()) mesaBands[y-1]=state(159,8);
        if(y<63 && bands.boolean()) mesaBands[y+1]=state(159,8);
    }
}

Density Overworld::density(int chunkX,int chunkZ) const {
    const auto nearby=biomes.densityBiomes(chunkX,chunkZ);
    constexpr float spacing=684.412f;
    auto min=perlin<33>(minLimit,chunkX*4,chunkZ*4,spacing,spacing,spacing);
    auto max=perlin<33>(maxLimit,chunkX*4,chunkZ*4,spacing,spacing,spacing);
    auto main=perlin<33>(blend,chunkX*4,chunkZ*4,spacing/80.f,spacing/160.f,spacing/80.f);
    auto ground=perlin<1>(depth,chunkX*4,chunkZ*4,200,1,200);
    static const auto weights=[] {
        std::array<float,25> out{};
        for(int x=-2;x<=2;++x) for(int z=-2;z<=2;++z)
            out[x+2+(z+2)*5]=10.f/std::sqrt(x*x+z*z+.2f);
        return out;
    }();
    Density result;
    for(int x=0;x<5;++x) for(int z=0;z<5;++z) {
        float root=0,variation=0,total=0;
        const float center=biome(nearby[x+2+(z+2)*10]).root;
        for(int dx=-2;dx<=2;++dx) for(int dz=-2;dz<=2;++dz) {
            const auto &neighbor=biome(nearby[x+dx+2+(z+dz+2)*10]);
            float height=neighbor.root,roughness=neighbor.variation;
            if(preset==Preset::Amplified && height>0.f) {
                height=1.f+height*2.f;
                roughness=1.f+roughness*4.f;
            }
            float weight=weights[dx+2+(dz+2)*5]/(height+2.f);
            if(neighbor.root>center) weight*=.5f;
            root+=height*weight;
            variation+=roughness*weight;
            total+=weight;
        }
        root/=total;
        variation/=total;
        root=(root*4.f-1.f)/8.f;
        variation=variation*.9f+.1f;
        double depthOffset=ground[x*5+z]/8000;
        if(depthOffset<0) depthOffset=-depthOffset*.3;
        depthOffset=depthOffset*3-2;
        if(depthOffset<0) depthOffset=std::max(-1.,depthOffset/2)/1.4/2;
        else depthOffset=std::min(1.,depthOffset)/8;
        double height=(root+depthOffset*.2)*8.5/8;
        double midpoint=8.5+height*4;
        for(int y=0;y<33;++y) {
            int index=(x*5+z)*33+y;
            double falloff=(y-midpoint)*12*128/256/variation;
            if(falloff<0) falloff*=4;
            auto a=min[index]/512,b=max[index]/512,t=(main[index]/10+1)/2;
            double value=(t<0?a:t>1?b:a+(b-a)*t)-falloff;
            if(y>29) {
                double upper=(y-29)/3.f;
                value=value*(1-upper)+(-10)*upper;
            }
            result[index]=value;
        }
    }
    return result;
}

Primer Overworld::stoneAndWater(const Density &samples) {
    Primer result;
    for(int x=0;x<4;++x) for(int z=0;z<4;++z) for(int y=0;y<32;++y) {
        auto sample=[&](int dx,int dz,int dy){return samples[((x+dx)*5+z+dz)*33+y+dy];};
        double a=sample(0,0,0),b=sample(0,1,0),c=sample(1,0,0),d=sample(1,1,0);
        const double da=(sample(0,0,1)-a)*.125,db=(sample(0,1,1)-b)*.125;
        const double dc=(sample(1,0,1)-c)*.125,dd=(sample(1,1,1)-d)*.125;
        for(int dy=0;dy<8;++dy) {
            double north=a,south=b;
            const double dn=(c-a)*.25,ds=(d-b)*.25;
            int height=y*8+dy;
            for(int dx=0;dx<4;++dx) {
                double step=(south-north)*.25;
                double value=north-step;
                for(int dz=0;dz<4;++dz) {
                    value+=step;
                    result.at(x*4+dx,height,z*4+dz)=value>0?state(1):height<seaLevel?state(9):state(0);
                }
                north+=dn;south+=ds;
            }
            a+=da;b+=db;c+=dc;d+=dd;
        }
    }
    return result;
}

std::array<int,2> Overworld::spawnCandidate(JavaRandom &random) const {
    // aec.a(0,0,256,...) replaces the candidate only on a successful draw,
    // and counts replacements rather than counting every acceptable cell.
    constexpr int radius=64,side=2*radius+1;
    const auto coarse=biomes.coarseBiomes(-radius,-radius,side,side);
    std::array<int,2> position{};
    int replacements=0;
    for(int z=0;z<side;++z) for(int x=0;x<side;++x) {
        int id=coarse[x+z*side];
        if(id!=Forest && id!=Plains && id!=Taiga && id!=TaigaHills && id!=ForestHills && id!=Jungle && id!=JungleHills) continue;
        if(!replacements || random.integer(replacements+1)==0) {
            position={(x-radius)*4,(z-radius)*4};
            ++replacements;
        }
    }
    return position;
}
}
