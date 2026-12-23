#pragma once
#include <condition_variable>
#include <mutex>
#include <thread>
#include "items.hpp"
#include "vanilla_light.hpp"
#include "liquid_ticks.hpp"
#include "redstone.hpp"
#include "tripwire.hpp"
#include "tripwire_model.hpp"
#include "worldgen.hpp"
#include <array>
#include <bit>
#include <map>
#include <set>
#include <vector>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

using Cell=std::array<int,3>;
using Chunk=std::pair<int,int>;
using Block=std::uint16_t;

inline Block generatedBlock(worldgen::State value) {
    using worldgen::state;
    if((value&4095)==55) return Block(Item::RedstoneWire0+(value>>12));
    if((value&4095)==23) return Block(Item::dispenserState(value>>12));
    if((value&4095)==131) return Block(Item::Hook0+(value>>12));
    if((value&4095)==132) return Block(Item::Tripwire0+(value>>12));
    if((value&4095)==69) return Block(Item::Lever0+(value>>12));
    if((value&4095)==93 || (value&4095)==94) return Block(Item::repeaterState(value>>12,(value&4095)==94));
    if((value&4095)==75 || (value&4095)==76) return Block(Item::torchState(value>>12,(value&4095)==76));
    switch(value) {
    case state(0):return Item::Air;
    case state(1):return Item::Stone;
    case state(1,1):return Item::Granite;
    case state(1,3):return Item::Diorite;
    case state(1,5):return Item::Andesite;
    case state(2):return Item::Grass;
    case state(3):return Item::Dirt;
    case state(3,1):return Item::CoarseDirt;
    case state(3,2):return Item::Podzol;
    case state(4):return Item::Cobble;
    case state(5,1):return Item::SprucePlanks;
    case state(7):return Item::Bedrock;
    case state(9):return Item::Water;
    case state(10):return Item::FlowingLava;
    case state(11):return Item::Lava;
    case state(12):return Item::Sand;
    case state(12,1):return Item::RedSand;
    case state(13):return Item::Gravel;
    case state(14):return Item::GoldOre;
    case state(15):return Item::IronOre;
    case state(16):return Item::CoalOre;
    case state(17):return Item::Log;
    case state(17,1):return Item::SpruceLog;
    case state(17,2):return Item::BirchLog;
    case state(21):return Item::LapisOre;
    case state(24):return Item::Sandstone;
    case state(24,1):return Item::ChiseledSandstone;
    case state(24,2):return Item::SmoothSandstone;
    case state(31,1):return Item::TallGrass;
    case state(31,2):return Item::Fern;
    case state(32):return Item::DeadBush;
    case state(37):return Item::Dandelion;
    case state(44,1):return Item::SandstoneSlab;
    case state(46):return Item::Tnt;
    case state(48):return Item::MossyCobble;
    case state(49):return Item::Obsidian;
    case state(52):return Item::Spawner;
    case state(54,2):case state(54,3):case state(54,4):case state(54,5):return Item::Chest;
    case state(56):return Item::DiamondOre;
    case state(58):return Item::Table;
    case state(70):return Item::StonePressurePlate;
    case state(70,1):return Item::PressedStonePlate;
    case state(73):return Item::RedstoneOre;
    case state(152):return Item::RedstoneBlock;
    case state(79):return Item::Ice;
    case state(80):return Item::Snow;
    case state(174):return Item::PackedIce;
    case state(81):return Item::Cactus;
    case state(82):return Item::Clay;
    case state(83):return Item::Reeds;
    case state(85):return Item::OakFence;
    case state(110):return Item::Mycelium;
    case state(111):return Item::Lily;
    case state(118):return Item::Cauldron;
    case state(140):return Item::FlowerPot;
    case state(159,0):return Item::WhiteClay;
    case state(159,1):return Item::OrangeClay;
    case state(159,4):return Item::YellowClay;
    case state(159,8):return Item::SilverClay;
    case state(159,11):return Item::BlueClay;
    case state(159,12):return Item::BrownClay;
    case state(159,14):return Item::RedClay;
    case state(172):return Item::HardenedClay;
    case state(179):return Item::RedSandstone;
    default:
        if(int id=value&4095;id>=8 && id<=11) return Item::fromLiquidLevel(id>=10,value>>12);
        if((value&4095)==18 && (value>>12&3)<=2) return Item::OakLeaves+(value>>12&3);
        if((value&4095)==86 && (value>>12)<=3) return Item::fromPumpkinMeta(value>>12);
        if((value&4095)==106) return Item::fromVineMeta(value>>12);
        if((value&4095)==134 && (value>>12)<4) return Item::fromSpruceStairsMeta(value>>12);
        if((value&4095)==128 && (value>>12)<4) return Item::fromSandstoneStairsMeta(value>>12);
        if((value&4095)==38 && (value>>12)<=8) return Item::Poppy+(value>>12);
        if((value&4095)==175) {
            if((value>>12)<=5) return Item::Sunflower+(value>>12);
            if(value>>15) return Item::UpperPlant;
        }
        if((value&4095)==78) return Item::SnowLayer1+(value>>12&7);
        throw std::logic_error("Unknown generated block state: "+std::to_string(value));
    }
}

// amz/go store Block.BLOCK_STATE_IDS (afh): block << 4 | metadata.
// Quartz's generator stores the same values with the metadata in the high bits.
inline Block remoteBlock(unsigned state) {
    static const auto lookup=[] {
        std::array<Block,4096> blocks{};
        for(unsigned raw=1;raw<blocks.size();++raw) {
            const int id=raw>>4,meta=raw&15;
            if(!id) continue;
            if(id>=8 && id<=11) {
                blocks[raw]=Item::fromLiquidLevel(id>=10,meta);
                continue;
            }
            if(id==78) {blocks[raw]=Item::SnowLayer1+(meta&7);continue;}
            if(id==61 || id==62) {
                constexpr int facing[]{0,0,0,2,1,3};
                blocks[raw]=Item::furnaceState(facing[std::clamp(meta,2,5)],id==62);
                continue;
            }
            if(id==5 && meta==2) {blocks[raw]=Item::BirchPlanks;continue;}
            if(id==17 && (meta&3)<3) {
                const Block logs[]{Item::Log,Item::SpruceLog,Item::BirchLog};
                blocks[raw]=logs[meta&3];continue;
            }
            try {blocks[raw]=generatedBlock(worldgen::state(id,meta));continue;}
            catch(const std::logic_error &) {}
            try {blocks[raw]=generatedBlock(worldgen::state(id));continue;}
            catch(const std::logic_error &) {}
            const int fallback=Item::dungeonItem(id);
            // Preserve collision for unmodeled blocks (and avoid invisible holes).
            blocks[raw]=Item::isBlock(fallback)?fallback:Block(Item::Stone);
        }
        return blocks;
    }();
    return state<lookup.size()?lookup[state]:Block(Item::Stone);
}

