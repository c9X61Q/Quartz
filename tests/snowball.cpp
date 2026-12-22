#include "animals.hpp"
#include "experience.hpp"
#include "thrown_item.hpp"
#include "dispenser.hpp"
#include <iostream>
#include <ranges>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool ok,const char *message) {if(!ok) throw std::runtime_error(message);}
const auto noTarget=[](Vec,Vec,bool){return false;};
const auto silent=[](auto...){};

void dispenserOracle() {
    int slotsCompared=0,facings=0,launches=0;
    for(std::string line;std::getline(std::cin,line);) {
        if(line.size()<3 || line[1]!=' ') continue;
        std::istringstream row(line.substr(2));
        if(line[0]=='S') {
            int mask,expected;std::uint64_t seed;
            require(bool(row>>mask>>seed>>expected),"invalid dispenser slot record");
            worldgen::detail::JavaRandom random(seed);
            Dispenser::Contents contents{};
            for(int i=0;i<9;++i) if(mask&(1<<i)) contents[i]={Item::Cobble,i+1};
            require(Dispenser::choose(contents,random)==expected,"vanilla dispenser selected a different slot");
            ++slotsCompared;
        } else if(line[0]=='F') {
            double x,y;int toward,expected;
            require(bool(row>>x>>y>>toward>>expected),"invalid dispenser placement record");
            require(Dispenser::facing({5,9,7},{x,y,7.5},toward)==expected,"vanilla dispenser faces a different direction");
            ++facings;
        } else if(line[0]=='P') {
            int facing,id,smoke;std::uint64_t seed;
            Vec pos,vel;
            require(bool(row>>facing>>id>>seed>>smoke>>pos[0]>>pos[1]>>pos[2]>>vel[0]>>vel[1]>>vel[2]) &&
                    facing>=0 && facing<6,"invalid dispenser projectile record");
            const Cell cell{5,9,7},dir=Circuit::faces[facing];
            require(Dispenser::smoke(dir)==smoke,"wrong smoke direction");
            Vec a,b;
            if(id==4) {
                worldgen::detail::JavaRandom random(seed);
                std::tie(a,b)=Dispenser::ordinary(cell,dir,random);
            } else if(id==262) {
                const auto shot=Dispenser::arrow(cell,dir,seed);
                require(shot.pickup==1 && !shot.shooter,"dispenser arrow was treated as shot by a player");
                a=shot.pos;b=shot.velocity;
            } else {
                int item=Item::dungeonItem(id);
                require(ThrownItem::supported(item),"unknown dispenser projectile");
                auto shot=Dispenser::thrown(cell,dir,item,seed);
                auto restored=ThrownItem::Flight::restore(shot.save(),item);
                require(restored && !restored->hasThrower,"dispenser projectile gained a thrower on reload");
                a=shot.pos;b=shot.velocity;
            }
            for(int j=0;j<3;++j)
                require(std::abs(a[j]-pos[j])<1.e-8 && std::abs(b[j]-vel[j])<1.e-8,
                        ("original dispenser launch differs: "+line).c_str());
            ++launches;
        }
    }
    require(slotsCompared==78 && facings==60 && launches==30,"incomplete dispenser oracle");
    std::cout<<"Matched "<<slotsCompared<<" slot samples, "<<facings<<" placements and "<<launches<<" launches.\n";
}

