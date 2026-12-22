#include "worldgen.hpp"
#include "worldgen_features.hpp"
#include "worldgen_springs.hpp"
#include "vanilla_light.hpp"
#include <stdexcept>

namespace worldgen {
namespace {
using detail::JavaRandom;
constexpr int quadrant(int x,int z) {return (x>>4)*2+(z>>4);}
constexpr int worldLimit=30000000;
constexpr bool insideChunk(int x,int z) {
    return x>=-worldLimit/16 && x<worldLimit/16 && z>=-worldLimit/16 && z<worldLimit/16;
}
constexpr bool valid(int x,int y,int z,int chunkX,int chunkZ) {
    if(x<0 || x>=32 || z<0 || z>=32 || y<0 || y>=256) return false;
    x+=chunkX*16;
    z+=chunkZ*16;
    return x>=-worldLimit && x<worldLimit && z>=-worldLimit && z<worldLimit;
}
constexpr int id(State value) {return value&4095;}
constexpr bool liquid(State value) {return id(value)>=8 && id(value)<=11;}
constexpr bool plant(State value) {
    int block=id(value);
    return block==31 || block==32 || block==37 || block==38 || block==83 || block==106 || block==175 || block==111;
}
constexpr bool solid(State value) {return value && !liquid(value) && !plant(value) && id(value)!=78;}
constexpr int opacity(State value) {
    if(!value || plant(value) || id(value)==78 || id(value)==10 || id(value)==11) return 0;
    if(id(value)==18) return 1;
    if(id(value)==8 || id(value)==9 || id(value)==79) return 3;
    return 255;
}

constexpr int steps[6][3]={{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};

bool brightEnoughToPreventFrost(const PopulationArea &area,int x,int y,int z) {
    // No light <=15 can reach level 10 from more than five steps away.
    // Query the actual post-decoration blocks and each cell's absorption;
    // sky light is irrelevant for both adm.v and adm.f.
    constexpr int range=5,side=2*range+1,volume=side*side*side;
    auto index=[](int dx,int dy,int dz){return (range+dx)*side*side+(range+dy)*side+range+dz;};
    struct Node {int x,y,z;};
    // A Manhattan ball of radius five contains 231 cells. A cell enters
    // any one budget bucket at most once.
    std::array<std::array<Node,231>,range+1> order;
    std::array<int,range+1> size{};
    std::array<std::uint8_t,volume> work;
    work.fill(range+1);
    order[0][size[0]++]={0,0,0};
    work[index(0,0,0)]=0;
    for(int cost=0;cost<=range;++cost) for(int j=0;j<size[cost];++j) {
        auto p=order[cost][j];
        if(work[index(p.x,p.y,p.z)]!=cost) continue;
        const unsigned block=id(area.get(x+p.x,y+p.y,z+p.z));
        const auto traits=block<256?VanillaLight::blockTraits[block]:0;
        const int emission=(traits>>4)&15;
        if(emission>=cost+10) return true;
        int absorb=traits&15;
        if(absorb==15 && emission) absorb=1;
        int next=cost+std::max(1,absorb);
        if(next>range) continue;
        for(const auto &d:steps) {
            Node n{p.x+d[0],p.y+d[1],p.z+d[2]};
            auto &best=work[index(n.x,n.y,n.z)];
            if(best<=next) continue;
            best=std::uint8_t(next);
            order[next][size[next]++]=n;
        }
    }
    return false;
}

// Vanilla initializes sky by column. Indirect light spreads when a block
// changes (amy.a and adm.c), rather than simply flooding all existing caves.
class LakeLight {
    PopulationArea &area;
    static constexpr int side=32,capacity=32768;
    std::array<std::uint8_t,side*side*256> sky{},block{};
    std::array<int,side*side> heights{};
    struct Node {int x,y,z,value;};
    std::vector<Node> queue;
    static int column(int x,int z) {return x*side+z;}
    static int index(int x,int y,int z) {return column(x,z)*256+y;}
    bool inside(int x,int y,int z) const {return valid(x,y,z,area.chunkX,area.chunkZ);}
    int height(int x,int z) {
        int y=256;
        while(y>0 && !opacity(area.get(x,y-1,z))) --y;
        return y;
    }
    static int emission(State value) {return id(value)==10 || id(value)==11?15:0;}

    int desired(int x,int y,int z,bool skylight) const {
        if(skylight && y>=heights[column(x,z)]) return 15;
        auto material=area.get(x,y,z);
        int light=skylight?0:emission(material);
        int absorb=std::max(1,opacity(material));
        if(absorb>=15 && light) absorb=1;
        if(absorb>=15 || light>=14) return light;
        for(const auto &d:steps) light=std::max(light,get(x+d[0],y+d[1],z+d[2],skylight)-absorb);
        return light;
    }
    void propagate(int x,int y,int z,bool skylight) {
        if(!inside(x,y,z)) return;
        auto &values=skylight?sky:block;
        auto dist=[=](Node n){return std::abs(n.x-x)+std::abs(n.y-y)+std::abs(n.z-z);};
        auto enqueue=[&](int px,int py,int pz,int level) {
            if(inside(px,py,pz) && queue.size()<capacity) queue.push_back({px,py,pz,level});
        };
        queue.clear();
        int old=get(x,y,z,skylight),now=desired(x,y,z,skylight);
        if(now>old) enqueue(x,y,z,0);
        else if(now<old) {
            enqueue(x,y,z,old);
            for(std::size_t i=0;i<queue.size();++i) {
                auto n=queue[i];
                auto &value=values[index(n.x,n.y,n.z)];
                if(value!=n.value) continue;
                value=0;
                if(n.value==0 || dist(n)>=17) continue;
                for(const auto &d:steps) {
                    int px=n.x+d[0],py=n.y+d[1],pz=n.z+d[2];
                    int neighbor=n.value-std::max(1,opacity(area.get(px,py,pz)));
                    if(get(px,py,pz,skylight)==neighbor) enqueue(px,py,pz,neighbor);
                }
            }
        }
        constexpr int spread[6][3]={{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
        for(std::size_t i=0;i<queue.size();++i) {
            auto n=queue[i];
            auto &value=values[index(n.x,n.y,n.z)];
            int next=desired(n.x,n.y,n.z,skylight);
            bool grow=next>value;
            value=std::uint8_t(next);
            if(!grow || dist(n)>=17 || queue.size()>=capacity-6) continue;
            for(const auto &d:spread) {
                int px=n.x+d[0],py=n.y+d[1],pz=n.z+d[2];
                if(get(px,py,pz,skylight)<next) enqueue(px,py,pz,0);
            }
        }
    }
public:
    explicit LakeLight(PopulationArea &area):area(area) {
        queue.reserve(capacity);
        for(int x=0;x<side;++x) for(int z=0;z<side;++z) {
            if(!inside(x,0,z)) continue;
            int h=heights[column(x,z)]=height(x,z);
            auto first=sky.begin()+index(x,0,z);
            std::fill(first+h,first+256,15);
            int light=15;
            for(int y=h-1;y>=0 && light>0;--y) {
                light-=std::max(1,opacity(area.get(x,y,z)));
                first[y]=std::uint8_t(std::max(0,light));
            }
        }
    }
    int get(int x,int y,int z,bool skylight) const {
        if(y<0) y=0;
        if(!inside(x,y,z)) {
            int wx=area.chunkX*16+x,wz=area.chunkZ*16+z;
            return skylight && (y>=256 || wx<-worldLimit || wx>=worldLimit || wz<-worldLimit || wz>=worldLimit)?15:0;
        }
        return (skylight?sky:block)[index(x,y,z)];
    }
    void write(int x,int y,int z,State material) {
        auto previous=area.get(x,y,z);
        area.set(x,y,z,material);
        if(opacity(previous)==opacity(material) && emission(previous)==emission(material)) return;
        int &h=heights[column(x,z)];
        if((opacity(material) && y>=h) || (!opacity(material) && y==h-1)) {
            int next=height(x,z);
            if(next!=h) {
                int low=std::min(h,next),high=std::max(h,next);
                for(int yy=low;yy<=high;++yy) propagate(x,yy,z,true);
                int old=h;
                h=next;
                auto first=sky.begin()+index(x,0,z);
                std::fill(first+low,first+high,next<old?15:0);
                int light=15;
                for(int yy=next-1;yy>=0 && light>0;--yy) {
                    light-=std::max(1,opacity(area.get(x,yy,z)));
                    first[yy]=std::uint8_t(std::max(0,light));
                }
                for(int d=2;d<6;++d) for(int yy=low;yy<high;++yy)
                    propagate(x+steps[d][0],yy,z+steps[d][2],true);
                for(int yy=low;yy<high;++yy) propagate(x,yy,z,true);
            }
        }
        propagate(x,y,z,true);
        propagate(x,y,z,false);
    }
};

// apc: find terrain below the random origin, union 4–7 ellipsoids,
// validate the shell, then carve the cavity and restore its rim.
void lake(PopulationArea &area,OrePatch &writes,JavaRandom &random,std::unique_ptr<LakeLight> &lighting,
          int x,int y,int z,State fluid) {
    while(y>5 && area.get(x,y,z)==state(0)) --y;
    if(y<=4) return;
    y-=4;
    std::array<bool,16*16*8> mask{};
    auto index=[](int a,int b,int c) {return (a*16+c)*8+b;};
    auto marked=[&](int a,int b,int c) {
        return a>=0 && a<16 && b>=0 && b<8 && c>=0 && c<16 && mask[index(a,b,c)];
    };
    auto rim=[&](int a,int b,int c) {
        if(marked(a,b,c)) return false;
        for(const auto &offset:steps)
            if(marked(a+offset[0],b+offset[1],c+offset[2])) return true;
        return false;
    };
    auto write=[&](int px,int py,int pz,State block) {
        if(!valid(px,py,pz,area.chunkX,area.chunkZ) || area.get(px,py,pz)==block) return;
        lighting->write(px,py,pz,block);
        writes[quadrant(px,pz)].push_back({std::uint16_t(Primer::index(px&15,py,pz&15)),block});
    };
    int lobes=random.integer(4)+4;
    for(int n=0;n<lobes;++n) {
        double sx=random.unit()*6+3,sy=random.unit()*4+2,sz=random.unit()*6+3;
        double cx=random.unit()*(16-sx-2)+1+sx/2;
        double cy=random.unit()*(8-sy-4)+2+sy/2;
        double cz=random.unit()*(16-sz-2)+1+sz/2;
        for(int a=1;a<15;++a) for(int c=1;c<15;++c) for(int b=1;b<7;++b) {
            double dx=(a-cx)/(sx/2),dy=(b-cy)/(sy/2),dz=(c-cz)/(sz/2);
            if(dx*dx+dy*dy+dz*dz<1) mask[index(a,b,c)]=true;
        }
    }
    for(int a=0;a<16;++a) for(int c=0;c<16;++c) for(int b=0;b<8;++b) if(rim(a,b,c)) {
        auto block=area.get(x+a,y+b,z+c);
        if(b>=4?liquid(block):!solid(block) && id(block)!=id(fluid)) return;
    }
    if(!lighting) lighting=std::make_unique<LakeLight>(area);
    for(int a=0;a<16;++a) for(int c=0;c<16;++c) for(int b=0;b<8;++b)
        if(marked(a,b,c)) write(x+a,y+b,z+c,b>=4?state(0):fluid);
    for(int a=0;a<16;++a) for(int c=0;c<16;++c) for(int b=4;b<8;++b) {
        int px=x+a,py=y+b,pz=z+c;
        if(marked(a,b,c) && id(area.get(px,py-1,pz))==3 && lighting->get(px,py,pz,true)>0)
            write(px,py-1,pz,biome(area.biomeId(px,pz)).family==Mushroom?state(110):state(2));
    }
    if(fluid==state(11)) {
        for(int a=0;a<16;++a) for(int c=0;c<16;++c) for(int b=0;b<8;++b)
            if(rim(a,b,c) && (b<4 || random.integer(2)!=0) && solid(area.get(x+a,y+b,z+c)))
                write(x+a,y+b,z+c,state(1));
    } else {
        for(int a=0;a<16;++a) for(int c=0;c<16;++c) {
            int px=x+a,py=y+4,pz=z+c;
            auto block=area.get(px,py,pz);
            if((block==state(8) || block==state(9)) &&
                biomeTemperature(area.biomeId(px,pz),area.chunkX*16+px,py,area.chunkZ*16+pz)<=.15f &&
                lighting->get(px,py,pz,false)<10) write(px,py,pz,state(79));
        }
    }
}

// The preceding stages already have the central 2x2 chunks in memory.
// Resolve a neighboring primer only if a spring actually reaches it.
class SpringArea final : public SpringWorld {
    PopulationArea &center;
    std::function<Primer(int,int)> load;
    mutable std::array<std::unique_ptr<Primer>,16> border;
    std::map<int,std::vector<OrePlacement>> &changes;
    Primer &chunk(int dx,int dz) const {
        if(dx>=0 && dx<2 && dz>=0 && dz<2) return center.chunks[dx*2+dz];
        auto &stored=border[springQuadrant(dx,dz)];
        if(!stored) stored=std::make_unique<Primer>(load(center.chunkX+dx,center.chunkZ+dz));
        return *stored;
    }
public:
    SpringArea(PopulationArea &area,decltype(load) read,decltype(changes) writes):
        center(area),load(std::move(read)),changes(writes) {}
    bool loaded(int x,int z) const override {
        return x>=center.chunkX-1 && x<=center.chunkX+2 && z>=center.chunkZ-1 && z<=center.chunkZ+2;
    }
    State get(SpringPos p) const override {
        const int x=p.x>>4,z=p.z>>4;
        if(!loaded(x,z)) return state(0);
        return chunk(x-center.chunkX,z-center.chunkZ).at(p.x&15,p.y,p.z&15);
    }
    void write(SpringPos p,State value) override {
        const int x=p.x>>4,z=p.z>>4;
        if(!loaded(x,z)) throw std::logic_error("Immediate spring write escaped the loaded neighborhood");
        const int dx=x-center.chunkX,dz=z-center.chunkZ;
        const auto index=std::uint16_t(Primer::index(p.x&15,p.y,p.z&15));
        chunk(dx,dz).blocks[index]=value;
        changes[springQuadrant(dx,dz)].push_back({index,value});
    }
};
}

State PopulationArea::get(int x,int y,int z) const {
    return valid(x,y,z,chunkX,chunkZ)?chunks[quadrant(x,z)].at(x&15,y,z&15):state(0);
}

int PopulationArea::biomeId(int x,int z) const {
    return columns[quadrant(x,z)][(x&15)+(z&15)*16];
}

void PopulationArea::set(int x,int y,int z,State block) {
    if(valid(x,y,z,chunkX,chunkZ)) chunks[quadrant(x,z)].at(x&15,y,z&15)=block;
}

void populateFrozenSurface(PopulationArea &area,OrePatch &writes) {
    auto place=[&](int x,int y,int z,State block) {
        area.set(x,y,z,block);
        writes[quadrant(x,z)].push_back({std::uint16_t(Primer::index(x&15,y,z&15)),block});
    };
    // aoa's final pass uses the precipitation height of each column in
    // [8,24), not a height map for one chunk or just the origin biome.
    for(int x=8;x<24;++x) for(int z=8;z<24;++z) {
        if(!valid(x,0,z,area.chunkX,area.chunkZ)) continue;
        const int biomeId=area.biomeId(x,z),wx=area.chunkX*16+x,wz=area.chunkZ*16+z;
        auto cold=[&](int y){return biomeTemperature(biomeId,wx,y,wz)<=.15f;};
        if(biome(biomeId).temperature>.15f && !cold(255)) continue;
        const auto &blocks=area.chunks[quadrant(x,z)].blocks;
        const int base=Primer::index(x&15,0,z&15);
        int y=255;
        State surface=0;
        for(;y>0;--y) {
            surface=blocks[base+y];
            if(VanillaLight::materialStopsPrecipitation(id(surface))) break;
        }
        if(y==0) continue;
        // Initial ice uses adm.v: even the center of a body of source
        // water freezes, unlike the edge-only check during weather ticks.
        if((surface==state(8) || surface==state(9)) && cold(y) && !brightEnoughToPreventFrost(area,x,y,z)) {
            place(x,y,z,state(79));
            surface=state(79);
        }
        if(y+1<256 && VanillaLight::snowSupportState(id(surface),surface>>12) &&
           !area.get(x,y+1,z) && cold(y+1) && !brightEnoughToPreventFrost(area,x,y+1,z))
            place(x,y+1,z,state(78));
    }
}

void PopulationPatch::apply(Primer &chunk,int quadrant) const {
    auto apply=[&](const auto &writes) {
        for(const auto &write:writes) {
            if((chunk.blocks[write.index]&4095)!=(write.block&4095)) chunk.dungeons.erase(write.index);
            chunk.blocks[write.index]=write.block;
        }
    };
    apply(structures[quadrant]);
    for(const auto &[index,chest]:structureChests[quadrant]) chunk.dungeons.chests.insert_or_assign(index,chest);
    for(const auto &[index,loot]:structureDispensers[quadrant]) chunk.dungeons.dispensers.insert_or_assign(index,loot);
    apply(lakes[quadrant]);
    apply(dungeonBlocks[quadrant]);
    for(const auto &[index,chest]:dungeonData[quadrant].chests) chunk.dungeons.chests.insert_or_assign(index,chest);
    for(const auto &[index,mob]:dungeonData[quadrant].spawners) chunk.dungeons.spawners.insert_or_assign(index,mob);
    apply(preDecoration[quadrant]);
    applyOres(chunk,ores[quadrant]);
    apply(decoration[quadrant]);
}

void PopulationPatch::applySprings(Primer &chunk,int dx,int dz) const {
    auto it=springs.find(springQuadrant(dx,dz));
    if(it==springs.end()) return;
    for(const auto &[index,value]:it->second) {
        if((chunk.blocks[index]&4095)!=(value&4095)) chunk.dungeons.erase(index);
        chunk.blocks[index]=value;
    }
}

void PopulationPatch::applyFrozenSurface(Primer &chunk,int quadrant) const {
    for(const auto &[index,value]:frozenSurface[quadrant]) chunk.blocks[index]=value;
}

PopulationPatch Overworld::populationPatch(int x,int z,int biomeId,const LoadPopulationArea &load) const {
    auto random=populationRandom(std::bit_cast<std::int64_t>(seedBits),x,z);
    PopulationPatch result;
    const bool frozen=populationVersion>=frozenSurfaceVersion;
    std::unique_ptr<PopulationArea> area;
    std::unique_ptr<LakeLight> lighting;
    if(mapFeatures && populationVersion>=structurePopulationVersion) {
        if(auto hut=swampHut(seedBits,biomes,x,z)) {
            area=load();
            auto source=hut->firstSource();
            int height=source==Chunk{x,z}?hutHeight(*hut,*area):hutHeight(*hut,*populationArea(source));
            if(height>=0) buildSwampHut(*hut,height,*area,result);
        } else if(populationVersion>=desertPyramidVersion) {
            if(auto pyramid=desertPyramid(seedBits,biomes,x,z)) {
                area=load();
                buildDesertPyramid(*pyramid,*area,result,random);
            } else if(populationVersion==jungleTempleVersion) {
                if(auto temple=jungleTemple(seedBits,biomes,x,z)) {
                    area=load();
                    auto source=temple->firstSource();
                    int height=source==Chunk{x,z}?templeHeight(*temple,*area):templeHeight(*temple,*populationArea(source));
                    if(height>=0) buildJungleTemple(*temple,height,*area,result,random);
                }
            }
        }
    }
    auto run=[&](int px,int py,int pz,State fluid) {
        if(!area) area=load();
        lake(*area,result.lakes,random,lighting,px,py,pz,fluid);
    };
    // aoa.populate with original lake settings. The +8 on the sample
    // position is canceled by the -8 on entry to apc.
    if(biomeId!=Desert && biomeId!=DesertHills && random.integer(4)==0) {
        int px=random.integer(16),py=random.integer(256),pz=random.integer(16);
        run(px,py,pz,state(9));
    }
    if(random.integer(8)==0) {
        int px=random.integer(16),bound=random.integer(248)+8;
        int py=random.integer(bound),pz=random.integer(16);
        if(py<seaLevel || random.integer(10)==0) run(px,py,pz,state(11));
    }
    if(populationVersion>=3) {
        if(!area) area=load();
        for(int i=0;i<8;++i) {
            int px=random.integer(16)+8,py=random.integer(256),pz=random.integer(16)+8;
            dungeon(*area,result,random,px,py,pz);
        }
    }
    Decorator plan;
    if(populationVersion>=4) plan=beginDecoration(*area,result.preDecoration,random,biomeId,populationVersion>=5,frozen);
    result.ores=orePatch(random,x,z);
    if(populationVersion>=4) {
        for(int i=0;i<4;++i) applyOres(area->chunks[i],result.ores[i]);
        decorate(*area,result.decoration,random,biomeId,plan,populationVersion>=5,populationVersion>=6);
        // In the supported biomes aeb enables springs after the cactus pass.
        // The unported decoration prefixes do not yet produce the correct RNG state.
        if(populationVersion>=6 && supportsSpringDecoration(biomeId,frozen)) {
            int phase=springPopulationPhase(x,z);
            SpringArea world(*area,[&](int cx,int cz) {
                if(!insideChunk(cx,cz)) return Primer{};
                auto chunk=raw({cx,cz}).blocks;
                applyEarlier(chunk,{cx,cz},phase);
                return chunk;
            },result.springs);
            // The original World RNG is shared with ticks and exploration.
            // Anchor it to the population source in v7 so species vary by
            // location while cache eviction cannot change an existing herd.
            const auto worldStreamSeed=populationVersion<structurePopulationVersion?seedBits:
                seedBits+std::uint64_t(x)*341873128712ULL+std::uint64_t(z)*132897987541ULL;
            JavaRandom worldRandom(worldStreamSeed);
            decorateSprings(world,worldRandom,random,x,z);
            if(populationVersion>=structurePopulationVersion)
                populateAnimals(*area,biomeId,worldRandom,random,result.animals);
        }
        if(frozen) populateFrozenSurface(*area,result.frozenSurface);
    }
    return result;
}

const Overworld::RawChunk &Overworld::raw(Chunk chunk) const {
    if(auto it=rawChunks.find(chunk);it!=rawChunks.end()) {
        it->second.used=++useCount;
        return it->second;
    }
    // Terrain sampled for nearby lake origins is more expensive than their
    // sparse output. Keep the raw cache bounded even at large view distances.
    const std::size_t limit=populationVersion>=6?512:256;
    if(rawChunks.size()>=limit) {
        auto oldest=std::min_element(rawChunks.begin(),rawChunks.end(),[](const auto &a,const auto &b) {
            return a.second.used<b.second.used;
        });
        rawChunks.erase(oldest);
    }
    auto [x,z]=chunk;
    auto columns=biomes.columnBiomes(x,z);
    auto base=baseChunk(x,z,columns);
    return rawChunks.emplace(chunk,RawChunk{std::move(base),std::move(columns),++useCount}).first->second;
}

int Overworld::populationBiome(Chunk source) const {
    if(auto it=populationBiomes.find(source);it!=populationBiomes.end()) return it->second;
    auto [x,z]=source;
    return populationBiomes.emplace(source,biomes.columnBiomes(x+1,z+1).front()).first->second;
}

std::unique_ptr<PopulationArea> Overworld::populationArea(Chunk source) const {
    auto [x,z]=source;
    auto area=std::make_unique<PopulationArea>();
    area->chunkX=x;area->chunkZ=z;
    for(int dx=0;dx<2;++dx) for(int dz=0;dz<2;++dz) {
        const Chunk target{x+dx,z+dz};
        const auto &before=raw(target);
        auto i=dx*2+dz;
        area->chunks[i]=before.blocks;
        area->columns[i]=before.columns;
        applyEarlier(area->chunks[i],target,populationVersion>=6?springPopulationPhase(x,z):populationPhase(x,z));
    }
    return area;
}

const PopulationPatch &Overworld::population(Chunk source) const {
    if(auto it=populations.find(source);it!=populations.end()) return it->second;
    auto [x,z]=source;
    int biomeId=populationVersion>=6?populationBiome(source):biomes.columnBiomes(x+1,z+1).front();
    auto patch=populationPatch(x,z,biomeId,[&] {return populationArea(source);});
    return populations.emplace(source,std::move(patch)).first->second;
}

void Overworld::applyEarlier(Primer &target,Chunk chunk,int before) const {
    auto [x,z]=chunk;
    if(!insideChunk(x,z)) return;
    if(populationVersion>=6) {
        // Such origins have disjoint 4x4 footprints. Preserve the four
        // legacy parity groups, but split each into four spring subphases.
        for(int phase=0;phase<before;++phase) {
            int modX=((phase>>3)&1)+2*((phase>>1)&1);
            int modZ=((phase>>2)&1)+2*(phase&1);
            int dx=((x+1-modX)&3)-1,dz=((z+1-modZ)&3)-1;
            const Chunk source{x-dx,z-dz};
            const bool center=dx>=0 && dx<=1 && dz>=0 && dz<=1;
            if(!center && !supportsSpringDecoration(populationBiome(source),populationVersion>=frozenSurfaceVersion)) continue;
            auto &patch=population(source);
            if(center) patch.apply(target,dx*2+dz);
            patch.applySprings(target,dx,dz);
            if(center) patch.applyFrozenSurface(target,dx*2+dz);
        }
        return;
    }
    // Origins of one phase have disjoint 2x2 footprints. Reading earlier
    // phases only makes exploration and cache eviction order irrelevant.
    for(int phase=0;phase<before;++phase) {
        int dx=(x^(phase>>1))&1,dz=(z^phase)&1;
        population({x-dx,z-dz}).apply(target,dx*2+dz);
    }
}

Primer Overworld::populatedChunk(int chunkX,int chunkZ) const {
    Chunk chunk{chunkX,chunkZ};
    auto result=raw(chunk).blocks;
    applyEarlier(result,chunk,populationVersion>=6?16:4);
    if(populationVersion>=structurePopulationVersion && insideChunk(chunkX,chunkZ)) {
        for(int phase=0;phase<16;++phase) {
            int dx=(chunkX-((phase>>3)&1)-2*((phase>>1)&1))&3,
                dz=(chunkZ-((phase>>2)&1)-2*(phase&1))&3;
            if(dx>1 || dz>1) continue;
            for(const auto &animal:population({chunkX-dx,chunkZ-dz}).animals)
                if((animal.x>>4)==chunkX && (animal.z>>4)==chunkZ) result.animals.push_back(animal);
        }
    }
    return result;
}

void Overworld::retainPopulation(int x,int z,int radius) const {
    // Four phases can consult chunks beyond the four direct sources.
    const int margin=populationVersion>=6?12:4;
    auto far=[=](const auto &entry) {
        return std::abs(entry.first.first-x)>radius+margin || std::abs(entry.first.second-z)>radius+margin;
    };
    std::erase_if(populations,far);
    std::erase_if(populationBiomes,far);
    std::erase_if(rawChunks,far);
}
}