class World {
    // Each horizontal column has sixteen optional 16^3 sections. Unedited
    // sections share the same flat generator, including below negative X/Z.
    struct Section {
        std::array<Block,4096> blocks;
        unsigned meltable=0;
    };
    std::map<Cell,Section> changes;
    std::map<Cell,Block> overrides;
    LiquidTicks liquids;
    std::map<Chunk,std::set<int>> layers;
    std::map<Chunk,int> addedEmitters;
    // -2 is unknown, -1 is an empty precipitation column. A block edit
    // invalidates only its X/Z column, independent of dirty terrain meshes.
    mutable std::map<Chunk,std::array<std::int16_t,256>> precipitation;
    void invalidatePrecipitation(Cell c) {
        auto it=precipitation.find({c[0]>>4,c[2]>>4});
        if(it!=precipitation.end()) it->second[(c[0]&15)+(c[2]&15)*16]=-2;
    }
    std::unique_ptr<worldgen::Overworld> generator;
    int populationVersion=worldgen::currentPopulationVersion;
    std::map<Cell,std::uint8_t> placedChests;
    // Placing a cage on a generated cage's old cell may leave no terrain
    // override. Keep block entity identity and countdown independently.
    struct Cage {int delay=20;bool placed=false;};
    std::map<Chunk,std::map<Cell,Cage>> cages;
    struct ChunkData {
        std::array<Block,65536> blocks;
        std::array<std::uint8_t,256> biomes;
        worldgen::DungeonData dungeons;
        std::vector<worldgen::AnimalSpawn> animals;
        std::map<std::uint16_t,std::uint8_t> chestFacing;
        using LightSection=std::array<std::uint8_t,4096>; // block and sky nibble planes
        std::map<int,LightSection> light;
        int height=0;
        bool emissive=false;
        std::uint16_t meltableSections=0;
    };
    mutable std::map<Chunk,ChunkData> cache;
    bool serverTerrain=false;
    mutable std::map<Chunk,worldgen::OrePatch> oreCache;
    static ChunkData buildChunk(const worldgen::Overworld &source,int version,Chunk chunk,
                                std::map<Chunk,worldgen::OrePatch> &orePatches) {
        const auto [x,z]=chunk;
        auto columns=source.layers().columnBiomes(x,z);
        auto primer=version>=2?source.populatedChunk(x,z):source.baseChunk(x,z,columns);
        // Fixed source order makes overlapping veins independent of which
        // chunk is queried first. Patches never modify cached neighbors or edits.
        if(version==1)
            for(int dx=1;dx>=0;--dx) for(int dz=1;dz>=0;--dz) {
                auto [it,fresh]=orePatches.try_emplace({x-dx,z-dz});
                if(fresh) it->second=source.oreOnlyPopulation(x-dx,z-dz);
                worldgen::applyOres(primer,it->second[dx*2+dz]);
            }
        ChunkData created;
        std::copy(columns.begin(),columns.end(),created.biomes.begin());
        for(unsigned j=0;j<primer.blocks.size();++j) {
            Block b=generatedBlock(primer.blocks[j]);
            created.blocks[j]=b;
            if(b==Item::Chest) created.chestFacing[j]=primer.blocks[j]>>12;
            if(b) created.height=std::max(created.height,int(j&255)+1);
            created.emissive|=VanillaLight::emission(b)>0;
            if(Item::meltsInBlockLight(b)) created.meltableSections|=1u<<((j&255)>>4);
        }
        created.dungeons=std::move(primer.dungeons);
        created.animals=std::move(primer.animals);
        return created;
    }
    const ChunkData &generated(Chunk chunk) const {
        if(auto it=cache.find(chunk);it!=cache.end()) return it->second;
        return cache.emplace(chunk,buildChunk(*generator,populationVersion,chunk,oreCache)).first->second;
    }
    // The worker owns a separate generator, including the generator's mutable
    // population caches. Only immutable baseline chunks cross back to the game.
    struct Stream {
        std::mutex mutex;
        std::condition_variable_any changed;
        std::vector<Chunk> todo;
        std::optional<Chunk> building;
        std::map<Chunk,ChunkData> complete;
        std::exception_ptr failure;
        Chunk center{};
        int radius=-1;
        std::jthread worker; // Joined before the state above is destroyed.

