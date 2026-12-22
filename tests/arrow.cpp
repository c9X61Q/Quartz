#include "animals.hpp"
#include "arrow_attachment.hpp"
#include "player_arrows.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {
void require(bool ok,const char *message) {if(!ok) throw std::runtime_error(message);}
const auto empty=[](Vec,Vec,std::optional<std::uint64_t>){return std::optional<int>{};};
const auto noHit=[](int,int){return false;};
const auto silent=[](Vec,float){};

void checkOracle() {
    std::string line;
    World world;
    Arrow::Flight flight;
    int count=0,last=-1;
    while(std::getline(std::cin,line)) {
        if(!line.starts_with("A ")) continue;
        std::istringstream in(line.substr(2));
        int scenario,tick,ground,life,shake;
        Vec p,v;
        require(bool(in>>scenario>>tick>>p[0]>>p[1]>>p[2]>>v[0]>>v[1]>>v[2]>>ground>>life>>shake),"invalid oracle row");
        if(scenario!=last) {
            require(tick==0 && scenario==last+1,"missing first oracle tick");
            last=scenario;
            if(scenario==1) for(int x=1;x<=12;++x) world.set({x,9,5},Item::Water);
            if(scenario==2) {
                for(int x=1;x<=12;++x) world.set({x,9,5},Item::Air);
                world.set({3,9,5},Item::TallGrass);
                world.set({5,9,5},Item::Stone);
            }
            Vec initial{1.2,.02,0};
            worldgen::detail::JavaRandom random{83};
            if(scenario==0) {
                const Vec direction{8.,1.2,-1.};
                const auto m=Arrow::length(direction);
                for(int i=0;i<3;++i) {
                    double noise=random.gaussian();
                    const int sign=random.boolean()?-1:1;
                    initial[i]=(direction[i]/m+noise*sign*.0075f*6.f)*1.6f;
                }
            }
            flight=Arrow::Flight({1.5,9.25,5.5},initial,83);
        } else {
            if(scenario==2 && tick==10) world.set({5,9,5},Item::Air);
            flight.tick(world,empty,noHit,silent);
        }
        for(int i=0;i<3;++i) if(std::abs(flight.pos[i]-p[i])>2e-7 || std::abs(flight.velocity[i]-v[i])>2e-7)
            throw std::runtime_error("trajectory differs: " + line);
        require(flight.embedded==bool(ground) && flight.groundTicks==life && flight.shake==shake,
                ("ground state differs: "+line).c_str());
        ++count;
    }
    require(count==48,"incomplete vanilla arrow oracle");
    std::cout<<"Compared "<<count<<" ticks and spawn states against wq in the Java 1.8.9 JAR\n";
}

void checkAttachmentOracle() {
    std::string line;
    worldgen::detail::JavaRandom random{0};
    Arrow::Attachments arrows;
    int placements=0,ticks=0,reloads=0;
    while(std::getline(std::cin,line)) {
        std::istringstream in(line);
        char tag;
        in>>tag;
        if(line.starts_with("P ")) {
            int slim,id,step,part;
            float x,y,z,yaw,pitch;
            require(bool(in>>slim>>id>>step>>part>>x>>y>>z>>yaw>>pitch),"invalid placement row");
            if(step==0) random=worldgen::detail::JavaRandom(std::uint64_t(std::int64_t(id)));
            const auto placement=PlayerArrows::sample(random,slim!=0);
            require(placement.index==part && (placement.point-QVector3D(x,y,z)).length()<1e-6f &&
                    std::abs(placement.yaw-yaw)<3e-5f && std::abs(placement.pitch-pitch)<3e-5f,
                    ("attachment sampling differs: "+line).c_str());
            ++placements;
        } else if(line.starts_with("D ")) {
            int initial,step,hit,count,timer;
            require(bool(in>>initial>>step>>hit>>count>>timer),"invalid decay row");
            if(step==0) arrows={Arrow::attachmentCount(initial),0};
            if(hit) arrows.hit();
            arrows.tick();
            require(arrows.count==count && arrows.timer==timer,("attachment decay differs: "+line).c_str());
            ++ticks;
        } else if(line.starts_with("S ")) {
            int count,timer;
            require(bool(in>>count>>timer) && !count && !timer,"vanilla restored temporary arrows from NBT");
            ++reloads;
        }
    }
    require(placements==768 && ticks==11250 && reloads==9,"incomplete attachment oracle");
    std::cout<<"Matched "<<placements<<" vanilla placements and "<<ticks<<" decay states; "
             <<reloads<<" NBT reloads cleared both fields.\n";
}

