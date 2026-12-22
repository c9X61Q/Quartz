#pragma once
#include "item_stack.hpp"

namespace smelting {
// abo: recipes whose input and output both exist in Quartz.
inline constexpr int result(int input) {
    using namespace Item;
    switch(input) {
    case Pork:return CookedPork;
    case Beef:return Steak;
    case RawChicken:return CookedChicken;
    case Mutton:return CookedMutton;
    case RabbitMeat:return CookedRabbit;
    case IronOre:return Iron;
    case GoldOre:return Gold;
    case DiamondOre:return Diamond;
    case Sand:case RedSand:return Glass;
    case Cobble:return Stone;
    case ClayBall:return Brick;
    case Clay:return HardenedClay;
    case Cactus:return CactusGreen;
    case Log:case SpruceLog:case BirchLog:return Charcoal;
    case CoalOre:return Coal;
    case RedstoneOre:return Redstone;
    case LapisOre:return Lapis;
    default:return Air;
    }
}
// abo keys this table by output, including the item's metadata.
inline constexpr float experience(int output) {
    using namespace Item;
    switch(output) {
    case Gold:case Diamond:return 1.f;
    case Iron:case Redstone:return .7f;
    case CookedPork:case Steak:case CookedChicken:case CookedMutton:case CookedRabbit:
    case HardenedClay:return .35f;
    case Brick:return .3f;
    case CactusGreen:case Lapis:return .2f;
    case Charcoal:return .15f;
    case Glass:case Stone:case Coal:return .1f;
    default:return 0;
    }
}
inline int takeExperience(ItemStack taken,auto unit) {
    const float rate=experience(taken.item);
    if(rate>=1) return taken.count;
    const float amount=taken.count*rate;
    const int whole=int(amount);
    return whole+(amount>whole && unit()<amount-whole);
}
// alh.b: the 1.8.9 burn time in game ticks, not elapsed wall time.
inline constexpr int fuel(int id) {
    using namespace Item;
    if(planks(id) || log(id) || id==Table || id==Chest || id==SpruceStairs || id==OakFence) return 300;
    if(id==WoodPick || id==WoodAxe || id==WoodShovel || id==WoodSword) return 200;
    if(id==Stick) return 100;
    if(id==Coal || id==Charcoal) return 1600;
    if(id==LavaBucket) return 20000;
    return 0;
}
}

struct FurnaceState {
    static constexpr int cookTime=200;
    std::array<ItemStack,3> contents{}; // input, fuel, output
    int burn=0,fuelTime=0,cook=0;
    bool active() const {return burn>0;}
    bool needsTick() const {return burn || cook || (contents[0] && contents[1]);}
    bool canCook() const {
        auto id=smelting::result(contents[0].item);
        return id && (!contents[2] || (contents[2].same({id,1}) && contents[2].count<Item::limit(id)));
    }
    void tick() {
        if(burn>0) --burn;
        auto &fuel=contents[1];
        if(burn || (fuel && contents[0])) {
            if(!burn && canCook()) {
                burn=fuelTime=smelting::fuel(fuel.item);
                if(burn) {
                    bool lava=fuel.item==Item::LavaBucket;
                    fuel.take();
                    if(lava && !fuel) fuel={Item::Bucket,1};
                }
            }
            if(burn && canCook()) {
                if(++cook==cookTime) {
                    if(contents[2]) ++contents[2].count;
                    else contents[2]={smelting::result(contents[0].item),1};
                    contents[0].take();
                    cook=0;
                }
            } else cook=0;
        } else cook=std::max(0,cook-2);
    }
};
