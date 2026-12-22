#include "view.hpp"
#include <stdexcept>

void check(bool valid,const char *message) {
    if(!valid) throw std::runtime_error(message);
}

int main() {
    World world;
    const Vec eye{29999487.5,5.62,-29999488.5}; // At the signed origin transition.
    const Cell front{29999487,5,-29999486};
    const Cell behind{29999487,5,-29999491};
    world.set(front,1);
    world.set(behind,6);
    auto cast=[&](Vec start,Vec direction,double distance) {
        return pickBlock(world,start,displacement(start,direction,distance));
    };
    auto hit=cast(eye,lookDirection(0,0),4.5);
    check(hit && hit->cell==front && hit->axis==2,"Far coordinates missed the actual block");
    check(hit->previous==Cell{front[0],front[1],front[2]-1},"Placement face differs from selection");
    check(!cast(eye,lookDirection(0,0),2.49),"Selected beyond the ray's end");
    auto internal=cast({front[0]+.5,5.62,front[2]+.5},lookDirection(0,0),2);
    check(internal && internal->cell==front && internal->previous[2]==front[2]+1,"Starting inside a block must detect the exit face");
    const auto back=worldView(world,eye,0,0,1),selfie=worldView(world,eye,0,0,2);
    // Vanilla measures eye-to-corner-hit distance, up to .02 beyond the
    // face here; the .05 near plane still excludes the obstacle.
    check(std::abs(back.eye[2]-(behind[2]+1))<.02,"Rear camera did not stop at the wall");
    check(std::abs(selfie.eye[2]-front[2])<.02,"Front camera did not stop at the wall");
    check(selfie.yaw==180 && back.yaw==0,"Third-person camera points the wrong way");
    world.set(behind,0); world.set(front,0);
    check(worldView(world,eye,0,0,1).eye[2]==eye[2]-4,"Unobstructed rear camera distance");
    check(worldView(world,eye,0,0,2).eye[2]==eye[2]+4,"Unobstructed front camera distance");
    hit=cast(eye,lookDirection(0,90),4.5);
    check(hit && hit->cell[1]==3 && hit->axis==1,"Vertical targeting should hit the floor");

    // Visual offsets do not displace the vanilla selection box. The grass
    // remains pickable while motion passes through to the rock behind it.
    World garden;
    garden.set({-1,4,1},Item::TallGrass);
    garden.set({-1,4,2},Item::Stone);
    garden.set({-2,4,1},Item::Peony);
    garden.set({-2,5,1},Item::UpperPlant);
    auto grass=pickBlock(garden,{-.5,4.5,0},{-.5,4.5,3});
    check(grass && grass->cell==Cell{-1,4,1} && std::abs(grass->point[2]-1.1)<1.e-6,
          "Tall grass selection must use its smaller, unshifted bounds");
    auto rock=pickBlock(garden,{-.02,4.5,0},{-.02,4.5,3});
    check(rock && rock->cell==Cell{-1,4,2},"Ray should miss the margins of tall grass");
    Motion move;
    move.body=Box::player({-.5,4,.5});
    move.velocity={0,0,2.5};
    move.move([&](Cell c){auto id=garden.get(c);return Item::solid(id)?id:Block(0);},false);
    check(move.feet()[2]>1.6 && move.feet()[2]<1.8,"Grass must not block player movement");
    auto upper=pickBlock(garden,{-1.5,5.5,0},{-1.5,5.5,3});
    check(upper && upper->cell==Cell{-2,5,1} && garden.plantKind(upper->cell,garden.get(upper->cell))==Item::Peony,
          "Upper half must be selectable and resolve to the lower variant");
    auto crop=mesh(garden,{-1,0});
    check(std::count_if(crop.begin(),crop.end(),[](auto v){return v.layer==Item::DoublePlantTop+5;})==12,
          "Upper half must use the peony texture on both crossed planes");
    garden.set({-2,4,1},Item::Air);
    crop=mesh(garden,{-1,0});
    check(std::none_of(crop.begin(),crop.end(),[](auto v){return v.layer==Item::DoublePlantTop+5;}),
          "An orphan upper half must not look like a valid plant");
}
