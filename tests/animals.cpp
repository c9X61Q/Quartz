#include "animal_model.hpp"
#include "spawners.hpp"
#include <QJsonDocument>
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>

void require(bool pass,const char *message) {if(!pass) throw std::runtime_error(message);}

void registryParity() {
    std::string line;
    int biomes=0,monsters=0,blocks=0;
    while(std::getline(std::cin,line)) {
        if(line.empty()) continue;
        std::istringstream row(line);
        if(line[0]=='B') {
            int id,opacity,emission,normal;
            char tag;
            require(bool(row>>tag>>id>>opacity>>emission>>normal),"invalid block oracle row");
            require(VanillaLight::blockTraits.at(id)==(opacity|(emission<<4)|(normal<<8)),
                    "block opacity, emission or normal-cube flag differs from Java");
            ++blocks;
        } else {
            const bool hostile=line[0]=='M';
            if(hostile) row.ignore(2);
            int id;
            require(bool(row>>id),"invalid biome oracle row");
            std::ostringstream actual;
            if(hostile) actual<<"M ";
            actual<<id;
            const int owner=hostile?worldgen::monsterTableOwner(id):worldgen::animalTableOwner(id);
            for(const auto &entry:hostile?worldgen::monsterTable(id):worldgen::animalTable(id))
                actual<<' '<<int(entry.kind)<<':'<<entry.weight<<':'<<entry.min<<':'<<entry.max<<'@'<<owner;
            if(actual.str()!=line) throw std::runtime_error("creature list differs: expected "+line+", got "+actual.str());
            ++(hostile?monsters:biomes);
        }
    }
    require(biomes==61 && monsters==61 && blocks==256,"incomplete vanilla registry oracle");
    std::cout<<"Compared "<<biomes<<" passive + "<<monsters<<" monster biome lists and "<<blocks<<" block material/light properties\n";
}

void passiveSpawn() {
    using namespace Animals;
    World flat;
    Cell test{15,4,15};
    require(PassiveSpawn::onGround(flat,test,Pig),"grass platform cannot support pigs");
    require(!PassiveSpawn::onGround(flat,test,Mooshroom),"mooshroom can spawn on grass");
    flat.set({15,3,15},Item::Mycelium);
    require(PassiveSpawn::onGround(flat,test,Mooshroom),"mycelium cannot support mooshrooms");
    flat.set({15,3,15},Item::Grass);
    flat.set(test,Item::TallGrass);
    require(PassiveSpawn::clear(flat,Mob(Pig,{15.5,4,15.5},0,1).bounds()),"tall grass obstructs mob spawning");
    flat.set(test,Item::Water);
    require(!PassiveSpawn::onGround(flat,test,Pig),"pig can spawn in water");
    flat.set(test,Item::Air);
    flat.set({16,4,15},Item::Glass);
    require(!PassiveSpawn::clear(flat,Mob(Horse,{15.5,4,15.5},0,1).bounds()),"horse intersects glass across a chunk edge");
    flat.set({16,4,15},Item::Air);
    require(!PassiveSpawn::atLeast24({24,4,0},{.01,4,0},{100,4,0}),"spawn inside player exclusion");
    require(PassiveSpawn::atLeast24({24,4,0},{0,4,0},{100,4,0}),"24-block edge should be inclusive");
    require(!PassiveSpawn::atLeast24({24,4,0},{100,4,0},{1,4,0}),"spawn inside world spawn exclusion");

    for(int x=8;x<=22;++x) for(int z=8;z<=22;++z) flat.set({x,6,z},Item::Stone);
    require(!EntityLight(flat).atLeast(test,9),"spawn in darkness under a sealed roof");
    flat.set({17,6,15},Item::Glass);
    require(EntityLight(flat).atLeast(test,11),"daylight cannot reach a block from a neighboring chunk");
    flat.set({17,6,15},Item::Stone);
    require(!EntityLight(flat).atLeast(test,9),"replacing the skylight did not close the light path");
    flat.set({17,4,15},Item::LitFurnaceEast);
    require(EntityLight(flat).atLeast(test,11) && !EntityLight(flat).atLeast(test,12),"furnace light does not fall off by one per block");

    World pasture;
    auto silent=[](const char*,float){};
    Herd herd;
    auto tick=[&](Herd &h,bool allowed=true,bool visible=true) {
        h.tick(pasture,{.5,4,.5},visible,91,{0,4,0},3,allowed,true,silent);
    };
    herd.restore({{"spawnPhase",1}},91);
    tick(herd);
    Herd reloaded;
    reloaded.restore(herd.save(),91);
    require(reloaded.save()==herd.save(),"spawn clock and RNG changed when restored");
    for(int i=0;i<398;++i) tick(reloaded);
    require(reloaded.save()["entities"].toArray().empty(),"save/load brought the 400-tick spawn pass forward");
    tick(reloaded);
    const auto spawned=reloaded.save()["entities"].toArray();
    require(!spawned.empty(),"flat grass world failed to naturally spawn passive mobs");
    for(auto entry:spawned) {
        auto a=entry.toArray();
        Vec feet{a[1].toDouble(),a[2].toDouble(),a[3].toDouble()};
        require(feet[1]==4 && PassiveSpawn::atLeast24(feet,{.5,4,.5},{0,4,0}),
                "spawned too close or outside the grass plane");
    }

    for(bool spectator:{false,true}) {
        Herd excluded;
        excluded.restore({},91);
        const auto state=excluded.save().value("spawnRandom");
        tick(excluded,spectator,!spectator);
        require(excluded.save()["entities"].toArray().empty() && state==excluded.save()["spawnRandom"],
                "spectator or gamerule allowed a spawn pass");
    }
    Herd saturated;
    QJsonArray entities;
    for(int i=0;i<11;++i) entities.append(Mob(Pig,{double(i)+.5,4,10.5},0,i).save());
    saturated.restore({{"entities",entities}},91);
    tick(saturated);
    require(saturated.save()["entities"].toArray().size()==11,"passive count over cap did not suppress the attempt");
    Herd remote;
    World server;
    server.configureRemote();
    remote.restore({},91);
    const auto before=remote.save();
    remote.tick(server,{.5,4,.5},true,91,{0,4,0},3,true,false,silent);
    require(remote.save()==before,"local passive spawner ran in a multiplayer world");
}

