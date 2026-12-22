#pragma once
#include "arrow_model.hpp"

namespace PlayerArrows {
enum Part {Head,Hat,Body,RightArm,LeftArm,RightLeg,LeftLeg,Ears,Cape,UnusedRightArm,UnusedLeftArm,UnusedLeftLeg,
           RightSleeve,LeftSleeve,RightTrouser,LeftTrouser,Jacket};
struct Cube {Part part;QVector3D origin,size;};
inline constexpr QVector3D head{-4,-8,-4},body{-4,0,-2},ra{-3,-2,-2},la{-1,-2,-2},leg{-2,0,-2};
inline constexpr QVector3D headSize{8,8,8},bodySize{8,12,4},armSize{4,12,4},slimArm{3,12,4};
inline constexpr Cube leading[]{
    {Head,head,headSize},{Hat,head,headSize},{Body,body,bodySize}
};
inline constexpr Cube middle[]{
    {RightLeg,leg,armSize},{UnusedLeftLeg,leg,armSize},{Ears,{-3,-6,-1},{6,6,1}},{Cape,{-5,0,-1},{10,16,1}}
};
inline constexpr Cube trailing[]{
    {LeftLeg,leg,armSize},{LeftTrouser,leg,armSize},{RightTrouser,leg,armSize},{Jacket,body,bodySize}
};
// bbj/bbr construct the box list in this order. Replaced base parts are
// still in bbo.s, and bcr samples the uninflated bounds of outer layers.
inline Cube cube(int index,bool slim) {
    if(index<3) return leading[index];
    if(index==3) return {slim?UnusedRightArm:RightArm,ra,armSize};
    if(index==4) return {UnusedLeftArm,la,armSize};
    if(index<9) return middle[index-5];
    if(slim) {
        if(index==9) return {LeftArm,la,slimArm};
        if(index==10) return {RightArm,{-2,-2,-2},slimArm};
        if(index==11) return {LeftSleeve,la,slimArm};
        if(index==12) return {RightSleeve,{-2,-2,-2},slimArm};
        return trailing[index-13];
    }
    if(index==9) return {LeftArm,la,armSize};
    if(index==10) return {LeftSleeve,la,armSize};
    if(index==11) return {RightSleeve,ra,armSize};
    return trailing[index-12];
}
struct Placement {int index;Part part;QVector3D point;float yaw,pitch;};
inline Placement sample(worldgen::detail::JavaRandom &rng,bool slim) {
    const int index=rng.integer(slim?17:16);
    rng.integer(1); // Vanilla still consumes RNG state for the cube selection.
    const auto box=cube(index,slim);
    const float x=rng.unitFloat(),y=rng.unitFloat(),z=rng.unitFloat();
    const QVector3D point=box.origin+QVector3D(box.size.x()*x,box.size.y()*y,box.size.z()*z);
    const float dx=-(x*2-1),dy=-(y*2-1),dz=-(z*2-1);
    const float horizontal=std::sqrt(dx*dx+dz*dz);
    const auto angle=[](double y,double x){return float(std::atan2(y,x)*180/std::numbers::pi_v<float>);};
    return {index,box.part,point/16.f,angle(dx,dz),angle(dy,horizontal)};
}
}