        Stream(std::int64_t seed,worldgen::Preset preset,int version,bool features)
            :worker([this,seed,preset,version,features](std::stop_token stop) {
            try {
                worldgen::Overworld source(seed,preset,version,features);
                std::map<Chunk,worldgen::OrePatch> ores;
                std::unique_lock lock(mutex);
                Chunk lastCenter{};
                int lastRadius=-1;
                while(changed.wait(lock,stop,[&]{return !todo.empty() && complete.size()<8;})) {
                    if(stop.stop_requested()) break;
                    const auto key=todo.back(),near=center;
                    int range=radius;
                    todo.pop_back();building=key;
                    lock.unlock();
                    if(near!=lastCenter || range!=lastRadius) {
                        source.retainPopulation(near.first,near.second,range+1);
                        std::erase_if(ores,[&](const auto &entry){return outside(entry.first,near,range+2);});
                        lastCenter=near;lastRadius=range;
                    }
                    auto chunk=buildChunk(source,version,key,ores);
                    lock.lock();
                    building.reset();
                    if(!outside(key,center,radius)) complete.try_emplace(key,std::move(chunk));
                }
            } catch(...) {
                std::lock_guard lock(mutex);
                failure=std::current_exception();
            }
        }) {}
    };
    std::unique_ptr<Stream> stream;
    std::int64_t terrainSeed=0;
    worldgen::Preset terrainPreset=worldgen::Preset::Flat;
    bool terrainFeatures=true;
    static bool outside(Chunk chunk,Chunk center,int radius) {
        return std::abs(chunk.first-center.first)>radius || std::abs(chunk.second-center.second)>radius;
    }
    Block baseline(Cell c) const {
        if(!inside(c)) return 0;
        if(serverTerrain) {
            const auto it=cache.find({c[0]>>4,c[2]>>4});
            return it==cache.end()?0:it->second.blocks[chunkOffset(c)];
        }
        if(!generator) return terrain(c[1]);
        return generated({c[0]>>4,c[2]>>4}).blocks[worldgen::Primer::index(c[0]&15,c[1],c[2]&15)];
    }
    static Block terrain(int y) {
        if(y<0 || y>=4) return 0;
        return y==0?10:y==3?1:2;
    }
    static int offset(Cell c) {
        return ((c[1]&15)*16+(c[2]&15))*16+(c[0]&15);
    }
    static Cell section(Cell c) {return {c[0]>>4,c[1]>>4,c[2]>>4};}
    static int chunkOffset(Cell c) {return worldgen::Primer::index(c[0]&15,c[1],c[2]&15);}
    void invalidateColumn(Chunk key) {
        for(int dx=-1;dx<=1;++dx) for(int dz=-1;dz<=1;++dz)
            dirty.emplace(key.first+dx,key.second+dz);
    }
public:
    std::set<Chunk> dirty;
    Circuit::Updates circuits;
    Tripwire::Updates tripwires;
    static bool inside(Cell c) {return c[1]>=0 && c[1]<256;}
    bool remote() const {return serverTerrain;}
    bool natural() const {return bool(generator) || serverTerrain;}
    bool cached(Chunk chunk) const {return !natural() || cache.contains(chunk);}
    // Available storage height, including edited sections. The simulation
    // uses this as an upper bound without triggering synchronous generation.
    int cachedHeightBound(Chunk chunk) const {
        if(!cached(chunk)) return 0;
        int height=natural()?cache.at(chunk).height:4;
        if(auto it=layers.find(chunk);it!=layers.end() && !it->second.empty())
            height=std::max(height,16*(*it->second.rbegin()+1));
        return height;
    }
    std::optional<int> precipitationHeight(int x,int z) const {
        const Chunk key{x>>4,z>>4};
        if(!cached(key)) return {};
        if(!natural() && !layers.contains(key)) return 4;
        auto [it,fresh]=precipitation.try_emplace(key);
        if(fresh) it->second.fill(-2);
        auto &height=it->second[(x&15)+(z&15)*16];
        if(height!=-2) return height;
        for(int y=cachedHeightBound(key)-1;y>0;--y)
            if(VanillaLight::stopsPrecipitation(get({x,y,z}))) return height=y+1;
        return height=-1;
    }
    bool cachedMayEmit(Chunk chunk) const {
        if(addedEmitters.contains(chunk)) return true;
        auto it=cache.find(chunk);
        return it!=cache.end() && it->second.emissive;
    }
    unsigned meltableSections(Chunk chunk) const {
        if(serverTerrain || !cached(chunk)) return 0;
        unsigned mask=generator?cache.at(chunk).meltableSections:0;
        if(auto it=layers.find(chunk);it!=layers.end())
            for(int y:it->second) {
                const Cell section{chunk.first,y,chunk.second};
                if(changes.at(section).meltable) mask|=1u<<y;
                else mask&=~(1u<<y);
            }
        return mask;
    }
    bool liquidNeighborhoodReady(Cell c) const {
        // Horizontal slope search can look five cells away. Include the
        // edited cells' immediate contacts and avoid generating on a tick.
        constexpr int reach=6;
        for(int x=(c[0]-reach)>>4;x<=(c[0]+reach)>>4;++x)
            for(int z=(c[2]-reach)>>4;z<=(c[2]+reach)>>4;++z)
                if(!cached({x,z})) return false;
        return true;
    }
    bool meshReady(Chunk chunk) const {
        if(serverTerrain) return cached(chunk);
        if(!generator) return true;
        for(int x=-1;x<=1;++x) for(int z=-1;z<=1;++z)
            if(!cached({chunk.first+x,chunk.second+z})) return false;
        return true;
    }
    void warm(Chunk chunk) const {if(generator) generated(chunk);}
    void streamAround(Chunk center,int radius) {
        if(!generator) return;
        if(!stream) stream=std::make_unique<Stream>(terrainSeed,terrainPreset,populationVersion,terrainFeatures);
        {
            std::lock_guard lock(stream->mutex);
            const bool changed=stream->center!=center || stream->radius!=radius;
            if(changed) {
                stream->center=center;stream->radius=radius;
                stream->todo.clear();
                for(int r=0;r<=radius;++r)
                    for(int x=-r;x<=r;++x) for(int z=-r;z<=r;++z) {
                        if(std::max(std::abs(x),std::abs(z))!=r) continue;
                        Chunk key{center.first+x,center.second+z};
                        if(!cached(key) && stream->building!=key && !stream->complete.contains(key))
                            stream->todo.push_back(key);
                    }
                std::reverse(stream->todo.begin(),stream->todo.end());
            }
            if(stream->failure) std::rethrow_exception(stream->failure);
            for(auto it=stream->complete.begin();it!=stream->complete.end();) {
                auto node=stream->complete.extract(it++);
                if(!outside(node.key(),center,radius+1)) cache.insert(std::move(node));
            }
            if(!changed) {stream->changed.notify_one();return;}
        }
        stream->changed.notify_one();
        retainChunks(center.first,center.second,radius+1);
    }
    std::span<const worldgen::AnimalSpawn> animals(Chunk chunk) const {
        if(!generator || populationVersion<worldgen::structurePopulationVersion) return {};
        return generated(chunk).animals;
    }
    void configure(std::int64_t seed,worldgen::Preset type,int version=worldgen::currentPopulationVersion,bool structures=true) {
        if(!worldgen::runtimePopulationVersion(version))
            throw std::invalid_argument("Unsupported world generation version: "+std::to_string(version));
        stream.reset();serverTerrain=false;
        terrainSeed=seed;terrainPreset=type;terrainFeatures=structures;
        changes.clear();overrides.clear();layers.clear();addedEmitters.clear();precipitation.clear();cache.clear();oreCache.clear();dirty.clear();generator.reset();
        cages.clear();
        placedChests.clear();
        liquids.reset(std::uint64_t(seed));
        circuits={};
        tripwires={};
        populationVersion=version;
        if(type!=worldgen::Preset::Flat) generator=std::make_unique<worldgen::Overworld>(seed,type,version,structures);
    }
    void configureRemote() {configure(0,worldgen::Preset::Flat);serverTerrain=true;}
    void removeRemoteColumn(Chunk key) {
        if(serverTerrain && cache.erase(key)) {precipitation.erase(key);invalidateColumn(key);}
    }
    void receiveRemoteColumn(Chunk key,bool full,std::uint16_t mask,std::span<const char> data,bool skyLight) {
        if(!serverTerrain) return;
        size_t sections=std::popcount(mask), bytes=sections*(8192+2048+(skyLight?2048:0))+(full?256:0);
        if(data.size()!=bytes) throw std::runtime_error("Invalid server column length");
        auto it=cache.find(key);
        const bool fresh=it==cache.end();
        if(fresh) {
            if(!full) return;
            if(cache.size()>=2048) throw std::runtime_error("Too many loaded server columns");
            it=cache.try_emplace(key).first;
        }
        auto &column=it->second;
        bool changed=fresh;
        if(full) {
            changed|=!std::equal(data.end()-256,data.end(),column.biomes.begin(),
                                 [](char wire,std::uint8_t biome){return std::uint8_t(wire)==biome;});
            std::copy_n(data.end()-256,256,column.biomes.begin());
        }
        size_t offset=0;
        size_t lightIndex=0;
        for(int sy=0;sy<16;++sy) {
            const bool included=mask&(1u<<sy);
            if(included) {
                auto &section=column.light[sy];
                const auto first=data.begin()+8192*sections+2048*lightIndex;
                std::copy_n(first,2048,section.begin());
                if(skyLight) std::copy_n(first+2048*sections,2048,section.begin()+2048);
                else std::fill(section.begin()+2048,section.end(),0);
                ++lightIndex;
            } else if(full) column.light.erase(sy);
            if(!included && (!full || sy*16>=column.height)) continue;
            for(int i=0;i<4096;++i) {
                unsigned state=0;
                if(included) {
                    state=std::uint8_t(data[offset])|(std::uint8_t(data[offset+1])<<8);offset+=2;
                }
                const int index=worldgen::Primer::index(i&15,sy*16+(i>>8),(i>>4)&15);
                const Block value=included?remoteBlock(state):Block(Item::Air);
                if(value==Item::Chest) {
                    const auto facing=std::clamp(state&15u,2u,5u);
                    const auto old=column.chestFacing.find(index);
                    changed|=old==column.chestFacing.end() || old->second!=facing;
                    column.chestFacing[index]=facing;
                }
                else if(column.blocks[index]==Item::Chest) column.chestFacing.erase(index);
                changed|=column.blocks[index]!=value;
                column.blocks[index]=value;
            }
        }
        column.height=full?(mask?16*std::bit_width(mask):0):std::max(column.height,16*std::bit_width(mask));
        // Camera light reads these planes directly. Light-only packets do
        // not require a geometry rebuild.
        if(changed) {precipitation.erase(key);invalidateColumn(key);}
    }
    std::optional<int> receivedLight(Cell c,int skyReduction,int blockBoost=0,int skyBoost=0) const {
        if(!serverTerrain || !inside(c)) return {};
        const auto column=cache.find({c[0]>>4,c[2]>>4});
        if(column==cache.end()) return {};
        const auto section=column->second.light.find(c[1]>>4);
        if(section==column->second.light.end()) return {};
        const int index=((c[1]&15)<<8)|((c[2]&15)<<4)|(c[0]&15);
        const auto &plane=section->second;
        const int shift=(index&1)*4;
        const int block=(plane[index>>1]>>shift)&15;
        const int sky=(plane[2048+(index>>1)]>>shift)&15;
        return std::max(std::min(15,block+blockBoost),std::min(15,sky+skyBoost)-skyReduction);
    }
    void receiveRemoteBlock(Cell c,unsigned state) {
        if(!serverTerrain || !inside(c)) return;
        Chunk key{c[0]>>4,c[2]>>4};
        auto it=cache.find(key);
        if(it==cache.end()) return;
        auto &column=it->second;
        auto index=chunkOffset(c);
        Block value=remoteBlock(state);
        bool changed=column.blocks[index]!=value;
        if(value==Item::Chest) {
            auto facing=std::clamp(state&15u,2u,5u);
            auto old=column.chestFacing.find(index);
            changed|=old==column.chestFacing.end() || old->second!=facing;
            column.chestFacing[index]=facing;
        } else if(column.blocks[index]==Item::Chest) column.chestFacing.erase(index);
        if(!changed) return;
        column.blocks[index]=value;
        invalidatePrecipitation(c);
        if(value) column.height=std::max(column.height,c[1]+1);
        const int lx=c[0]&15,lz=c[2]&15;
        for(int dx=-(lx==0);dx<=(lx==15);++dx) for(int dz=-(lz==0);dz<=(lz==15);++dz)
            dirty.emplace(key.first+dx,key.second+dz);
    }
    const worldgen::DungeonChest *dungeonChest(Cell c) const {
        if(!generator || get(c)!=Item::Chest || placedChests.contains(c)) return nullptr;
        const auto &chests=generated({c[0]>>4,c[2]>>4}).dungeons.chests;
        auto it=chests.find(chunkOffset(c));
        return it==chests.end()?nullptr:&it->second;
    }
    const worldgen::DispenserLoot *dungeonDispenser(Cell c) const {
        if(serverTerrain || !generator || !inside(c)) return nullptr;
        const auto &stock=generated({c[0]>>4,c[2]>>4}).dungeons.dispensers;
        auto it=stock.find(chunkOffset(c));
        return it==stock.end()?nullptr:&it->second;
    }
    int chestFacing(Cell c) const {
        if(auto it=placedChests.find(c);it!=placedChests.end()) return it->second;
        if(serverTerrain) {
            if(auto column=cache.find({c[0]>>4,c[2]>>4});column!=cache.end()) {
                const auto &facing=column->second.chestFacing;
                if(auto it=facing.find(chunkOffset(c));it!=facing.end()) return it->second;
            }
        } else if(generator && inside(c)) {
            const auto &facing=generated({c[0]>>4,c[2]>>4}).chestFacing;
            if(auto it=facing.find(chunkOffset(c));it!=facing.end()) return it->second;
        }
        return 2;
    }
    bool isPlacedChest(Cell c) const {return placedChests.contains(c);}
    void restoreCage(Cell c,int delay,bool placed) {
        if(!serverTerrain && inside(c) && c[0]>=-30000000 && c[0]<30000000 && c[2]>=-30000000 && c[2]<30000000)
            cages[{c[0]>>4,c[2]>>4}][c]={std::clamp(delay,0,799),placed};
    }
    void cageDelay(Cell c,int delay) {
        if(!serverTerrain) cages[{c[0]>>4,c[2]>>4}][c].delay=delay;
    }
    void savedCages(const auto &visit) const {
        for(const auto &[_,entries]:cages)
            for(const auto &[pos,cage]:entries) visit(pos,cage.delay,cage.placed);
    }
    void cachedCages(Chunk key,const auto &visit) const {
        if(serverTerrain || !cached(key)) return;
        auto found=cages.find(key);
        const auto *edits=found==cages.end()?nullptr:&found->second;
        if(generator) for(const auto &[offset,kind]:cache.at(key).dungeons.spawners) {
            Cell c{key.first*16+(offset>>12),offset&255,key.second*16+((offset>>8)&15)};
            auto state=edits?edits->find(c):std::map<Cell,Cage>::const_iterator{};
            const bool saved=edits && state!=edits->end();
            if((!saved || !state->second.placed) && get(c)==Item::Spawner) {
                using enum worldgen::AnimalKind;
                visit(c,kind==worldgen::DungeonMob::Skeleton?Skeleton:
                        kind==worldgen::DungeonMob::Zombie?Zombie:Spider,saved?state->second.delay:20);
            }
        }
        if(edits) for(const auto &[c,cage]:*edits)
            if(cage.placed && get(c)==Item::Spawner) visit(c,worldgen::AnimalKind::Pig,cage.delay);
    }
    void orientChest(Cell c,int facing) {
        if(get(c)!=Item::Chest) return;
        placedChests[c]=std::clamp(facing,2,5);
        dirty.emplace(c[0]>>4,c[2]>>4);
    }
    void retainChunks(int x,int z,int radius) {
        std::erase_if(precipitation,[=](const auto &entry) {
            return std::abs(entry.first.first-x)>radius || std::abs(entry.first.second-z)>radius;
        });
        std::erase_if(cache,[=](const auto &entry) {
            return std::abs(entry.first.first-x)>radius || std::abs(entry.first.second-z)>radius;
        });
        std::erase_if(oreCache,[=](const auto &entry) {
            auto [cx,cz]=entry.first;
            return cx<x-radius-1 || cx>x+radius || cz<z-radius-1 || cz>z+radius;
        });
        if(generator && populationVersion>=2) generator->retainPopulation(x,z,radius);
    }
    int biomeId(int x,int z) const {
        if(serverTerrain) {
            auto it=cache.find({x>>4,z>>4});
            return it==cache.end()?int(worldgen::Plains):it->second.biomes[(x&15)+(z&15)*16];
        }
        if(!generator) return worldgen::Plains;
        return generated({x>>4,z>>4}).biomes[(x&15)+(z&15)*16];
    }
    int top(int x,int z) const {
        for(int y=255;y>=0;--y) if(Block b=get({x,y,z});b && !Item::plant(b)) return y+1;
        return 0;
    }
    Cell spawn(std::int64_t seed,std::stop_token stop={}) const {
        if(!generator) return {48,4,48};
        worldgen::detail::JavaRandom random(seed);
        auto [x,z]=generator->spawnCandidate(random);
        int y=top(x,z);
        // le.b(adp) tries grass columns. Use the top of the actual chunk
        // as the feet height; decoration and multiplayer spawn fuzz follow later.
        for(int tries=0;tries<1000 && get({x,y-1,z})!=Item::Grass;++tries) {
            if(stop.stop_requested()) break;
            int dx=random.integer(64),dx2=random.integer(64),dz=random.integer(64),dz2=random.integer(64);
            x+=dx-dx2;z+=dz-dz2;y=top(x,z);
        }
        return {x,y,z};
    }
    Block get(Cell c) const {
        if(!inside(c)) return 0;
        if(changes.empty()) return baseline(c);
        auto it=changes.find(section(c));
        return it==changes.end()?baseline(c):it->second.blocks[offset(c)];
    }
    Block plantKind(Cell c,Block b) const {
        if(b!=Item::UpperPlant) return b;
        Block lower=get({c[0],c[1]-1,c[2]});
        return Item::doublePlant(lower)?lower:Block(Item::Air);
    }
    int particleTile(Cell c,Block b) const {
        if(b==Item::UpperPlant) {
            int kind=plantKind(c,b);
            if(!kind) return 0;
            return kind==Item::Sunflower?int(Item::SunflowerFront):Item::DoublePlantTop+kind-Item::Sunflower;
        }
        if(Item::snowLayer(b)) return Item::Snow;
        if(Item::stonePlate(b)) return Item::Stone;
        if(Item::redstoneWire(b)) return Item::RedstoneCross;
        if(Item::tripwire(b)) return Item::TripwireTexture;
        if(Item::tripwireHook(b)) return Item::Planks;
        if(Item::lever(b)) return Item::Cobble;
        if(Item::repeater(b)) return Item::poweredRepeater(b)?Item::RepeaterOnTile:Item::RepeaterOffTile;
        if(Item::redstoneTorch(b)) return Item::litRedstoneTorch(b)?Item::RedstoneTorch:Item::UnlitRedstoneTorchTile;
        return Item::doublePlant(b)?Item::DoublePlantBottom+b-Item::Sunflower:
               b==Item::Reeds?int(Item::ReedsWorld):Item::asItem(b);
    }
    void set(Cell c,Block id) {
        if(serverTerrain || !inside(c) || get(c)==id) return;
        auto key=section(c);
        auto [it,fresh]=changes.try_emplace(key);
        if(fresh) {
            layers[{key[0],key[2]}].insert(key[1]);
            for(int i=0;i<4096;++i) {
                Cell pos{key[0]*16+(i&15),key[1]*16+(i>>8),key[2]*16+((i>>4)&15)};
                auto &b=it->second.blocks[i];
                b=baseline(pos);
                it->second.meltable+=Item::meltsInBlockLight(b);
            }
        }
        const auto changed=overrides.find(c);
        const bool emittedBefore=changed!=overrides.end() && VanillaLight::emission(changed->second)>0;
        const bool emittedAfter=VanillaLight::emission(id)>0 && id!=baseline(c);
        const Chunk chunk{key[0],key[2]};
        if(emittedBefore!=emittedAfter) {
            auto &count=addedEmitters[chunk];
            count+=emittedAfter?1:-1;
            if(!count) addedEmitters.erase(chunk);
        }
        auto &value=it->second.blocks[offset(c)];
        if(Circuit::tracked(value) || Circuit::tracked(id)) circuits.stage(c,value,id);
        if(Tripwire::member(value) || Tripwire::member(id)) tripwires.stage(c,value,id);
        it->second.meltable=it->second.meltable-Item::meltsInBlockLight(value)+Item::meltsInBlockLight(id);
        value=id;
        invalidatePrecipitation(c);
        if(id==baseline(c)) overrides.erase(c);
        else overrides.insert_or_assign(c,id);
        placedChests.erase(c);
        if(id==Item::Chest) placedChests[c]=2;
        if(id==Item::Spawner) cages[chunk][c]={20,true};
        else if(auto it=cages.find(chunk);it!=cages.end()) {
            it->second.erase(c);
            if(it->second.empty()) cages.erase(it);
        }
        dirty.emplace(key[0],key[2]);
        for(int axis:{0,2}) {
            int local=c[axis]&15;
            if(local==0 || local==15) {
                auto neighbor=key;
                neighbor[axis]+=local==0?-1:1;
                dirty.emplace(neighbor[0],neighbor[2]);
            }
        }
        // A fluid corner also samples the diagonally touching chunk, one
        // level down as well when testing whether the fluid continues above.
        if(((c[0]&15)==0 || (c[0]&15)==15) && ((c[2]&15)==0 || (c[2]&15)==15)) {
            int x=c[0]+((c[0]&15)==0?-1:1),z=c[2]+((c[2]&15)==0?-1:1);
            if(!cached({x>>4,z>>4}) || Item::liquid(get({x,c[1],z})) || Item::liquid(get({x,c[1]-1,z}))) dirty.emplace(x>>4,z>>4);
        }
    }
    // Live writes (including internal fluid ticks) send vertical support
    // updates. Save restoration uses set() because edits arrive unordered.
    void setLive(Cell c,Block b) {
        if(serverTerrain || !inside(c)) return;
        const auto old=get(c);
        if(old==b) return;
        if(Item::tripwire(b) && !Item::tripwire(old))
            b=Item::Tripwire0+(!Circuit::supports(get(Circuit::add(c,Circuit::down)),false)?Tripwire::suspended:0);
        set(c,b);
        circuits.changed(c);
        tripwires.changed(c,old,b);
        while(!VanillaLight::supportsSnow(b) && ++c[1]<256 && Item::snowLayer(get(c))) {
            const auto snow=get(c);
            set(c,Item::Air); // ajp drops zero snowballs on lost support.
            circuits.changed(c);
            tripwires.changed(c,snow,Item::Air);
            b=Item::Air;
        }
    }
    // Metadata changes in aki/akj are not another placement or break.
    // Only hook output transitions can affect the adjacent circuit.
    void setCircuitState(Cell c,Block b) {
        const auto old=get(c);
        if(old==b) return;
        set(c,b);
        if(Item::tripwireHook(b) && ((Item::hookMeta(old)^Item::hookMeta(b))&Tripwire::output))
            circuits.changed(c);
    }
    // set() restores raw terrain, while editBlock() is a live change.
    void editBlock(Cell c,Block b) {liquids.edit(*this,c,b);}
    void meltIce(Cell c) {liquids.edit(*this,c,Item::Water,true);}
    void setLiquidFeedback(std::function<void(Cell)> callback) {liquids.setFeedback(std::move(callback));}
    bool canPourLiquid(Cell c) const {return LiquidTicks::inside(c) && !LiquidTicks::solidMaterial(get(c));}
    void tickLiquids(const auto &washDrop) {liquids.tick(*this,washDrop);}
    template<class F> void pendingLiquids(F visit) const {liquids.pending(visit);}
    void resumeLiquid(Cell c,int delay) {liquids.resume(*this,c,delay);}
    std::uint64_t liquidRandomState() const {return liquids.randomState();}
    void restoreLiquidRandom(std::uint64_t state) {liquids.restoreRandom(state);}
    template<class F> void edits(F visit) const {
        for(const auto &[cell,id]:overrides) visit(cell,id);
    }
    template<class F> void solids(Chunk chunk,F visit) const {
        auto scan=[&](int base,int count) {
            for(int y=base;y<base+count;++y)
                for(int z=0;z<16;++z) for(int x=0;x<16;++x) {
                    Cell c{chunk.first*16+x,y,chunk.second*16+z};
                    if(Block id=get(c)) visit(c,id);
                }
        };
        auto it=layers.find(chunk);
        if(generator || serverTerrain) {
            if(serverTerrain && !cached(chunk)) return;
            const auto &original=serverTerrain?cache.at(chunk):generated(chunk);
            for(int section=0;section<16;++section) {
                if(it!=layers.end() && it->second.contains(section)) scan(section*16,16);
                else if(section*16<original.height) {
                    for(int x=0;x<16;++x) for(int z=0;z<16;++z) {
                        int pos=worldgen::Primer::index(x,section*16,z);
                        for(int y=section*16;y<std::min(section*16+16,original.height);++y)
                            if(Block id=original.blocks[pos++]) visit({chunk.first*16+x,y,chunk.second*16+z},id);
                    }
                }
            }
            return;
        }
        scan(0,it!=layers.end() && it->second.contains(0)?16:4);
        if(it!=layers.end())
            for(int layer:it->second) if(layer) scan(layer*16,16);
    }
};

