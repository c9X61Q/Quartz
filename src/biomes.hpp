#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace worldgen {
enum class Preset : std::uint8_t { Normal=0, Flat=1, LargeBiomes=2, Amplified=3 };
enum BiomeId {
    Ocean, Plains, Desert, Hills, Forest, Taiga, Swamp, River, Nether, End,
    FrozenOcean, FrozenRiver, IcePlains, IceMountains, Mushroom, MushroomShore, Beach,
    DesertHills, ForestHills, TaigaHills, HillsEdge, Jungle, JungleHills, JungleEdge,
    DeepOcean, StoneBeach, ColdBeach, Birch, BirchHills, Roofed, ColdTaiga, ColdTaigaHills,
    MegaTaiga, MegaTaigaHills, HillsPlus, Savanna, SavannaPlateau, Mesa, MesaForest, MesaPlateau
};
struct Biome {
    std::string_view name;
    BiomeId family;
    int climate;
    bool snowy;
    float root, variation, temperature, rainfall;
};
const Biome& biome(int id);

class BiomeLayers {
    enum class Op {
        Island, Fuzzy, Zoom, AddIsland, RemoveOcean, Snow, CoolWarm, HeatIce, Special,
        AddMushroom, DeepenOcean, Select, Edge, RiverSeed, Hills, Rare, Shore, River, Smooth,
        Mix, Voronoi
    };
    struct Layer {Op op; std::uint64_t seed; int parent, second;};
    std::vector<Layer> layers;
    int coarse, columns;
    int add(Op op, int salt, int parent=-1, int second=-1, bool seeded=true);
    int zoom(int count, int parent, bool seeded=true);
    std::vector<int> sample(int layer,int x,int z,int width,int depth) const;
    std::uint64_t worldSeed;
public:
    BiomeLayers(std::int64_t seed, Preset preset);
    // Both arrays are indexed x + z * width, as in vanilla's biome provider.
    std::vector<int> densityBiomes(int chunkX,int chunkZ) const;
    std::vector<int> columnBiomes(int chunkX,int chunkZ) const;
    std::vector<int> coarseBiomes(int x,int z,int width,int depth) const;
};
}
