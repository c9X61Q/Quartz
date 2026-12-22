#include "experience.hpp"
#include "inventory.hpp"
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool yes,const std::string &where) {if(!yes) throw std::runtime_error(where);}
using namespace Item;

void oracle() {
    std::unique_ptr<World> world;
    Experience::Orb orb;
    Experience::Player player;
    worldgen::detail::JavaRandom random(83);
    constexpr Experience::Target target{1,{-.5,9,.5},1.62f};
    std::map<int,std::set<int>> ores;
    int motion=0,levels=0,tiles=0,outputs=0,saves=0,collections=0,baseline=0;
    std::string line;
    while(std::getline(std::cin,line)) {
        std::istringstream in(line.substr(2));
        if(line.starts_with("O ")) {
            int scenario,tick,age,frame,delay,health;
            bool onGround,dead;
            Vec pos,velocity;
            require(bool(in>>scenario>>tick>>pos[0]>>pos[1]>>pos[2]>>velocity[0]>>velocity[1]>>velocity[2]
                           >>age>>frame>>delay>>health>>std::boolalpha>>onGround>>dead),line);
            if(!tick) {
                world=std::make_unique<World>();
                random=worldgen::detail::JavaRandom(83);
                for(int x=-12;x<=12;++x) for(int z=-6;z<=6;++z) world->set({x,8,z},scenario==1?Ice:Stone);
                if(scenario==2) world->set({-2,9,0},SandstoneSlab);
                if(scenario==3) for(int x=-8;x<=0;++x) for(int z=-3;z<=3;++z)
                    world->set({x,9,z},fromLiquidLevel(false,std::min(x+8,7)));
                if(scenario==7) world->set({-4,9,0},fromLiquidLevel(true,0));
                orb={};orb.pos=orb.last=pos;orb.velocity=velocity;orb.value=7;orb.id=33;orb.age=age;orb.delay=delay;
            } else {
                orb.tick(*world,true,scenario==4?std::span(&target,1):std::span<const Experience::Target>{},
                         [&]{return random.unitFloat();},[](auto...){});
            }
            for(int axis=0;axis<3;++axis)
                require(std::abs(orb.pos[axis]-pos[axis])<1.e-8 &&
                        std::abs(orb.velocity[axis]-velocity[axis])<1.e-8,
                        "motion: "+line+" axis "+std::to_string(axis)+" got "+std::to_string(orb.pos[axis])+
                        " "+std::to_string(orb.velocity[axis]));
            require(orb.age==age && orb.frame==frame && orb.delay==delay && orb.health==health &&
                    orb.grounded==onGround && orb.alive()!=dead,"orb state: "+line+" health="+std::to_string(orb.health));
            ++motion;
        } else if(line.starts_with("P ")) {
            int points,level,total,needed,loss;
            float progress;
            require(bool(in>>points>>level>>total>>progress>>needed>>loss),line);
            player.grant(points,0,[](float){});
            require(player.level==level && player.total==total && std::abs(player.progress-progress)<1.e-7 &&
                    Experience::toNext(level)==needed && player.lostOnDeath()==loss,line);
            ++levels;
        } else if(line.starts_with("C ")) {
            int step,extra,cooldown;
            bool picked;
            require(bool(in>>step>>extra>>cooldown>>std::boolalpha>>picked),line);
            if(step==0) baseline=player.total;
            if(step==3) {player.tick();player.tick();}
            const bool take=player.canCollect(step==0?1:0);
            if(take) player.collect(3,0,[](float){});
            require(take==picked && player.total==baseline+extra && player.cooldown==cooldown,line);
            ++collections;
        } else if(line.starts_with("D ")) {
            int points,split,tile;
            require(bool(in>>points>>split>>tile) && Experience::split(points)==split && Experience::tileIndex(points)==tile,line);
            ++tiles;
        } else if(line.starts_with("M ")) {
            int id,points;
            require(bool(in>>id>>points),line);
            ores[id].insert(points);
        } else if(line.starts_with("F ")) {
            int id,meta;
            float rate;
            require(bool(in>>id>>meta>>rate),line);
            const std::map<std::pair<int,int>,int> mapping{
                {{1,0},Stone},{{20,0},Glass},{{172,0},HardenedClay},{{263,0},Coal},{{263,1},Charcoal},
                {{264,0},Diamond},{{265,0},Iron},{{266,0},Gold},{{320,0},CookedPork},{{331,0},Redstone},
                {{336,0},Brick},{{351,2},CactusGreen},
                {{351,4},Lapis},{{364,0},Steak},{{366,0},CookedChicken},{{412,0},CookedRabbit},{{424,0},CookedMutton}};
            require(std::abs(smelting::experience(mapping.at({id,meta}))-rate)<1.e-7,line);
            ++outputs;
        } else if(line.starts_with("S ")) {
            int value,age,health,frame,delay;
            require(bool(in>>value>>age>>health>>frame>>delay) && value==17 && age==429 && health==3 && frame==0 && delay==0,line);
            ++saves;
        }
    }
    const std::map<int,int> source{{14,GoldOre},{15,IronOre},{16,CoalOre},{21,LapisOre},{52,Spawner},{56,DiamondOre},{73,RedstoneOre}};
    for(const auto &[id,kind]:source) {
        const auto min=Experience::orePoints(kind,[](int){return 0;});
        const auto max=Experience::orePoints(kind,[](int n){return n-1;});
        const auto &sample=ores[id];
        require(!sample.empty() && *sample.begin()>=min && *sample.rbegin()<=max,"block XP range: "+std::to_string(id));
        if(kind!=Spawner) require(int(sample.size())==max-min+1,"block XP range endpoints: "+std::to_string(id));
    }
    require(motion==155 && levels==13 && tiles==22 && outputs==17 && saves==1 && collections==4,"Missing Java samples.");
    std::cout<<"Matched "<<motion<<" orb states, "<<levels<<" player XP updates, "<<tiles<<" denominations, "
             <<outputs<<" furnace outputs, "<<collections<<" pickup attempts and a save record; sampled seven block drop callbacks.\n";
}
void transactions() {
    Experience::Player player;
    float chime=0;
    player.grant(56,101,[&](float volume){chime=volume;});
    require(player.level==5 && player.total==56 && std::abs(player.progress-1.f/17)<1.e-6 && chime==.125f,
            "level-up chime");
    player.grant(105,201,[&](float){throw std::runtime_error("chime cooldown");});
    require(player.level==10 && player.lostOnDeath()==70,"level progression and death limit");
    require(smelting::takeExperience({Iron,3},[]{return .09;})==3 &&
            smelting::takeExperience({Iron,3},[]{return .11;})==2,"furnace rounds fractions probabilistically");
    Inventory inv;
    FurnaceState furnace;
    inv.openFurnace(furnace);
    furnace.contents[2]={Iron,7};
    inv.click(Inventory::FurnaceOutput,true);
    require(inv.cursor.count==4 && inv.takeSmelted().count==4,"right click");
    inv.click(Inventory::FurnaceOutput,false);
    require(inv.cursor.count==7 && inv.takeSmelted().count==3,"same-stack left click");
    furnace.contents[2]={Iron,7};inv.cursor={};
    inv.items.fill({Cobble,64});inv.items[8]={Iron,63};
    inv.click(Inventory::FurnaceOutput,false,true);
    require(furnace.contents[2].count==6 && inv.takeSmelted().count==1,"partial shift transfer");
    inv.click(Inventory::FurnaceOutput,false,true);
    require(!inv.takeSmelted(),"blocked shift transfer");
    inv.items[0]={};
    inv.number(Inventory::FurnaceOutput,0);
    require(inv.items[0].count==6 && inv.takeSmelted().count==6,"number swap");
    furnace.contents[2]={Iron,6};
    require(inv.toss(Inventory::FurnaceOutput,false).count==1 && inv.takeSmelted().count==1,"Q toss");
    inv.cursor={Iron,2};
    inv.collect(1); // Occupied destination doesn't start a double-click sweep.
    require(!inv.takeSmelted(),"blocked double click");
    inv.items[1]={};inv.collect(1);
    require(!furnace.contents[2] && inv.takeSmelted().count==5 && !inv.takeSmelted(),"double click reports consumed output once");
}
}
int main(int argc,char **) {
    try {if(argc>1) oracle();else transactions();}
    catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