struct Vertex {
    float x,y,z,u,v,layer,light;
    float face=-1;
    float tint=16777215.f;
};

// Build rectangles only from visible, axis-aligned faces on the block grid.
// Each mask covers one plane of a 16-block section and is allocated on demand.
class GreedyTerrain {
    using Code=std::uint64_t;
    using Plane=std::array<Code,16*16>;
    std::map<int,Plane> planes;
public:
    void add(Cell c,int axis,int sign,int tile,float face,float tint) {
        const int uAxis=axis==0?2:0,vAxis=axis==1?2:1;
        const int col=c[uAxis]&15,row=15-(c[vAxis]&15);
        const unsigned overlay=face>=0?unsigned(face)+1:0;
        const Code code=(Code(unsigned(tile)+1)) | (Code(overlay)<<10) | (Code(face==-6.f)<<19)
            | (Code(tint)<<20);
        const int plane=((c[1]>>4)*6+axis*2+(sign>0))*16+(c[axis]&15);
        planes.try_emplace(plane).first->second[row*16+col]=code;
    }
    void append(std::vector<Vertex> &vertices,Chunk chunk,Cell origin) {
        for(auto &[key,plane]:planes) {
            const int section=key/96,axis=(key/32)%3;
            const bool positive=key&16;
            const int uAxis=axis==0?2:0,vAxis=axis==1?2:1;
            const Cell anchor{chunk.first*16-origin[0],section*16-origin[1],chunk.second*16-origin[2]};
            const float light=axis==1?(positive?1.f:.5f):axis==0?.6f:.8f;
            // The original corner order points along +X, +Y, -Z.
            const bool reverse=positive==(axis==2);
            for(int row=0;row<16;++row) for(int col=0;col<16;++col) {
                const auto code=plane[row*16+col];
                if(!code) continue;
                int width=1,height=1;
                while(col+width<16 && plane[row*16+col+width]==code) ++width;
                while(row+height<16) {
                    auto begin=plane.begin()+(row+height)*16+col;
                    if(!std::all_of(begin,begin+width,[code](Code c){return c==code;})) break;
                    ++height;
                }
                for(int r=0;r<height;++r) std::fill_n(plane.begin()+(row+r)*16+col,width,Code(0));
                const auto overlay=unsigned((code>>10)&511);
                const float face=overlay?float(overlay-1):code&(Code(1)<<19)?-6.f:-1.f;
                for(int corner=0;corner<4;++corner) {
                    const int i=reverse && (corner==1 || corner==2)?3-corner:corner;
                    const int u=i&1?width:0,v=i&2?height:0;
                    Cell p=anchor;
                    p[axis]+=(key&15)+positive;
                    p[uAxis]+=col+u;
                    p[vAxis]+=16-row-v;
                    vertices.push_back({float(p[0]),float(p[1]),float(p[2]),float(u),float(v),
                                        float((code&1023)-1),light,face,float(code>>20)});
                }
                col+=width-1;
            }
        }
    }
};