void zombieBehavior() {
    using namespace Animals;
    const auto silent=[](const char*,float){};
    const Vec player{.5,4,5.5};
    auto approach=[&](bool closed) {
        World arena;
        Mob mob(Zombie,{.5,4,.5},0,89);
        // The first hit supplies an attacker even before their next LOS check.
        mob.attack(1,player,false);
        for(int x=-3;x<=3;++x) {
            for(int y=4;y<=(closed?6:4);++y) arena.set({x,y,2},Item::Stone);
            for(int y=4;y<=6;++y) if(closed)
                for(int side:{-3,3}) for(int z=-2;z<=2;++z) arena.set({side,y,z},Item::Stone);
            if(closed) for(int y=4;y<=6;++y) arena.set({x,y,-2},Item::Stone);
        }
        int last=-20,hits=0;
        double peak=4;
        for(int tick=0;tick<280;++tick) {
            EntityLight light(arena);
            int budget=512;
            mob.tick(arena,player,true,silent,{&light,18000,2,true,&budget},[&](Melee hit) {
                auto damage=hit.damage;
                require(tick-last>=20 && damage==3,"normal zombie attack cadence or damage differs");
                last=tick;++hits;
            });
            peak=std::max(peak,mob.feet()[1]);
        }
        if(closed) require(!hits && mob.feet()[2]<2,"zombie attacked or clipped through a sealed wall");
        else require(hits>=2 && peak>4.8,"zombie failed to jump the step and attack");
    };
    approach(false);approach(true);
    for(int variant=0;variant<4;++variant) {
        World pen;
        for(int x=-1;x<=1;++x) for(int z=-1;z<=1;++z) if(x || z) for(int y=4;y<6;++y) pen.set({x,y,z},Item::Stone);
        if(variant==1) pen.set({0,6,0},Item::Stone);
        Mob zombie(Zombie,{.5,4,.5},0,62,variant==3,variant==3);
        if(variant==2) {
            // Check immersion of an already burning zombie. In a shallow
            // pool it may jump out on subsequent ticks and ignite again.
            pen.set({0,4,0},Item::Water);
            auto saved=zombie.save();
            auto flags=saved[13].toObject();
            flags["fire"]=100;saved[13]=flags;
            zombie=*Mob::restore(saved);
        }
        bool sawFire=false;
        for(int i=0;i<(variant==2?1:1000) && zombie.alive();++i) {
            EntityLight light(pen);
            zombie.tick(pen,player,true,silent,{&light,6000,2,false,nullptr},[](Melee){});
            sawFire|=zombie.burning();
        }
        if(sawFire!=(variant==0))
            throw std::runtime_error("Wrong burn state in fixture "+std::to_string(variant));
        require(zombie.alive()==(variant!=0),"open-sky burning did not kill the zombie");
        if(variant) {
            const auto save=zombie.save();
            const auto reloaded=Mob::restore(save);
            require(reloaded && reloaded->save()==save,"zombie variant did not round-trip");
        }
    }
    for(bool night:{false,true}) {
        World field;
        Herd herd;
        herd.restore({{"spawnPhase",1}},91);
        int deaths=0;
        for(int i=0;i<140;++i) herd.tick(field,{.5,4,.5},true,91,{0,4,0},4,true,2,night?18000:6000,false,silent,
            [](Melee){},[&](const Mob &){++deaths;});
        int zombies=0;
        for(const auto &item:herd.save()["entities"].toArray()) {
            const auto a=item.toArray();
            if(a[0].toInt()==int(Zombie)) ++zombies;
        }
        require((zombies>0)==night && deaths==0,"outdoor hostile spawning ignored day/night");
        herd.tick(field,{.5,4,.5},true,91,{0,4,0},4,true,0,18000,false,silent,
            [](Melee){},[&](const Mob &){++deaths;});
        require(herd.save()["entities"].toArray().isEmpty() && deaths==0,"peaceful removal dealt damage or produced loot");
    }
}

