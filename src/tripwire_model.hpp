#pragma once
#include "items.hpp"
#include <array>
#include <vector>

class Resources;

namespace Tripwire {
struct ModelFace {
    struct Corner {std::array<float,3> pos;float u,v;};
    std::array<Corner,4> corners;
    std::array<int,3> cull;
    int tile;
    float shade;
};
struct Models {
    using Model=std::vector<ModelFace>;
    std::array<Model,64> lines; // attached, suspended, NESW
    std::array<Model,32> hooks; // suspended, hook metadata
    std::array<Model,16> levers;
    std::array<Model,64> repeaters; // locked, powered, metadata
    std::array<Model,10> torches; // lit, mounting metadata
    static Models load(const Resources &resources);
};
}
