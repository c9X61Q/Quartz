#include "view.hpp"
#include <iostream>
#include <source_location>
#include <stdexcept>

static void check(bool ok,std::source_location loc=std::source_location::current()) {
    if(!ok) throw std::runtime_error("liquid regression at line "+std::to_string(loc.line()));
}

static void advance(World &world,int ticks) {
    for(int i=0;i<ticks;++i) world.tickLiquids([](Cell,Block){});
}

static auto pending(const World &world) {
    std::vector<std::pair<Cell,int>> result;
    world.pendingLiquids([&](Cell c,int ticks){result.emplace_back(c,ticks);});
    return result;
}

static void fallingAndRetreat() {
    World world;
    world.configure(1,worldgen::Preset::Flat);
    world.editBlock({15,6,0},Item::Lava);
    advance(world,29);
    check(!world.get({15,5,0}));
    advance(world,1);
    check(world.get({15,5,0})==Item::fromLiquidLevel(true,8));
    advance(world,30);
    check(world.get({15,4,0})==Item::fromLiquidLevel(true,8));
    advance(world,30);
    check(world.get({16,4,0})==Item::fromLiquidLevel(true,1));
    check(world.dirty.contains({1,0}));
    advance(world,60);
    // WorldServer 1.8.9 at tick 150: the initial source also spreads
    // higher up, so another falling column feeds the ground at x=16.
    constexpr int levels[]={8,10,2,4,-1,-1};
    for(int i=0;i<6;++i) {
        auto b=world.get({15+i,4,0});
        check((Item::lava(b)?Item::liquidLevel(b):-1)==levels[i]);
    }
    world.editBlock({15,6,0},Item::Air);

    // Reopen after the source is removed and before any queued retreat.
    World reopened;
    reopened.configure(1,worldgen::Preset::Flat);
    world.edits([&](Cell c,Block b){reopened.set(c,b);});
    for(auto [c,ticks]:pending(world)) reopened.resumeLiquid(c,ticks);
    reopened.restoreLiquidRandom(world.liquidRandomState());
    check(pending(reopened)==pending(world));
    for(int i=0;i<600;++i) {
        advance(world,1);advance(reopened,1);
        check(pending(reopened)==pending(world));
        check(reopened.get({16,4,0})==world.get({16,4,0}));
    }
    check(!world.get({15,5,0}) && !world.get({15,4,0}) && !world.get({18,4,0}));
    check(pending(world).empty());
}

static void contactAndNeighborChange() {
    World world;
    std::vector<Cell> fizz;
    world.setLiquidFeedback([&](Cell c){fizz.push_back(c);});
    world.set({0,4,0},Item::FlowingLava);
    world.editBlock({1,4,0},Item::Water);
    check(world.get({0,4,0})==Item::Obsidian);
    world.set({8,4,0},Item::fromLiquidLevel(true,4));
    world.editBlock({8,5,0},Item::Water);
    check(world.get({8,4,0})==Item::Cobble);
    world.set({12,4,0},Item::fromLiquidLevel(true,6));
    world.editBlock({12,5,0},Item::Water);
    check(world.get({12,4,0})==Item::fromLiquidLevel(true,6));
    world.set({20,4,0},Item::Water);
    world.editBlock({20,5,0},Item::Lava);
    check(world.get({20,5,0})==Item::Lava && world.get({20,4,0})==Item::Water);
    advance(world,30);
    check(world.get({20,4,0})==Item::Stone);
    check(fizz==std::vector<Cell>{{0,4,0},{8,4,0},{20,4,0}});
    world.editBlock({0,4,0},Item::Obsidian);
    advance(world,2);
    check(fizz.size()==3);

    // Opening a wall wakes a still source. Its immediate drop outranks
    // neighbors above a solid floor, including across a negative chunk edge.
    world.set({0,5,16},Item::Lava);
    world.set({0,4,16},Item::Stone);
    for(Cell c:std::array{Cell{1,4,16},Cell{0,4,15},Cell{0,4,17},Cell{-1,5,16}}) world.set(c,Item::Stone);
    world.editBlock({-1,5,16},Item::Air);
    advance(world,30);
    check(world.get({-1,5,16})==Item::fromLiquidLevel(true,2));
    check(!world.get({1,5,16}) && !world.get({0,5,17}));

    World corridor;
    for(int x=-4;x<=4;++x) {
        corridor.set({x,5,23},Item::Stone);
        corridor.set({x,5,25},Item::Stone);
        if(x!=-2 && x!=4) corridor.set({x,4,24},Item::Stone);
    }
    corridor.editBlock({0,5,24},Item::Lava);
    advance(corridor,30);
    check(corridor.get({-1,5,24})==Item::fromLiquidLevel(true,2));
    check(!corridor.get({1,5,24}));
}

static void waterDrops() {
    World world;
    world.set({1,4,1},Item::RoseBush);
    world.set({1,5,1},Item::UpperPlant);
    world.editBlock({1,6,1},Item::Water);
    std::vector<std::pair<Cell,Block>> drops;
    for(int i=0;i<5;++i) world.tickLiquids([&](Cell c,Block b){drops.emplace_back(c,b);});
    check(world.get({1,5,1})==Item::fromLiquidLevel(false,8));
    check(!world.get({1,4,1}));
    check(drops==std::vector<std::pair<Cell,Block>>{{{1,4,1},Item::RoseBush}});
}

static void raysAndBounds() {
    World world;
    world.set({0,5,1},Item::fromLiquidLevel(true,2));
    world.set({0,5,2},Item::FlowingLava);
    world.set({0,5,3},Item::Stone);
    Vec eye{.5,5.5,.5},end{.5,5.5,5};
    auto empty=pickBlock(world,eye,end,BlockPick::LiquidSources);
    auto filled=pickBlock(world,eye,end,BlockPick::BucketPlacement);
    check(empty && empty->cell==Cell{0,5,2});
    check(filled && filled->previous==Cell{0,5,2});
    check(world.canPourLiquid({0,5,2}) && !world.canPourLiquid({0,5,3}));
    check(!world.canPourLiquid({0,256,2}) && !world.canPourLiquid({30000000,5,2}));
    world.editBlock({0,256,2},Item::Lava);
    world.editBlock({30000000,5,2},Item::Lava);
    check(pending(world).empty());
}

int main() {
    fallingAndRetreat();
    contactAndNeighborChange();
    raysAndBounds();
    waterDrops();
    std::cout<<"Liquid ticks, reloaded queue, mixing, boundaries and source rays passed\n";
}