void spiders() {
    using namespace Animals;
    auto silent=[](const char*,float){};
    auto simulate=[&](Mob &mob,World &w,Vec player,int time,int difficulty,int ticks,const auto &melee) {
        double high=mob.feet()[1];
        for(int i=0;i<ticks;++i) {
            EntityLight light(w);
            int budget=512;
            mob.tick(w,player,true,silent,{&light,time,difficulty,true,&budget},
                     [&](Melee hit){melee(i,hit);});
            high=std::max(high,mob.feet()[1]);
        }
        return high;
    };
    World field;
    Vec player{.5,4,2.25};
    Mob day(Spider,{.5,4,.5},0,15);
    auto noHit=[](int,Melee){throw std::runtime_error("Spider struck without a valid attack");};
    simulate(day,field,player,6000,2,100,noHit);
    for(int difficulty=1;difficulty<=3;++difficulty) {
        Mob cave(CaveSpider,{.5,4,.5},0,15);
        int last=-20,hits=0;
        simulate(cave,field,player,18000,difficulty,120,[&](int tick,Melee hit) {
            require(tick-last>=20 && hit.damage==(difficulty==3?3:2) &&
                    hit.poison==(difficulty==3?300:difficulty==2?140:0),"Cave spider damage or poison differs");
            last=tick;++hits;
        });
        require(hits>1,"Cave spider failed to attack in low light");
    }
    Mob provoked(Spider,{.5,4,.5},0,2);
    require(provoked.attack(1,player,false),"Could not provoke a daylight spider");
    int retaliation=0;
    simulate(provoked,field,player,6000,2,25,[&](int,Melee) {++retaliation;});
    require(retaliation>0,"Daylight spider did not retaliate");

    World wall;
    // Beyond the navigator's search radius: a short wall has a walkable
    // route around it, so doesn't exercise the wall-climber fallback.
    for(int x=-40;x<=40;++x) for(int y=4;y<=8;++y) wall.set({x,y,2},Item::Stone);
    Vec above{.5,9,3.5};
    Mob climber(Spider,{.5,4,.5},0,83);
    require(climber.attack(1,climber.feet(),false),"No target for wall approach");
    require(simulate(climber,wall,above,18000,2,50,[](int,Melee){})>7.,"Spider did not climb the wall");
    auto stored=climber.save();
    auto restored=Mob::restore(stored);
    require(restored && restored->save()==stored,"Spider behavior did not survive reload");
    bool leap=false;
    for(int i=0;i<20 && !leap;++i) {
        Mob jumper(Spider,{.5,4,.5},0,i);
        require(jumper.attack(1,jumper.feet(),false),"No target for leap");
        leap=simulate(jumper,field,{.5,4,4.25},18000,2,20,[](int,Melee){})>4.55;
    }
    require(leap,"Grounded spiders never leapt at an in-range target");
}

