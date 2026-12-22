#pragma once
#include "arrow.hpp"
#include <QMatrix4x4>

namespace Arrow {
// bih: two faces on the tail and four textured faces around the shaft.
inline void appendModel(std::vector<Vertex> &mesh,QMatrix4x4 matrix,float yaw,float pitch,float shake=0,
                        bool unlit=false) {
    matrix.rotate(yaw-90.f,0,1,0);
    matrix.rotate(pitch,0,0,1);
    if(shake>0) matrix.rotate(-trig(shake*3)*shake,0,0,1);
    matrix.rotate(45,1,0,0);
    matrix.scale(.05625f);
    matrix.translate(-4,0,0);
    auto quad=[&](std::array<QVector3D,4> points,float u,float v0,float v1,float light) {
        const float us[]{0,u,u,0},vs[]{v0,v0,v1,v1};
        for(int i:{0,1,2,0,2,3}) {
            const auto p=matrix.map(points[i]);
            mesh.push_back({p.x(),p.y(),p.z(),us[i],vs[i],float(Item::ArrowEntityTile),unlit?1.f:light});
        }
    };
    quad({{{-7,-2,-2},{-7,-2,2},{-7,2,2},{-7,2,-2}}},5/32.f,5/32.f,10/32.f,.8f);
    quad({{{-7,2,-2},{-7,2,2},{-7,-2,2},{-7,-2,-2}}},5/32.f,5/32.f,10/32.f,.8f);
    for(int i=0;i<4;++i) {
        matrix.rotate(90,1,0,0);
        quad({{{-8,-2,0},{8,-2,0},{8,2,0},{-8,2,0}}},.5f,0,5/32.f,.85f);
    }
}
inline void append(std::vector<Vertex> &mesh,const Flight &shot,Cell origin,float partial) {
    QMatrix4x4 matrix;
    QVector3D point;
    for(int i=0;i<3;++i) point[i]=float(std::lerp(shot.previous[i],shot.pos[i],partial)-origin[i]);
    matrix.translate(point);
    appendModel(mesh,matrix,std::lerp(shot.previousYaw,shot.yaw,partial),
                std::lerp(shot.previousPitch,shot.pitch,partial),shot.shake-partial);
}
}
