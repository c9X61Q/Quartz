#pragma once
#include "worldgen.hpp"
#include <optional>

namespace worldgen {
struct SwampHut {
    int x,z;       // Start chunk, before the population window's +8 shift.
    int direction; // North, East, South, West in cq.c.HORIZONTAL order.
    int width() const {return direction&1?9:7;}
    int depth() const {return direction&1?7:9;}
    bool intersects(int sourceX,int sourceZ) const;
    std::pair<int,int> firstSource() const;
};

std::pair<int,int> scatteredFeatureChunk(std::uint64_t seed,int regionX,int regionZ);
std::optional<SwampHut> swampHut(std::uint64_t seed,const BiomeLayers &layers,
                                int sourceX,int sourceZ);
struct DesertPyramid {
    int x,z,direction;
};
std::optional<DesertPyramid> desertPyramid(std::uint64_t seed,const BiomeLayers &layers,
                                          int sourceX,int sourceZ);
void buildDesertPyramid(const DesertPyramid &pyramid,PopulationArea &area,PopulationPatch &patch,
                        detail::JavaRandom &random);
struct JungleTemple {
    int x,z,direction;
    int width() const {return direction&1?15:12;}
    int depth() const {return direction&1?12:15;}
    std::pair<int,int> firstSource() const;
};
std::optional<JungleTemple> jungleTemple(std::uint64_t seed,const BiomeLayers &layers,int sourceX,int sourceZ);
int templeHeight(const JungleTemple &temple,const PopulationArea &area);
void buildJungleTemple(const JungleTemple &temple,int height,PopulationArea &area,PopulationPatch &patch,
                       detail::JavaRandom &rng);
int groundSurface(const PopulationArea &area,int x,int z);
int hutHeight(const SwampHut &hut,const PopulationArea &area);
void buildSwampHut(const SwampHut &hut,int height,PopulationArea &area,PopulationPatch &patch);
void populateAnimals(const PopulationArea &area,int biome,detail::JavaRandom &worldRandom,
                     detail::JavaRandom &decorationRandom,std::vector<AnimalSpawn> &out);
}
