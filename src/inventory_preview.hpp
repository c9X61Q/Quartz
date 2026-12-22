#pragma once
#include "player_model.hpp"
#include "item_glint.hpp"
#include <QPainter>
#include <limits>

// The menu draws through QPainter, so rasterize the same model and textures
// used by the world renderer into the small player viewport. Depth testing
// keeps the held object and outer skin layers aligned while the head turns.
inline void paintPlayerPreview(QPainter &p,QRect viewport,QPoint pointer,PlayerPose pose,
                               const ItemDisplay &display,const std::vector<Vertex> &held,
                               const auto &textures,const ArmorModel::Textures &armorTextures) {
    int zoom=std::clamp(qRound(std::abs(p.transform().m11())),1,4);
    int w=viewport.width()*zoom,h=viewport.height()*zoom;
    QImage image(w,h,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    std::vector<float> depth(w*h,-std::numeric_limits<float>::infinity());
    float horizontal=std::atan((viewport.center().x()-pointer.x())/40.f);
    float vertical=std::atan((viewport.bottom()-50-pointer.y())/40.f);
    pose.bodyYaw=horizontal*20;
    pose.headYaw=horizontal*40;
    pose.pitch=-vertical*20;
    std::vector<Vertex> vertices;
    const auto model=PlayerModel::sample({},pose);
    model.append(vertices,pose,display,held);
    model.appendArrows(vertices,pose);
    QMatrix4x4 projection;
    projection.translate(w*.5f,h-zoom,0);
    projection.scale(30*zoom,-30*zoom,1);
    projection.rotate(vertical*20,1,0,0);
    for(auto &v:vertices) {
        auto pt=projection.map(QVector3D(v.x,v.y,v.z));
        v.x=pt.x();v.y=pt.y();v.z=pt.z();
    }
    auto edge=[](const Vertex &a,const Vertex &b,float x,float y) {
        return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
    };
    const int glintTime=ItemGlint::millis();
    for(std::size_t i=0;i+2<vertices.size();i+=3) {
        const auto &a=vertices[i],&b=vertices[i+1],&c=vertices[i+2];
        float area=edge(a,b,c.x,c.y);
        if(std::abs(area)<1e-5f) continue;
        int tile=int(a.layer);
        const auto &tex=tile>=ArmorModel::firstTile && tile<ArmorModel::tileEnd?
            armorTextures[tile-ArmorModel::firstTile]:textures[tile];
        if(tex.isNull()) continue;
        int x0=std::clamp(int(std::floor(std::min({a.x,b.x,c.x}))),0,w-1);
        int x1=std::clamp(int(std::ceil(std::max({a.x,b.x,c.x}))),0,w-1);
        int y0=std::clamp(int(std::floor(std::min({a.y,b.y,c.y}))),0,h-1);
        int y1=std::clamp(int(std::ceil(std::max({a.y,b.y,c.y}))),0,h-1);
        for(int y=y0;y<=y1;++y) {
            auto *row=reinterpret_cast<QRgb*>(image.scanLine(y));
            for(int x=x0;x<=x1;++x) {
                float u=edge(b,c,x+.5f,y+.5f)/area;
                float v=edge(c,a,x+.5f,y+.5f)/area;
                float t=1-u-v;
                if(u<0 || v<0 || t<0) continue;
                float z=u*a.z+v*b.z+t*c.z;
                auto &nearest=depth[y*w+x];
                if(z<=nearest) continue;
                const float su=u*a.u+v*b.u+t*c.u,sv=u*a.v+v*b.v+t*c.v;
                int tx=std::clamp(int(su*tex.width()),0,tex.width()-1);
                int ty=std::clamp(int(sv*tex.height()),0,tex.height()-1);
                auto color=tex.pixel(tx,ty);
                if(qAlpha(color)<128) continue;
                float light=a.light;
                auto lit=qRgb(qRound(qRed(color)*light),qRound(qGreen(color)*light),qRound(qBlue(color)*light));
                row[x]=tile==Item::ExperienceBottle?ItemGlint::shade(textures[Item::ItemGlintTile],lit,su,sv,glintTime):lit;
                nearest=z;
            }
        }
    }
    p.drawImage(viewport,image);
}
