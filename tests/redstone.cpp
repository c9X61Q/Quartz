#include "motion.hpp"
#include <cstdlib>
#include <iostream>

struct Fixture {
    World world;
    std::optional<Cell> player;
    std::vector<int> drops;
    std::vector<bool> clicks;
    std::vector<Tripwire::Sound> tripwireSounds;
    std::optional<Box> trigger;
    int primed=0,dispensed=0,burned=0;
    void settle() {
        world.tripwires.flush(world,[&](Cell,int item){drops.push_back(item);},
                             [&](Cell,Tripwire::Sound event){tripwireSounds.push_back(event);});
        world.circuits.settle(world,[&](Cell,int item){drops.push_back(item);},
                              [&](Cell c){++primed;world.editBlock(c,Item::Air);});
    }
    void edit(Cell c,int id) {world.editBlock(c,id);settle();}
    void tick() {
        world.circuits.tickPlates(world,player?std::set{*player}:std::set<Cell>{},[&](Cell,bool on){clicks.push_back(on);});
        std::set<Cell> occupied;
        if(trigger) {
            const auto cell=[](Vec v){return Cell{int(std::floor(v[0])),int(std::floor(v[1])),int(std::floor(v[2]))};};
            const auto lo=cell(trigger->lo),hi=cell(trigger->hi);
            for(int x=lo[0];x<=hi[0];++x) for(int y=lo[1];y<=hi[1];++y) for(int z=lo[2];z<=hi[2];++z) {
                const Cell c{x,y,z};
                const auto b=world.get(c);
                if(Item::tripwire(b) && trigger->overlap(Box::block(c,b))) occupied.insert(c);
            }
        }
        world.tripwires.tick(world,occupied,[&](Cell,int item){drops.push_back(item);},
                             [&](Cell,Tripwire::Sound event){tripwireSounds.push_back(event);});
        settle();
        world.circuits.tickComponents(world,[&](Cell){++dispensed;},[&](Cell){++burned;},[&]{settle();});
    }
    void cut(Cell p) {
        const int b=world.get(p);
        if(Item::tripwire(b)) world.setCircuitState(p,Item::Tripwire0+(Item::tripwireMeta(b)|Tripwire::disarmed));
        edit(p,Item::Air);
    }
    int power(Cell p) {return Circuit::powerAt([&](Cell c){return world.get(c);},p);}
};

