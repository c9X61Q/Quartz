#include "frozen_surface.hpp"
#include <cstdlib>
#include <iostream>
#include <string_view>

static void require(bool ok,const char *message) {
    if(!ok) {std::cerr<<message<<'\n';std::exit(1);}
}
static void initialFrost() {
    worldgen::PopulationArea area;
    area.chunkX=-124;area.chunkZ=-44;
    for(auto &b:area.columns) b.assign(256,worldgen::IcePlains);
    using worldgen::state;
    // The entire pond is source water. Keep one flowing surface cell and
    // one source illuminated by lava (water absorbs three light levels).
    for(int x=9;x<=13;++x) for(int z=9;z<=13;++z) area.set(x,63,z,state(9));
    area.set(11,63,9,state(8,1));
    area.set(12,64,11,state(11));
    area.set(17,70,17,state(18,1));
    area.set(18,70,17,state(20));
    area.set(22,70,17,state(18,1));
    area.set(22,71,17,state(31,1));
    area.set(12,255,16,state(1));
    area.set(7,70,17,state(1)); // adjacent parity source owns this column
    worldgen::OrePatch patch;
    populateFrozenSurface(area,patch);
    require(area.get(10,63,10)==state(79),"pond interior did not freeze in population");
    require(area.get(11,63,9)==state(8,1),"population froze a non-source");
    require(area.get(12,63,10)==state(9),"lava light did not protect nearby water");
    require(area.get(17,71,17)==state(78) && area.get(18,71,17)==state(0),"leaf/glass snow support");
    require(area.get(22,71,17)==state(31,1),"snow replaced an existing grass sprite");
    require(area.get(12,255,16)==state(1) && area.get(7,71,17)==state(0),"frost escaped the build height or footprint");
    worldgen::OrePatch repeated;
    populateFrozenSurface(area,repeated);
    require(std::ranges::all_of(repeated,[](const auto &edits){return edits.empty();}),"population stacked or rewrote snow");
}
static void frozenTerrain() {
    World w;
    w.configure(1,worldgen::Preset::Normal,0,false);
    constexpr Chunk key{-124,-44}; // Ice Plains, verified by both biome providers.
    const Cell ice{key.first*16+8,200,key.second*16+8};
    const Cell pond{ice[0]+1,200,ice[2]+1};
    const Cell grass{ice[0]-2,199,ice[2]};
    const Cell cover{grass[0],200,grass[2]};
    auto column=[&](Cell p,float rain) {
        EntityLight light(w);
        FrozenSurface::column(w,light,p[0],p[2],rain);
    };
    require(w.biomeId(ice[0],ice[2])==worldgen::IcePlains,"cold world fixture changed");
    w.set(pond,Item::Water);
    w.set(grass,Item::Grass);
    column(pond,0);
    require(w.get(pond)==Item::Ice && !w.get({pond[0],201,pond[2]}),"clear weather must freeze an exposed source");
    column(grass,.2f);
    require(!w.get(cover),"snow accumulated before rain reached 0.2");
    column(grass,1);
    column(grass,1);
    require(w.get(cover)==Item::SnowLayer1 && w.precipitationHeight(grass[0],grass[2])==200,
            "snow grew beyond one layer or changed the precipitation height");
    w.editBlock(grass,Item::Air);
    require(w.get(cover)==Item::Air,"support change left a floating layer");

    const Cell lightSource{ice[0]+2,200,ice[2]};
    w.warm({key.first+1,key.second}); // The melt probes reach this loaded neighbor.
    const Cell snow{lightSource[0],200,lightSource[2]-1};
    const Cell layer{lightSource[0],200,lightSource[2]+1};
    w.set(ice,Item::Ice);
    w.set(lightSource,Item::Lava);
    w.set(snow,Item::Snow);
    w.set({layer[0],layer[1]-1,layer[2]},Item::Stone);
    w.set(layer,Item::SnowLayer1);
    FrozenSurface::Ticks ticks(1);
    ticks.rate=0;
    auto noDrops=[](Cell,int){require(false,"unexpected snowballs");};
    for(int i=0;i<64;++i) ticks.tick(w,key,0,0,noDrops);
    require(w.get(ice)==Item::Ice && w.get(snow)==Item::Snow && w.get(layer)==Item::SnowLayer1,
            "gamerule zero allowed melting");
    ticks.rate=4096;
    for(int i=0;i<8 && (w.get(ice)==Item::Ice || w.get(layer));++i)
        ticks.tick(w,key,0,0,noDrops);
    require(w.get(ice)==Item::Water,"block light did not melt ice");
    require(w.get(snow)==Item::Snow && !w.get(layer),"snow ignored opacity or thin snow did not melt");
    for(int i=0;i<50;++i) w.tickLiquids(noDrops);
    require(w.get({ice[0],199,ice[2]})==Item::Air,"unperturbed random melt scheduled flowing water");
    w.editBlock({ice[0]-1,200,ice[2]},Item::Stone);
    for(int i=0;i<5;++i) w.tickLiquids(noDrops);
    require(w.get({ice[0],199,ice[2]})==Item::fromLiquidLevel(false,8),"neighbor update did not wake the melted water source");

    const Cell margin{key.first*16,220,key.second*16+8};
    w.set(margin,Item::Water);
    w.resumeLiquid(margin,1);
    column(margin,1);
    w.tickLiquids(noDrops);
    require(!w.cached({key.first-1,key.second}) && w.get(margin)==Item::Water && !w.get({margin[0],219,margin[2]}),
            "weather or pending liquids generated an unloaded neighboring chunk");
    w.warm({key.first-1,key.second});
    for(int i=0;i<20;++i) w.tickLiquids(noDrops);
    require(w.get({margin[0],219,margin[2]})==Item::fromLiquidLevel(false,8),"liquid tick was lost during unload");
}
static int original() {
    Weather::State state;
    char category;
    int count=0;
    while(std::cin>>category) {
        if(category=='T') {
            int seed,i,c,r,t,rBits,tBits,dim;
            std::string rain,thunder;
            std::cin>>seed>>i>>c>>r>>t>>rain>>thunder>>rBits>>tBits>>dim;
            if(i==0) {state={};state.rng=Weather::Random(seed);}
            if(i==10) state.set(Weather::Kind::Rain,9);
            if(i==243) state.set(Weather::Kind::Thunder,20);
            if(i==386) state.set(Weather::Kind::Clear,6);
            if(i==520) state.set(Weather::Kind::Thunder,2);
            if(i==1100) state.set(Weather::Kind::Rain,1);
            state.tick();
            const auto strength=state.sample();
            const auto interp=(state.previousThunder+(state.thunder-state.previousThunder)*.375f)*
                              (state.previousRain+(state.rain-state.previousRain)*.375f);
            if(state.clearTime!=c || state.rainTime!=r || state.thunderTime!=t || state.raining!=(rain=="true") ||
               state.thundering!=(thunder=="true") || std::bit_cast<int>(strength.rain)!=rBits ||
               std::bit_cast<int>(interp)!=tBits ||
               Daylight::reduction(0,strength.daylight())!=dim) {
                std::cerr<<"Weather mismatch seed "<<seed<<" tick "<<i<<" (sky "<<dim<<"/"
                         <<Daylight::reduction(0,strength.daylight())<<", timers "<<c<<","<<r<<","<<t
                         <<"/"<<state.clearTime<<","<<state.rainTime<<","<<state.thunderTime
                         <<", rain "<<rBits<<"/"<<std::bit_cast<int>(strength.rain)
                         <<", thunder "<<tBits<<"/"<<std::bit_cast<int>(interp)
                         <<", flags "<<rain<<","<<thunder<<"/"<<state.raining<<","<<state.thundering<<")\n";return 1;
            }
        } else if(category=='B') {
            int id,x,y;std::string rain,snow,warm;
            std::cin>>id>>x>>y>>rain>>snow>>warm;
            const auto expected=(rain=="true" || snow=="true")?(warm=="true"?Weather::Fall::Rain:Weather::Fall::Snow):Weather::Fall::None;
            if(Weather::allowsRain(id)!=(rain=="true") || Weather::fall(id,x,y,117)!=expected) {
                std::cerr<<"Biome weather mismatch at biome "<<id<<", y "<<y<<"\n";return 1;
            }
        } else if(category=='H') {
            int id;std::string material;
            std::cin>>id>>material;
            if(id==51) continue; // Fire is not yet a terrain block.
            const auto b=remoteBlock(unsigned(id)<<4);
            if(Weather::stops(b)!=(material=="true")) {
                std::cerr<<"Precipitation material mismatch at block "<<id<<'\n';return 1;
            }
        } else if(category=='S' || category=='F') {
            int biome,id,meta,variant,level;
            std::string answer,unrestricted;
            std::cin>>biome>>id>>meta>>variant>>level>>answer;
            const Cell target{8,80,8};
            World w;
            const Block state=remoteBlock(16u*id+meta);
            if(category=='S') {
                w.set({8,79,8},state);
                if(variant) w.set(target,Item::TallGrass);
            } else {
                std::cin>>unrestricted;
                w.set(target,state);
                for(int side=0;side<4;++side)
                    if(!variant || side!=1) w.set(horizontalNeighbor(target,side),Item::WaterLevel1);
            }
            // Inject vanilla's reported target light with a real light source.
            // The target water absorbs three levels; air and plants one.
            int step=category=='F' && Item::water(state)?3:1;
            int raise=15-level-step+1;
            if(level && raise>0) w.set({8,80+raise,8},Item::Lava);
            EntityLight light(w);
            bool actual=category=='S'?FrozenSurface::canSnow(w,light,target,biome):
                FrozenSurface::canFreeze(w,light,target,biome,true);
            if(actual!=(answer=="true") || (category=='F' &&
                FrozenSurface::canFreeze(w,light,target,biome,false)!=(unrestricted=="true"))) {
                std::cerr<<"Frozen surface mismatch: "<<category<<" biome "<<biome<<" block "<<id<<':'<<meta
                         <<" variant "<<variant<<" light "<<level<<" (Quartz "<<actual<<", vanilla "<<answer<<")\n";
                return 1;
            }
        } else if(category=='V') {
            int id,meta;
            std::string answer,stops;
            std::cin>>id>>meta>>answer>>stops;
            require(VanillaLight::snowSupportState(id,meta)==(answer=="true") &&
                    VanillaLight::materialStopsPrecipitation(id)==(stops=="true"),"raw vanilla winter material mismatch");
            const auto b=remoteBlock(16u*id+meta);
            if(VanillaLight::blockId(b)==id && VanillaLight::supportsSnow(b)!=(answer=="true")) {
                std::cerr<<"Snow support mismatch for block "<<id<<':'<<meta<<'\n';
                return 1;
            }
        } else if(category=='M') {
            int id,light,after,count;
            std::cin>>id>>light>>after>>count;
            const auto b=remoteBlock(16u*id);
            const bool melts=light>=FrozenSurface::meltThreshold(b);
            require((melts?VanillaLight::blockId(FrozenSurface::meltedBlock(b)):id)==after &&
                    (melts?FrozenSurface::meltedSnowballs(b):0)==count,"vanilla random melt tick mismatch");
        } else return 1;
        ++count;
    }
    require(count>=8600,"missing original Java weather records");
    std::cout<<"Matched "<<count<<" original Java weather records\n";
    return 0;
}
int main(int argc,char **argv) {
    if(argc>1 && std::string_view(argv[1])=="--oracle") return original();
    World world;
    Weather::State state;
    state.packet(1,0);
    state.packet(7,.8f);
    state.packet(8,.5f);
    require(state.raining && state.sample(.25f).rain==.8f && state.sample(.25f).thunder==.4f,"server strength changed between packet endpoints");
    state.packet(2,0);
    state.packet(7,.1f);
    require(!state.raining && state.sample(0).rain==.1f,"stop marker overwrote subsequent strength");
    require(Weather::attempts(1,true,0)==100 && Weather::attempts(1,false,1)==12 && Weather::attempts(1,true,2)==0,
            "graphics or particle setting ignored");
    require(Weather::height(world,0,0)==4,"flat ground");
    world.set({0,7,0},Item::Glass);
    world.set({0,9,0},Item::TallGrass);
    require(Weather::height(world,0,0)==8,"glass should stop rain; grass should not");
    world.set({0,7,0},Item::Air);
    world.set({0,5,0},Item::Water);
    require(Weather::height(world,0,0)==6,"rain fell through liquid");
    auto verts=Weather::geometry(world,{.5,4,.5},{0,4,0},{},30,.5f,1,true);
    require(!verts.empty() && verts.size()%6==0,"missing precipitation columns");
    for(auto &v:verts) require(std::isfinite(v.x) && std::isfinite(v.u) && v.layer==float(Item::RainWeatherTile),"invalid rain geometry");
    int impacts=0,sounds=0;
    state.packet(7,1);
    for(int tick=0;tick<32;++tick) Weather::impacts(world,state,{0,4,0},tick,true,0,
        [&](bool lava,Vec at) {
            require(!lava && at[1]>4,"rain impact beneath ground");
            ++impacts;
        },[&](Vec,float volume,float pitch) {
            require(volume==.2f && pitch==1,"open rain used sheltered sound");
            ++sounds;
        });
    require(impacts>300 && sounds>4,"rain failed to drive effects and weather audio");
    Weather::impacts(world,state,{0,4,0},0,true,2,
        [](bool,Vec){require(false,"Minimal emitted a droplet");},
        [](Vec,float,float){require(false,"Minimal emitted a rain sound");});
    // Original snow state metadata controls rendering and the thinner
    // collision box, but even eight layers use a non-blocking material.
    for(unsigned i=0;i<8;++i) {
        const Block b=remoteBlock(78u*16+i);
        require(Item::snowLayers(b)==int(i)+1 && Item::bounds(b).hi[1]==(i+1)/8. &&
                !Weather::stops(b),"snow layer lost its metadata or blocked precipitation");
        int hits=0;
        Motion::obstacles({{0.,4.,0.},{.9,5.,.9}},{},[&](Cell cell){return cell==Cell{0,4,0}?b:Block(0);},
            [&](Box box){++hits;require(box.hi[1]==4+i/8.,"snow collision uses selection height");});
        require(hits==int(i>0),"single layer stops the player");
    }
    world.configureRemote();
    require(Weather::geometry(world,{.5,4,.5},{0,4,0},{},30,0,1,true).empty(),"rain queried unloaded terrain");
    require(!Weather::height(world,0,0),"unloaded column reported a height");
    std::string packet(12288+256,0);
    std::fill(packet.end()-256,packet.end(),char(worldgen::IcePlains));
    world.receiveRemoteColumn({0,0},true,1,packet,true);
    world.receiveRemoteBlock({0,3,0},2<<4);
    require(Weather::height(world,0,0)==4,"remote height did not use updated ground");
    world.receiveRemoteBlock({0,70,0},20<<4);
    require(Weather::height(world,0,0)==71,"remote height ignored new roof");
    world.receiveRemoteColumn({0,0},true,1,packet,true);
    require(Weather::height(world,0,0)==-1,"full chunk did not invalidate height");
    world.removeRemoteColumn({0,0});
    require(!Weather::height(world,0,0),"unloaded column retained height");
    frozenTerrain();
    initialFrost();
}
