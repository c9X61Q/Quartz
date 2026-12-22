#include "worldgen.hpp"

namespace worldgen {
namespace {
using detail::JavaRandom;
using Trees=Decorator::Trees;
struct Pos {
    int x,y,z;
    Pos offset(int dx,int dy,int dz) const {return {x+dx,y+dy,z+dz};}
};
constexpr int id(State s) {return s&4095;}
constexpr bool leaf(int b) {return b==18 || b==161;}
constexpr bool soil(int b) {return b==2 || b==3 || b==60;}
constexpr bool plant(int b) {return b==31 || b==32 || b==37 || b==38 || b==83 || b==106 || b==175 || b==111;}
constexpr bool tallPlant(int b) {return b==31 || b==32 || b==175;} // arm.l; ordinary flowers use arm.k
constexpr bool water(int b) {return b==8 || b==9;}
constexpr bool replaceable(int b) {
    return !b || leaf(b) || b==2 || b==3 || b==17 || b==162 || b==6 || b==106;
}
constexpr bool opaque(int b) {
    return b && !leaf(b) && !plant(b) && b!=79 && b!=78 && b!=54 && b!=52 && b!=81 && (b<8 || b>11);
}
class Surface {
    PopulationArea &area;
    OrePatch &writes;
    bool leafUpdates;
public:
    Surface(PopulationArea &area,OrePatch &writes,bool leafUpdates=false):area(area),writes(writes),leafUpdates(leafUpdates) {}
    State get(Pos p) const {return area.get(p.x,p.y,p.z);}
    int block(Pos p) const {return id(get(p));}
    int height(Pos p,bool floorUnderWater=false) const {
        // adm.m uses Chunk.heightMap. adm.r skips leaves and tests the
        // material's movement blocking flag, so it can return water.
        if(!floorUnderWater && (area.chunkX*16+p.x < -30000000 || area.chunkX*16+p.x >= 30000000 ||
           area.chunkZ*16+p.z < -30000000 || area.chunkZ*16+p.z >= 30000000)) return Overworld::seaLevel+1;
        for(p.y=255;p.y>=0;--p.y) {
            int b=block(p);
            if(floorUnderWater?(opaque(b) || b==79 || b==54 || b==52 || b==81):
                              (opaque(b) || leaf(b) || water(b) || b==79)) return p.y+1;
        }
        return floorUnderWater?-1:0;
    }
    void set(Pos p,State s) {
        if(p.x<0 || p.x>=32 || p.z<0 || p.z>=32 || p.y<0 || p.y>=256) return;
        const int x=area.chunkX*16+p.x,z=area.chunkZ*16+p.z;
        const auto old=area.get(p.x,p.y,p.z);
        if(x<-30000000 || x>=30000000 || z<-30000000 || z>=30000000 || old==s) return;
        area.set(p.x,p.y,p.z,s);
        writes[(p.x>>4)*2+(p.z>>4)].push_back({std::uint16_t(Primer::index(p.x&15,p.y,p.z&15)),s});
        // amy calls the old block's removal callback only when its type
        // changes. A trunk can replace leaves just placed by this tree.
        if(leafUpdates && leaf(id(old)) && id(old)!=id(s)) {
            for(int dx=-1;dx<=1;++dx) for(int dy=-1;dy<=1;++dy) for(int dz=-1;dz<=1;++dz) {
                auto q=p.offset(dx,dy,dz);
                auto around=get(q);
                if(leaf(id(around))) set(q,State(around|state(0,8)));
            }
        }
    }
    Pos absolute(Pos p) const {return p.offset(area.chunkX*16,0,area.chunkZ*16);}
};
Pos origin(JavaRandom &rng) {return {rng.integer(16)+8,0,rng.integer(16)+8};}
int randomDifference(JavaRandom &rng,int bound) {int a=rng.integer(bound);return a-rng.integer(bound);}
Pos scatter(Pos p,JavaRandom &rng) {
    int dx=randomDifference(rng,8),dy=randomDifference(rng,4),dz=randomDifference(rng,8);
    return p.offset(dx,dy,dz);
}
// The biomes share the same fixed seed Simplex noise for flower selection.
double flowerNoise(Pos world,double scale) {
    static const auto noise=[] {
        JavaRandom seed(2345);
        detail::Simplex result;
        result.initialize(seed);
        return result;
    }();
    return noise.sample(world.x/scale,world.z/scale);
}
// aos, aou and apu use the same scatter distribution. Unlike flowers,
// tall grass starts by descending through air and leaf blocks.
bool plants(Surface &world,JavaRandom &rng,Pos p,State plantState) {
    const int kind=id(plantState);
    if(kind==31) while(p.y>0 && (!world.block(p) || leaf(world.block(p)))) --p.y;
    bool placed=false;
    for(int i=0;i<(kind==31?128:64);++i) {
        Pos q=scatter(p,rng);
        if(q.y<=0 || q.y>=256 || world.block(q) || !soil(world.block(q.offset(0,-1,0)))) continue;
        if(kind==175 && (q.y>=255 || world.block(q.offset(0,1,0)))) continue;
        world.set(q,plantState);
        if(kind==175) world.set(q.offset(0,1,0),state(175,10)); // agi's default NORTH facing
        placed=true;
    }
    return placed;
}
bool doublePlant(Surface &world,JavaRandom &rng,int variant) {
    Pos p=origin(rng);
    p.y=rng.integer(world.height(p)+32);
    return plants(world,rng,p,state(175,variant));
}
// apo and aop: obtain the bottom surface, then replace existing dirt
// and grass (or dirt and clay) inside a horizontal disk.
void sediment(Surface &world,JavaRandom &rng,int count,int material,int maxRadius,int depth) {
    for(int i=0;i<count;++i) {
        Pos p=origin(rng);
        p.y=world.height(p,true);
        if(!water(world.block(p))) continue;
        int radius=rng.integer(maxRadius-2)+2;
        for(int dx=-radius;dx<=radius;++dx) for(int dz=-radius;dz<=radius;++dz) {
            if(dx*dx+dz*dz>radius*radius) continue;
            for(int dy=-depth;dy<=depth;++dy) {
                Pos q=p.offset(dx,dy,dz);
                if(int b=world.block(q);b==3 || b==(material==82?82:2)) world.set(q,state(material));
            }
        }
    }
}

template<typename Radius,typename Accept>
bool clearance(Surface &world,Pos p,int height,Radius radius,Accept accept) {
    if(p.y<1 || p.y+height+1>=256) return false;
    for(int dy=0;dy<=height+1;++dy) {
        int width=radius(dy);
        for(int dx=-width;dx<=width;++dx) for(int dz=-width;dz<=width;++dz)
            if(!accept(world.block(p.offset(dx,dy,dz)))) return false;
    }
    return true;
}
void trunk(Surface &world,Pos p,int species,int height,bool oak) {
    for(int dy=0;dy<height;++dy) {
        Pos q=p.offset(0,dy,0);
        if(int b=world.block(q);!b || leaf(b) || (oak && tallPlant(b))) world.set(q,state(17,species));
    }
}
// apv and aoj: round off the corners, using the decoration RNG even at
// the top layer where the corner will remain empty.
void broadleaf(Surface &world,JavaRandom &rng,Pos p,int species,bool tall) {
    const bool oak=species==0;
    int height=rng.integer(3)+(oak?4:5);
    if(tall) height+=rng.integer(7);
    if(!clearance(world,p,height,[=](int y){return !y?0:y>=height-1?2:1;},replaceable)) return;
    Pos below=p.offset(0,-1,0);
    if(!soil(world.block(below))) return;
    if(world.block(below)!=3) world.set(below,state(3));
    for(int dy=-3;dy<=0;++dy) {
        int width=1-dy/2;
        for(int dx=-width;dx<=width;++dx) for(int dz=-width;dz<=width;++dz) {
            if(std::abs(dx)==width && std::abs(dz)==width && (rng.integer(2)==0 || dy==0)) continue;
            Pos q=p.offset(dx,height+dy,dz);
            if(int b=world.block(q);!b || leaf(b) || (oak && tallPlant(b))) world.set(q,state(18,species));
        }
    }
    trunk(world,p,species,height,oak);
}
// apk and aps: the narrow pine and the stepped spruce use different
// crown radii, and have different truncation of the top of the trunk.
void conifer(Surface &world,JavaRandom &rng,Pos p,bool pine) {
    int height,firstLeaf,radius;
    if(pine) {
        height=rng.integer(5)+7;
        firstLeaf=height-rng.integer(2)-3;
        radius=1+rng.integer(height-firstLeaf+1);
    } else {
        height=rng.integer(4)+6;
        firstLeaf=1+rng.integer(2);
        radius=2+rng.integer(2);
    }
    auto open=pine?replaceable:+[](int b){return !b || leaf(b);};
    if(!clearance(world,p,height,[=](int y){return y<firstLeaf?0:radius;},open)) return;
    Pos below=p.offset(0,-1,0);
    if(int b=world.block(below);pine?(b!=2 && b!=3):!soil(b)) return;
    if(world.block(below)!=3) world.set(below,state(3));
    int width=pine?0:rng.integer(2),limit=1,reset=0;
    for(int dy=height;dy>=firstLeaf;--dy) {
        for(int dx=-width;dx<=width;++dx) for(int dz=-width;dz<=width;++dz) {
            if(width>0 && std::abs(dx)==width && std::abs(dz)==width) continue;
            Pos q=p.offset(dx,dy,dz);
            if(int b=world.block(q);!opaque(b) && !leaf(b)) world.set(q,state(18,1)); // afh.o(): leaves are full blocks
        }
        if(pine) {
            if(width>=1 && dy==firstLeaf+1) --width;
            else if(width<radius) ++width;
        } else if(width>=limit) {
            width=reset;
            reset=1;
            limit=std::min(limit+1,radius);
        } else ++width;
    }
    trunk(world,p,1,height-(pine?1:rng.integer(3)),false);
}
// apt: roots can start in water, and vines are tried west, east, north, south.
void swampOak(Surface &world,JavaRandom &rng,Pos p) {
    const int height=rng.integer(4)+5;
    while(water(world.block(p.offset(0,-1,0)))) --p.y;
    if(!clearance(world,p,height,[=](int y){return !y?0:y>=height-1?3:1;},
                  [](int b){return !b || leaf(b) || water(b);})) return;
    auto below=p.offset(0,-1,0);
    if(int b=world.block(below);b!=2 && b!=3) return;
    // Water is permitted only at the trunk's lowest level.
    for(int dy=1;dy<=height+1;++dy) {
        int width=dy>=height-1?3:1;
        for(int dx=-width;dx<=width;++dx) for(int dz=-width;dz<=width;++dz)
            if(water(world.block(p.offset(dx,dy,dz)))) return;
    }
    if(world.block(below)!=3) world.set(below,state(3));
    for(int dy=-3;dy<=0;++dy) {
        int width=2-dy/2;
        for(int dx=-width;dx<=width;++dx) for(int dz=-width;dz<=width;++dz) {
            if(std::abs(dx)==width && std::abs(dz)==width && (rng.integer(2)==0 || dy==0)) continue;
            Pos q=p.offset(dx,height+dy,dz);
            if(int b=world.block(q);!opaque(b) && !leaf(b)) world.set(q,state(18));
        }
    }
    for(int dy=0;dy<height;++dy) {
        auto q=p.offset(0,dy,0);
        if(int b=world.block(q);!b || leaf(b) || water(b)) world.set(q,state(17));
    }
    constexpr Pos sides[]={{-1,0,0},{1,0,0},{0,0,-1},{0,0,1}};
    constexpr int attachments[]={8,2,1,4};
    for(int dy=-3;dy<=0;++dy) {
        int width=2-dy/2;
        for(int dx=-width;dx<=width;++dx) for(int dz=-width;dz<=width;++dz) {
            Pos q=p.offset(dx,height+dy,dz);
            if(!leaf(world.block(q))) continue;
            for(int i=0;i<4;++i) {
                auto vine=q.offset(sides[i].x,0,sides[i].z);
                if(rng.integer(4)!=0 || world.block(vine)) continue;
                for(int len=0;len<5 && !world.block(vine);++len,vine=vine.offset(0,-1,0))
                    world.set(vine,state(106,attachments[i]));
            }
        }
    }
}
int flower(Surface &world,JavaRandom &rng,Pos p,int biomeId) {
    Pos at=world.absolute(p);
    if(biomeId==132) {
        int type=int(std::clamp((1+flowerNoise(at,48))/2,0.,.9999)*10);
        return type==2?1:type;
    }
    if(biomeId==Plains || biomeId==129) {
        if(flowerNoise(at,200)<-.8) {
            constexpr int tulips[]={6,5,8,7};
            return tulips[rng.integer(4)];
        }
        if(rng.integer(3)>0) {
            constexpr int flowers[]={1,4,9};
            return flowers[rng.integer(3)];
        }
        return 0;
    }
    return biomeId==Swamp?2:rng.integer(3)>0?0:1;
}

constexpr Pos horizontal[]={{0,0,-1},{1,0,0},{0,0,1},{-1,0,0}};
bool nextToWater(const Surface &world,Pos p) {
    for(auto d:horizontal) if(water(world.block(p.offset(d.x,0,d.z)))) return true;
    return false;
}
template<class Generate>
void sampleBelowTwiceTop(Surface &world,JavaRandom &rng,Generate generate) {
    Pos p=origin(rng);
    if(int bound=2*world.height(p);bound>0) {
        p.y=rng.integer(bound);
        generate(p);
    }
}
// aeb's tail through the cactus pass, before liquid springs.
void decoratePlants(Surface &world,JavaRandom &rng,const Decorator &plan) {
    for(int i=0;i<plan.deadBushes;++i) sampleBelowTwiceTop(world,rng,[&](Pos p) {
        while(p.y>0 && (!world.block(p) || leaf(world.block(p)))) --p.y;
        for(int j=0;j<4;++j) {
            Pos q=scatter(p,rng);
            int below=world.block(q.offset(0,-1,0));
            if(!world.block(q) && (below==3 || below==12 || below==159 || below==172)) world.set(q,state(32));
        }
    });
    for(int i=0;i<plan.lilies;++i) sampleBelowTwiceTop(world,rng,[&](Pos p) {
        while(p.y>0 && !world.block(p.offset(0,-1,0))) --p.y;
        for(int j=0;j<10;++j) {
            Pos q=scatter(p,rng);
            State below=world.get(q.offset(0,-1,0));
            if(!world.block(q) && (below==state(8) || below==state(9))) world.set(q,state(111));
        }
    });
    // aom always scatters exactly 64 samples. Keep the RNG sequence through
    // this pass, but defer placements until chunk lighting is carried through
    // preceding population sources and across their borders.
    auto mushroomRolls=[&](Pos p) {for(int i=0;i<64;++i) scatter(p,rng);};
    auto scatteredMushrooms=[&] {sampleBelowTwiceTop(world,rng,mushroomRolls);};
    for(int i=0;i<plan.mushrooms;++i) {
        if(rng.integer(4)==0) {
            Pos p=origin(rng);
            p.y=world.height(p);
            mushroomRolls(p);
        }
        if(rng.integer(8)==0) scatteredMushrooms();
    }
    if(rng.integer(4)==0) scatteredMushrooms();
    if(rng.integer(8)==0) scatteredMushrooms();
    for(int i=0;i<plan.reeds+10;++i) sampleBelowTwiceTop(world,rng,[&](Pos p) {
        for(int j=0;j<20;++j) {
            int dx=randomDifference(rng,4),dz=randomDifference(rng,4);
            Pos q=p.offset(dx,0,dz),below=q.offset(0,-1,0);
            if(world.block(q) || !nextToWater(world,below)) continue;
            int height=2+rng.integer(rng.integer(3)+1);
            if(int b=world.block(below);b==2 || b==3 || b==12 || b==83)
                for(int k=0;k<height;++k) world.set(q.offset(0,k,0),state(83));
        }
    });
    if(rng.integer(32)==0) sampleBelowTwiceTop(world,rng,[&](Pos p) {
        constexpr int facing[]={2,3,0,1}; // cq.c.HORIZONTAL order
        for(int j=0;j<64;++j) {
            Pos q=scatter(p,rng);
            if(!world.block(q) && world.block(q.offset(0,-1,0))==2)
                world.set(q,state(86,facing[rng.integer(4)]));
        }
    });
    for(int i=0;i<plan.cacti;++i) sampleBelowTwiceTop(world,rng,[&](Pos p) {
        for(int j=0;j<10;++j) {
            Pos q=scatter(p,rng);
            if(world.block(q)) continue;
            int height=1+rng.integer(rng.integer(3)+1);
            int below=world.block(q.offset(0,-1,0));
            if(below!=12 && below!=81) continue;
            bool clear=true;
            for(auto d:horizontal) {
                int b=world.block(q.offset(d.x,0,d.z));
                // Material.isSolid, not full cube (ice, chests, leaves).
                if(b && !plant(b) && b!=78 && (b<8 || b>11)) clear=false;
            }
            if(clear) for(int k=0;k<height;++k) world.set(q.offset(0,k,0),state(81));
        }
    });
}
}

bool supportsSpringDecoration(int b,bool icePlains) {
    switch(b) {
    case IcePlains:case IceMountains:return icePlains;
    case Plains:case 129:
    case Forest:case ForestHills:case 132:case Birch:case BirchHills:case 155:case 156:
    case Taiga:case TaigaHills:case ColdTaiga:case ColdTaigaHills:case 133:case 158:
    case Desert:case DesertHills:case 130:case StoneBeach:case Beach:case ColdBeach:
    case Swamp:case 134:
        return true;
    default:
        return false;
    }
}

Decorator beginDecoration(PopulationArea &area,OrePatch &writes,JavaRandom &rng,int biomeId,bool extended,bool icePlains) {
    Surface world(area,writes);
    Decorator plan;
    switch(biomeId) {
    case IcePlains:case IceMountains:
        if(icePlains) {plan.trees=Trees::IceSpruce;plan.flowers=2;plan.grass=1;}
        break;
    case Plains:case 129:
        plan.trees=Trees::None;
        if(flowerNoise(world.absolute({8,0,8}),200)<-.8) {
            plan.flowers=15;plan.grass=5;
        } else {
            plan.flowers=4;plan.grass=10;
            for(int i=0;i<7;++i) doublePlant(world,rng,2);
        }
        if(biomeId==129) for(int i=0;i<10;++i) doublePlant(world,rng,0);
        break;
    case Forest:case ForestHills:case 132:case Birch:case BirchHills:case 155:case 156: {
        const bool flowerForest=biomeId==132;
        plan.trees=(biomeId==155 || biomeId==156)?Trees::TallBirch:
                   (biomeId==Birch || biomeId==BirchHills)?Trees::Birch:Trees::OakAndBirch;
        plan.treeCount=flowerForest?6:10;
        plan.flowers=flowerForest?100:2;
        plan.grass=flowerForest?1:2;
        // aem's tall birch mutations delegate directly to the decorator.
        if(plan.trees!=Trees::TallBirch) {
            int count=rng.integer(5)-(flowerForest?1:3);
            constexpr int variants[]={1,4,5};
            for(int i=0;i<count;++i) {
                int variant=variants[rng.integer(3)];
                for(int tries=0;tries<5;++tries) if(doublePlant(world,rng,variant)) break;
            }
        }
        break;
    }
    case Taiga:case TaigaHills:case ColdTaiga:case ColdTaigaHills:
        for(int i=0;i<7;++i) doublePlant(world,rng,3);
        [[fallthrough]];
    case 133:case 158:
        plan.trees=Trees::Spruce;plan.treeCount=10;plan.flowers=2;plan.grass=1;plan.mushrooms=1;
        break;
    case Savanna:case SavannaPlateau:
        for(int i=0;i<7;++i) doublePlant(world,rng,2);
        break;
    case Desert:case DesertHills:case 130:
        plan.deadBushes=2;plan.reeds=50;plan.cacti=10;
        [[fallthrough]];
    case StoneBeach:case Beach:case ColdBeach:
        plan.trees=Trees::None;plan.flowers=2;plan.grass=1;
        break;
    case Swamp:case 134:
        plan.sand=0;plan.gravel=0;
        if(extended) {
            plan.trees=Trees::SwampOak;plan.treeCount=2;plan.flowers=1;plan.grass=5;
            plan.lilies=4;plan.deadBushes=1;plan.mushrooms=8;plan.reeds=10;
        }
        break;
    case Roofed:case 157:case MegaTaiga:case MegaTaigaHills:case 160:case 161:
    case Mesa:case MesaForest:case MesaPlateau:case 165:case 166:case 167:case 140:
        // Their biome-specific decoration prefixes and decorators are separate ports.
        plan.sand=plan.clay=plan.gravel=0;
        break;
    }
    return plan;
}

void decorate(PopulationArea &area,OrePatch &writes,JavaRandom &rng,int biomeId,const Decorator &plan,
              bool extended,bool leafUpdates) {
    Surface world(area,writes,leafUpdates);
    sediment(world,rng,plan.sand,12,7,2);
    sediment(world,rng,plan.clay,82,4,1);
    sediment(world,rng,plan.gravel,13,6,2);
    if(plan.trees==Trees::Unported) return;
    int trees=plan.treeCount+(rng.integer(10)==0);
    for(int i=0;i<trees && plan.trees!=Trees::None;++i) {
        Pos p=origin(rng);
        if(plan.trees==Trees::Spruce || plan.trees==Trees::IceSpruce) {
            // aei always chooses aps and consumes no tree selection RNG.
            bool pine=plan.trees==Trees::Spruce && rng.integer(3)==0;
            p.y=world.height(p);
            conifer(world,rng,p,pine);
        } else if(plan.trees==Trees::SwampOak) {
            p.y=world.height(p);
            swampOak(world,rng,p);
        } else {
            bool oak=plan.trees==Trees::OakAndBirch && rng.integer(5)!=0;
            bool tall=plan.trees==Trees::TallBirch && rng.boolean();
            p.y=world.height(p);
            broadleaf(world,rng,p,oak?0:2,tall);
        }
    }
    for(int i=0;i<plan.flowers;++i) {
        Pos p=origin(rng);
        p.y=rng.integer(world.height(p)+32);
        int type=flower(world,rng,p,biomeId);
        plants(world,rng,p,type?state(38,type-1):state(37));
    }
    for(int i=0;i<plan.grass;++i) {
        Pos p=origin(rng);
        int bound=2*world.height(p);
        if(bound<=0) continue;
        p.y=rng.integer(bound);
        // aem forwards tree selection, but inherits ady's grass generator.
        const bool taigaFerns=plan.trees==Trees::Spruce && biomeId!=133 && biomeId!=158;
        int variant=taigaFerns && rng.integer(5)>0?2:1;
        plants(world,rng,p,state(31,variant));
    }
    if(extended) decoratePlants(world,rng,plan);
}
}
