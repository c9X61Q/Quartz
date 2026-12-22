#include "worldgen_features.hpp"

namespace worldgen {
namespace {
constexpr int id(State s) {return s&4095;}
constexpr bool liquid(int b) {return b>=8 && b<=11;}
constexpr bool plant(int b) {
    return b==31 || b==32 || (b>=37 && b<=40) || b==51 || b==78 || b==83 || b==106 || b==111 || b==175;
}
constexpr bool blocksMovement(int b) {
    return b!=0 && !liquid(b) && !plant(b) && b!=55 && b!=69 && b!=70 && b!=93 && b!=131 && b!=132 && b!=140;
}
constexpr bool fullCube(int b) {
    // afh.v() requires an opaque material; leaves do not block creature
    // placement even if they occupy the chosen column above a solid log.
    return blocksMovement(b) && b!=18 && b!=44 && b!=53 && b!=54 && b!=67 && b!=81 &&
           b!=85 && b!=118 && b!=128 && b!=134 && b!=161;
}
constexpr bool insideWindow(int x,int z) {return x>=8 && x<24 && z>=8 && z<24;}
constexpr int stairMeta[4][4]={{0,1,2,3},{2,3,1,0},{0,1,3,2},{2,3,0,1}};
constexpr int horizontalOffsets[4][2]={{0,-1},{1,0},{0,1},{-1,0}};
struct TempleLoot {int item,min,max,weight;};
constexpr TempleLoot templeLoot[]={{264,1,3,3},{265,1,5,10},{266,2,7,15},{388,1,3,2},
    {352,4,6,20},{367,3,7,16},{329,1,1,3},{417,1,1,1},{418,1,1,1},{419,1,1,1},{403,1,1,1}};
DungeonChest fillTempleChest(detail::JavaRandom &rng,int count,const Enchantments &enchantments) {
    constexpr int total=[] {int n=0;for(auto e:templeLoot) n+=e.weight;return n;}();
    DungeonChest slots{};
    for(int i=0;i<count;++i) {
        int weight=rng.integer(total);
        for(auto e:templeLoot) if((weight-=e.weight)<0) {
            int stack=e.min+rng.integer(e.max-e.min+1),slot=rng.integer(27);
            slots[slot]={std::uint16_t(e.item),std::uint8_t(stack),e.item==403?enchantments:Enchantments{}};
            break;
        }
    }
    return slots;
}
int chestFacing(const PopulationArea &area,int x,int y,int z) {
    auto neighbor=[&](int direction) {
        auto [dx,dz]=horizontalOffsets[direction];
        return id(area.get(x+dx,y,z+dz));
    };
    auto opaque=[&](int direction) {return fullCube(neighbor(direction));};
    // afs.f: blocked north → south → west → east.
    int facing=0,wall=-1;
    for(int d=0;d<4;++d) {
        if(neighbor(d)==54) return 2;
        if(opaque(d)) {
            if(wall!=-1) {wall=-1;break;}
            wall=d;
        }
    }
    if(wall!=-1) facing=wall^2;
    else {
        if(opaque(facing)) facing^=2;
        if(opaque(facing)) facing=(facing+1)&3;
        if(opaque(facing)) facing^=2;
    }
    constexpr int meta[]={2,5,3,4};
    return meta[facing];
}
template<class Piece> std::pair<int,int> firstWindow(const Piece &piece) {
    std::pair<int,int> best{piece.x-1,piece.z-1};
    for(int x=piece.x-1;x<=piece.x;++x) for(int z=piece.z-1;z<=piece.z;++z) {
        if((x==piece.x && piece.width()<=8) || (z==piece.z && piece.depth()<=8)) continue;
        if(springPopulationPhase(x,z)<springPopulationPhase(best.first,best.second)) best={x,z};
    }
    return best;
}
detail::JavaRandom structureRandom(std::uint64_t seed,int x,int z) {
    detail::JavaRandom factors(seed);
    const auto a=factors.longBits(),b=factors.longBits();
    detail::JavaRandom rng(seed^(std::uint64_t(x)*a)^(std::uint64_t(z)*b));
    rng.discardInt();
    return rng;
}
std::pair<int,int> hutPosition(const SwampHut &hut,int x,int z) {
    switch(hut.direction) {
    case 0:return {hut.x*16+x,hut.z*16+8-z};
    case 1:return {hut.x*16+z,hut.z*16+x};
    case 2:return {hut.x*16+x,hut.z*16+z};
    default:return {hut.x*16+8-z,hut.z*16+x};
    }
}

// ady and its subclasses, in append order. The ocelot in aej is in the
// monster list; it is not eligible in adt's chunk-generation creature list.
using Entry=AnimalSpawnEntry;
using enum AnimalKind;
constexpr std::array defaults{Entry{Sheep,12,4,4},Entry{Rabbit,10,3,3},Entry{Pig,10,4,4},
                              Entry{Chicken,10,4,4},Entry{Cow,8,4,4}};
constexpr auto with(Entry entry) {
    return std::array{defaults[0],defaults[1],defaults[2],defaults[3],defaults[4],entry};
}
constexpr auto plains=with({Horse,5,2,6}),savanna=with({Horse,1,2,6}),forest=with({Wolf,5,4,4}),
               taiga=with({Wolf,8,4,4}),jungle=with({Chicken,10,4,4});
constexpr std::array mushroom{Entry{Mooshroom,8,4,8}};
}
std::span<const AnimalSpawnEntry> animalTable(int b) {
    switch(b) {
    case Ocean:case DeepOcean:case FrozenOcean:case River:case FrozenRiver:case Nether:case End:
    case Desert:case DesertHills:case 130:case IcePlains:case IceMountains:case 140:
    case Beach:case ColdBeach:case StoneBeach:case Mesa:case MesaForest:case MesaPlateau:
    case 165:case 166:case 167:
        return {};
    case Mushroom:case MushroomShore:return mushroom;
    case Plains:case 129:return plains;
    case Forest:case ForestHills:return forest;
    case Taiga:case TaigaHills:case ColdTaiga:case ColdTaigaHills:case MegaTaiga:case MegaTaigaHills:
    case 133:case 158:case 160:case 161:return taiga;
    case Jungle:case JungleHills:case JungleEdge:case 149:case 151:return jungle;
    case Savanna:case SavannaPlateau:case 163:case 164:return savanna;
    default:return defaults;
    }
}

int animalTableOwner(int biome) {
    // ady mutations either construct new lists or shallow-copy the base
    // biome entries (ael). Group crossing uses the latter object identity.
    switch(biome) {
    case 133:case 134:case 149:case 151:case 155:case 156:
    case 157:case 158:case 163:case 164:return biome-128;
    default:return biome;
    }
}

std::span<const AnimalSpawnEntry> monsterTable(int biome) {
    // ady builds the whole list before adt rolls a weighted entry. Keep
    // the other entries even while their entity types are unimplemented.
    constexpr auto entry=[](int id,int weight,int min=4,int max=4) {return Entry{AnimalKind(id),weight,min,max};};
    static constexpr std::array common{entry(52,100),entry(54,100),entry(51,100),entry(50,100),
                                       entry(55,100),entry(58,10,1,4),entry(66,5,1,1)};
    static constexpr auto with=[](Entry e) {
        return std::array{common[0],common[1],common[2],common[3],common[4],common[5],common[6],e};
    };
    static constexpr auto swamp=with(entry(55,1,1,1)),jungle=with(entry(98,2,1,1));
    static constexpr std::array nether{entry(56,50),entry(57,100),entry(62,1)};
    static constexpr std::array end{entry(58,10)};
    switch(biome) {
    case Mushroom:case MushroomShore:return {};
    case Nether:return nether;
    case End:return end;
    case Swamp:case 134:return swamp;
    case Jungle:case JungleHills:case 149:return jungle;
    default:return common;
    }
}
int monsterTableOwner(int biome) {
    // Desert M shares the monster entries but has no passive entries.
    return biome==130?Desert:animalTableOwner(biome);
}

bool SwampHut::intersects(int sourceX,int sourceZ) const {
    int sx=sourceX*16+8,sz=sourceZ*16+8;
    return x*16<=sx+15 && x*16+width()>sx && z*16<=sz+15 && z*16+depth()>sz;
}
std::pair<int,int> SwampHut::firstSource() const {
    return firstWindow(*this);
}
std::pair<int,int> JungleTemple::firstSource() const {
    return firstWindow(*this);
}
std::pair<int,int> scatteredFeatureChunk(std::uint64_t seed,int regionX,int regionZ) {
    detail::JavaRandom random(seed+std::uint64_t(regionX)*341873128712ULL+
                              std::uint64_t(regionZ)*132897987541ULL+14357617);
    return {regionX*32+random.integer(24),regionZ*32+random.integer(24)};
}
std::optional<SwampHut> swampHut(std::uint64_t seed,const BiomeLayers &layers,int sourceX,int sourceZ) {
    for(int rx=sourceX>>5;rx<=((sourceX+1)>>5);++rx) for(int rz=sourceZ>>5;rz<=((sourceZ+1)>>5);++rz) {
        auto [x,z]=scatteredFeatureChunk(seed,rx,rz);
        if(x<sourceX || x>sourceX+1 || z<sourceZ || z>sourceZ+1) continue;
        if(layers.columnBiomes(x,z)[8+8*16]!=Swamp) continue;
        SwampHut hut{x,z,structureRandom(seed,x,z).integer(4)};
        if(hut.intersects(sourceX,sourceZ)) return hut;
    }
    return std::nullopt;
}
int groundSurface(const PopulationArea &area,int x,int z) {
    for(int y=255;y>=0;--y) {
        int block=id(area.get(x,y,z));
        if(blocksMovement(block) && block!=18 && block!=161) return y+1;
    }
    return -1;
}
static int clippedHeight(int chunkX,int chunkZ,int width,int depth,const PopulationArea &area) {
    int sum=0,count=0;
    const int minX=(chunkX-area.chunkX)*16,minZ=(chunkZ-area.chunkZ)*16;
    for(int x=minX;x<minX+width;++x) for(int z=minZ;z<minZ+depth;++z) if(insideWindow(x,z)) {
        sum+=std::max(Overworld::seaLevel+1,groundSurface(area,x,z));
        ++count;
    }
    return count?sum/count:-1;
}
int hutHeight(const SwampHut &hut,const PopulationArea &area) {
    return clippedHeight(hut.x,hut.z,hut.width(),hut.depth(),area);
}
int templeHeight(const JungleTemple &temple,const PopulationArea &area) {
    return clippedHeight(temple.x,temple.z,temple.width(),temple.depth(),area);
}
void buildSwampHut(const SwampHut &hut,int height,PopulationArea &area,PopulationPatch &patch) {
    const int ox=area.chunkX*16,oz=area.chunkZ*16;
    auto put=[&](int x,int y,int z,State block) {
        auto [px,pz]=hutPosition(hut,x,z);
        px-=ox; pz-=oz; y+=height;
        if(!insideWindow(px,pz) || y<0 || y>=256 || area.get(px,y,pz)==block) return;
        area.set(px,y,pz,block);
        patch.structures[(px>>4)*2+(pz>>4)].push_back({std::uint16_t(Primer::index(px&15,y,pz&15)),block});
    };
    auto fill=[&](int x1,int y1,int z1,int x2,int y2,int z2,State block) {
        for(int y=y1;y<=y2;++y) for(int x=x1;x<=x2;++x) for(int z=z1;z<=z2;++z) put(x,y,z,block);
    };
    constexpr auto spruce=state(5,1),log=state(17),fence=state(85);
    fill(1,1,1,5,1,7,spruce);
    fill(1,4,2,5,4,7,spruce);
    fill(2,1,0,4,1,0,spruce);
    fill(2,2,2,3,3,2,spruce);
    fill(1,2,3,1,3,6,spruce);
    fill(5,2,3,5,3,6,spruce);
    fill(2,2,7,4,3,7,spruce);
    for(int x:{1,5}) for(int z:{2,7}) fill(x,0,z,x,3,z,log);
    put(2,3,2,fence);put(3,3,7,fence);
    put(1,3,4,0);put(5,3,4,0);put(5,3,5,0);
    put(1,3,5,state(140)); // agx: contents are not part of the four legacy metadata bits.
    put(3,2,6,state(58));put(4,2,6,state(118));
    put(1,2,1,fence);put(5,2,1,fence);
    const auto &m=stairMeta[hut.direction];
    fill(0,4,1,6,4,1,state(134,m[3]));
    fill(0,4,2,0,4,7,state(134,m[0]));
    fill(6,4,2,6,4,7,state(134,m[1]));
    fill(0,4,8,6,4,8,state(134,m[2]));
    for(int z:{2,7}) for(int x:{1,5}) {
        auto [px,pz]=hutPosition(hut,x,z);
        if(!insideWindow(px-ox,pz-oz)) continue;
        for(int y=height-1;y>1;--y) {
            int old=id(area.get(px-ox,y,pz-oz));
            if(old!=0 && !liquid(old)) break;
            put(x,y-height,z,log);
        }
    }
    auto [x,z]=hutPosition(hut,2,5);
    if(insideWindow(x-ox,z-oz)) patch.animals.push_back({Witch,x,height+2,z,0});
}

std::optional<DesertPyramid> desertPyramid(std::uint64_t seed,const BiomeLayers &layers,int sx,int sz) {
    for(int rx=sx>>5;rx<=((sx+1)>>5);++rx) for(int rz=sz>>5;rz<=((sz+1)>>5);++rz) {
        auto [x,z]=scatteredFeatureChunk(seed,rx,rz);
        if(x<sx || x>sx+1 || z<sz || z>sz+1) continue;
        int b=layers.columnBiomes(x,z)[8+8*16];
        if(b==Desert || b==DesertHills) return DesertPyramid{x,z,structureRandom(seed,x,z).integer(4)};
    }
    return std::nullopt;
}

void buildDesertPyramid(const DesertPyramid &p,PopulationArea &area,PopulationPatch &patch,
                        detail::JavaRandom &rng) {
    // aqn.a uses a fixed Y of 64, even when buried by dunes. Every write goes
    // through the individual aoa population window (offset +8 in both axes).
    const int ox=(p.x-area.chunkX)*16,oz=(p.z-area.chunkZ)*16;
    auto pos=[&](int x,int z) {
        switch(p.direction) {
        case 0:return std::pair{ox+x,oz+20-z};
        case 1:return std::pair{ox+z,oz+x};
        case 2:return std::pair{ox+x,oz+z};
        default:return std::pair{ox+20-z,oz+x};
        }
    };
    auto put=[&](int x,int y,int z,State block) {
        auto [px,pz]=pos(x,z);
        y+=64;
        if(!insideWindow(px,pz) || area.get(px,y,pz)==block) return;
        area.set(px,y,pz,block);
        patch.structures[(px>>4)*2+(pz>>4)].push_back({std::uint16_t(Primer::index(px&15,y,pz&15)),block});
    };
    auto box=[&](int x1,int y1,int z1,int x2,int y2,int z2,State shell,State inside) {
        for(int y=y1;y<=y2;++y) for(int x=x1;x<=x2;++x) for(int z=z1;z<=z2;++z)
            put(x,y,z,x==x1 || x==x2 || y==y1 || y==y2 || z==z1 || z==z2?shell:inside);
    };
    auto fill=[&](int x,int y,int z,int xx,int yy,int zz,State b) {box(x,y,z,xx,yy,zz,b,b);};
    constexpr auto air=state(0),sand=state(24),cut=state(24,2),glyph=state(24,1),
                   orange=state(159,1),blue=state(159,11);
    auto stair=[&](int x,int y,int z,int d) {put(x,y,z,state(128,stairMeta[p.direction][d]));};

    fill(0,-4,0,20,0,20,sand);
    for(int y=1;y<=9;++y) {
        fill(y,y,y,20-y,y,20-y,sand);
        fill(y+1,y,y+1,19-y,y,19-y,air);
    }
    for(int x=0;x<21;++x) for(int z=0;z<21;++z) {
        auto [px,pz]=pos(x,z);
        if(!insideWindow(px,pz)) continue;
        for(int y=59;y>1;--y) {
            const int block=id(area.get(px,y,pz));
            if(block && !liquid(block)) break;
            put(x,y-64,z,sand);
        }
    }
    for(int x:{0,16}) {
        box(x,0,0,x+4,9,4,sand,air);
        fill(x+1,10,1,x+3,10,3,sand);
        stair(x+2,10,0,3);stair(x+2,10,4,2);
        stair(x,10,2,0);stair(x+4,10,2,1);
    }
    box(8,0,0,12,4,4,sand,air);
    fill(9,1,0,11,3,4,air);
    for(int x=9;x<=11;++x) put(x,3,1,cut);
    for(int x:{9,11}) fill(x,1,1,x,2,1,cut);
    for(int x:{4,12}) {
        box(x,1,1,x+4,3,3,sand,air);
        fill(x,1,2,x+4,2,2,air);
    }
    fill(5,4,5,15,4,15,sand);
    fill(9,4,9,11,4,11,air);
    for(int x:{8,12}) for(int z:{8,12}) fill(x,1,z,x,3,z,cut);
    fill(1,1,5,4,4,11,sand);
    fill(16,1,5,19,4,11,sand);
    for(int x:{5,15}) {
        int inner=x==5?6:14;
        fill(inner,7,9,inner,7,11,sand);
        fill(x,5,9,x,7,11,cut);
        put(x,5,10,air);put(x,6,10,air);put(inner,6,10,air);
    }
    for(int x:{2,18}) {
        fill(x,4,4,x,6,4,air);
        stair(x,4,5,3);stair(x,3,4,3);
    }
    fill(1,1,3,2,2,3,sand);
    fill(18,1,3,19,2,3,sand);
    for(int x:{1,19}) {
        put(x,1,2,state(128,3)); // bO.Q() defaults to north without a rotation.
        put(x,2,2,state(44,1));
    }
    stair(2,1,2,1);stair(18,1,2,0);
    fill(4,3,5,4,3,18,sand);
    fill(16,3,5,16,3,17,sand);
    fill(3,1,5,4,2,16,air);
    fill(15,1,5,16,2,16,air);
    for(int x:{4,16}) for(int z=5;z<=17;z+=2) {
        put(x,1,z,cut);put(x,2,z,glyph);
    }
    for(int i:{-3,-2,2,3}) {
        put(10+i,0,10,orange);put(10,0,10+i,orange);
    }
    for(int dx:{-1,1}) for(int dz:{-1,1}) put(10+dx,0,10+dz,orange);
    put(10,0,10,blue);
    constexpr State ankh[][3]={{cut,orange,cut},{cut,orange,cut},{orange,glyph,orange},
        {cut,orange,cut},{orange,glyph,orange},{orange,orange,orange},{cut,cut,cut}};
    for(int y=2;y<=8;++y) for(int a=0;a<3;++a) {
        for(int x:{0,20}) put(x,y,1+a,ankh[y-2][a]);
        for(int x:{1,17}) put(x+a,y,0,ankh[y-2][a]);
    }
    fill(8,4,0,12,6,0,cut);
    put(8,6,0,air);put(12,6,0,air);
    put(9,5,0,orange);put(10,5,0,glyph);put(11,5,0,orange);

    // Treasure shaft, 3x3 TNT layer and the four chest alcoves.
    fill(8,-14,8,12,-11,12,cut);
    fill(8,-10,8,12,-10,12,glyph);
    fill(8,-9,8,12,-9,12,cut);
    fill(8,-8,8,12,-1,12,sand);
    fill(9,-11,9,11,-1,11,air);
    put(10,-11,10,state(70));
    fill(9,-13,9,11,-13,11,state(46));
    for(auto [dx,dz]:horizontalOffsets) {
        put(10+2*dx,-11,10+2*dz,air);put(10+2*dx,-10,10+2*dz,air);
        put(10+3*dx,-11,10+3*dz,cut);put(10+3*dx,-10,10+3*dz,glyph);
    }
    // All four chest cells lie inside the start chunk's shifted window.
    // Before that window, vanilla still creates the book and rolls count for
    // each not-yet-placed chest; after it, the component flags skip both.
    if(springPopulationPhase(area.chunkX,area.chunkZ)>springPopulationPhase(p.x,p.z)) return;
    for(auto [dx,dz]:horizontalOffsets) {
        auto enchantments=randomLootBook(rng);
        int count=2+rng.integer(5);
        const int x=10+2*dx,z=10+2*dz;
        auto [px,pz]=pos(x,z);
        if(!insideWindow(px,pz) || id(area.get(px,53,pz))==54) continue;
        put(x,-11,z,state(54,chestFacing(area,px,53,pz)));
        auto &slots=patch.structureChests[(px>>4)*2+(pz>>4)][Primer::index(px&15,53,pz&15)];
        slots=fillTempleChest(rng,count,enchantments);
    }
}

std::optional<JungleTemple> jungleTemple(std::uint64_t seed,const BiomeLayers &layers,int sx,int sz) {
    for(int rx=sx>>5;rx<=((sx+1)>>5);++rx) for(int rz=sz>>5;rz<=((sz+1)>>5);++rz) {
        auto [x,z]=scatteredFeatureChunk(seed,rx,rz);
        if(x<sx || x>sx+1 || z<sz || z>sz+1) continue;
        int b=layers.columnBiomes(x,z)[8+8*16];
        if(b==Jungle || b==JungleHills) return JungleTemple{x,z,structureRandom(seed,x,z).integer(4)};
    }
    return std::nullopt;
}

void buildJungleTemple(const JungleTemple &p,int height,PopulationArea &area,PopulationPatch &patch,
                       detail::JavaRandom &rng) {
    // aqn.b chooses one height from the first intersecting population window.
    const int ox=(p.x-area.chunkX)*16,oz=(p.z-area.chunkZ)*16;
    auto pos=[&](int x,int z) {
        switch(p.direction) {
        case 0:return std::pair{ox+x,oz+14-z};
        case 1:return std::pair{ox+z,oz+x};
        case 2:return std::pair{ox+x,oz+z};
        default:return std::pair{ox+14-z,oz+x};
        }
    };
    auto put=[&](int x,int y,int z,State block) {
        auto [px,pz]=pos(x,z);
        y+=height;
        if(!insideWindow(px,pz) || y<0 || y>=256 || area.get(px,y,pz)==block) return;
        area.set(px,y,pz,block);
        patch.structures[(px>>4)*2+(pz>>4)].push_back({std::uint16_t(Primer::index(px&15,y,pz&15)),block});
    };
    auto fill=[&](int x1,int y1,int z1,int x2,int y2,int z2,State block) {
        for(int y=y1;y<=y2;++y) for(int x=x1;x<=x2;++x) for(int z=z1;z<=z2;++z) put(x,y,z,block);
    };
    auto clear=[&](int x1,int y1,int z1,int x2,int y2,int z2) {fill(x1,y1,z1,x2,y2,z2,0);};
    auto cobble=[&](int x1,int y1,int z1,int x2,int y2,int z2) {
        // Vanilla selects material before testing the clip, so even writes
        // in another population window consume a draw in this source.
        for(int y=y1;y<=y2;++y) for(int x=x1;x<=x2;++x) for(int z=z1;z<=z2;++z)
            put(x,y,z,state(rng.unitFloat()<.4f?4:48));
    };
    auto stair=[&](int x,int y,int z,int d) {put(x,y,z,state(67,stairMeta[p.direction][d]));};
    constexpr int facing[4][6]={{0,1,2,3,4,5},{0,1,5,4,2,3},{0,1,3,2,4,5},{0,1,4,5,2,3}};
    constexpr int horizontal[4][4]={{0,1,2,3},{1,2,3,0},{2,1,0,3},{3,2,1,0}};
    auto hook=[&](int x,int y,int z,int dir) {put(x,y,z,state(131,4|horizontal[p.direction][dir]));};
    auto wire=[&](int x,int y,int z) {put(x,y,z,state(55));};
    auto visible=[&](int x,int y,int z) {
        auto [px,pz]=pos(x,z);
        return insideWindow(px,pz) && y+height>=0 && y+height<256;
    };
    auto dispenser=[&](int x,int y,int z,int dir) {
        if(!visible(x,y,z)) return;
        auto [px,pz]=pos(x,z);
        if(id(area.get(px,y+height,pz))==23) return;
        put(x,y,z,state(23,facing[p.direction][dir]));
        auto &slots=patch.structureDispensers[(px>>4)*2+(pz>>4)][Primer::index(px&15,y+height,pz&15)];
        for(int i=0;i<2;++i) {
            rng.integer(30); // Select the only weighted entry (arrows).
            auto count=2+rng.integer(6);
            auto slot=rng.integer(9);
            slots[slot]={262,std::uint8_t(count),{}};
        }
    };
    auto chest=[&](int x,int y,int z) {
        auto [px,pz]=pos(x,z);
        // The placed flag is shared across all windows. Skip the RNG only
        // after the one that contains the chest, even when clipped here.
        int sourceX=area.chunkX+((px-8)>>4),sourceZ=area.chunkZ+((pz-8)>>4);
        if(springPopulationPhase(sourceX,sourceZ)<springPopulationPhase(area.chunkX,area.chunkZ)) return;
        auto enchantments=randomLootBook(rng);
        auto count=2+rng.integer(5);
        if(!visible(x,y,z) || id(area.get(px,y+height,pz))==54) return;
        put(x,y,z,state(54,chestFacing(area,px,y+height,pz)));
        auto &slots=patch.structureChests[(px>>4)*2+(pz>>4)][Primer::index(px&15,y+height,pz&15)];
        slots=fillTempleChest(rng,count,enchantments);
    };

    cobble(0,-4,0,11,0,14);
    cobble(2,1,2,9,2,2);cobble(2,1,12,9,2,12);
    cobble(2,1,3,2,2,11);cobble(9,1,3,9,2,11);
    cobble(1,3,1,10,6,1);cobble(1,3,13,10,6,13);
    cobble(1,3,2,1,6,12);cobble(10,3,2,10,6,12);
    cobble(2,3,2,9,3,12);cobble(2,6,2,9,6,12);
    cobble(3,7,3,8,7,11);cobble(4,8,4,7,8,10);
    clear(3,1,3,8,2,11);clear(4,3,6,7,3,9);clear(2,4,2,9,5,12);
    clear(4,6,5,7,6,9);clear(5,7,6,6,7,8);
    clear(5,1,2,6,2,2);clear(5,2,12,6,2,12);
    clear(5,5,1,6,5,1);clear(5,5,13,6,5,13);
    for(int z:{5,9}) for(int x:{1,10}) put(x,5,z,0);
    for(int z:{0,14}) for(int x:{2,4,7,9}) cobble(x,4,z,x,5,z);
    cobble(5,6,0,6,6,0);
    for(int x:{0,11}) {
        for(int z=2;z<=12;z+=2) cobble(x,4,z,x,5,z);
        for(int z:{5,9}) cobble(x,6,z,x,6,z);
    }
    for(int z:{2,12}) for(int x:{2,9}) cobble(x,7,z,x,9,z);
    for(int z:{4,10}) for(int x:{4,7}) cobble(x,9,z,x,9,z);
    cobble(5,9,7,6,9,7);
    for(int x:{5,6}) {stair(x,9,6,3);stair(x,9,8,2);}
    for(int x=4;x<=7;++x) stair(x,0,0,3);
    for(int x:{4,7}) for(int y=1;y<=3;++y) stair(x,y,7+y,3);
    cobble(4,1,9,4,1,9);cobble(7,1,9,7,1,9);
    cobble(4,1,10,7,2,10);cobble(5,4,5,6,4,5);
    stair(4,4,5,0);stair(7,4,5,1);
    for(int i=0;i<4;++i) {
        stair(5,-i,6+i,2);stair(6,-i,6+i,2);
        clear(5,-i,7+i,6,-i,9+i);
    }
    clear(1,-3,12,10,-1,13);clear(1,-3,1,3,-1,13);clear(1,-3,1,9,-1,5);
    for(int z=1;z<=13;z+=2) cobble(1,-3,z,1,-2,z);
    for(int z=2;z<=12;z+=2) cobble(1,-1,z,3,-1,z);
    cobble(2,-2,1,5,-2,1);cobble(7,-2,1,9,-2,1);
    cobble(6,-3,1,6,-3,1);cobble(6,-1,1,6,-1,1);

    // Two arrow traps and the main treasure chest.
    hook(1,-3,8,3);hook(4,-3,8,1);
    fill(2,-3,8,3,-3,8,state(132,4));
    fill(5,-3,1,5,-3,7,state(55));wire(4,-3,1);
    put(3,-3,1,state(48));dispenser(3,-2,1,2);
    put(3,-2,2,state(106,15));
    hook(7,-3,1,2);hook(7,-3,5,0);
    fill(7,-3,2,7,-3,4,state(132,4));
    wire(8,-3,6);wire(9,-3,6);wire(9,-3,5);
    put(9,-3,4,state(48));wire(9,-2,4);dispenser(9,-2,3,4);
    put(8,-1,3,state(106,15));put(8,-2,3,state(106,15));
    chest(8,-3,3);

    // Hidden chest behind the three-lever piston mechanism.
    for(auto [x,y,z]:std::array<std::array<int,3>,9>{{
        {9,-3,2},{8,-3,1},{4,-3,5},{5,-2,5},{5,-1,5},{6,-3,5},{7,-2,5},{7,-1,5},{8,-3,5}
    }}) put(x,y,z,state(48));
    cobble(9,-1,1,9,-1,5);
    clear(8,-3,8,10,-1,10);
    fill(8,-2,11,10,-2,11,state(98,3));
    constexpr int leverMeta[]={0,0,4,3,2,1};
    fill(8,-2,12,10,-2,12,state(69,leverMeta[facing[p.direction][2]]));
    cobble(8,-3,8,8,-3,10);cobble(10,-3,8,10,-3,10);
    put(10,-2,9,state(48));
    wire(8,-2,9);wire(8,-2,10);wire(10,-1,9);
    put(9,-2,8,state(29,1));
    put(10,-2,8,state(29,facing[p.direction][4]));
    put(10,-1,8,state(29,facing[p.direction][4]));
    put(10,-2,10,state(93,horizontal[p.direction][2]));
    chest(9,-3,10);
}

void populateAnimals(const PopulationArea &area,int b,detail::JavaRandom &worldRandom,
                     detail::JavaRandom &decorationRandom,std::vector<AnimalSpawn> &out) {
    const auto list=animalTable(b);
    if(list.empty()) return;
    int total=0;
    for(auto e:list) total+=e.weight;
    auto &rng=decorationRandom;
    auto step=[&] {int a=rng.integer(5);return a-rng.integer(5);};
    while(rng.unitFloat()<.1f) {
        int weight=worldRandom.integer(total);
        auto e=list.begin();
        while((weight-=e->weight)>=0) ++e;
        int n=e->min+rng.integer(e->max-e->min+1);
        int x=8+rng.integer(16),z=8+rng.integer(16),startX=x,startZ=z;
        for(int i=0;i<n;++i) for(int attempt=0;attempt<4;++attempt) {
            int y=groundSurface(area,x,z),floor=id(area.get(x,y-1,z)),at=id(area.get(x,y,z));
            bool spawned=fullCube(floor) && floor!=7 && floor!=166 && !fullCube(at) && !liquid(at)
                                          && !fullCube(id(area.get(x,y+1,z)));
            if(spawned) out.push_back({e->kind,area.chunkX*16+x,y,area.chunkZ*16+z,rng.unitFloat()*360.f});
            x+=step(); z+=step();
            while(!insideWindow(x,z)) {x=startX+step();z=startZ+step();}
            if(spawned) break;
        }
    }
}
}
