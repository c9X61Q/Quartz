#pragma once
#include "biomes.hpp"
#include "worldgen_noise.hpp"
#include "enchantments.hpp"
#include "animal_types.hpp"
#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace worldgen {
// ChunkPrimer uses vanilla block IDs in the low 12 bits, metadata above.
using State=std::uint16_t;
constexpr State state(int block,int metadata=0) {return State(block|(metadata<<12));}
constexpr int structurePopulationVersion=7;
constexpr int desertPyramidVersion=8;
// The terrain oracle can exercise the temple before its new block states,
// containers and mechanisms are supported by the client.
constexpr int jungleTempleVersion=9;
constexpr int frozenSurfaceVersion=10;
constexpr int currentPopulationVersion=frozenSurfaceVersion;
constexpr bool runtimePopulationVersion(int version) {
    return version>=0 && version<=currentPopulationVersion && version!=jungleTempleVersion;
}
struct DungeonLoot {
    std::uint16_t item=0; // Vanilla item ID
    std::uint8_t count=0;
    Enchantments enchantments{};
    bool operator==(const DungeonLoot&) const=default;
};
using DungeonChest=std::array<DungeonLoot,27>;
using DispenserLoot=std::array<DungeonLoot,9>;
enum class DungeonMob : std::uint8_t {Skeleton=1,Zombie,Spider};
struct DungeonData {
    std::map<std::uint16_t,DungeonChest> chests;
    std::map<std::uint16_t,DungeonMob> spawners;
    std::map<std::uint16_t,DispenserLoot> dispensers;
    void erase(std::uint16_t index) {chests.erase(index);spawners.erase(index);dispensers.erase(index);}
    bool operator==(const DungeonData&) const=default;
};
struct Primer {
    static constexpr int index(int x,int y,int z) {return (16*x+z)*256+y;}
    std::array<State,16*16*256> blocks{};
    DungeonData dungeons;
    std::vector<AnimalSpawn> animals;
    State &at(int x,int y,int z) {return blocks[index(x,y,z)];}
    State at(int x,int y,int z) const {return blocks[index(x,y,z)];}
};
using Density=std::array<double,5*5*33>;
using SurfaceTops=std::array<State,256>;
enum class Carver {Caves,Ravines};
struct OrePlacement {std::uint16_t index; State block;};
// Indexed by dx*2+dz from the decoration origin, as apj offsets by +8.
using OrePatch=std::array<std::vector<OrePlacement>,4>;
struct PopulationArea {
    int chunkX=0,chunkZ=0;
    std::array<Primer,4> chunks;
    std::array<std::vector<int>,4> columns;
    State get(int x,int y,int z) const;
    int biomeId(int x,int z) const;
    void set(int x,int y,int z,State block);
};
struct PopulationPatch {
    OrePatch structures,lakes,dungeonBlocks,preDecoration,ores,decoration,frozenSurface;
    std::vector<AnimalSpawn> animals;
    std::array<std::map<std::uint16_t,DungeonChest>,4> structureChests;
    std::array<std::map<std::uint16_t,DispenserLoot>,4> structureDispensers;
    std::array<DungeonData,4> dungeonData;
    // Indexed in the 4x4 neighborhood from (-1,-1) through (2,2).
    std::map<int,std::vector<OrePlacement>> springs;
    void apply(Primer &chunk,int quadrant) const;
    void applySprings(Primer &chunk,int dx,int dz) const;
    void applyFrozenSurface(Primer &chunk,int quadrant) const;
};
using LoadPopulationArea=std::function<std::unique_ptr<PopulationArea>()>;
constexpr int populationPhase(int x,int z) {return (x&1)*2+(z&1);}
constexpr int springPopulationPhase(int x,int z) {return populationPhase(x,z)*4+populationPhase(x>>1,z>>1);}
constexpr int springQuadrant(int dx,int dz) {return (dx+1)*4+dz+1;}
float biomeTemperature(int id,int x,int y,int z);
void populateFrozenSurface(PopulationArea &area,OrePatch &writes);
detail::JavaRandom populationRandom(std::int64_t seed,int chunkX,int chunkZ);
OrePatch orePatch(detail::JavaRandom &random,int chunkX,int chunkZ);
void applyOres(Primer &chunk,std::span<const OrePlacement> patch);
void dungeon(PopulationArea &area,PopulationPatch &patch,detail::JavaRandom &random,int x,int y,int z);
Enchantments randomLootBook(detail::JavaRandom &rng);
struct Decorator {
    enum class Trees {Unported,None,OakAndBirch,Birch,TallBirch,Spruce,IceSpruce,SwampOak};
    Trees trees=Trees::Unported;
    int treeCount=0,flowers=0,grass=0;
    int sand=3,clay=1,gravel=1;
    int deadBushes=0,lilies=0,mushrooms=0,reeds=0,cacti=0;
};
bool supportsSpringDecoration(int biomeId,bool icePlains);
Decorator beginDecoration(PopulationArea &area,OrePatch &writes,detail::JavaRandom &random,int biome,bool extended,bool icePlains);
void decorate(PopulationArea &area,OrePatch &writes,detail::JavaRandom &random,int biome,const Decorator &plan,
              bool extended,bool leafUpdates=false);
