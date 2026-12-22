#include "item_drop.hpp"
#include "inventory.hpp"
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool ok,const std::string &what) {if(!ok) throw std::runtime_error(what);}
constexpr auto silent=[](auto...){};
ItemDrop::Entity make(Vec pos,int count,int age=0,int delay=0) {
    auto motion=ItemDrop::MotionState::at(pos,{},0);
    motion.age=age;motion.delay=delay;
    return {motion,{Item::Stone,count}};
}
void oracle() {
    auto world=std::make_unique<World>();
    worldgen::detail::JavaRandom random(83);
    ItemDrop::Entity drop;
    std::string line;
    int traces=0,merges=0,inventory=0;
    while(std::getline(std::cin,line)) {
        if(line.starts_with("D ")) {
            int scenario,tick,age,delay,life;
            Vec pos,speed;
            bool grounded,wet,dead;
            std::istringstream in(line.substr(2));
            require(bool(in>>scenario>>tick>>pos[0]>>pos[1]>>pos[2]>>speed[0]>>speed[1]>>speed[2]>>
                age>>delay>>life>>std::boolalpha>>grounded>>wet>>dead),line);
            if(!tick) {
                world=std::make_unique<World>();
                random=worldgen::detail::JavaRandom(83);
                for(int x=-12;x<=12;++x) for(int z=-5;z<=5;++z)
                    world->set({x,8,z},scenario==1?Item::Ice:Item::Stone);
                if(scenario==2) world->set({-2,9,0},Item::SandstoneSlab);
                if(scenario==3) for(int x=-8;x<=0;++x) for(int z=-3;z<=3;++z)
                    world->set({x,9,z},Item::fromLiquidLevel(false,std::min(x+8,7)));
                if(scenario==4) world->set({-4,9,0},Item::Stone);
                if(scenario==6) world->set({-4,9,0},Item::Cactus);
                if(scenario==7) world->set({-4,9,0},Item::fromLiquidLevel(true,0));
                drop=make(pos,1,age,delay);drop.velocity=speed;
            } else {
                drop.tick(*world,true,silent,silent,silent,[&]{return random.unitFloat();});
            }
            for(int k=0;k<3;++k) {
                require(std::abs(drop.pos[k]-pos[k])<1.e-7 && std::abs(drop.velocity[k]-speed[k])<1.e-7,
                        "Item motion differs on axis "+std::to_string(k)+": "+line+" vs "+
                        std::to_string(drop.pos[k])+", "+std::to_string(drop.velocity[k]));
            }
            require(drop.age==age && drop.delay==delay && drop.health==life && drop.grounded==grounded &&
                    drop.wet==wet && drop.alive()!=dead,"Item state differs: "+line+
                    " vs health "+std::to_string(drop.health));
            ++traces;
        } else if(line.starts_with("M ")) {
            std::istringstream in(line.substr(2));
            int ac,bc,aa,ba,ad,bd;
            bool merged;
            require(bool(in>>ac>>bc>>aa>>ba>>ad>>bd>>std::boolalpha>>merged),line);
            auto a=make({.5,10,.5},ac,aa,ad),b=make({.7,10,.5},bc,ba,bd);
            require(a.merge(b)==merged,"Merge outcome differs: "+line);
            for(const auto *e:{&a,&b}) {
                int count,age,delay;
                require(bool(in>>count>>age>>delay) && e->stack.count==count && e->age==age && e->delay==delay,
                        "Merge survivors differ: "+line);
            }
            ++merges;
        } else if(line.starts_with("I ")) {
            int scenario,count;
            bool took;
            std::istringstream in(line.substr(2));
            require(bool(in>>scenario>>std::boolalpha>>took>>count),line);
            Inventory inv;
            if(scenario) inv.items.fill({Item::IronPick,1});
            if(scenario<=2) inv.items[2]={Item::Stone,62};
            if(scenario==0) inv.items[8]={Item::Stone,63};
            ItemStack stack{Item::Stone,5};
            require(inv.pickup(stack,scenario>=2)==took && stack.count==count,"Pickup outcome differs: "+line);
            for(int slot:{0,2,8}) {
                int n;
                require(bool(in>>n) && inv.items[slot].count==n,"Pickup slot differs: "+line);
            }
            ++inventory;
        }
    }
    require(traces>100 && merges==6 && inventory==5,"incomplete drop oracle");
    std::cout<<"Matched "<<traces<<" item states, "<<merges<<" merges and "<<inventory<<" inventory cases against Java 1.8.9.\n";
}
void boundaries() {
    World world;
    // Two adjacent columns at negative coordinates, with horizontal centers
    // 0.749 blocks apart. The third item is at the strict .75 edge.
    std::vector<ItemDrop::Entity> drops{
        make({-.5,4,.5},5),make({.249,4,.5},6),make({-.501,4,.5},4),make({.249,4.31,.5},2)
    };
    // Temporarily keep the third stack out of merging with the first.
    drops[2].stack.damage=1;
    drops[0].ticks=drops[1].ticks=drops[3].ticks=24;
    ItemDrop::tick(drops,world,silent,silent,[]{return 0.f;});
    require(drops.size()==3 && drops[0].stack.count==11 &&
            std::abs(drops[0].pos[0]-.249)<1.e-9 && drops[1].stack.count==4 && drops[2].stack.count==2,
            "Merge across a loaded negative-coordinate chunk edge");
    auto a=make({-.5,4,1.},1),b=make({.25,4,1.},1),c=make({-.5,4.25,1.},1);
    require(!a.merge(b) && !a.merge(c),"Merge must exclude exact horizontal and vertical boundary contacts");
    ItemDrop::Collection p{{Item::Stone,1},{0,1,0},{3,2,3},{},20,1,.9f};
    require(p.sample(p.collectorFeet,.5f)==Vec{.75,1.375,.75},"Collection path is quadratic and ends above the collector");
}
}
int main(int argc,char **) {
    try {if(argc>1) oracle();else boundaries();}
    catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
