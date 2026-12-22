#pragma once
#include "view.hpp"
#include <QMatrix4x4>
#include <algorithm>

namespace GuardianAppearance {
// bcr: six faces from the original model texture rather than a screen sprite.
struct Face {
    std::array<QVector3D,4> p;
    std::array<QVector2D,4> uv;
    float depth;
};
inline void box(std::vector<Face> &faces,const QMatrix4x4 &m,QVector3D eye,
                QVector3D lo,QVector3D size,int u,int v,bool mirror=false) {
    const auto hi=lo+size;
    const auto [x0,x1]=mirror?std::pair(hi.x(),lo.x()):std::pair(lo.x(),hi.x());
    const float y0=lo.y(),y1=hi.y(),z0=lo.z(),z1=hi.z();
    std::array<QVector3D,8> p{{{x0,y0,z0},{x1,y0,z0},{x1,y1,z0},{x0,y1,z0},
                              {x0,y0,z1},{x1,y0,z1},{x1,y1,z1},{x0,y1,z1}}};
    for(auto &point:p) point=m.map(point/16);
    constexpr int indices[6][4]{{5,1,2,6},{0,4,7,3},{5,4,0,1},{2,3,7,6},{1,0,3,2},{4,5,6,7}};
    const float w=size.x(),h=size.y(),d=size.z();
    const float bounds[6][4]{{u+d+w,v+d,u+2*d+w,v+d+h},{float(u),v+d,u+d,v+d+h},
                             {u+d,float(v),u+d+w,v+d},{u+d+w,v+d,u+d+2*w,float(v)},
                             {u+d,v+d,u+d+w,v+d+h},{u+2*d+w,v+d,u+2*d+2*w,v+d+h}};
    for(int i=0;i<6;++i) {
        Face face;
        const auto [l,t,r,b]=bounds[i];
        const QVector2D uv[4]{{r/64,t/64},{l/64,t/64},{l/64,b/64},{r/64,b/64}};
        for(int j=0;j<4;++j) {
            const int k=mirror?3-j:j;
            face.p[j]=p[indices[i][k]];
            face.uv[j]=uv[k];
        }
        const auto center=(face.p[0]+face.p[2])*.5f;
        const auto normal=QVector3D::crossProduct(face.p[1]-face.p[0],face.p[2]-face.p[0]);
        if(QVector3D::dotProduct(normal,eye-center)<=0) continue;
        face.depth=(center-eye).lengthSquared();
        faces.push_back(face);
    }
}
inline void append(std::vector<Vertex> &out,QVector3D feet,QVector3D eye,Vec worldFeet,
                   float yaw,float pitch,float life,float partial,float tailPhase,float face) {
    // bdz and bjl/bjc: camera-relative root, followed by the living model's
    // own 180-degree yaw, inverted axes, elder scale and model origin.
    QMatrix4x4 m;
    m.translate(feet);
    m.translate(0,1.8f,0);
    m.rotate(180-yaw,0,1,0);
    m.rotate(60-150*life-pitch,1,0,0);
    m.translate(0,-.4f,-1.5f);
    m.scale(.42553192f);
    m.rotate(180,0,1,0);
    m.scale(-2.35f,-2.35f,2.35f);
    m.translate(0,-1.5078125f,0);

    std::vector<Face> faces;
    faces.reserve(80);
    auto add=[&](const QMatrix4x4 &matrix,QVector3D p,QVector3D size,int u,int v,bool mirror=false) {
        box(faces,matrix,eye,p,size,u,v,mirror);
    };
    add(m,{-6,10,-8},{12,12,16},0,0);
    add(m,{-8,10,-6},{2,12,12},0,28);
    add(m,{6,10,-6},{2,12,12},0,28,true);
    add(m,{-6,8,-6},{12,2,12},16,40);
    add(m,{-6,22,-6},{12,2,12},16,40);
    constexpr int x[]{0,0,8,-8,-8,8,8,-8,0,0,8,-8};
    constexpr int y[]{-8,-8,-8,-8,0,0,0,0,8,8,8,8};
    constexpr int z[]{8,-8,0,0,-8,-8,8,8,8,-8,0,0};
    constexpr float rx[]{1.75f,.25f,0,0,.5f,.5f,.5f,.5f,1.25f,.75f,0,0};
    constexpr float ry[]{0,0,0,0,.25f,1.75f,1.25f,.75f,0,0,0,0};
    constexpr float rz[]{0,0,.25f,1.75f,0,0,0,0,0,0,.75f,1.25f};
    for(int i=0;i<12;++i) {
        const float sway=1+trig(partial*1.5f+i,true)*.01f;
        auto spine=m;
        spine.translate(x[i]*sway/16,(16+y[i]*sway)/16,z[i]*sway/16);
        spine.rotate(rz[i]*180,0,0,1);spine.rotate(ry[i]*180,0,1,0);spine.rotate(rx[i]*180,1,0,0);
        add(spine,{-1,-4.5f,-1},{2,9,2},0,0);
    }
    // bbg's eye tracks the camera entity from the virtual elder at (0,0,0).
    const auto horizontal=std::hypot(worldFeet[0],worldFeet[2]);
    const double dot=horizontal>0?-worldFeet[0]/horizontal:0;
    auto pupil=m;
    pupil.translate(float(std::copysign(2*std::sqrt(std::abs(dot)),dot))/16,
                    worldFeet[1]+1.62>1?.0f:.0625f,-8.25f/16);
    add(pupil,{-1,15,0},{2,2,1},8,0);

    auto tail=m;
    const float bend=trig(tailPhase)*180;
    tail.rotate(bend*.05f,0,1,0);
    add(tail,{-2,14,7},{4,4,8},40,0);
    tail.translate(-1.5f/16,.5f/16,14.f/16);tail.rotate(bend*.1f,0,1,0);
    add(tail,{0,14,0},{3,3,7},0,54);
    tail.translate(.5f/16,.5f/16,6.f/16);tail.rotate(bend*.15f,0,1,0);
    add(tail,{0,14,0},{2,2,6},41,32);
    add(tail,{1,10.5f,3},{1,9,9},25,19);
    std::ranges::sort(faces,[](const Face &a,const Face &b){return a.depth>b.depth;});
    for(const auto &f:faces) for(int i:{0,1,2,0,2,3}) {
        const auto p=f.p[i];
        out.push_back({p.x(),p.y(),p.z(),f.uv[i].x(),f.uv[i].y(),float(Item::GuardianElderTile),1,face});
    }
}
}
