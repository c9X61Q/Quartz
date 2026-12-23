#include "liquid_display.hpp"
#include "breathing.hpp"

#include <cstdlib>
#include <iostream>

using namespace Particle;
static auto nobody=[](std::uint64_t)->std::optional<Body>{return {};};
static auto material=[](int id,Cell,std::array<int,2> args) {
    return Surface{args[0]==12 && id==BlockDust?int(Item::Sand):0,1,0xffffff};
};
static void check(bool ok,const char *what) {
    if(!ok) {std::cerr<<what<<'\n';std::exit(1);}
}
static Position center(const std::vector<Vertex> &v,int quad=0) {
    const auto &a=v.at(quad*6),&b=v.at(quad*6+5);
    return {(a.x+b.x)*.5,(a.y+b.y)*.5,(a.z+b.z)*.5};
}
static bool near(Position a,Position b,double epsilon=.00002) {
    for(int i=0;i<3;++i) if(std::abs(a[i]-b[i])>epsilon) return false;
    return true;
}
static int frame(const std::vector<Vertex> &v,int quad=0) {
    const auto &p=v.at(quad*6+1); // Top right: min U and min V.
    return int(std::lround(p.u*16))+16*int(std::lround(p.v*16));
}

struct Particle::ParticleOracle {
    static int compare() {
        World world;
        // The Java fixture installs only the suspended stone platform.
        // Long-lived snow particles can drift off it and fall below y=4.
        for(int x=-16;x<32;++x) for(int z=-16;z<32;++z)
            for(int y=0;y<4;++y) world.set({x,y,z},Item::Air);
        for(int x=0;x<10;++x) for(int z=0;z<10;++z) world.set({x,8,z},Item::Stone);
        System fx(2345);
        const std::array players{PlayerMotion{{4,9,4},.065}};
        std::cin>>std::boolalpha;
        char tag;
        int id=-1,scenario=0,motion=0,registry=0,display=0,redstoneDisplay=0,lifetime=0,firework=0,patterns=0,appearance=0;
        Vec start,args;
        while(std::cin>>tag) {
            if(tag=='R') {
                int factory;
                check(bool(std::cin>>factory) && fx.supported(factory),"Original factory is not registered in Quartz");
                ++registry;
            } else if(tag=='S') {
                bool noclip;
                float radius;
                Vec color;
                check(bool(std::cin>>id>>scenario>>start[0]>>start[1]>>start[2]>>args[0]>>args[1]>>args[2]>>lifetime>>noclip
                    >>radius>>color[0]>>color[1]>>color[2]),"Malformed original constructor record");
                fx.clear();fx.spawn(id,start,args,world,true);
                check(fx.sprites.size()==1,"Factory did not create a sprite");
                auto &p=fx.sprites.front();
                check(p.collision!=noclip,"Factory collision flag mismatch");
                if(id==Note) check(near({p.r,p.g,p.b},{std::clamp(color[0],0.,1.),std::clamp(color[1],0.,1.),
                                                       std::clamp(color[2],0.,1.)}),"Note hue did not match Java's sine table");
                if(id==Footstep || id==Heart || id==AngryVillager || id==Note) check(p.life==lifetime,"Fixed lifetime mismatch");
                if(id==Portal || id==EnchantmentTable) {
                    const bool glyph=id==EnchantmentTable;
                    check(p.life>=(glyph?30:40) && p.life<(glyph?40:50) &&
                          p.frame>=(glyph?225:0) && p.frame<(glyph?251:8),"Random portal/glyph factory limits mismatch");
                }
                // Java uses constructor-local random state and Math.random.
                // Compare updates starting from the recorded original state.
                p.life=lifetime;
            } else if(tag=='F') {
                check(bool(std::cin>>scenario>>start[0]>>start[1]>>start[2]>>args[0]>>args[1]>>args[2]>>lifetime),
                      "Malformed vanilla spark constructor record");
                id=FireworkSpark;
                fx.clear();fx.spawn(id,start,args,world,true);
                auto &p=fx.sprites.at(0);
                check(lifetime>=48 && lifetime<60 && p.life>=48 && p.life<60,"Invalid spark lifetime");
                p.life=lifetime;System::tint(p,System::rgb(0xff2200));p.fade=System::rgb(0x00ff88);
            } else if(tag=='P') {
                int shape,seed,count;
                check(bool(std::cin>>shape>>seed>>count),"Malformed original shell/burst record");
                worldgen::detail::JavaRandom rng(seed);
                int actual=0;
                fireworkPattern(shape,{.11,.23,-.17},rng,[&](Vec direction) {
                    Vec expected;
                    check(++actual<=count && bool(std::cin>>expected[0]>>expected[1]>>expected[2]) && near(direction,expected),
                          "Original firework shell or burst velocity mismatch");
                    (void)rng.integer(1); // The starter chooses a color for each spark.
                });
                check(actual==count,"Original firework shell or burst size mismatch");
                patterns+=count;
            } else if(tag=='G') {
                check(bool(std::cin>>lifetime) && lifetime==30,"Original guardian apparition duration mismatch");
                id=MobAppearance;scenario=0;
                fx.clear();fx.spawn(id,{4,10,4},{.11,.23,-.17},world,true);
            } else if(tag=='T') {
                int step,age,sprite;
                bool dead;
                Vec pos,vel;
                check(bool(std::cin>>step>>age>>dead>>sprite>>pos[0]>>pos[1]>>pos[2]>>vel[0]>>vel[1]>>vel[2]),
                      "Malformed original trajectory record");
                float alpha=0;
                Vec color;
                if(id==FireworkSpark)
                    check(bool(std::cin>>alpha>>color[0]>>color[1]>>color[2]),"Malformed original spark fade record");
                if(step==0) {
                    auto &p=fx.sprites.front();
                    check(scenario==1 || near(p.position,pos),"Factory spawn position mismatch");
                    if(id!=Portal && id!=EnchantmentTable) check(p.frame==sprite,"Factory atlas frame mismatch");
                    p.previous=p.position=pos;p.velocity=vel;p.frame=sprite;
                    if(scenario==1) p.firstMoveOffset=0; // Java fixture repositioned the box.
                } else fx.tick(world,nobody,scenario==2?std::span<const PlayerMotion>(players):std::span<const PlayerMotion>());
                check(fx.sprites.empty()==dead,"Sprite lifetime disagreed with the original tick");
                if(!dead) {
                    const auto &p=fx.sprites.front();
                    if(!near(p.position,pos) || !near(p.velocity,vel) || (id!=Footstep && p.age!=age) || p.frame!=sprite) {
                        std::cerr<<"Original motion mismatch: factory "<<id<<" scenario "<<scenario<<" tick "<<step
                                 <<"; y="<<p.position[1]<<" vs "<<pos[1]<<", vy="<<p.velocity[1]<<" vs "<<vel[1]
                                 <<", frame="<<p.frame<<" vs "<<sprite<<'\n';
                        return 1;
                    }
                    if(id==FireworkSpark)
                        check(std::abs(p.opacity-alpha)<.00002 && near({p.r,p.g,p.b},color),"Spark alpha or color fade mismatch");
                }
                if(id==FireworkSpark) ++firework;
                if(id==MobAppearance) ++appearance;
                ++motion;
            } else if(tag=='M' || tag=='D') {
                unsigned block=110,meta=0;
                if(tag=='D') check(bool(std::cin>>block>>meta),"Malformed redstone display block state");
                int seed,count;
                check(bool(std::cin>>seed>>count),"Malformed original display tick");
                const Cell cell{4,8,4};
                world.set(cell,remoteBlock((block<<4)|meta));
                worldgen::detail::JavaRandom rng(seed*181L);
                int emitted=0;
                LiquidDisplay::sample(world,cell,rng,[&](int type,Vec p,Vec v) {
                    int expectedType;
                    Vec expectedPos,expectedV;
                    check(++emitted<=count && bool(std::cin>>expectedType>>expectedPos[0]>>expectedPos[1]>>expectedPos[2]
                          >>expectedV[0]>>expectedV[1]>>expectedV[2]) && type==expectedType && near(p,expectedPos,1e-9) && near(v,expectedV),
                          "Block display tick emitted the wrong particle");
                },[](const char *,Vec,float,float){check(false,"Block display tick played an unexpected sound");});
                check(emitted==count,"Block display tick emitted the wrong particle count");
                if(tag=='D') ++redstoneDisplay;
                else ++display;
            } else check(false,"Unexpected particle oracle record");
        }
        check(std::cin.eof() && registry==41 && motion>500 && display==256 && redstoneDisplay==672 && firework>=150 && appearance==32 &&
              patterns==98+386+70,"Incomplete particle oracle coverage");
        std::cout<<registry<<" original factories, "<<motion<<" motion records ("<<firework<<" sparks, "<<appearance
                 <<" guardian), "<<patterns<<" burst vectors, "<<display<<" mycelium and "<<redstoneDisplay
                 <<" redstone display ticks matched\n";
        return 0;
    }
};

