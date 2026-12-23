#include "world.hpp"
#include "view.hpp"
#include <stdexcept>

void check(bool value) {
    if(!value) throw std::runtime_error("World invariant failed");
}
int main() {
    World w;
    constexpr int base=16*16*2*6;
    check(mesh(w,{-1,-1}).size()==base);
    std::vector<Vertex> cubes;
    check(mesh(w,{-1,-1},{-16,0,-16},nullptr,{},{},nullptr,&cubes).empty());
    // The grass top and bedrock underside each become one tiled quad.
    check(cubes.size()==8);
    for(std::size_t i=0;i<cubes.size();i+=4) {
        const auto &a=cubes[i],&b=cubes[i+1],&c=cubes[i+2],&d=cubes[i+3];
        const float normalY=(b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z);
        check(a.y==b.y && a.y==c.y && a.y==d.y);
        check(normalY==(a.y==4?256.f:-256.f) && (a.y==4 || a.y==0));
        check(a.u==0 && a.v==0 && d.u==16 && d.v==16);
    }
    for(int x:{-33,-17,-16,-1,0,15,16,96,16000}) {
        check(w.get({x,3,-x})==1);
        check(w.get({x,4,-x})==0);
    }
    w.set({-1,4,-1},6);
    check(w.dirty==std::set<Chunk>{{-1,-1},{0,-1},{-1,0}});
    check(mesh(w,{-1,-1}).size()==base+4*6);
    w.set({0,4,-1},3);
    check(mesh(w,{-1,-1}).size()==base+3*6);
    check(mesh(w,{0,-1}).size()==base+3*6);
    w.set({0,4,-1},0);
    check(mesh(w,{0,-1}).size()==base);
    w.set({0,255,0},7);
    w.set({0,256,0},8);
    w.set({0,-1,0},2);
    check(w.get({0,255,0})==7 && !w.get({0,256,0}) && !w.get({0,-1,0}));
    check(mesh(w,{0,0}).size()==base+6*6);
    check(w.get({-1,4,-1})==6);

    // Vanilla seed 0 reference chunks (0,0) and (-1,-1), after carving.
    w.configure(0,worldgen::Preset::Normal,0);
    check(w.top(0,0)==72 && w.top(-16,-16)==77);
    check(w.biomeId(0,0)==worldgen::Forest && w.biomeId(-1,-1)==worldgen::Forest);
    check(w.get({0,71,0})==Item::Grass && w.get({0,70,0})==Item::Dirt);
    check(w.get({0,9,0})==Item::Lava && w.get({8,35,11})==Item::Air);
    check(w.get({-1,70,-1})==Item::Grass && w.get({-1,10,-1})==Item::Lava);
    w.set({-1,70,-1},Item::Air);
    w.retainChunks(100,100,2);
    check(w.get({-1,70,-1})==Item::Air && w.get({-1,69,-1})==Item::Dirt);
    int edits=0;
    w.edits([&](Cell c,Block b){check(c==Cell{-1,70,-1} && b==Item::Air);++edits;});
    check(edits==1);
    w.set({-1,70,-1},Item::Grass);
    w.edits([&](Cell,Block){check(false);});

    // Worker-generated baseline and synchronous lookup must agree, and
    // publishing the pending chunks cannot replace an edited section.
    World streamed;
    streamed.configure(0,worldgen::Preset::Normal,0);
    streamed.set({-1,70,-1},Item::Air);
    auto until=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(!streamed.meshReady({-1,-1}) && std::chrono::steady_clock::now()<until) {
        streamed.streamAround({-1,-1},1);
        std::this_thread::yield();
    }
    check(streamed.meshReady({-1,-1}) && streamed.get({-1,70,-1})==Item::Air);
    check(streamed.get({-1,69,-1})==w.get({-1,69,-1}) && streamed.top(-16,-16)==w.top(-16,-16));
    streamed.streamAround({200,200},1);
    check(!streamed.cached({-1,-1}));
    streamed.edits([&](Cell c,Block b){check(c==Cell{-1,70,-1} && b==Item::Air);});
    check(!streamed.cached({-1,-1})); // Saving cannot regenerate distant terrain.
    streamed.configure(0,worldgen::Preset::Flat);
    check(streamed.get({-1,3,-1})==Item::Grass);

    // Source and falling blocks have the same weighted height, but are
    // different states. A shallow flow across the seam shares its corners.
    World liquids;
    Cell source{15,4,15},shallow{16,4,15},seam{16,4,16};
    Block flowing=generatedBlock(worldgen::state(8,5)),falling=generatedBlock(worldgen::state(8,13));
    check(Item::water(flowing) && Item::liquidLevel(flowing)==5);
    check(Item::water(falling) && Item::liquidLevel(falling)==13);
    check(Item::lava(generatedBlock(worldgen::state(11,7))));
    liquids.set(source,Item::Water);
    liquids.set(shallow,flowing);
    auto ray=[&](Cell c) {
        return pickBlock(liquids,{c[0]+.5,6,c[2]+.5},{c[0]+.5,3,c[2]+.5},true);
    };
    auto sourceHit=ray(source),shallowHit=ray(shallow);
    check(sourceHit && sourceHit->cell==source && shallowHit && shallowHit->cell[1]==3);
    auto corner=liquidCorner(liquids,seam,Item::Water);
    check(std::abs(corner-(1-(11.f/9+6.f/9+2)/14))<1e-6);
    check(horizontalFlow(liquids,source,Item::Water)==std::array<int,2>{5,0});
    std::vector<Vertex> left,right;
    mesh(liquids,{0,0},{},&left);
    mesh(liquids,{1,0},{},&right);
    for(const auto &vertices:{&left,&right})
        check(std::any_of(vertices->begin(),vertices->end(),[&](auto v) {
            return v.x==16 && v.z==16 && v.layer==float(Item::WaterFlowTile) && std::abs(v.y-(4+corner-.001f))<1e-6;
        }));
    liquids.dirty.clear();
    liquids.set({16,5,16},falling);
    check(liquids.dirty.contains({0,0}) && liquidCorner(liquids,seam,Item::Water)==1.f);

    World hut;
    hut.configure(0,worldgen::Preset::Normal);
    // East-facing seed 0 hut, after all touching population windows.
    const Cell pot{53,67,753},cauldron{54,66,756};
    check(hut.get(pot)==Item::FlowerPot && hut.get(cauldron)==Item::Cauldron);
    auto witches=[&] {
        int count=0;
        for(int x:{2,3}) for(int z:{46,47}) for(auto a:hut.animals({x,z}))
            if(a.kind==worldgen::AnimalKind::Witch) {
                check(a.x==53 && a.y==66 && a.z==754 && a.yaw==0);
                ++count;
            }
        return count;
    };
    check(witches()==1);
    hut.retainChunks(-100,-100,1);
    check(witches()==1 && hut.get(pot)==Item::FlowerPot);
    hut.configure(0,worldgen::Preset::Normal,worldgen::currentPopulationVersion,false);
    check(witches()==0 && hut.get(pot)!=Item::FlowerPot);

    World shape;
    shape.set({15,4,0},Item::OakFence);
    auto get=[&](Cell c) {return shape.get(c);};
    check(fenceBounds({15,4,0},get).hi[0]==10/16.);
    shape.set({16,4,0},Item::SprucePlanks);
    check(fenceBounds({15,4,0},get).hi[0]==1);
    shape.set({0,4,0},Item::SpruceStairs);
    auto low=pickBlock(shape,{.25,6,.5},{.25,3,.5}),high=pickBlock(shape,{.75,6,.5},{.75,3,.5});
    check(low && high && low->point[1]==4.5 && high->point[1]==5.);

    // A server can resend a full column or send section light updates without
    // replacing the mesh. Omissions and block-entity facing must still invalidate it.
    World remote;
    remote.configureRemote();
    constexpr int columnsBytes=8192+2048+2048, chest=(54<<4);
    const Cell chestCell{-16,16,16};
    std::vector<char> packets(columnsBytes+256);
    auto setWire=[&](std::size_t offset,unsigned state) {
        packets[offset]=char(state&255);packets[offset+1]=char(state>>8);
    };
    setWire(0,chest|2);
    packets[columnsBytes]=char(129);
    const Chunk key{-1,1};
    remote.receiveRemoteColumn(key,true,2,packets,true);
    check(remote.get(chestCell)==Item::Chest && remote.chestFacing(chestCell)==2);
    check(remote.dirty.size()==9 && remote.biomeId(-16,16)==129);
    remote.dirty.clear();
    remote.receiveRemoteColumn(key,true,2,packets,true);
    check(remote.dirty.empty());
    packets[8192]=char(255); // Block-light nibble array, same geometry.
    packets[10240]=char(0xe7);
    remote.receiveRemoteColumn(key,false,2,std::span(packets).first(columnsBytes),true);
    check(remote.dirty.empty());
    check(remote.receivedLight(chestCell,5)==15 && remote.receivedLight({-14,16,16},5)==0);
    packets[8192]=char(0x36);
    setWire(0,chest|5);
    remote.receiveRemoteColumn(key,false,2,std::span(packets).first(columnsBytes),true);
    check(remote.dirty.size()==9 && remote.chestFacing(chestCell)==5);
    check(remote.receivedLight(chestCell,5)==6 && remote.receivedLight({-15,16,16},5)==9);
    remote.dirty.clear();
    setWire(0,0);
    remote.receiveRemoteColumn(key,true,1,packets,true); // The omitted upper section becomes air.
    check(remote.dirty.size()==9 && remote.get(chestCell)==Item::Air);
    check(!remote.receivedLight(chestCell,0));
    check(remote.chestFacing(chestCell)==2);
    remote.dirty.clear();
    remote.removeRemoteColumn(key);
    check(!remote.cached(key) && remote.dirty.size()==9);
}
