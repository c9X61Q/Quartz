#include "world.hpp"
#include "worldgen_features.hpp"
#include "worldgen_springs.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
std::uint64_t read(std::istream &in,int bytes) {
    std::uint64_t value=0;
    while(bytes--) {
        int b=in.get();
        if(b<0) throw std::runtime_error("Truncated vanilla fixture");
        value=(value<<8)|unsigned(b);
    }
    return value;
}

int compareSprings(std::istream &in) {
    using namespace worldgen;
    using Blocks=std::map<SpringPos,State>;
    struct Area final : SpringWorld {
        int edge=0;
        Blocks blocks;
        State get(SpringPos p) const override {
            auto it=blocks.find(p);
            return it==blocks.end()?0:it->second;
        }
        void write(SpringPos p,State s) override {
            if(s) blocks[p]=s;
            else blocks.erase(p);
        }
        bool loaded(int x,int z) const override {return x>=-1 && z>=-1 && x<=edge && z<=edge;}
    };
    auto integer=[&] {return std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));};
    auto pos=[&] {return SpringPos{integer(),integer(),integer()};};
    auto blocks=[&] {
        Blocks output;
        int count=integer();
        for(int i=0;i<count;++i) {
            const auto p=pos();
            const auto s=State(read(in,2));
            output[p]=s;
        }
        return output;
    };
    int count=integer(),errors=0;
    for(int i=0;i<count;++i) {
        Area area;
        area.edge=integer();
        auto p=pos();
        bool lava=read(in,1);
        area.blocks=blocks();
        auto expected=blocks();
        detail::JavaRandom worldRandom(0),decorator(0);
        generateSpring(area,worldRandom,decorator,p,lava);
        for(auto [q,s]:expected) if(auto actual=area.get(q);s!=actual) {
            if(errors++<12) std::cerr<<"Spring case "<<i<<" ("<<q.x<<','<<q.y<<','<<q.z<<"): expected "<<s<<", got "<<actual<<'\n';
        }
        for(auto [q,s]:area.blocks) if(!expected.contains(q)) {
            if(errors++<12) std::cerr<<"Spring case "<<i<<" ("<<q.x<<','<<q.y<<','<<q.z<<"): unexpected "<<s<<'\n';
        }
    }
    if(in.peek()!=std::istream::traits_type::eof()) throw std::runtime_error("Trailing spring fixture data");
    if(errors) {
        std::cerr<<errors<<" spring block differences\n";
        return 1;
    }
    std::cout<<count<<" spring fixtures match vanilla WorldServer block states\n";
    return 0;
}