inline Cell horizontalNeighbor(Cell c,int direction) {
    c[direction<2?0:2]+=direction%2?-1:1;
    return c;
}
inline bool fenceConnection(Block id) {
    return id==Item::OakFence || (Item::occludes(id) && !Item::pumpkin(id));
}
inline Item::Bounds fenceBounds(Cell c,const auto &get,double height=1) {
    auto shape=Item::bounds(Item::OakFence);
    shape.hi[1]=height;
    for(int dir=0;dir<4;++dir) if(fenceConnection(get(horizontalNeighbor(c,dir)))) {
        int axis=dir<2?0:2;
        if(dir%2) shape.lo[axis]=0;
        else shape.hi[axis]=1;
    }
    return shape;
}

// aju: the facing half of a lower stair occupies the upper half block.
// A perpendicular stair on either end can remove or add a quadrant.
inline void stairBoxes(Cell c,Block id,const auto &get,const auto &visit) {
    visit(Item::Bounds{{0,0,0},{1,.5,1}});
    const int facing=Item::stairsMeta(id);
    auto beside=[&](int side) {return get(horizontalNeighbor(c,side));};
    auto turn=[&](int side,bool inner) {
        Block neighbor=beside(side);
        if(!Item::stairs(neighbor)) return -1;
        int direction=Item::stairsMeta(neighbor);
        if((direction<2)==(facing<2)) return -1;
        auto guard=beside(direction^(inner?0:1));
        return Item::stairs(guard) && Item::stairsMeta(guard)==facing?-1:direction;
    };
    const int outer=turn(facing,false),inner=outer<0?turn(facing^1,true):-1;
    for(int x=0;x<2;++x) for(int z=0;z<2;++z) {
        auto onSide=[&](int dir) {return (dir<2?x:z)==1-dir%2;};
        if((onSide(facing) && (outer<0 || onSide(outer))) || (inner>=0 && onSide(inner)))
            visit(Item::Bounds{{x*.5,.5,z*.5},{(x+1)*.5,1,(z+1)*.5}});
    }
}