void cages() {
    using namespace Animals;
    World land;
    Herd herd;
    herd.restore({},91);
    Spawners spawners;
    spawners.restore(91,-1);
    const Cell cage{8,20,8};
    const Vec nearby{14.5,20.5,8.5};
    land.set(cage,Item::Spawner);
    int delay=-1,births=0,resets=0;
    auto tick=[&](Vec feet,bool spectator=false) {
        const auto body=Box::player(feet);
        spawners.tick(land,herd,feet,spectator?nullptr:&body,3,6000,2,91,
            [&](Cell where,worldgen::AnimalKind kind,int,bool reset) {
                require(where==cage && kind==Pig,"Placed cage did not default to Pig");
                resets+=reset;
            },[&](Cell,Vec where,worldgen::AnimalKind kind) {
                require(kind==Pig && where[1]==20 && std::abs(where[0]-8.5)<4 && std::abs(where[2]-8.5)<4,
                        "Cage spawned outside its valid footprint");
                ++births;
            });
        delay=-1;
        land.cachedCages(chunkAt(cage),[&](Cell,worldgen::AnimalKind,int d){delay=d;});
    };
    tick({24.5,20.5,8.5});require(delay==20,"Cage activated at exactly 16 blocks");
    tick(nearby,true);require(delay==20,"Spectator activated cage");
    for(int i=0;i<20;++i) tick(nearby);
    require(!delay && !births,"Cage attempted a spawn before its initial delay elapsed");
    tick(nearby);require(!delay && !births && !resets,"Cage reset with no valid spawn ground");
    for(int x=3;x<=13;++x) for(int z=3;z<=13;++z) land.set({x,19,z},Item::Grass);
    for(int i=0;i<80 && !births;++i) tick(nearby);
    require(births>0 && births<=4 && resets==1 && delay>=200 && delay<800,"Cage failed to spawn or reset");
    QJsonArray cap;
    for(int i=0;i<6;++i)
        cap.append(Mob(Pig,{5.5+i,20,5.5},0,100+i).save());
    herd.restore({{"entities",cap}},91);
    land.cageDelay(cage,0);
    const int oldBirths=births;
    tick(nearby);
    require(resets==2 && births==oldBirths && delay>=200,"Six nearby pigs did not reset cage");
    land.set(cage,Item::Air);
    tick(nearby);
    require(delay<0 && births==oldBirths && herd.save()["entities"].toArray().size()==6,"Destruction erased mobs or left a ticking cage");

    // Seed 231's vanilla dungeon: preserve location and generated type
    // even if its column is evicted while the block entity has a timer.
    World dungeon;
    const Cell natural{-11,33,19};
    const Chunk column=chunkAt(natural);
    const Vec visitor{-9.5,33,17.5};
    const auto body=Box::player(visitor);
    Herd monsters;
    dungeon.configure(231,worldgen::Preset::Normal,3);
    dungeon.warm(column);
    auto state=[&](int wanted,worldgen::AnimalKind type) {
        int d=-1;
        dungeon.cachedCages(column,[&](Cell at,worldgen::AnimalKind species,int remaining) {
            if(at==natural) {require(species==type,"Generated cage type changed");d=remaining;}
        });
        require(d==wanted,"Dungeon cage delay changed unexpectedly");
    };
    state(20,Zombie);
    auto step=[&](int difficulty) {
        spawners.tick(dungeon,monsters,visitor,&body,3,18000,difficulty,231,
                      [](Cell,worldgen::AnimalKind,int,bool){},[&](Cell,Vec,worldgen::AnimalKind){++births;});
    };
    step(2);state(19,Zombie);
    dungeon.retainChunks(50,50,0);
    require(!dungeon.cached(column),"Fixture failed to evict cage column");
    step(2);
    require(!dungeon.cached(column),"Cage tick synchronously regenerated an evicted column");
    dungeon.warm(column);
    state(19,Zombie);
    dungeon.cageDelay(natural,0);
    step(0);
    require(births==oldBirths,"A hostile spawned from a cage in Peaceful");
    state(0,Zombie);

    // When the block is replaced by the same ID, there is no terrain edit.
    // A fresh world's timer record alone must retain the pig cage identity.
    dungeon.set(natural,Item::Air);
    dungeon.set(natural,Item::Spawner);
    dungeon.edits([](Cell,Block){throw std::runtime_error("Fixture must match original terrain after cage replacement");});
    state(20,Pig);
    World restarted;
    restarted.configure(231,worldgen::Preset::Normal,3);
    dungeon.savedCages([&](Cell c,int d,bool placed){restarted.restoreCage(c,d,placed);});
    require(!restarted.cached(column),"Loading timers generated terrain");
    restarted.warm(column);
    int restored=0;
    restarted.cachedCages(column,[&](Cell c,worldgen::AnimalKind type,int d) {
        if(c==natural && type==Pig && d==20) ++restored;
    });
    require(restored==1,"Replacement cage reverted to generated kind after loading");
}