void oracle(int item) {
    std::string line;
    auto world=std::make_unique<World>();
    ThrownItem::Flight shot;
    int count=0,last=-1;
    double eyes=NAN;
    while(std::getline(std::cin,line)) {
        if(line.starts_with("E ")) {eyes=std::stod(line.substr(2));continue;}
        if(!line.starts_with("S ")) continue;
        std::istringstream in(line.substr(2));
        int scenario,tick,poof,bubble,splash;
        Vec pos,vel;
        require(bool(in>>scenario>>tick>>pos[0]>>pos[1]>>pos[2]>>vel[0]>>vel[1]>>vel[2]>>poof>>bubble>>splash),"invalid snowball oracle row");
        int puffs=0,bubbles=0,splashes=0;
        if(scenario!=last) {
            require(tick==0 && scenario==last+1,"incomplete snowball scenario");
            last=scenario;
            world=std::make_unique<World>();
            if(scenario==1 || scenario==4 || scenario==5) {
                for(int x=scenario==5?4:0;x<=12;++x) for(int z=4;z<=6;++z) {
                    const int level=scenario==4?std::min(x,7):0;
                    world->set({x,9,z},Block(level?Item::WaterLevel1+level-1:Item::Water));
                }
            }
            if(scenario==2) world->set({5,9,5},Item::Stone);
            if(scenario==3) world->set({3,9,5},Item::TallGrass);
            shot=scenario==0?ThrownItem::Flight::launch({1.5,eyes,5.5},-73.4f,-13.f,83,item):
                ThrownItem::Flight({1.5,9.25,5.5},{1.2,.02,0},item,0);
        } else {
            shot.tick(*world,false,noTarget,[&](Vec at){puffs+=8;require(at==shot.previous,"wrong impact feedback position");},
                [&](Vec,Vec){bubbles+=4;},[&](Vec,Vec){bubbles+=6;splashes+=6;});
        }
        for(int i=0;i<3;++i) if(std::abs(shot.pos[i]-pos[i])>2e-7 || std::abs(shot.velocity[i]-vel[i])>2e-7)
            throw std::runtime_error("snowball trajectory differs: "+line+" got axis "+std::to_string(i)+": "+
                                     std::to_string(shot.pos[i])+", "+std::to_string(shot.velocity[i]));
        require(puffs==poof && bubbles==bubble && splashes==splash,("snowball particle events differ: "+line).c_str());
        ++count;
    }
    require(count==72 && last==5 && std::isfinite(eyes),"incomplete vanilla snowball oracle");
    std::cout<<"Compared "<<count<<' '<<Item::get(item).model<<" states and effect requests with the original 1.8.9 JAR\n";
}

void bottleOracle() {
    std::string line;
    int launches=0,impacts=0;
    std::array<int,12> frequency{};
    const Vec start{-1.125,9.25,-5.01},speed{.4,0,0};
    World empty,wall;
    wall.set({-1,9,-6},Item::Stone);
    while(std::getline(std::cin,line)) {
        if(line.starts_with("L ")) {
            float yaw,pitch;double eyes;
            std::uint64_t seed;
            Vec pos,velocity;
            std::istringstream row(line.substr(2));
            require(bool(row>>yaw>>pitch>>seed>>eyes>>pos[0]>>pos[1]>>pos[2]>>velocity[0]>>velocity[1]>>velocity[2]),
                    "invalid bottle launch record");
            auto shot=ThrownItem::Flight::launch({-2.5,eyes,5.5},yaw,pitch,seed,Item::ExperienceBottle);
            auto restored=ThrownItem::Flight::restore(shot.save(),Item::ExperienceBottle);
            require(restored && restored->pos==shot.pos && restored->velocity==shot.velocity &&
                    restored->item==Item::ExperienceBottle,"bottle save round trip differs");
            for(int i=0;i<3;++i)
                require(std::abs(shot.pos[i]-pos[i])<2e-7 && std::abs(shot.velocity[i]-velocity[i])<2e-7,
                        "Java bottle launch differs");
            ++launches;continue;
        }
        if(!line.starts_with("H ")) continue;
        std::istringstream row(line.substr(2));
        std::uint64_t seed;
        int client,removed,event,meta;
        Cell cell;
        require(bool(row>>client>>seed>>removed>>event>>meta>>cell[0]>>cell[1]>>cell[2]),"invalid bottle impact record");
        std::vector<int> expected,actual;
        for(int value;row>>value;) expected.push_back(value);
        auto shot=ThrownItem::Flight(start,speed,Item::ExperienceBottle);
        // Alternate a block collision and a collidable entity.
        const bool entity=(impacts%2)!=0;
        int smashes=0,called=0;
        auto target=[&](Vec,Vec,bool){++called;return entity;};
        const auto impact=[&](Vec p) {
            worldgen::detail::JavaRandom random(seed);
            ThrownItem::bottleImpact(p,random,[&](Cell at,int data) {
                require(at==cell && data==meta && event==2002,"wrong bottle world event");
                ++smashes;
            },[&](Vec at,int total) {
                require(at==start && smashes==1,"orbs did not spawn at the pre-move position after the world effect");
                require(total>=3 && total<=11,"bottle XP is out of range");
                ++frequency[total];
                while(total>0) {int value=Experience::split(total);actual.push_back(value);total-=value;}
            });
        };
        shot.tick(entity?empty:wall,!client,target,impact,silent,silent);
        require(smashes==(event==2002) && shot.gone==bool(removed) && actual==expected && called==!client,
                "bottle impact differs from Java");
        ++impacts;
    }
    require(launches==28 && impacts==1024 && std::ranges::all_of(frequency|std::views::drop(3),[](int n){return n>0;}),
            "incomplete bottle oracle");
    require(Item::dungeonItem(384)==Item::ExperienceBottle && Item::limit(Item::ExperienceBottle)==64 &&
            ThrownItem::fromObject(75)==Item::ExperienceBottle,"wrong bottle registration");
    std::cout<<"Compared "<<launches<<" launches and "<<impacts<<" impacts against the original 1.8.9 JAR\n";
}