void checkBowOracle() {
    std::string line;
    int count=0,shots=0;
    while(std::getline(std::cin,line)) {
        if(!line.starts_with("B ")) continue;
        std::istringstream in(line.substr(2));
        int scenario,ticks,drawing,launched,remaining,bowCount,wear;
        require(bool(in>>scenario>>ticks>>drawing>>launched>>remaining>>bowCount>>wear),"invalid bow oracle row");
        const bool creative=scenario==3;
        ItemStack bow{Item::Bow,1,scenario==5?384:0};
        if(scenario==2 || scenario==4) bow.enchantments[0]={51,1};
        if(scenario==4) {
            bow.enchantments[1]={48,3};bow.enchantments[2]={49,2};bow.enchantments[3]={50,1};
        }
        std::array<ItemStack,36> inventory{};
        if(scenario==0 || scenario>=4) inventory[9]={Item::Arrow,2};
        const bool canDraw=Bow::canDraw(creative,inventory);
        const auto charge=Bow::charge(float(ticks));
        const bool fired=canDraw && Bow::releases(charge);
        require(canDraw==bool(drawing) && fired==bool(launched),"draw threshold or ammo prerequisite differs");
        const bool unlimited=Bow::unlimited(creative,bow);
        require(remaining==inventory[9].count-int(fired && !unlimited),"arrow count differs");
        require(bowCount==int(!(fired && scenario==5)),"broken bow threshold differs");
        if(bowCount) require(wear==bow.damage+int(fired && !creative),"bow wear differs");
        if(fired) {
            ++shots;
            int pickup,critical,punch,fire;
            double damage;
            Vec p,v;
            require(bool(in>>pickup>>critical>>punch>>fire>>damage>>p[0]>>p[1]>>p[2]>>v[0]>>v[1]>>v[2]),"missing oracle projectile");
            const auto shot=Arrow::Flight::player({-11.5,71+double(1.62f),8.25},-67.5f+scenario*33,7.25f-scenario*7,
                                                charge,bow,creative,1729);
            require(shot.pickup==pickup && shot.critical==bool(critical) && shot.fire==fire &&
                    shot.punch==punch && shot.damage==damage,"projectile flags or damage differ");
            for(int i=0;i<3;++i)
                require(std::abs(shot.pos[i]-p[i])<2e-7 && std::abs(shot.velocity[i]-v[i])<2e-7,
                        ("bow launch position or velocity differs: "+line).c_str());
        }
        ++count;
    }
    require(count==150 && shots==88,"incomplete vanilla bow oracle");
    std::cout<<"Compared "<<count<<" real yt draw/release cases and "<<shots<<" wq launch states\n";
}

void pickup() {
    Arrow::Flight shot;
    shot.pos={.5,4.5,1.1};
    shot.embedded=true;
    const auto player=Box::player({.5,4,.5});
    require(!shot.collectible(player,true),"skeleton arrow can be picked up");
    shot.pickup=1;shot.shake=1;
    require(!shot.collectible(player,false),"arrow picked up before shake ended");
    shot.shake=0;
    require(shot.collectible(player,false),"ordinary embedded arrow is not collectible");
    shot.fire=2000;shot.punch=2;
    auto loaded=Arrow::Flight::restore(shot.save());
    require(loaded && loaded->save()==shot.save(),"player arrow broke save round-trip");
    shot.pickup=2;
    require(!shot.collectible(player,false) && shot.collectible(player,true),"creative pickup restriction differs");
}