static void ambientGeometry() {
    System fx(47);
    World world;
    const Vec at{3.5,8.01,3.5};
    fx.context(at,Quality::All);
    fx.receive({Footstep,false,at,{},0,0},world,material);
    auto batch=fx.geometry({0,0,1},0,{},0,[](Cell,int){return .67f;});
    const auto &decal=batch.translucent;
    check(batch.solid.empty() && decal.size()==6,"Footprint should be a single blended ground decal");
    for(auto v:decal) check(v.layer==float(Item::FootprintParticle) && std::abs(v.y-at[1])<.00001 && v.light==.67f &&
                           std::abs(v.face-footprintFace-.2f)<.00005,"Footprint billboard, opacity or light mismatch");
    const auto corner=decal.front();
    for(int i=0;i<190;++i) fx.tick(world,nobody);
    batch=fx.geometry({1,0,0},0,{},90);
    check(batch.translucent.size()==6 && batch.translucent[0].x==corner.x && batch.translucent[0].y==corner.y &&
          batch.translucent[0].z==corner.z &&
          batch.translucent[0].face<footprintFace+.05f,"Footprints should stay in place and fade out");
    fx.clear();
    fx.receive({Barrier,false,at,{},0,0},world,material);
    batch=fx.geometry({0,0,1},1,{});
    check(batch.solid.size()==6 && batch.solid[0].layer==float(Item::BarrierParticle) && batch.solid[0].u==1 &&
          batch.solid[0].y-batch.solid[5].y==1,"Barrier should use a full-size billboard with its own texture");
    for(int i=0;i<81;++i) fx.tick(world,nobody);
    check(fx.geometry({0,0,1},1,{}).solid.empty(),"Barrier marker failed to expire");
}
static void liquidTests() {
    using worldgen::detail::JavaRandom;
    World world;
    const Cell source{4,64,6};
    world.set(source,Item::Water);
    const Body wet{{4.5,64,6.5},.6f,1.8f},dry{{4.5,65,6.5},.6f,1.8f};
    const Body side{{3.85,64,6.5},.6f,1.8f};
    namespace L=LiquidDisplay;
    L::Contact player;
    check(L::waterContact(world,side)==true,"Water contact missed the edge of the player's AABB");
    check(!player.entered(L::waterContact(world,wet)),"Spawning in water produced an entry splash");
    check(!player.entered(L::waterContact(world,dry)) && player.entered(L::waterContact(world,wet)),
          "Leaving and then entering water did not produce a splash");
    check(!player.entered(L::waterContact(world,wet)),"Remaining in water repeated the splash");
    check(!player.entered(std::nullopt) && !player.entered(L::waterContact(world,wet)),
          "Loading a previously unknown area produced a false entry splash");
    World remote;remote.configureRemote();
    check(!L::waterContact(remote,{{15.8,64,6.5},.6f,1.8f}) && !remote.cached({1,0}),
          "Remote contact read or treated an unavailable column as dry terrain");
    check(Breathing::eyesInWater(world,{4.5,64.998,6.5})==true &&
          Breathing::eyesInWater(world,{4.5,65,6.5})==false &&
          !Breathing::eyesInWater(remote,{15.8,64,6.5}),"Source-water eye test used mesh height or read an unloaded column");

    JavaRandom random(421);
    int smoke=0,fizzSounds=0;
    L::fizz(source,random,[&](int id,Vec p,Vec v) {
        check(id==LargeSmoke && p[0]>=4 && p[0]<5 && p[1]==65.2 && p[2]>=6 && p[2]<7 && v==Vec{},
              "Cooling liquid used the wrong smoke type, position or velocity");
        ++smoke;
    },[&](const char *event,Vec p,float volume,float pitch) {
        check(std::string_view(event)=="random.fizz" && p==Vec{4.5,64.5,6.5} &&
              volume==.5f && pitch>1.8f && pitch<3.4f,"Cooling liquid used the wrong sound parameters");
        ++fizzSounds;
    });
    check(smoke==8 && fizzSounds==1,"Cooling liquid did not emit eight large smoke particles and one sound");
    int bubbles=0,splashes=0,sounds=0;
    const Position fall{.3,-.9,.5};
    L::splash(wet,fall,random,[&](int id,Vec p,Vec v) {
        check(p[1]==65 && std::abs(p[0]-4.5)<=.6 && std::abs(p[2]-6.5)<=.6,
              "Water entry particles did not use the block top and AABB width");
        check(v[0]==fall[0] && v[2]==fall[2],"Water entry lost horizontal momentum");
        if(id==Bubble) {
            ++bubbles;check(v[1]<=fall[1] && v[1]>=fall[1]-.2f,"Wrong bubble entry momentum");
        } else {
            check(id==Splash && v==fall,"Wrong splash entry momentum");
            ++splashes;
        }
    },[&](float volume,float pitch) {
        check(volume>.18f && volume<.20f && pitch>.6f && pitch<1.4f,"Splash audio did not use fall speed or pitch jitter");
        ++sounds;
    });
    check(bubbles==13 && splashes==13 && sounds==1,"A .6-wide player did not emit the vanilla entry counts");

    // Sample many display ticks at a fixed cell to isolate the material and
    // support conditions from the camera's triangular position distribution.
    std::map<int,int> visuals;
    std::map<std::string,int> audio;
    auto samples=[&](World &land,Cell cell) {
        visuals.clear();audio.clear();
        for(int i=0;i<2400;++i) L::sample(land,cell,random,
            [&](int id,Vec p,Vec){
                if(id==DripWater || id==DripLava) check(p[1]==cell[1]-1.05,"Drip did not start below the supporting block");
                if(id==LavaPop) check(p[1]==cell[1]+1,"Lava pop started at the mesh height");
                ++visuals[id];
            },[&](const char *name,Vec,float volume,float pitch) {
                check(volume>0 && pitch>0,"Invalid liquid sound");
                ++audio[name];
            });
    };
    world.set({4,63,6},Item::Stone);
    samples(world,source);
    check(visuals[Suspended]>0 && visuals[DripWater]>0 && audio.empty(),"Source water lost suspension or drip, or played a flow sound");
    world.set(source,Item::fromLiquidLevel(false,3));
    check(Immersion::cameraMedium(world,{4.5,64.66,6.5},0,90,true)==Immersion::Air &&
          Immersion::cameraMedium(world,{4.5,64.66,6.5},0,90,false)==Immersion::Water,
          "Camera material ignored near-plane position at the surface");
    const auto plain=Immersion::fog(Immersion::Water,0,false,1);
    const auto protectedFog=Immersion::fog(Immersion::Water,0,true,1);
    check(plain.color[2]==.2f && plain.density==.1f && protectedFog.color[2]==.8f &&
          protectedFog.density==.01f && Immersion::fog(Immersion::Lava,0,false,1).density==2.f,
          "Vanilla fog branch or potion constants are wrong");
    check(Breathing::eyesInWater(world,{4.5,64.6,6.5})==true &&
          Breathing::eyesInWater(world,{4.5,64.7,6.5})==false,
          "Level-three flow did not use the original eye-height threshold");
    samples(world,source);
    check(visuals[Suspended]==0 && visuals[DripWater]>0 && audio["liquid.water"]>0,"Flowing water used the source-water display branch");
    world.set(source,Item::fromLiquidLevel(false,8));
    samples(world,source);
    check(visuals[Suspended]>0 && audio.empty(),"Falling water did not use the suspension branch");
    world.set(source,Item::Lava);
    samples(world,source);
    check(visuals[LavaPop]>0 && visuals[DripLava]>0 && audio["liquid.lavapop"]==visuals[LavaPop] && audio["liquid.lava"]>0,
          "Exposed lava lost its pop, drip or original sound");
    world.set({4,65,6},Item::TallGrass);
    world.set({4,62,6},Item::Water);
    samples(world,source);
    check(visuals.empty() && audio.empty(),"Covered lava or a liquid-filled gap emitted an invalid effect");
    world.set({4,62,6},Item::Air);
    world.set({4,63,6},Item::SandstoneSlab);
    samples(world,source);
    check(visuals.empty(),"A lower slab falsely supported a drip");
    samples(remote,{1'000'000,64,-1'000'000});
    check(visuals.empty() && audio.empty() && !remote.cached({62500,-62500}),
          "Liquid display read or loaded an unavailable column");

    System fx(423);
    fx.context(wet.feet,Quality::All);
    auto draw=[&]{return fx.geometry({0,0,1},1,{}).solid;};
    auto send=[&](int id,Vec p,Vec v={}){
        fx.receive({id,false,p,v,1,0},world,material);
    };
    world.set(source,Item::Water);
    send(Bubble,{4.5,64.2,6.5});
    send(Suspended,{4.5,64.2,6.5});
    fx.tick(world,nobody);
    auto sprites=draw();
    check(sprites.size()==12 && frame(sprites)==32 && frame(sprites,1)==0 &&
          near(center(sprites,1),{4.5,64.075,6.5}),"Bubble or water suspension used the wrong factory/position");
    world.set(source,Item::Air);
    fx.tick(world,nobody);
    check(draw().empty(),"Water bubbles and suspension survived after drainage");
    send(Splash,{4.5,65,6.5},{.3,0,-.2});
    send(Wake,{4.5,65,6.5},{.25,.02,.1});
    fx.tick(world,nobody);
    sprites=draw();
    check(near(center(sprites),{4.8,65+.1-.04f,6.3}) &&
          near(center(sprites,1),{4.75,65.02,6.6}),"Splash's zero-Y branch or wake motion lost packet input");
    fx.clear();

    world.set({4,63,6},Item::Stone);
    send(DripWater,{4.45,64.9,6.5});
    send(DripLava,{4.55,64.9,6.5});
    for(int i=0;i<40;++i) fx.tick(world,nobody);
    sprites=draw();
    check(sprites.size()==12 && frame(sprites)==113 && frame(sprites,1)==113 &&
          center(sprites)[1]>64.8 && sprites[6].face==flameFace,
          "Drip did not hang for forty ticks or the lava drip was not emissive");
    fx.tick(world,nobody);
    sprites=draw();
    check(frame(sprites)==112 && frame(sprites,1)==112 && center(sprites)[1]<64.8,"Drips did not fall after hanging");
    int children=0;
    for(int i=0;i<16;++i) {
        fx.tick(world,nobody);
        sprites=draw();
        if(!sprites.empty() && frame(sprites)==114) {
            children=int(sprites.size()/6)-1;
            check(near(center(sprites),{4.55,64,6.5}) && children==1 &&
                  frame(sprites,1)>=20 && frame(sprites,1)<=23,
                  "Drip landing did not replace water with one splash and leave the landed lava frame");
            break;
        }
    }
    check(children==1,"Drips fell through floor or never reached it");
    fx.clear();
    world.set(source,Item::fromLiquidLevel(false,7));
    send(DripWater,{4.5,64.05,6.5});
    send(DripLava,{4.5,64.19,6.5});
    fx.tick(world,nobody);
    check(draw().size()==6 && near(center(draw()),{4.5,64.19-.06f*.02,6.5}),
          "Drips did not use the flowing liquid's actual height");
    world.set(source,Item::Water);
    fx.tick(world,nobody);
    check(draw().empty(),"Replacing shallow flow with a source did not engulf the remaining drip");
    send(LavaPop,{4.5,65,6.5});
    fx.tick(world,nobody);
    sprites=draw();
    check(sprites.size()==12 && frame(sprites)==49 && center(sprites)[1]>65 &&
          sprites[0].face==flameFace,"Lava pop did not rise and emit its secondary smoke");
    fx.clear();
    send(Droplet,{4.5,64.2,6.5});
    fx.tick(world,nobody);
    check(draw().empty(),"Droplet did not disappear on entering a liquid surface");
    fx.drowning(wet.feet,{.1,0,.2},world);
    sprites=draw();
    check(sprites.size()==8*6,"Drowning did not spawn eight bubbles");
    for(int i=0;i<8;++i)
        check(frame(sprites,i)==32 && near(center(sprites,i),wet.feet,1.),
              "Drowning burst used the wrong sprite or position");
}
int main(int argc,char **argv) {
    if(argc==2 && std::string_view(argv[1])=="--vanilla") return ParticleOracle::compare();
    if(argc==2 && std::string_view(argv[1])=="--potion-oracle") {
        for(int meta=0;meta<32768;++meta) {
            unsigned color;
            bool instant;
            int read;
            if(!(std::cin>>read>>color>>std::boolalpha>>instant) || read!=meta ||
               potionAppearance(meta)!=std::pair{color,instant}) {
                std::cerr<<"Potion metadata mismatch at "<<meta<<'\n';
                return 1;
            }
        }
        std::cout<<"Matched potion color and instant-particle choice for all 32768 metadata values.\n";
        return 0;
    }
    ambientGeometry();
    World world;
    auto draw=[](const System &fx){return fx.geometry({0,0,1},1,{});};
    const Position scene{4,64,6};
    System system(854);
    system.context(scene,Quality::All);
    system.receive({AmbientSpell,false,scene,{.2,.5,.8},.5f,0},world,material);
    const auto ambient=draw(system);
    check(ambient.solid.empty() && ambient.translucent.size()==6,"Ambient mob spell did not go to the blended batch");
    check(near(center(ambient.translucent),scene),"Zero count moved a particle away from its exact packet position");
    check(unsigned(ambient.translucent[0].tint)==0x193f66 &&
          std::abs(ambient.translucent[0].face-alphaFace-ambientOpacity)<.0001,"Mob spell's velocity parameters weren't treated as RGB");
    system.clear();

    system.receive({BlockDust,false,scene,{.5,1,1.5},.2f,40,{12,0}},world,material);
    auto spread=draw(system).solid;
    check(spread.size()==40*6 && spread[0].layer==float(Item::Sand),"Count or encoded block state was not passed to the block dust factory");
    check(!near(center(spread),center(spread,1)),"Positive count produced no positional spread");
    system.tick(world,nobody);
    const auto moved=draw(system).solid;
    auto a=center(spread),b=center(spread,1),c=center(moved),d=center(moved,1);
    for(int i=0;i<3;++i) {c[i]-=a[i];d[i]-=b[i];}
    check(!near(c,d),"Positive count didn't sample independent velocities");
    system.clear();
    system.receive({BlockDust,false,scene,{.2,.4,.8},.5f,0,{12,0}},world,material);
    system.tick(world,nobody);
    check(near(center(draw(system).solid),{4.1,64.16,6.4}),"Block dust didn't retain count-zero velocity/gravity");
    system.clear();

    system.context(scene,Quality::Minimal);
    system.cage(scene,world);
    check(draw(system).solid.empty(),"Vanilla Minimal should reject regular cage effects");
    system.receive({Flame,true,{4,64,26},{},0,0},world,material);
    system.receive({Flame,false,scene,{0,NAN,0},0,100,{0,0}},world,material);
    check(draw(system).solid.size()==6,"Forced and invalid particles were not handled correctly");
    system.blockBreak({4,64,6},{Item::Stone,1,0xffffff});
    check(draw(system).solid.size()==65*6,"Direct block break must add 64 fragments even on Minimal");
    for(int i=0;i<85;++i) system.tick(world,nobody);
    check(draw(system).solid.empty(),"Particles survived their vanilla maximum lifetime");

    // bec's hit helper uses a single small chip on the struck face. Sample a
    // later frame too: the firework flash formula used to grow it over time.
    system.blockHit(world,{4,64,6},{4,64,5},2,Item::Stone,{Item::Stone,1,0xffffff});
    for(int i=0;i<3;++i) {
        const auto chip=draw(system);
        check(chip.solid.size()==6 && chip.translucent.empty(),"A hit chip must use the terrain sprite pass");
        const auto &a=chip.solid.front(),&b=chip.solid.back();
        const auto width=std::hypot(a.x-b.x,a.z-b.z);
        check(width>=.059 && width<=.121 && a.layer==float(Item::Stone) && a.face==cutoutFace,
              "Hit chip must stay within the vanilla 0.06 to 0.12 block width");
        system.tick(world,nobody);
    }
    system.clear();

    system.context(scene,Quality::Decreased);
    system.receive({Flame,false,scene,{},0,300},world,material);
    auto count=draw(system).solid.size()/6;
    check(count>160 && count<240,"Decreased should reject roughly one third of the ordinary emissions");
    system.clear();
    system.context(scene,Quality::All);
    system.spawn(Flame,{4,64,22.001},{},world);
    system.spawn(Flame,{4,64,22},{},world);
    check(draw(system).solid.size()==6,"Vanilla's ordinary particle cutoff is 16 blocks inclusive");
    system.clear();

    world.set({4,63,6},Item::Stone);
    system.receive({BlockDust,false,{4.5,64.1,6.5},{0,-1,0},1,0,{12,0}},world,material);
    system.tick(world,nobody);
    check(near(center(draw(system).solid),{4.5,64,6.5}),"Particle swept through the surface of a solid block");

    // A long-distance packet may arrive before its column. Its simulation
    // must neither query the generator nor turn the missing column into a wall.
    World remote;remote.configureRemote();
    system.clear();
    system.receive({BlockDust,true,{1000000,70,-1000000},{0,-1,0},1,0,{12,0}},remote,material);
    system.tick(remote,nobody);
    auto untouched=system.geometry({0,0,1},1,{999936,0,-1000192}).solid;
    check(near(center(untouched),{64,68.96,192}),"Far particle unexpectedly collided in an unloaded column");
    check(!remote.cached({1000000>>4,-1000000>>4}),"Particle loaded its own remote column");

    system.clear();
    system.receive({Flame,true,scene,{},0,1000000000},world,material);
    check(draw(system).solid.size()==4096*6,"Server count bypassed the live-particle cap");
    system.clear();
    system.context(scene,Quality::All);
    system.receive({RedDust,false,scene,{1,.15,0},1,0},world,material);
    const auto dust=draw(system).solid;
    check(dust.size()==6 && near(center(dust),scene),
          "Red dust did not use the exact packet position");
    const auto dustTint=unsigned(dust[0].tint);
    check((dustTint>>16)>=120 && ((dustTint>>8)&255)<40 && (dustTint&255)==0,
          "Red dust treated normalized RGB as particle velocity");
    for(int i=0;i<41;++i) system.tick(world,nobody);
    check(draw(system).solid.empty(),"Red dust outlived its maximum lifetime");
    check(potionAppearance(16421)==std::pair(16262179u,true) &&
          potionAppearance(16452)==std::pair(5149489u,false),"Splash-potion recipe bits picked the wrong spell/color");
    system.context(scene,Quality::Minimal);
    system.explosion(scene,1.f,std::array<Cell,0>{},world);
    auto large=draw(system).solid;
    check(large.size()==6 && large[0].layer==float(Item::ExplosionParticle) && large[0].face==flameFace &&
          near(center(large),scene),"Small blast didn't request the stationary fullbright explosion sheet");
    system.tick(world,nobody);
    auto advanced=draw(system).solid;
    check(advanced.size()==6 && (advanced[0].u!=large[0].u || advanced[0].v!=large[0].v) &&
          near(center(advanced),scene),"Large explosion frame didn't advance in place");
    system.clear();
    system.receive({HugeExplosion,false,scene,{},0,0},world,material);
    check(draw(system).solid.empty(),"Huge explosion drew a spurious parent quad");
    for(int t=0;t<8;++t) {
        system.tick(world,nobody);
        const auto batch=draw(system).solid;
        check(batch.size()>=36,"Huge explosion stopped emitting before 8 ticks");
        for(int k=0;k<6;++k) {
            const auto p=center(batch,int(batch.size()/6)-6+k);
            for(int axis=0;axis<3;++axis)
                check(std::abs(p[axis]-scene[axis])<=4.,"Huge explosion child escaped the vanilla position range");
        }
    }
    for(int i=0;i<9;++i) system.tick(world,nobody);
    check(draw(system).solid.empty(),"Huge explosion child survived beyond the last animation frame");
    liquidTests();
    std::cout<<"Verified protocol, quality, rendering batches, collision, lifetime, block break and liquid display.\n";
}