inline void shapedBlockMesh(std::vector<Vertex> &out,const World &world,Cell cell,Cell origin,Block id) {
    auto get=[&](Cell c) {return world.get(c);};
    auto draw=[&](Item::Bounds b,int side,int top,int bottom) {
        for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
            const double depth=sign<0?b.lo[axis]:b.hi[axis];
            Cell adjacent=cell;
            adjacent[axis]+=sign;
            const Block neighbor=get(adjacent);
            if(depth==(sign>0?1:0) && Item::occludes(neighbor)) continue;
            auto faceBounds=b;
            if(axis!=1 && Item::snowLayer(id) && Item::snowLayer(neighbor)) {
                faceBounds.lo[1]=Item::snowLayers(neighbor)/8.;
                if(faceBounds.lo[1]>=b.hi[1]) continue;
            }
            const int uAxis=axis==0?2:0,vAxis=axis==1?2:1;
            const float light=axis==1?(sign>0?1.f:.5f):axis==0?.6f:.8f;
            const int layer=axis!=1?side:sign>0?top:bottom;
            for(int i:{0,1,2,2,1,3}) {
                std::array<float,3> p{};
                p[axis]=depth;
                p[uAxis]=(i&1)?faceBounds.hi[uAxis]:faceBounds.lo[uAxis];
                p[vAxis]=(i&2)?faceBounds.lo[vAxis]:faceBounds.hi[vAxis];
                const float v=Item::stonePlate(id) && axis==1?p[vAxis]:1-p[vAxis];
                out.push_back({p[0]+float(cell[0]-origin[0]),p[1]+float(cell[1]-origin[1]),
                               p[2]+float(cell[2]-origin[2]),p[uAxis],v,float(layer),light});
            }
        }
    };
    auto part=[&](std::array<int,3> lo,std::array<int,3> hi,int side,int top,int bottom) {
        Item::Bounds b;
        for(int k=0;k<3;++k) {b.lo[k]=lo[k]/16.;b.hi[k]=hi[k]/16.;}
        draw(b,side,top,bottom);
    };
    if(Item::stairs(id)) {
        const bool wood=Item::spruceStairs(id);
        stairBoxes(cell,id,get,[&](auto b) {
            draw(b,wood?Item::SprucePlanks:Item::Sandstone,wood?Item::SprucePlanks:Item::SandstoneTop,
                 wood?Item::SprucePlanks:Item::SandstoneBottom);
        });
    } else if(id==Item::SandstoneSlab || Item::stonePlate(id) || Item::snowLayer(id)) {
        draw(Item::bounds(id),Item::tile(id,0,1),Item::tile(id,1,1),Item::tile(id,1,-1));
    } else if(id==Item::OakFence) {
        auto wood=[&](auto lo,auto hi) {part(lo,hi,Item::Planks,Item::Planks,Item::Planks);};
        wood(std::array{6,0,6},std::array{10,16,10});
        for(int dir=0;dir<4;++dir) {
            if(!fenceConnection(get(horizontalNeighbor(cell,dir)))) continue;
            for(int y:{6,12}) {
                std::array lo{7,y,7},hi{9,y+3,9};
                int axis=dir<2?0:2;
                if(dir%2) {lo[axis]=0;hi[axis]=6;}
                else {lo[axis]=10;hi[axis]=16;}
                wood(lo,hi);
            }
        }
    } else if(id==Item::FlowerPot) {
        auto pot=[&](std::array<int,3> lo,std::array<int,3> hi,int top=Item::FlowerPot) {
            part(lo,hi,Item::FlowerPot,top,Item::FlowerPot);
        };
        pot({5,0,5},{6,6,11});pot({10,0,5},{11,6,11});
        pot({6,0,5},{10,6,6});pot({6,0,10},{10,6,11});
        pot({6,0,6},{10,4,10},Item::Dirt);
    } else if(id==Item::Cauldron) {
        auto side=[&](std::array<int,3> lo,std::array<int,3> hi) {
            part(lo,hi,Item::Cauldron,Item::CauldronTop,Item::CauldronInner);
        };
        side({0,3,0},{2,16,16});side({14,3,0},{16,16,16});
        side({2,3,0},{14,16,2});side({2,3,14},{14,16,16});
        part({2,3,2},{14,4,14},Item::Cauldron,Item::CauldronInner,Item::CauldronInner);
        for(int x:{0,12}) for(int z:{0,12}) {
            auto leg=[&](std::array<int,3> lo,std::array<int,3> hi) {
                part(lo,hi,Item::Cauldron,Item::CauldronTop,Item::CauldronBottom);
            };
            leg({x,0,z?z+2:z},{x+4,3,z?z+4:z+2});
            leg({x?x+2:x,0,z?z:z+2},{x?x+4:x+2,3,z?z+2:z+4});
        }
    }
}
// bgf: foliage models with XY/XYZ offsets use Java's wrapped position hash.
inline std::array<float,3> plantOffset(Cell c,int id) {
    std::uint64_t h=std::int64_t(std::bit_cast<std::int32_t>(std::uint32_t(c[0])*3129871u)) ^
                    (std::uint64_t(c[2])*116129781u);
    h=h*h*42317861u+h*11u;
    auto fraction=[=](int shift) {return float((h>>shift)&15)/15.f;};
    return {(fraction(16)-.5f)*.5f,(id==Item::TallGrass || id==Item::Fern)?(fraction(20)-1.f)*.2f:0.f,
            (fraction(24)-.5f)*.5f};
}
inline void plantMesh(std::vector<Vertex> &out,Cell cell,Cell origin,int id,bool upper,float tint) {
    if(Item::vine(id)) {
        int sides=Item::vineMeta(id);
        // vine_1.json: the model plane is inset by 0.8 pixels; the
        // interaction box in akk is a full pixel deep.
        for(int side=0;side<4;++side) if(sides&(1<<side)) {
            int axis=side%2==0?2:0;
            float depth=(side==0 || side==3)?.95f:.05f;
            for(int i:{0,1,2,2,1,3}) {
                float u=i&1,v=i>>1;
                std::array<float,3> p={float(cell[0]-origin[0]),float(cell[1]-origin[1])+1-v,float(cell[2]-origin[2])};
                p[axis]+=depth;
                p[2-axis]+=u;
                out.push_back({p[0],p[1],p[2],u,v,float(Item::VineWorld),1.f,-3.f,tint});
            }
        }
        return;
    }
    auto at=(id==Item::Reeds || id==Item::DeadBush)?std::array<float,3>{}:plantOffset(cell,id);
    for(int k=0;k<3;++k) at[k]+=float(cell[k]-origin[k])+.5f;
    int tile=id==Item::TallGrass?Item::TallGrassWorld:id==Item::Fern?Item::FernWorld:
             id==Item::Reeds?Item::ReedsWorld:
             Item::doublePlant(id)?(upper?Item::DoublePlantTop:Item::DoublePlantBottom)+id-Item::Sunflower:id;
    bool crown=upper && id==Item::Sunflower;
    // The cross model is inset by 0.8/16 on each edge after rotation and
    // rescaling. The top of a sunflower has half a cross and a separate head.
    for(int side:{-1,1}) for(int i:{0,1,2,2,1,3}) {
        float u=float(i&1),v=float(i>>1);
        float dx=(u-.5f)*.9f;
        out.push_back({at[0]+dx,at[1]-.5f+(1-v)*(crown?.5f:1.f),at[2]+side*dx,
                       u,crown?.5f+v*.5f:v,float(tile),1.f,-3.f,tint});
    }
    if(crown) for(int i:{0,1,2,2,1,3}) {
        // double_sunflower_top.json, rotated 22.5 degrees about Z.
        float u=float(i&1),v=float(i>>1),dy=(7-16*v)/16;
        constexpr float tan22=.41421356237f;
        out.push_back({at[0]+.1f-dy*tan22,at[1]+dy+.1f*tan22,at[2]+(u-.5f)*.875f,
                       u,v,float(Item::SunflowerFront),1.f,-4.f});
    }
}
// bge samples the four columns that share this corner. Source blocks and
// falling liquid carry ten extra samples so nearby air does not flatten them.
inline float liquidCorner(const World &world,Cell corner,Block fluid) {
    float sum=0;
    int count=0;
    for(int i=0;i<4;++i) {
        int x=corner[0]-(i&1),y=corner[1],z=corner[2]-(i>>1);
        if(Item::sameLiquid(world.get({x,y+1,z}),fluid)) return 1.f;
        Block b=world.get({x,y,z});
        if(Item::sameLiquid(b,fluid)) {
            int n=Item::liquidLevel(b);
            float depth=((n>=8?0:n)+1)/9.f;
            if(!n || n>=8) {
                sum+=depth*10;
                count+=10;
            }
            sum+=depth;
            ++count;
        } else if(!Item::solid(b)) {
            sum+=1;
            ++count;
        }
    }
    return count?1.f-sum/count:0.f;
}