int compareSpringsInTerrain(std::istream &in) {
    using namespace worldgen;
    struct Area final : SpringWorld {
        int x=0,z=0;
        std::array<Primer,16> chunks;
        bool loaded(int cx,int cz) const override {return cx>=x && cx<x+4 && cz>=z && cz<z+4;}
        Primer &at(int cx,int cz) {return chunks[(cx-x)*4+cz-z];}
        State get(SpringPos p) const override {
            int cx=p.x>>4,cz=p.z>>4;
            return loaded(cx,cz)?chunks[(cx-x)*4+cz-z].at(p.x&15,p.y,p.z&15):0;
        }
        void write(SpringPos p,State s) override {
            int cx=p.x>>4,cz=p.z>>4;
            if(!loaded(cx,cz)) throw std::runtime_error("Spring wrote past loaded chunk boundary");
            at(cx,cz).at(p.x&15,p.y,p.z&15)=s;
        }
    };
    const auto count=read(in,4);
    std::uint64_t compared=0,errors=0,water=0,lava=0,crossBorder=0;
    for(unsigned i=0;i<count;++i) {
        auto seed=std::bit_cast<std::int64_t>(read(in,8));
        auto preset=static_cast<Preset>(read(in,1));
        int x=std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));
        int z=std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));
        auto area=std::make_unique<Area>();
        area->x=x-1;
        area->z=z-1;
        Overworld generator(seed,preset);
        for(int dx=-1;dx<=2;++dx) for(int dz=-1;dz<=2;++dz)
            area->at(x+dx,z+dz)=generator.baseChunk(x+dx,z+dz,generator.layers().columnBiomes(x+dx,z+dz));
        auto decorationRandom=populationRandom(seed,x,z);
        detail::JavaRandom worldRandom(seed);
        auto base=std::make_unique<Area>(*area);
        decorateSprings(*area,worldRandom,decorationRandom,x,z);
        for(int dx=-1;dx<=2;++dx) for(int dz=-1;dz<=2;++dz) {
            auto &before=base->at(x+dx,z+dz).blocks;
            auto &after=area->at(x+dx,z+dz).blocks;
            for(unsigned j=0;j<after.size();++j) {
                auto expected=State(read(in,2));
                if(expected!=after[j] && errors++<12)
                    std::cerr<<"Spring terrain seed="<<seed<<" preset="<<int(preset)<<" chunk=("<<x+dx<<','<<z+dz
                             <<") local=("<<j/4096<<','<<(j&255)<<','<<((j>>8)&15)<<"): expected "<<expected<<", got "<<after[j]<<'\n';
                if(expected!=before[j]) {
                    int id=expected&4095;
                    water+=id==8 || id==9;
                    lava+=id==10 || id==11;
                    crossBorder+=dx<0 || dx>1 || dz<0 || dz>1;
                }
                ++compared;
            }
        }
    }
    if(in.peek()!=std::istream::traits_type::eof()) throw std::runtime_error("Trailing spring terrain data");
    if(errors) {
        std::cerr<<errors<<" spring terrain block differences\n";
        return 1;
    }
    if(!water || !lava) throw std::runtime_error("Spring terrain fixtures need both fluids");
    std::cout<<count<<" regions ("<<count*16<<" chunks), "<<compared<<" spring terrain states match; "
             <<water<<" water and "<<lava<<" lava states changed, "<<crossBorder<<" changes outside the four decoration chunks\n";
    return 0;
}