void eggOracle() {
    std::string line;
    int seen=0;
    std::array<int,5> outcomes{};
    while(std::getline(std::cin,line)) {
        if(!line.starts_with("H ")) continue;
        std::istringstream in(line.substr(2));
        int client,count,removed;
        std::uint64_t seed;
        require(bool(in>>client>>seed>>count>>removed),"invalid egg impact record");
        ThrownItem::Flight shot({1.5,9.25,5.5},{.25,0,0},Item::Egg,seed);
        auto restored=ThrownItem::Flight::restore(shot.save(),Item::Egg);
        require(restored.has_value(),"egg flight lost on save");
        const int hatched=client?0:restored->hatch();
        require(count==hatched && !removed==bool(client),"egg hatch or disposal mismatch");
        if(!client) ++outcomes[hatched];
        for(int i=0;i<8;++i) {
            const auto speed=restored->shellVelocity();
            for(double axis:speed) {
                double expected;
                require(bool(in>>expected) && std::abs(axis-expected)<1e-14,"egg shell motion differs");
            }
        }
        ++seen;
    }
    require(seen==1280 && outcomes[0]>0 && outcomes[1]>0 && outcomes[4]>0,"egg oracle didn't cover all hatch outcomes");
    std::cout<<"Compared "<<seen<<" egg impacts (server 0/1/4 chicks: "<<outcomes[0]<<"/"<<outcomes[1]<<"/"
             <<outcomes[4]<<") and "<<seen*8<<" shell velocities with Java 1.8.9\n";
}