// ahv uses the local fluid-level gradient, including a drop into the cell
// below an open side. Falling metadata is treated as level zero here.
inline std::array<int,2> horizontalFlow(const World &world,Cell c,Block fluid) {
    auto level=[&](Block b) {
        if(!Item::sameLiquid(fluid,b)) return -1;
        int n=Item::liquidLevel(b);
        return n>=8?0:n;
    };
    std::array<int,2> flow{};
    int here=level(fluid);
    for(auto d:std::array<std::array<int,2>,4>{{{0,-1},{1,0},{0,1},{-1,0}}}) {
        int x=c[0]+d[0],y=c[1],z=c[2]+d[1];
        Block neighbor=world.get({x,y,z});
        int n=level(neighbor),delta=0;
        if(n>=0) delta=n-here;
        else if(!Item::solid(neighbor) && (n=level(world.get({x,y-1,z})))>=0) delta=n-here+8;
        flow[0]+=d[0]*delta;
        flow[1]+=d[1]*delta;
    }
    return flow;
}

inline void liquidMesh(std::vector<Vertex> &out,const World &world,Cell c,Cell origin,Block fluid) {
    const bool water=Item::water(fluid);
    const int still=water?Item::Water:Item::Lava,flowing=water?Item::WaterFlowTile:Item::FlowingLava;
    std::array<bool,6> show{};
    for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
        Cell next=c;
        next[axis]+=sign;
        Block neighbor=world.get(next);
        show[axis*2+(sign>0)]=!Item::sameLiquid(fluid,neighbor) &&
            ((axis==1 && sign>0) || !Item::occludes(neighbor));
    }
    if(std::none_of(show.begin(),show.end(),[](bool face){return face;})) return;
    const bool top=show[3];
    const auto flow=top?horizontalFlow(world,c,fluid):std::array<int,2>{};
    float sn=0,cs=0;
    if(flow[0] || flow[1]) {
        float scale=.25f/std::sqrt(float(flow[0]*flow[0]+flow[1]*flow[1]));
        sn=-flow[0]*scale;
        cs=flow[1]*scale;
    }
    constexpr float inset=.001f;
    float tint=16777215.f;
    if(water && world.natural()) {
        unsigned red=0,green=0,blue=0;
        for(int z=c[2]-1;z<=c[2]+1;++z) for(int x=c[0]-1;x<=c[0]+1;++x) {
            const auto color=worldgen::biome(world.biomeId(x,z)).family==worldgen::Swamp?14745518u:16777215u;
            red+=color>>16;green+=(color>>8)&255;blue+=color&255;
        }
        tint=float((red/9)<<16 | (green/9)<<8 | blue/9);
    }
    std::array<float,4> heights;
    for(int i=0;i<4;++i)
        heights[i]=liquidCorner(world,{c[0]+(i&1),c[1],c[2]+(i>>1)},fluid)-(top?inset:0);
    for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
        if(!show[axis*2+(sign>0)]) continue;
        bool surface=axis==1 && sign>0,side=axis!=1;
        int tile=side || (surface && (flow[0] || flow[1]))?flowing:still;
        float light=water?(axis==1?(surface?1.f:.5f):axis==0?.6f:.8f):1.f;
        for(int i:{0,1,2,2,1,3}) {
            int u=i&1,v=i>>1;
            std::array<int,3> corner{};
            corner[axis]=sign>0;
            corner[axis==0?2:0]=u;
            corner[axis==1?2:1]=1-v;
            float h=corner[1]?heights[corner[0]+2*corner[2]]:0;
            float tx=float(corner[0]),tz=float(corner[2]),tu=float(u),tv=float(v);
            if(side) {
                if(axis==0) tx+=(sign>0?-inset:inset);
                else tz+=(sign>0?-inset:inset);
                if(axis==0?sign>0:sign<0) tu=1-tu;
                tu*=.5f;
                tv=.5f*(1-h);
            } else if(surface) {
                tu=tx;
                tv=tz;
                if(tile==flowing) {
                    float dx=tx*2-1,dz=tz*2-1;
                    tu=.5f+cs*dx+sn*dz;
                    tv=.5f+cs*dz-sn*dx;
                }
            }
            out.push_back({float(c[0]-origin[0])+tx,float(c[1]-origin[1])+h,float(c[2]-origin[2])+tz,
                           tu,tv,float(tile),light,water?-2.f:-6.f,tint});
        }
    }
}
inline void redstoneMesh(std::vector<Vertex> &out,const World &world,Cell cell,Cell origin,Block id) {
    const auto get=[&](Cell p){return world.get(p);};
    std::array<Circuit::Connection,4> connection;
    int mask=0;
    for(int i=0;i<4;++i) {
        connection[i]=Circuit::connection(get,cell,Circuit::sides[i]);
        if(connection[i]!=Circuit::None) mask|=1<<i;
    }
    const float tint=Circuit::tint(Item::wirePower(id));
    auto pushVertex=[&](std::array<float,3> p,float u,float v,int tile,float color) {
        out.push_back({cell[0]-origin[0]+p[0],cell[1]-origin[1]+p[1],cell[2]-origin[2]+p[2],
                       u,v,float(tile),1.f,-1.f,color});
    };
    // The blockstate uses a straight line for a single arm (and for opposite
    // arms). Corners and junctions use a cropped rectangle of the cross.
    const bool straight=mask && (!(mask&3) || !(mask&12));
    for(int overlay=0;overlay<2;++overlay) {
        const float nudge=overlay/4096.f,color=overlay?16777215.f:tint;
        const int cross=overlay?Item::RedstoneCrossOverlay:Item::RedstoneCross;
        const int line=overlay?Item::RedstoneLineOverlay:Item::RedstoneLine;
        for(int i:{0,1,2,2,1,3}) {
            const float x=i&1?(straight || (mask&8)?1.f:11/16.f):(straight || (mask&4)?0.f:5/16.f);
            const float z=i&2?(straight || (mask&2)?1.f:11/16.f):(straight || (mask&1)?0.f:5/16.f);
            if(straight && (mask&3)) pushVertex({x,1/64.f+nudge,z},z,1-x,line,color);
            else pushVertex({x,1/64.f+nudge,z},x,z,straight?line:cross,color);
        }
        for(int side=0;side<4;++side) if(connection[side]==Circuit::Up) {
            const float k=side&1?63/64.f-nudge:1/64.f+nudge;
            for(int i:{0,1,2,2,1,3}) {
                const float h=i&2?1.f:0.f,s=i&1?1.f:0.f;
                pushVertex(side<2?std::array{s,h,k}:std::array{k,h,s},h,
                     side==0 || side==3?s:1-s,line,color);
            }
        }
    }
}