int comparePopulation(std::istream &in,int version) {
    const bool lakes=version>=2,dungeons=version>=3,decoration=version>=4;
    const bool springs=version>=6;
    const bool clientVersion=worldgen::runtimePopulationVersion(version);
    const bool frost=version==worldgen::frozenSurfaceVersion;
    auto count=read(in,4);
    if(!count) throw std::runtime_error("No ore fixtures");
    std::uint64_t compared=0,mismatches=0,spilled=0;
    std::set<worldgen::State> deposits;
    std::uint64_t lakeWater=0,lakeLava=0,lakeIce=0,restoredRim=0;
    std::uint64_t flowingWater=0,flowingLava=0;
    unsigned rebuiltFlows=0;
    unsigned chests=0,books=0,spawners=0;
    const bool creatures=version>=worldgen::structurePopulationVersion;
    unsigned animals=0,witches=0,hutBlocks=0,pyramidStairs=0,pressurePlates=0,tnt=0;
    unsigned templeStairs=0,dispensers=0,templeOrientations=0;
    unsigned pyramidOrientations=0;
    unsigned snowLayers=0,frozenCenters=0;
    std::set<worldgen::AnimalKind> generatedSpecies;
    auto integer=[&] {return std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));};
    for(unsigned i=0;i<count;++i) {
        auto before=mismatches;
        bool checkedChestReload=false;
        bool checkedSnowReload=false;
        auto seed=std::bit_cast<std::int64_t>(read(in,8));
        auto preset=static_cast<worldgen::Preset>(read(in,1));
        int x=std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));
        int z=std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));
        worldgen::Overworld generator(seed,preset,version);
        if(version==worldgen::jungleTempleVersion)
            if(auto temple=worldgen::jungleTemple(std::uint64_t(seed),generator.layers(),x,z))
                templeOrientations|=1u<<temple->direction;
        std::array<worldgen::OrePatch,4> patches;
        if(!lakes) for(int dx=0;dx<2;++dx) for(int dz=0;dz<2;++dz)
            patches[dx*2+dz]=generator.oreOnlyPopulation(x+dx-1,z+dz-1);
        World world;
        World reloaded;
        // Generate the neighboring meshes first in one world only. Neither
        // read order nor eviction may affect an overlapping vein.
        if(clientVersion) {
            world.configure(seed,preset,version);
            reloaded.configure(seed,preset,version);
            for(int dx=1;dx>=-1;--dx) for(int dz=1;dz>=-1;--dz)
                if(dx || dz) reloaded.get({(x+dx)*16,10,(z+dz)*16});
        }
        auto check=[&](auto expected,auto actual,int cx,int cz,unsigned index) {
            if(expected!=actual && mismatches++-before<3)
                std::cerr<<(decoration?"decoration":lakes?"lake and ore":"ore")<<" population seed="<<seed<<" preset="<<int(preset)<<" chunk=("<<cx<<','<<cz
                         <<") local=("<<index/4096<<','<<(index&255)<<','<<((index>>8)&15)
                         <<"): expected "<<int(expected)<<", got "<<int(actual)<<'\n';
        };
        for(int cx=x-1;cx<=x+1;++cx) for(int cz=z-1;cz<=z+1;++cz) {
            auto original=generator.baseChunk(cx,cz,generator.layers().columnBiomes(cx,cz));
            auto chunk=lakes?generator.populatedChunk(cx,cz):original;
            if(!lakes) for(int dx=0;dx<2;++dx) for(int dz=0;dz<2;++dz) {
                int px=cx-(x+dx-1),pz=cz-(z+dz-1);
                if(px>=0 && px<2 && pz>=0 && pz<2)
                    worldgen::applyOres(chunk,patches[dx*2+dz][px*2+pz]);
            }
            // The far east/south row gets no origins of its own in this fixture.
            for(unsigned j=0;j<chunk.blocks.size();++j) {
                auto expected=worldgen::State(read(in,2));
                if((expected&4095)==134) ++hutBlocks;
                if((expected&4095)==128) {
                    ++pyramidStairs;
                    pyramidOrientations|=1u<<(expected>>12);
                }
                if((expected&4095)==70) ++pressurePlates;
                if((expected&4095)==46) ++tnt;
                if((expected&4095)==67) ++templeStairs;
                if(frost && expected==worldgen::state(78)) {
                    ++snowLayers;
                    if(cx==x && cz==z) {
                        ++frozenCenters;
                        if(!checkedSnowReload) {
                            checkedSnowReload=true;
                            Cell cell{cx*16+int(j>>12),int(j&255),cz*16+int((j>>8)&15)};
                            world.editBlock(cell,Item::Air);
                            world.retainChunks(x+64,z+64,1);
                            reloaded.retainChunks(x-64,z-64,1);
                            check(Block(Item::SnowLayer1),reloaded.get(cell),cx,cz,j);
                            world.edits([&](Cell saved,Block value){reloaded.set(saved,value);});
                            check(Block(Item::Air),reloaded.get(cell),cx,cz,j);
                            world.set(cell,Item::SnowLayer1);reloaded.set(cell,Item::SnowLayer1);
                            World legacy;
                            legacy.configure(seed,preset,worldgen::desertPyramidVersion);
                            if(Item::snowLayer(legacy.get(cell)))
                                throw std::runtime_error("Legacy terrain profile began generating snow layers");
                        }
                    }
                }
                ++compared;
                check(expected,chunk.blocks[j],cx,cz,j);
                if(expected!=original.blocks[j]) {
                    deposits.insert(expected);
                    if(cx==x+1 || cz==z+1) ++spilled;
                    if(expected==worldgen::state(9)) ++lakeWater;
                    if(expected==worldgen::state(11)) ++lakeLava;
                    if(expected==worldgen::state(79)) ++lakeIce;
                    if(expected==worldgen::state(2) || expected==worldgen::state(110)) ++restoredRim;
                    if(expected>>12) {
                        const int id=expected&4095;
                        flowingWater+=id==8 || id==9;
                        flowingLava+=id==10 || id==11;
                    }
                }
                if(clientVersion && cx==x && cz==z) {
                    auto block=generatedBlock(expected);
                    const Cell cell{cx*16+int(j/4096),int(j&255),cz*16+int((j>>8)&15)};
                    check(block,world.get(cell),cx,cz,j);
                    check(block,reloaded.get(cell),cx,cz,j);
                }
            }
            if(dungeons) {
                worldgen::DungeonData expected;
                auto entities=read(in,2);
                for(unsigned tile=0;tile<entities;++tile) {
                    auto index=std::uint16_t(read(in,2));
                    switch(read(in,1)) {
                    case 23:
                        ++dispensers;
                        for(auto &loot:expected.dispensers[index]) {
                            loot.item=read(in,2);
                            if(loot.item) loot.count=read(in,1);
                        }
                        break;
                    case 52:
                        ++spawners;
                        expected.spawners[index]=worldgen::DungeonMob(read(in,1));
                        break;
                    case 54: {
                        ++chests;
                        auto &chest=expected.chests[index];
                        for(auto &loot:chest) {
                            loot.item=read(in,2);
                            if(loot.item) {
                                if(!Item::dungeonItem(loot.item)) throw std::runtime_error("Unmapped dungeon loot");
                                loot.count=read(in,1);
                                if(loot.item==403) {
                                    ++books;
                                    auto count=read(in,1);
                                    if(count>loot.enchantments.size()) throw std::runtime_error("Invalid book fixture");
                                    for(unsigned k=0;k<count;++k) {
                                        loot.enchantments[k].id=read(in,1);
                                        loot.enchantments[k].level=read(in,1);
                                    }
                                }
                            }
                        }
                        if(!clientVersion) break;
                        Cell cell{cx*16+(index>>12),index&255,cz*16+((index>>8)&15)};
                        auto *actual=world.dungeonChest(cell);
                        if(!actual || *actual!=chest) check(1,0,cx,cz,index);
                        if(!checkedChestReload) {
                            checkedChestReload=true;
                            const int travel=springs?64:12;
                            reloaded.retainChunks(x+travel,z+travel,1);
                            actual=reloaded.dungeonChest(cell);
                            if(!actual || *actual!=chest) check(1,0,cx,cz,index);
                            reloaded.set(cell,Item::Air);
                            reloaded.set(cell,Item::Chest);
                            if(reloaded.dungeonChest(cell)) check(0,1,cx,cz,index);
                            reloaded.configure(seed,preset,version);
                        }
                        break;
                    }
                    default:throw std::runtime_error("Unknown dungeon block entity");
                    }
                }
                if(expected!=chunk.dungeons && mismatches++<12)
                    std::cerr<<"dungeon loot/spawner mismatch seed="<<seed<<" preset="<<int(preset)
                             <<" chunk=("<<cx<<','<<cz<<")\n";
            }
            if(creatures) {
                std::vector<worldgen::AnimalSpawn> expected;
                auto size=read(in,2);
                for(unsigned j=0;j<size;++j) {
                    const auto kind=worldgen::AnimalKind(read(in,1));
                    const int px=integer(),py=integer(),pz=integer();
                    expected.push_back({kind,px,py,pz,std::bit_cast<float>(std::uint32_t(read(in,4)))});
                    if(kind==worldgen::AnimalKind::Witch) ++witches;
                    else {++animals;generatedSpecies.insert(kind);}
                }
                if(expected!=chunk.animals) {
                    ++mismatches;
                    std::cerr<<"Mob spawns seed="<<seed<<" chunk=("<<cx<<','<<cz<<"): expected "<<expected.size()
                             <<", got "<<chunk.animals.size()<<'\n';
                    for(auto *list:{&expected,&chunk.animals}) {
                        for(auto e:*list) std::cerr<<int(e.kind)<<':'<<e.x<<','<<e.y<<','<<e.z<<','<<e.yaw<<' ';
                        std::cerr<<'\n';
                    }
                }
                if(clientVersion && cx==x && cz==z && !expected.empty()) {
                    reloaded.retainChunks(x+64,z+64,1);
                    auto rebuilt=reloaded.animals({cx,cz});
                    if(!std::ranges::equal(rebuilt,expected))
                        throw std::runtime_error("Mob spawns changed after cache eviction");
                }
            }
            if(!clientVersion || cx!=x || cz!=z) continue;
            for(unsigned j=0;j<chunk.blocks.size();++j) {
                auto block=generatedBlock(chunk.blocks[j]);
                if(lakes?(!Item::liquid(block) || chunk.blocks[j]==original.blocks[j]):!Item::ore(block)) continue;
                if(springs && !(chunk.blocks[j]>>12)) continue;
                Cell cell{cx*16+int(j/4096),int(j&255),cz*16+int((j>>8)&15)};
                Block edited=lakes?Item::Cobble:Item::Air;
                world.set(cell,edited);
                const int travel=springs?64:10;
                world.retainChunks(x+travel,z+travel,1);
                if(springs) {
                    reloaded.retainChunks(x-travel,z-travel,1);
                    check(block,reloaded.get(cell),cx,cz,j);
                }
                check(edited,world.get(cell),cx,cz,j);
                world.edits([&](Cell saved,Block value){reloaded.set(saved,value);});
                check(edited,reloaded.get(cell),cx,cz,j);
                world.set(cell,block);
                check(block,world.get(cell),cx,cz,j);
                if(springs) ++rebuiltFlows;
                break;
            }
        }
        if(mismatches!=before)
            std::cerr<<"Fixture "<<seed<<' '<<int(preset)<<' '<<x<<' '<<z<<": "<<mismatches-before<<" differences\n";
    }
    if(in.peek()!=std::istream::traits_type::eof()) throw std::runtime_error("Trailing bytes in ore fixture");
    if(mismatches) {
        std::cerr<<mismatches<<" population mismatches\n";
        return 1;
    }
    if(creatures && version<worldgen::jungleTempleVersion) {
        if(!witches || !hutBlocks || generatedSpecies.size()<3)
            throw std::runtime_error("Incomplete hut and animal fixture coverage");
        std::cout<<hutBlocks<<" spruce roof stair states, "<<animals<<" spawns of "<<generatedSpecies.size()
                 <<" animal species and "<<witches<<" hut witch spawns match\n";
    }
    if(version==worldgen::desertPyramidVersion || pressurePlates) {
        if(pyramidOrientations!=15 || pressurePlates<4 || tnt!=pressurePlates*9)
            throw std::runtime_error("Incomplete desert pyramid fixture coverage");
        std::cout<<pyramidStairs<<" sandstone stair states and "<<pressurePlates
                 <<" treasure chambers ("<<tnt<<" TNT) match\n";
    }
    if(version==worldgen::jungleTempleVersion) {
        if(templeOrientations!=15 || templeStairs<96 || dispensers<8)
            throw std::runtime_error("Incomplete jungle temple fixture coverage");
        std::cout<<templeStairs<<" cobblestone stair states in four orientations and "
                 <<dispensers<<" arrow dispenser inventories match\n";
    }
    if(frost) {
        if(!snowLayers || !frozenCenters || !lakeIce) throw std::runtime_error("Missing frost population coverage");
        std::cout<<count*9<<" chunks, "<<compared<<" states match after the frost pass: "<<snowLayers
                 <<" initial snow layers, "<<lakeIce<<" ice changes versus raw terrain\n";
        return 0;
    }
    if(!clientVersion) {
        std::cout<<count<<" regions ("<<count*9<<" chunks), "<<compared<<" states and "
                 <<chests<<" chest inventories including "<<books<<" enchanted books match; "
                 <<"raw generation only\n";
        return 0;
    }
    if(lakes) {
        if(!lakeWater || !lakeLava)
            throw std::runtime_error("Lake fixtures did not cover both fluids");
        std::cout<<count<<" regions ("<<count*9<<" chunks), "<<compared<<" states after lakes, "
                 <<(springs?"dungeons, ores, selected decoration and springs":
                    decoration?"dungeons, ores and selected decoration":dungeons?"dungeons, and ores":"and ores")<<" match; "
                 <<lakeWater<<" water, "<<lakeLava<<" lava, "<<lakeIce<<" ice and "<<restoredRim<<" grass/mycelium changes\n";
        if(springs) {
            if(!flowingWater || !flowingLava || !rebuiltFlows)
                throw std::runtime_error("Spring population fixtures need both flowing fluids and a center-chunk rebuild");
            std::cout<<flowingWater<<" water and "<<flowingLava<<" lava states with nonzero levels; "
                     <<rebuiltFlows<<" reproductions of flow after cache eviction and player edits\n";
        }
        if(decoration) {
            std::set<int> ids;
            for(auto state:deposits) ids.insert(state&4095);
            for(int id:{12,13,17,18,31,37,38,82,175})
                if(!ids.contains(id)) throw std::runtime_error("Missing decoration coverage: "+std::to_string(id));
            std::cout<<"Sediment, tree, tall grass, flower and double plant states covered\n";
            if(version>=5) {
                for(int id:{32,81,83,86,106,111})
                    if(!ids.contains(id)) throw std::runtime_error("Missing decoration tail coverage: "+std::to_string(id));
                std::cout<<"Dead bushes, cactus, reeds, pumpkins, vines and lily pads covered\n";
            }
        }
        if(dungeons) {
            if(!chests || !spawners) throw std::runtime_error("Dungeon fixtures did not cover chests and spawners");
            std::cout<<chests<<" chest inventories including "<<books<<" enchanted books and "<<spawners<<" spawners match\n";
        }
        return 0;
    }
    if(deposits.size()!=11 || !spilled) throw std::runtime_error("Ore fixtures did not cover all deposits and adjacent spill");
    std::cout<<count<<" regions ("<<count*9<<" chunks), "<<compared<<" vanilla block states match; "
             <<deposits.size()<<" deposit states and "<<spilled<<" writes into unpopulated east/south neighbors\n";
    return 0;
}
}
int main(int argc,char **argv) try {
    if(argc!=2) throw std::runtime_error("Expected a vanilla fixture file");
    std::ifstream in(argv[1],std::ios::binary);
    if(!in) throw std::runtime_error("Cannot open vanilla fixture");
    auto magic=read(in,4);
    if(magic==0x53313839u) return compareSprings(in);
    if(magic==0x52313839u) return compareSpringsInTerrain(in);
    constexpr std::array populationFormats{0x4f313839u,0x4c313839u,0x44313839u,0x50313839u,
        0x54313839u,0x55313839u,0x56313839u,0x46313839u,0x4a313839u,0x49313839u};
    if(auto format=std::find(populationFormats.begin(),populationFormats.end(),magic);format!=populationFormats.end())
        return comparePopulation(in,int(format-populationFormats.begin())+1);
    const bool carvers=magic==0x43313839,terrain=carvers || magic==0x57313839;
    if(magic!=0x42313839 && !terrain) throw std::runtime_error("Wrong fixture format");
    auto count=read(in,4);
    std::set<int> covered;
    unsigned mismatches=0,densityMismatches=0,baseMismatches=0,surfaceMismatches=0;
    unsigned caveMismatches=0,ravineMismatches=0,caveChunks=0,ravineChunks=0;
    for(unsigned i=0;i<count;++i) {
        auto seed=std::bit_cast<std::int64_t>(read(in,8));
        auto preset=static_cast<worldgen::Preset>(read(in,1));
        auto x=std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));
        auto z=std::bit_cast<std::int32_t>(std::uint32_t(read(in,4)));
        auto report=[&](const char *stage,unsigned index,auto expected,auto actual,unsigned &errors) {
            if(errors++<12)
                std::cerr<<stage<<" seed="<<seed<<" preset="<<int(preset)<<" chunk=("<<x<<','<<z
                         <<") index="<<index<<": expected "<<expected<<", got "<<actual<<'\n';
        };
        worldgen::Overworld generator(seed,preset);
        const auto &map=generator.layers();
        auto compare=[&](const char *stage,const std::vector<int>& ids,int stride) {
            for(unsigned j=0;j<ids.size();++j) {
                int expected=read(in,1);
                covered.insert(expected);
                if(ids[j]!=expected && mismatches++<12)
                    std::cerr<<stage<<" seed="<<seed<<" preset="<<int(preset)<<" chunk=("<<x<<','<<z
                        <<") local=("<<j%stride<<','<<j/stride<<"): expected "<<expected<<", got "<<ids[j]<<'\n';
            }
        };
        compare("density biomes",map.densityBiomes(x,z),10);
        auto columns=map.columnBiomes(x,z);
        compare("column biomes",columns,16);
        if(terrain) {
            auto density=generator.density(x,z);
            for(unsigned j=0;j<density.size();++j) {
                auto expected=std::bit_cast<double>(read(in,8));
                if(expected!=density[j]) report("density",j,expected,density[j],densityMismatches);
            }
            auto stone=generator.stoneAndWater(density);
            for(unsigned j=0;j<stone.blocks.size();++j) {
                auto expected=read(in,2);
                if(expected!=stone.blocks[j]) report("base blocks",j,expected,stone.blocks[j],baseMismatches);
            }
            auto tops=generator.cover(x,z,stone,columns);
            for(unsigned j=0;j<stone.blocks.size();++j) {
                auto expected=read(in,2);
                if(expected!=stone.blocks[j]) report("surface blocks",j,expected,stone.blocks[j],surfaceMismatches);
            }
            if(carvers) for(auto kind:{worldgen::Carver::Caves,worldgen::Carver::Ravines}) {
                const auto before=stone;
                generator.carve(kind,x,z,stone,columns,tops);
                const bool caves=kind==worldgen::Carver::Caves;
                if(before.blocks!=stone.blocks) ++(caves?caveChunks:ravineChunks);
                for(unsigned j=0;j<stone.blocks.size();++j) {
                    auto expected=read(in,2);
                    if(expected!=stone.blocks[j]) report(caves?"after caves":"after ravines",j,expected,stone.blocks[j],
                                                         caves?caveMismatches:ravineMismatches);
                }
            }
            for(auto state:stone.blocks) (void)generatedBlock(state);
        }
    }
    if(in.peek()!=std::istream::traits_type::eof()) throw std::runtime_error("Trailing bytes in fixture");
    if(mismatches || densityMismatches || baseMismatches || surfaceMismatches || caveMismatches || ravineMismatches) {
        std::cerr<<mismatches<<" biome, "<<densityMismatches<<" density, "<<baseMismatches<<" base, "
                 <<surfaceMismatches<<" surface, "<<caveMismatches<<" cave, "<<ravineMismatches<<" ravine mismatches\n";
        return 1;
    }
    std::cout<<count<<" chunks, "<<count*356<<" biome samples, "<<covered.size()<<" distinct biome IDs match\n";
    if(terrain) std::cout<<count*825<<" density samples and "<<count*65536
        <<" block states at each of the base and surface stages match\n";
    if(carvers) std::cout<<count*65536<<" states after each carver match; "<<caveChunks<<" chunks have cave cuts and "
        <<ravineChunks<<" have ravine cuts\n";
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