void measureHostileTicks() {
    using namespace Animals;
    World terrain;
    terrain.configure(1,worldgen::Preset::Normal,worldgen::currentPopulationVersion,true);
    auto spawn=terrain.spawn(1);
    auto [cx,cz]=chunkAt(spawn);
    for(int x=cx-7;x<=cx+8;++x) for(int z=cz-7;z<=cz+7;++z) terrain.warm({x,z});
    Herd herd;
    herd.restore({},1);
    std::vector<double> times;
    for(int i=0;i<400;++i) {
        const double x=spawn[0]+.5+i/20.;
        const double z=spawn[2]+.5;
        const double y=terrain.top(int(std::floor(x)),int(std::floor(z)));
        const auto begin=std::chrono::steady_clock::now();
        herd.tick(terrain,{x,y,z},true,1,spawn,8,true,2,18000,true,
                  [](const char*,float){},[](Melee){},[](const Mob&){});
        times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
    }
    std::sort(times.begin(),times.end());
    std::cout<<"Natural terrain, 8 chunks, midnight, 400 hostile ticks: p95 "<<times[379]<<" ms, p99 "
             <<times[395]<<" ms, max "<<times.back()<<" ms, entities "<<herd.save()["entities"].toArray().size()<<"\n";
}

int main(int argc,char **argv) {
    if(argc==2 && std::string_view(argv[1])=="--creature-registry") {
        registryParity();
        return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--measure-hostile-ticks") {
        measureHostileTicks();
        return 0;
    }
    passiveSpawn();
    zombieBehavior();
    spiders();
    cages();
    using namespace Animals;
    World land;
    Mob pig(Pig,{.5,4,.5},0,917);
    Vec start=pig.feet();
    auto silent=[](const char*,float){};
    bool moving=false,looking=false;
    for(int i=0;i<1500;++i) {
        auto before=pig.feet();
        pig.tick(land,{2,4,0},true,silent);
        auto after=pig.feet();
        auto pose=pig.pose(.5f);
        require(after[1]==4,"pig sank through the floor");
        for(int k=0;k<3;++k) require(std::abs(pose.feet[k]-(before[k]+after[k])*.5)<1e-8,"pose snapped between ticks");
        moving|=std::hypot(after[0]-start[0],after[2]-start[2])>1;
        looking|=std::abs(pose.headYaw)>5;
    }
    require(moving && looking,"pig did not walk and look independently");
    auto pose=pig.pose(1);
    pose.limbPhase=2;pose.limbAmount=.9f;
    std::vector<Vertex> animated,idle;
    AnimalModel::append(animated,pose,{0,0,0});
    pose.limbAmount=0;
    AnimalModel::append(idle,pose,{0,0,0});
    require(!idle.empty() && idle.size()==animated.size(),"walk changed the model topology");
    require(!std::equal(animated.begin(),animated.end(),idle.begin(),[](Vertex a,Vertex b) {
        return a.x==b.x && a.y==b.y && a.z==b.z;
    }),"walk did not animate any joints");

    // A live sheep saved during its grazing goal eats on the same tick after
    // reload. Also exercise tall grass taking precedence over the soil below.
    for(bool tall:{false,true}) {
        World turf;
        if(tall) turf.set({3,4,3},Item::TallGrass);
        auto sheep=Mob::restore({int(Sheep),3.5,4,3.5,0,"15",120,0,0,0,5});
        require(sheep.has_value(),"saved sheep state was rejected");
        sheep->tick(turf,{100,4,100},false,silent);
        require(turf.get({3,4,3})==Item::Air,"grazing did not eat tall grass");
        require(turf.get({3,3,3})==(tall?Item::Grass:Item::Dirt),"grazing changed the wrong block");
        int edits=0;
        turf.edits([&](Cell c,Block b){
            require(tall?c==Cell{3,4,3} && b==Item::Air:c==Cell{3,3,3} && b==Item::Dirt,"graze edit mismatch");++edits;
        });
        require(edits==(tall?0:1),"grazing left invalid persistence data");
    }

    // Block the mob with solid blocks from four sides and confirm that
    // physical movement stays in the enclosure even when wander runs.
    World pen;
    for(int y=4;y<=5;++y) for(int i=-2;i<=2;++i) for(int side:{-2,2}) {
        pen.set({side,y,i},Item::Stone);pen.set({i,y,side},Item::Stone);
    }
    Mob captive(Pig,{.5,4,.5},0,42);
    for(int i=0;i<2000;++i) {
        captive.tick(pen,{0,4,6},true,silent);
        auto b=captive.bounds();
        require(b.lo[0]>=-1.00001 && b.hi[0]<=2.00001 && b.lo[2]>=-1.00001 && b.hi[2]<=2.00001,"animal escaped through a wall");
    }
    auto stored=captive.save();
    auto restored=Mob::restore(stored);
    require(restored && restored->save()==stored,"animal save round-trip changed its state");

    // Trapped living mobs use their own eye height and keep the air
    // countdown when serialized. Environmental damage cannot credit a player.
    World tank;
    tank.set({0,4,0},Item::Water);
    tank.set({0,5,0},Item::Water);
    Mob wetPig(Pig,{.5,4,.5},0,81);
    wetPig.tick(tank,{0,4,2},false,silent);
    auto wetSave=wetPig.save();
    require(wetSave.size()==14 && wetSave.at(13).toObject().value("air").toInt()==299,
            "Submerged animal did not store its own air");
    wetSave[13]=QJsonObject{{"air",-19}};
    auto submerged=Mob::restore(wetSave);
    require(submerged.has_value(),"Submerged animal state could not be restored");
    int bursts=0;
    Combat underwater;
    underwater.drowning=[&](Vec feet,Vec velocity) {
        require(feet==submerged->feet() && velocity==submerged->velocity(),"Animal bubbles lost their source pose");
        ++bursts;
    };
    submerged->tick(tank,{0,4,2},false,silent,underwater,[](Melee){});
    require(bursts==1 && submerged->save()[11].toDouble()==8 && !submerged->recentlyHitByPlayer(),
            "Drowning after reload did not produce one uncredited 2 HP hit");
    tank.set({0,4,0},Item::Air);
    tank.set({0,5,0},Item::Air);
    submerged->tick(tank,{0,4,2},false,silent,underwater,[](Melee){});
    require(submerged->save().size()==13,"Animal did not fully recover its air after drainage");

    // Check the interval in which equal damage is ignored, stronger hits
    // deal only the difference, and saved health survives a reload.
    Mob target(Pig,{.5,4,.5},0,3);
    Vec eyes{.5,5.62,-1.5},aim{0,-.47,.883};
    require(pickEntity(target.bounds(),eyes,aim,3).has_value(),"in-range pig missed the ray");
    require(!pickEntity(target.bounds(),eyes,aim,1.),"ray hit a pig through a nearer block");
    require(target.attack(4,{.5,4,-1.5},false),"initial hit rejected");
    require(!target.attack(4,{.5,4,-1.5},false),"equal damage ignored the immunity window");
    require(target.attack(6,{.5,4,-1.5},false),"stronger hit rejected in immunity window");
    require(target.save()[11].toDouble()==4,"second hit dealt more than the damage difference");
    auto loaded=Mob::restore(target.save());
    require(loaded && loaded->save()[11].toDouble()==4,"wounded mob healed when restoring a save");
    require(loaded->attack(4,{.5,4,-1.5},false) && !loaded->alive(),"lethal hit left the mob alive");
    for(int i=0;i<20;++i) loaded->tick(land,{0,4,1},false,silent);
    require(loaded->expired(),"dead mob never left the world");
}