inline void tripwireMesh(std::vector<Vertex> &out,const World &world,Cell cell,Cell origin,Block block,
                         const Tripwire::Models &models) {
    const auto get=[&](Cell p){return world.get(p);};
    const Tripwire::Models::Model *model;
    if(Item::lever(block)) model=&models.levers[Item::leverMeta(block)];
    else if(Item::repeater(block)) {
        const int variant=Item::repeaterMeta(block)+(Item::poweredRepeater(block)?16:0);
        model=&models.repeaters[variant+(Circuit::repeaterLocked(get,cell,block)?32:0)];
    } else if(Item::redstoneTorch(block)) {
        model=&models.torches[Item::torchMeta(block)-1+(Item::litRedstoneTorch(block)?5:0)];
    } else if(Item::tripwireHook(block)) {
        const bool hanging=!Circuit::supports(get(Circuit::add(cell,Circuit::down)),false);
        model=&models.hooks[Item::hookMeta(block)+(hanging?16:0)];
    } else {
        int key=(Item::tripwireMeta(block)&(Tripwire::attached|Tripwire::suspended))<<3;
        constexpr Cell nesw[]={{0,0,-1},{1,0,0},{0,0,1},{-1,0,0}};
        for(int i=0;i<4;++i) if(Tripwire::connected(get,cell,block,nesw[i])) key|=1<<i;
        model=&models.lines[key];
    }
    for(const auto &face:*model) {
        if(face.cull!=Cell{} && Item::occludes(get(Circuit::add(cell,face.cull)))) continue;
        for(int i:{0,1,2,0,2,3}) {
            const auto &v=face.corners[i];
            out.push_back({v.pos[0]+float(cell[0]-origin[0]),v.pos[1]+float(cell[1]-origin[1]),
                           v.pos[2]+float(cell[2]-origin[2]),v.u,v.v,float(face.tile),face.shade,-15.f});
        }
    }
}

inline std::vector<Vertex> mesh(const World &world,Chunk chunk,Cell origin={},std::vector<Vertex> *transparent=nullptr,
                               std::span<const std::uint32_t> grassColors={},
                               std::span<const std::uint32_t> foliageColors={},
                               const Tripwire::Models *tripwireModels=nullptr,
                               std::vector<Vertex> *cubeFaces=nullptr) {
    std::vector<Vertex> vertices;
    vertices.reserve(3072);
    GreedyTerrain greedy;
    auto biomeTint=[&](Cell c,bool foliage,bool average) {
        auto colors=foliage?foliageColors:grassColors;
        if(colors.size()!=65536) return 16777215.f;
        unsigned red=0,green=0,blue=0;
        int r=average?1:0;
        for(int dx=-r;dx<=r;++dx) for(int dz=-r;dz<=r;++dz) {
            int x=c[0]+dx,z=c[2]+dz,biome=world.biomeId(x,z);
            auto color=foliage?worldgen::foliageColor(biome,x,c[1],z,colors):
                               worldgen::grassColor(biome,x,c[1],z,colors);
            red+=color>>16;green+=(color>>8)&255;blue+=color&255;
        }
        int n=average?9:1;
        return float((red/n)<<16 | (green/n)<<8 | blue/n);
    };
    world.solids(chunk,[&](Cell c,Block id) {
        bool seeThrough=Item::translucent(id);
        auto &out=seeThrough && transparent?*transparent:vertices;
        if(id==Item::Lily) {
            for(int i:{0,1,2,2,1,3}) {
                int u=i&1,v=i>>1;
                out.push_back({float(c[0]-origin[0]+u),float(c[1]-origin[1])+1/64.f,float(c[2]-origin[2]+v),
                    float(u),float(v),float(Item::Lily),1.f});
            }
            return;
        }
        if(Item::plant(id)) {
            int kind=world.plantKind(c,id);
            if(kind) {
                bool turf=kind==Item::TallGrass || kind==Item::Fern;
                bool doubleTurf=kind==Item::DoubleGrass || kind==Item::LargeFern;
                plantMesh(out,c,origin,kind,id==Item::UpperPlant,
                          Item::vine(kind)?biomeTint(c,true,true):
                          turf || doubleTurf || kind==Item::Reeds?biomeTint(c,false,doubleTurf):16777215.f);
            }
            return;
        }
        if(Item::liquid(id)) {
            liquidMesh(out,world,c,origin,id);
            return;
        }
        if(Item::redstoneWire(id)) {
            redstoneMesh(out,world,c,origin,id);
            return;
        }
        if(Tripwire::member(id) || Item::lever(id) || Item::repeater(id) || Item::redstoneTorch(id)) {
            if(tripwireModels) tripwireMesh(out,world,c,origin,id,*tripwireModels);
            return;
        }
        if(Item::stairs(id) || id==Item::SandstoneSlab || Item::stonePlate(id) ||
           id==Item::OakFence || id==Item::FlowerPot || id==Item::Cauldron || Item::snowLayer(id)) {
            shapedBlockMesh(out,world,c,origin,id);
            return;
        }
        int facing=id==Item::Chest?world.chestFacing(c):0;
        bool grass=id==Item::Grass && world.natural() && grassColors.size()==65536;
        const Block above=id==Item::Grass?world.get({c[0],c[1]+1,c[2]}):Block(0);
        const bool snowyGrass=above==Item::Snow || Item::snowLayer(above);
        std::optional<float> grassTint;
        float leafTint=id==Item::OakLeaves?biomeTint(c,true,true):16777215.f;
        // Only closed cuboids enter the native indexed batch. Water and the
        // separate model paths above retain their original face behavior.
        const bool indexed=cubeFaces && !seeThrough;
        auto &faces=indexed?*cubeFaces:out;
        constexpr std::array<unsigned,6> triangles{0,1,2,2,1,3};
        for(int axis=0;axis<3;axis++) for(int sign:{-1,1}) {
            const auto [lo,hi]=Item::meshBounds(id,axis);
            Cell neighbor=c;
            neighbor[axis]+=sign;
            Block next=world.get(neighbor);
            if(id!=Item::Chest && !(id==Item::Cactus && axis!=1) &&
               (Item::occludes(next) || (next==id && id!=Item::Spawner && !Item::leaves(id)))) continue;
            int tile=Item::tile(id,axis,sign);
            if(facing && axis!=1) tile=(axis==2?2:4)+(sign>0)==facing?Item::Chest:Item::ChestSide;
            float face=seeThrough?-2.f:VanillaLight::emission(id)>=13?-6.f:-1.f,tint=16777215.f;
            if(id==Item::OakLeaves) {
                tile=Item::OakLeavesWorld;
                tint=leafTint;
            }
            if(snowyGrass && axis!=1) tile=Item::SnowyGrassSide;
            else if(grass && (axis!=1 || sign>0)) {
                if(!grassTint) grassTint=biomeTint(c,false,true);
                tint=*grassTint;
                tile=axis==1?Item::GrassTopUntinted:Item::GrassSideUntinted;
                if(axis!=1) face=Item::GrassSideOverlay;
            }
            float light=axis==1?(sign>0?1.f:.5f):axis==0?.6f:.8f;
            if(indexed && lo==std::array{0.,0.,0.} && hi==std::array{1.,1.,1.}) {
                greedy.add(c,axis,sign,tile,face,tint);
                continue;
            }
            const bool reverse=indexed && ((sign>0)==(axis==2));
            for(unsigned vertex=0;vertex<(indexed?4u:6u);++vertex) {
                // Keep the triangle diagonal and the original UV at each
                // corner while orienting the indexed quad outward.
                const int i=indexed?(reverse && (vertex==1 || vertex==2)?3-vertex:vertex):triangles[vertex];
                int u=i&1,v=i>>1;
                std::array<int,3> corner{};
                corner[axis]=sign>0;
                corner[axis==0?2:0]=u;
                corner[axis==1?2:1]=1-v;
                std::array<float,3> p{};
                for(int k=0;k<3;++k) p[k]=float(c[k]-origin[k]+(corner[k]?hi[k]:lo[k]));
                faces.push_back({p[0],p[1],p[2],
                    float(u),float(v),float(tile),light,face,tint});
            }
        }
    });
    if(cubeFaces) greedy.append(*cubeFaces,chunk,origin);
    return vertices;
}
