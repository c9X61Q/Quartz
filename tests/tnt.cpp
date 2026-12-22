#include "tnt.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool ok,const std::string &what) {if(!ok) throw std::runtime_error(what);}
void oracle() {
    std::string line;
    auto world=std::make_unique<World>();
    Tnt::Primed charge;
    std::set<Cell> affected;
    int trajectoryRows=0,scenarios=0,cells=0;
    while(std::getline(std::cin,line)) {
        if(line.starts_with("T ")) {
            int scenario,tick,fuse;
            Vec pos,speed;
            bool dead;
            double smoke,actualSmoke=-1;
            std::istringstream in(line.substr(2));
            require(bool(in>>scenario>>tick>>pos[0]>>pos[1]>>pos[2]>>speed[0]>>speed[1]>>speed[2]>>fuse>>std::boolalpha>>dead>>smoke),
                    "bad vanilla TNT row");
            if(!tick) {
                world=std::make_unique<World>();
                for(int x=0;x<=12;++x) for(int z=3;z<=7;++z) {
                    world->set({x,8,z},Item::Stone);
                    if(scenario==2) world->set({x,9,z},Item::fromLiquidLevel(false,std::min(x,7)));
                }
                if(scenario==1) {world->set({4,9,5},Item::Stone);world->set({4,10,5},Item::Stone);}
                charge={pos,pos,speed,fuse};
            } else {
                charge.tick(*world,[&](Vec at){actualSmoke=at[1];});
            }
            for(int i=0;i<3;++i)
                require(std::abs(pos[i]-charge.pos[i])<1.e-7 && std::abs(speed[i]-charge.velocity[i])<1.e-7,
                        "TNT trajectory differs: "+line);
            require(charge.gone==dead && charge.fuse==fuse && std::abs(actualSmoke-smoke)<1.e-7,
                    "TNT fuse/smoke differs: "+line);
            ++trajectoryRows;
        } else if(line.starts_with("B ")) {
            int scenario,count;
            float density;
            std::istringstream in(line.substr(2));
            require(affected.empty() && bool(in>>scenario>>count>>density),"bad vanilla blast row");
            world=std::make_unique<World>();
            for(int x=-10;x<=10;++x) for(int z=-10;z<=10;++z)
                world->set({x,89,z},scenario==2?Item::Obsidian:Item::Stone);
            if(scenario==1) world->set({-1,90,-2},Item::Water);
            if(scenario==2) for(int z=-3;z<=0;++z) world->set({0,90,z},Item::SandstoneSlab);
            worldgen::detail::JavaRandom random(242);
            const Vec center{-.5,90.07,-1.5};
            affected=Tnt::affected(*world,center,4,random);
            require(int(affected.size())==count,"TNT blast affected block count differs: "+line+
                    " versus "+std::to_string(affected.size()));
            require(std::abs(Tnt::exposure(*world,center,{{1.7,90,-1.8},{2.3,91.8,-1.2}})-density)<1.e-6,
                    "TNT blast exposure differs: "+line);
            ++scenarios;
        } else if(line.starts_with("C ")) {
            Cell cell;
            std::istringstream in(line.substr(2));
            require(bool(in>>cell[0]>>cell[1]>>cell[2]) && affected.erase(cell)==1,"TNT blast reached the wrong set of cells: "+line);
            ++cells;
        }
    }
    require(trajectoryRows==110 && scenarios==3 && affected.empty() && cells>0,"incomplete TNT oracle");
    std::cout<<"Matched "<<trajectoryRows<<" TNT states and smoke requests, "<<cells
             <<" blast cells and "<<scenarios<<" exposure samples against the unmodified 1.8.9 JAR.\n";
}
}
int main() {
    try {oracle();}
    catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