void collisions() {
    World world;
    const Vec start{1.5,5.4,.5},velocity{4,0,0};
    const Box target{{4.6,4,0},{5.4,6,1}};
    const auto find=[&](Vec a,Vec b,std::optional<std::uint64_t> ignore) {
        return Arrow::entityIntercept(target,a,b) && (!ignore || *ignore!=17)?std::optional(17):std::nullopt;
    };
    auto hit=Arrow::Flight(start,velocity,12);
    hit.damage=1.4;
    int damage=0;
    hit.tick(world,find,[&](int id,int amount){require(id==17,"wrong target");damage=amount;return true;},silent);
    require(hit.gone && damage==6,"entity hit damage or removal differs");
    auto bounce=Arrow::Flight(start,velocity,12);
    bounce.tick(world,find,noHit,silent);
    require(!bounce.gone && bounce.airTicks==0 && bounce.velocity[0]<0,"rejected damage did not bounce");
    auto own=Arrow::Flight(start,velocity,12);
    own.shooter=17;
    own.tick(world,find,[](int,int){throw std::runtime_error("arrow hit shooter during grace period");return false;},silent);
    require(!own.gone && own.airTicks==1,"arrow did not survive shooter exclusion");
    world.set({3,5,0},Item::Stone);
    auto blocked=Arrow::Flight(start,velocity,12);
    blocked.tick(world,find,[](int,int){throw std::runtime_error("arrow hit target through wall");return false;},silent);
    require(blocked.embedded && !blocked.gone && blocked.shake==7,"wall did not embed arrow");
    auto loaded=Arrow::Flight::restore(blocked.save());
    require(loaded && loaded->save()==blocked.save(),"embedded arrow failed save round-trip");
    world.set({3,5,0},Item::Dirt);
    loaded->tick(world,empty,noHit,silent);
    require(!loaded->embedded && loaded->groundTicks==0 && loaded->airTicks==0,"changed block did not free arrow");
    blocked.groundTicks=1199;
    world.set({3,5,0},Item::Stone);
    blocked.tick(world,empty,noHit,silent);
    require(blocked.gone,"embedded arrow survived its vanilla lifetime");
}

void streamingBoundary() {
    World world;
    world.configure(91,worldgen::Preset::Normal,0,false);
    world.warm({0,0});
    Arrow::Flight arrow({15.5,200.5,5.5},{1,0,0},12);
    arrow.tick(world,empty,noHit,silent);
    require(!world.cached({1,0}) && arrow.pos[0]==15.5 && arrow.airTicks==0,
            "arrow advanced through or synchronously generated an unloaded chunk");
    world.warm({1,0});
    world.set({16,200,5},Item::Stone);
    arrow.tick(world,empty,noHit,silent);
    require(arrow.embedded && arrow.embeddedCell==Cell{16,200,5},"arrow did not resume into the loaded wall");
}

void skeleton() {
    using namespace Animals;
    World world;
    EntityLight light(world);
    std::vector<Arrow::Flight> shots;
    int budget=5000;
    Combat combat{&light,18000,2,true,&budget,&shots};
    Mob skeleton(Skeleton,{8.5,4,8.5},0,77);
    std::vector<std::string> cues;
    auto sound=[&](const char *s,float){cues.emplace_back(s);};
    auto melee=[](Melee){throw std::runtime_error("skeleton used zombie melee");};
    for(int i=0;i<110;++i) skeleton.tick(world,{8.5,4,16.5},true,sound,combat,melee);
    require(shots.size()>=2 && shots.front().shooter==77 && shots.front().velocity[2]>1.4,"skeleton did not aim/fire");
    require(std::ranges::count(cues,std::string("random.bow"))==std::ssize(shots),"missing bow sounds");
    const auto save=skeleton.save();
    auto loaded=Mob::restore(save);
    require(loaded && loaded->save()==save,"skeleton did not survive save round-trip");
    // A solid wall in this one block wide lane is too tall to path over.
    for(int x=-4;x<=20;++x) for(int y=4;y<10;++y) world.set({x,y,12},Item::Stone);
    shots.clear();
    Mob blockedArcher(Skeleton,{8.5,4,8.5},0,77);
    for(int i=0;i<65;++i) blockedArcher.tick(world,{8.5,4,16.5},true,sound,combat,melee);
    require(shots.empty(),"skeleton fired through a wall");
}
}

int main(int argc,char **argv) {
    try {
        if(argc>1 && std::string_view(argv[1])=="--attachments") checkAttachmentOracle();
        else if(argc>1 && std::string_view(argv[1])=="--bow") checkBowOracle();
        else if(argc>1) checkOracle();else {collisions();pickup();streamingBoundary();skeleton();}
    }
    catch(const std::exception &ex) {std::cerr<<ex.what()<<'\n';return 1;}
}