int main(int argc,char **argv) {
    Fixture f;
    if(argc>1 && std::string_view(argv[1])=="--components") {
        char op;
        while(std::cin>>op) {
            if(op=='T') {
                int count;std::cin>>count;
                while(count-->0) f.tick();
                continue;
            }
            if(op=='N') {std::cout<<"N "<<f.burned<<'\n';continue;}
            Cell p;std::cin>>p[0]>>p[1]>>p[2];
            const auto get=[&](Cell c){return f.world.get(c);};
            const int b=get(p);
            if(op=='S' || op=='R') {
                unsigned id,meta;std::cin>>id>>meta;
                f.world.editBlock(p,remoteBlock((id<<4)|meta));
                if(op=='R') f.world.circuits.placedRepeater(get,p);
                f.settle();
            } else if(op=='L') f.edit(p,Item::Lever0+(Item::leverMeta(b)^8));
            else if(op=='P') std::cout<<"P "<<f.power(p)<<'\n';
            else if(op=='B') {
                const int meta=Item::lever(b)?Item::leverMeta(b):Item::repeater(b)?Item::repeaterMeta(b):
                    Item::redstoneTorch(b)?Item::torchMeta(b):Item::wirePower(b);
                std::cout<<"B "<<VanillaLight::blockId(b)<<' '<<meta<<'\n';
            } else if(op=='K') std::cout<<"K "<<Circuit::repeaterLocked(get,p,b)<<'\n';
            else if(op=='E') {
                for(auto d:Circuit::faces)
                    std::cout<<Circuit::emission(get,p,d,false,true)<<':'<<Circuit::emission(get,p,d,true,true)<<' ';
                std::cout<<'\n';
            } else return 1;
        }
        return 0;
    }
    if(argc>1 && std::string_view(argv[1])=="--tripwire") {
        char op;
        while(std::cin>>op) {
            if(op=='T') {
                int count;std::cin>>count;
                while(count-->0) f.tick();
                continue;
            }
            if(op=='N') {std::cout<<"N "<<f.dispensed<<'\n';continue;}
            Cell p;std::cin>>p[0]>>p[1]>>p[2];
            if(op=='S') {
                unsigned id,meta;std::cin>>id>>meta;
                f.edit(p,remoteBlock((id<<4)|meta));
            } else if(op=='C') {
                int kind;double height;
                std::cin>>kind>>height;
                f.trigger.reset();
                if(kind==1 || kind==2) {
                    const double x=p[0]+.5,y=p[1]+height,z=p[2]+.5;
                    const double width=kind==1?.125:.45f;
                    f.trigger=Box{{x-width,y,z-width},{x+width,y+(kind==1?.25:.9f),z+width}};
                }
            } else if(op=='X') f.cut(p);
            else if(op=='P') std::cout<<"P "<<f.power(p)<<'\n';
            else if(op=='B') {
                const int b=f.world.get(p);
                const int meta=Item::tripwire(b)?Item::tripwireMeta(b):
                    Item::tripwireHook(b)?Item::hookMeta(b):Item::dispenser(b)?Item::dispenserMeta(b):0;
                std::cout<<"B "<<VanillaLight::blockId(b)<<' '<<meta<<'\n';
            } else return 1;
        }
        return 0;
    }
    if(argc>1) {
        char op;
        int supportCase=0;
        std::cout<<std::boolalpha;
        while(std::cin>>op) {
            if(op=='D') {std::cout<<"D "<<Circuit::plateDelay<<'\n';continue;}
            Cell p;
            std::cin>>p[0]>>p[1]>>p[2];
            switch(op) {
            case 'S': {
                unsigned id,meta;
                std::cin>>id>>meta;
                f.edit(p,remoteBlock((id<<4)|meta));
                break;
            }
            case 'O': {
                int present;
                std::cin>>present;
                f.player=present?std::optional{p}:std::nullopt;
                f.tick();
                break;
            }
            case 'T':
                for(int i=0;i<Circuit::plateDelay;++i) f.tick();
                break;
            case 'A': {
                int kind;
                std::cin>>kind;
                if(kind==90) {f.player=p;f.tick();f.player.reset();}
                break;
            }
            case 'P': std::cout<<"P "<<f.power(p)<<'\n';break;
            case 'B': {
                const int id=f.world.get(p),meta=Item::redstoneWire(id)?Item::wirePower(id):id==Item::PressedStonePlate?1:0;
                std::cout<<"B "<<VanillaLight::blockId(id)<<' '<<meta<<'\n';
                break;
            }
            case 'F': {
                const int id=f.world.get(p);
                std::cout<<"F "<<++supportCase<<' '<<Circuit::opaque(id)<<' '<<Circuit::supports(id,false)<<' '
                         <<Circuit::supports(id,false)<<' '<<Circuit::supports(id,true)<<'\n';
                break;
            }
            default:return 1;
            }
        }
        return 0;
    }
    const Cell plate{-1,4,0},wire{0,4,0},charge{1,4,0};
    auto require=[](bool ok,const char *what) {
        if(!ok) {std::cerr<<what<<'\n';std::exit(1);}
    };
    f.edit(plate,Item::StonePressurePlate);
    f.edit(wire,Item::RedstoneWire0);
    f.player=plate;f.tick();
    require(f.world.get(wire)==Item::RedstoneWire15 && f.clicks==std::vector<bool>{true},"Plate didn't power wire");
    f.player.reset();
    for(int i=1;i<Circuit::plateDelay;++i) f.tick();
    require(f.world.get(plate)==Item::PressedStonePlate,"Plate released early");
    f.edit(charge,Item::Tnt);
    require(f.primed==1 && f.world.get(charge)==Item::Air,"Placement in an active circuit didn't prime TNT");
    f.tick();
    require(f.world.get(wire)==Item::RedstoneWire0 && f.clicks==std::vector<bool>{true,false},"Plate didn't release on time");
    f.edit({-1,3,0},Item::Air);
    f.edit({0,3,0},Item::Air);
    require(f.world.get(plate)==Item::Air && f.world.get(wire)==Item::Air &&
            f.drops==std::vector<int>{Item::StonePressurePlate,Item::Redstone},"Support loss didn't drop the inventory items");

    Fixture wet;
    wet.edit(wire,Item::RedstoneWire0);
    wet.edit({0,5,0},Item::Water);
    for(int i=0;i<6;++i) wet.world.tickLiquids([&](Cell,int b){wet.drops.push_back(Item::asItem(b));});
    wet.settle();
    require(Item::water(wet.world.get(wire)) && wet.drops==std::vector<int>{Item::Redstone},"Water didn't wash dust away once");
    require(remoteBlock(70<<4|1)==Item::PressedStonePlate && remoteBlock(55<<4|13)==Item::RedstoneWire0+13,
            "Remote metadata was lost");
    require(!Item::hasSolidCollision(Item::PressedStonePlate) && !Item::hasSolidCollision(Item::RedstoneWire15),
            "Plate or wire obstructs movement");

    Fixture d;
    const Cell emitter{0,4,0};
    d.edit(emitter,Item::dispenserState(5));
    d.edit(plate,Item::StonePressurePlate);
    d.player=plate;d.tick();
    require(d.world.get(emitter)==Item::dispenserState(13),"Dispenser did not latch the power edge");
    d.tick();
    int delay=-1;
    d.world.circuits.savedDispensers([&](Cell p,int left){if(p==emitter) delay=left;});
    require(delay==3,"Incorrect persisted dispenser delay");
    d.player.reset();
    d.edit(plate,Item::Air);
    require(d.world.get(emitter)==Item::dispenserState(5),"Dispenser did not release its latch");
    d.edit(plate,Item::PressedStonePlate);
    for(int i=0;i<2;++i) d.tick();
    require(!d.dispensed,"Dispenser fired early");
    d.tick();
    require(d.dispensed==1,"Original discharge did not survive a short pulse and re-power");
    for(int i=0;i<6;++i) d.tick();
    require(d.dispensed==1,"Dispenser repeated under continuous power");

    Fixture resumed;
    resumed.edit(emitter,Item::dispenserState(5));
    resumed.world.circuits.resumeDispenser(emitter,delay);
    for(int i=0;i<delay;++i) resumed.tick();
    require(resumed.dispensed==1,"Unpowered pending discharge was lost after reload");
    resumed.world.circuits.resumeDispenser(emitter,2);
    resumed.edit(emitter,Item::Stone);
    for(int i=0;i<3;++i) resumed.tick();
    require(resumed.dispensed==1,"Removed dispenser fired");

    Fixture above;
    const Cell highPlate{0,6,0};
    above.edit(emitter,Item::dispenserState(2));
    above.edit({0,5,0},Item::Stone);
    above.edit(highPlate,Item::StonePressurePlate);
    above.player=highPlate;above.tick();
    require(above.world.get(emitter)==Item::dispenserState(10),"Power above the dispenser did not latch it");
    for(int i=0;i<4;++i) above.tick();
    require(above.dispensed==1,"Power above the dispenser did not issue a discharge");

    Fixture crossing;
    auto &terrain=crossing.world;
    terrain.configure(91,worldgen::Preset::Normal,0,false);
    const Cell first{14,250,7},second{17,250,7},segment{15,250,7};
    terrain.warm({0,0});terrain.warm({1,0});
    crossing.edit({13,250,7},Item::Stone);
    crossing.edit({18,250,7},Item::Stone);
    crossing.edit(first,Item::Hook0+3);
    crossing.edit(second,Item::Hook0+1);
    crossing.edit(segment,Item::Tripwire0);
    crossing.edit({16,250,7},Item::Tripwire0);
    for(int i=0;i<Tripwire::delay;++i) crossing.tick();
    require(terrain.get(first)==Item::Hook0+7 && terrain.get(second)==Item::Hook0+5,"Cross-chunk line did not attach");
    terrain.retainChunks(0,0,0);
    crossing.edit(segment,Item::Air);
    crossing.tick();
    require(!terrain.cached({1,0}),"Tripwire synchronously generated a missing neighbor");
    Fixture restored;
    restored.world.configure(91,worldgen::Preset::Normal,0,false);
    terrain.edits([&](Cell p,Block b){restored.world.set(p,b);});
    terrain.tripwires.saveChanges([&](Cell p,int old,int next){restored.world.tripwires.resumeChange(p,old,next);});
    terrain.tripwires.saveSupports([&](Cell p){restored.world.tripwires.resumeSupport(p);});
    restored.settle();
    require(restored.world.get(first)==Item::Hook0+15 && restored.world.get(second)==Item::Hook0+13,
            "Deferred tamper pulse did not survive save/reload");
    for(int i=0;i<Tripwire::delay;++i) restored.tick();
    require(restored.world.get(first)==Item::Hook0+3 && restored.world.get(second)==Item::Hook0+1,
            "Pulse after deferred removal failed to clear both hooks");

    // Pause an eight-tick short pulse mid-queue, as with a save between clicks.
    Fixture source;
    const Cell diode{0,5,5},lever{1,5,5};
    source.edit({0,4,5},Item::Stone);
    source.edit({1,4,5},Item::Stone);
    source.edit(diode,Item::repeaterState(15));
    source.edit(lever,Item::Lever0+13);
    source.tick();
    source.edit(lever,Item::Lever0+5);
    Fixture reload;
    source.world.edits([&](Cell p,Block b){reload.world.set(p,b);});
    source.world.circuits.savedComponents([&](Cell p,int family,int left,int prio) {
        reload.world.circuits.resumeComponent(p,family,left,prio);
    });
    for(int i=1;i<=16;++i) {
        reload.tick();
        require(Item::poweredRepeater(reload.world.get(diode))==(i>=7 && i<15),
                "Saved repeater pulse lost or shifted its deadline");
    }
}
