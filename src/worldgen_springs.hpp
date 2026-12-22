#pragma once
#include "worldgen.hpp"

namespace worldgen {
struct SpringPos {
    int x,y,z;
    auto operator<=>(const SpringPos &) const=default;
};

// A spring can flow out of the four chunks in PopulationArea. The caller
// supplies block storage and the current loaded-chunk boundary explicitly.
struct SpringWorld {
    virtual ~SpringWorld()=default;
    virtual State get(SpringPos pos) const=0;
    virtual void write(SpringPos pos,State block)=0;
    virtual bool loaded(int chunkX,int chunkZ) const=0;
};

// apr and the immediate agl/ajw callbacks in an Overworld. Block ticks queued
// for later, item drops and particles belong to the live world simulation.
bool generateSpring(SpringWorld &world,detail::JavaRandom &worldRandom,
                    detail::JavaRandom &decorationRandom,SpringPos pos,bool lava);
void decorateSprings(SpringWorld &world,detail::JavaRandom &worldRandom,
                     detail::JavaRandom &decorationRandom,int chunkX,int chunkZ);
}