std::uint32_t grassColor(int id,int x,int y,int z,std::span<const std::uint32_t> colormap);
std::uint32_t foliageColor(int id,int x,int y,int z,std::span<const std::uint32_t> colormap);

class Overworld {
    using Chunk=std::pair<int,int>;
    Preset preset;
    int populationVersion;
    bool mapFeatures;
    std::uint64_t seedBits;
    BiomeLayers biomes;
    detail::Octaves<16> minLimit,maxLimit,depth;
    detail::Octaves<8> blend;
    detail::Octaves<4,detail::Simplex> surface,mesaPillars;
    detail::Octaves<1,detail::Simplex> mesaBandOffset,mesaPillarLimit;
    std::array<State,64> mesaBands;
    mutable std::map<Chunk,PopulationPatch> populations;
    mutable std::map<Chunk,int> populationBiomes;
    struct RawChunk {Primer blocks; std::vector<int> columns; std::uint64_t used;};
    mutable std::map<Chunk,RawChunk> rawChunks;
    mutable std::uint64_t useCount=0;
    const RawChunk &raw(Chunk chunk) const;
    int populationBiome(Chunk source) const;
    const PopulationPatch &population(Chunk source) const;
    std::unique_ptr<PopulationArea> populationArea(Chunk source) const;
    void applyEarlier(Primer &target,Chunk chunk,int before) const;
    void mesaColumn(Primer &chunk,int x,int z,int biomeId,double noise,detail::JavaRandom &random) const;
public:
    static constexpr int seaLevel=63;
    Overworld(std::int64_t seed,Preset type,int version=currentPopulationVersion,bool structures=true);
    const BiomeLayers &layers() const {return biomes;}
    std::array<int,2> spawnCandidate(detail::JavaRandom &random) const;
    Density density(int chunkX,int chunkZ) const;
    static Primer stoneAndWater(const Density &density);
    SurfaceTops cover(int chunkX,int chunkZ,Primer &chunk,const std::vector<int> &columns) const;
    void carve(Carver kind,int chunkX,int chunkZ,Primer &chunk,const std::vector<int> &columns,
               const SurfaceTops &tops) const;
    Primer baseChunk(int chunkX,int chunkZ,const std::vector<int> &columns) const;
    // Profile retained for saves created before lake population was added.
    OrePatch oreOnlyPopulation(int chunkX,int chunkZ) const;
    Primer populatedChunk(int chunkX,int chunkZ) const;
    void retainPopulation(int x,int z,int radius) const;
private:
    PopulationPatch populationPatch(int chunkX,int chunkZ,int biome,const LoadPopulationArea &load) const;
};
}