void chickGrowth() {
    World world;
    Animals::Herd herd;
    herd.hatchChickens({1.5,4,5.5},63,4,91);
    auto saved=herd.save().value("entities").toArray();
    require(saved.size()==4,"hatch did not insert four chicks at one impact point");
    auto chick=saved[0].toArray();
    auto flags=chick.at(13).toObject();
    require(flags["growingAge"].toInt()==-24000,"newborn age differs");
    flags["growingAge"]=-2;flags["eggLayTime"]=1;
    chick[13]=flags;
    auto mob=Animals::Mob::restore(chick);
    require(mob && mob->juvenile() && mob->bounds().hi[1]-mob->bounds().lo[1]<.36,"chick hitbox differs on load");
    int laid=0;
    Animals::Combat combat;
    combat.eggLaid=[&](Vec,float pitch){require(pitch>=.8f && pitch<=1.2f,"lay sound pitch");++laid;};
    const auto tick=[&] {mob->tick(world,{20,4,20},false,silent,combat,[](Animals::Melee){});};
    tick();
    require(laid==0 && mob->juvenile(),"a chick laid an egg");
    mob=Animals::Mob::restore(mob->save());
    require(mob.has_value(),"chick did not reload");
    tick();
    require(laid==1 && !mob->juvenile() && mob->bounds().hi[1]-mob->bounds().lo[1]>.69,"chicken did not mature and lay");
    auto fresh=mob->save().at(13).toObject()["eggLayTime"].toInt();
    require(fresh>=6000 && fresh<=11999,"egg timer did not reset");
    require(Item::limit(Item::Egg)==16,"egg stack limit differs");
}
void collisions() {
    World world;
    const Vec start{1.5,5.4,.5};
    const Vec speed{4,0,0};
    int bursts=0;
    auto poof=[&](Vec at){++bursts;require(at==start,"projectile poof was not emitted from flight position");};
    Animals::Mob pig(Animals::Pig,{5,5,.5},0,17);
    auto entity=[&](Vec a,Vec b,bool exclude) {
        require(exclude,"thrower not excluded on the first tick");
        if(!Arrow::entityIntercept(pig.bounds(),a,b)) return false;
        return pig.attack(0,{0,4,0},false);
    };
    const auto hp=pig.save().at(11);
    auto hit=ThrownItem::Flight(start,speed);
    hit.tick(world,true,entity,poof,silent,silent);
    require(pig.save().at(11)==hp && pig.hurt() && pig.velocity()[0]>0 && hit.gone && bursts==1,
            "zero-damage mob feedback or projectile disposal differs");
    hit.tick(world,true,entity,poof,silent,silent);
    require(bursts==1,"spent projectile burst again");
    world.set({3,5,0},Item::Stone);
    auto wall=ThrownItem::Flight(start,speed);
    wall.tick(world,true,entity,poof,silent,silent);
    require(wall.gone && bursts==2,"terrain did not clip entity hit or stop projectile");
    ThrownItem::Flight returned({2.5,200,5.5},{0,0,0});
    for(int t=1;t<=5;++t) returned.tick(world,true,[&](Vec,Vec,bool omit){
        require(omit==(t<5),"thrower grace period differs");return !omit;
    },silent,silent,silent);
    require(returned.gone,"returned snowball could not collide with the thrower");
    auto saved=ThrownItem::Flight::restore(ThrownItem::Flight(start,speed).save());
    require(saved && saved->pos==start && saved->velocity==speed && !saved->gone,"snowball save round-trip differs");
}

void streaming() {
    World world;
    world.configure(91,worldgen::Preset::Normal,0,false);
    world.warm({0,0});
    ThrownItem::Flight shot({15.5,200.5,5.5},{1,0,0});
    shot.tick(world,true,noTarget,silent,silent,silent);
    require(!world.cached({1,0}) && shot.pos[0]==15.5 && shot.airTicks==0,"snowball synchronously generated unloaded terrain");
    world.warm({1,0});
    world.set({16,200,5},Item::Stone);
    shot.tick(world,true,noTarget,silent,silent,silent);
    require(shot.gone,"snowball failed to resume toward loaded terrain");
}
}

int main(int argc,char **argv) {
    try {
        if(argc<=1) {collisions();streaming();chickGrowth();}
        else if(std::string_view(argv[1])=="--egg-impact") eggOracle();
        else if(std::string_view(argv[1])=="--bottle-impact") bottleOracle();
        else if(std::string_view(argv[1])=="--dispenser") dispenserOracle();
        else {
            const auto option=std::string_view(argv[1]);
            oracle(option=="--egg-flight"?Item::Egg:option=="--bottle-flight"?Item::ExperienceBottle:Item::Snowball);
        }
    }
    catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
