#pragma once
#include "armor.hpp"
#include "skin.hpp"
#include <QPainter>

namespace ArmorModel {
enum Box {Head,Hat,Body,Arm,Boot,Waist,Leg,BoxCount};
struct Layout {QPoint origin; int w,h,d,layer;};
inline constexpr Layout layouts[]={
    {{0,0},8,8,8,1}, {{32,0},8,8,8,1}, {{16,16},8,12,4,1},
    {{40,16},4,12,4,1}, {{0,16},4,12,4,1}, {{16,16},8,12,4,2}, {{0,16},4,12,4,2}
};
inline constexpr int firstTile=Item::ArmorTileFirst,layerCount=5*2,tileEnd=firstTile+layerCount;
static_assert(tileEnd<=2*Item::atlasBankSize);
inline constexpr bool inWorldAtlas=Item::TotalTiles>=tileEnd;
using Textures=std::array<QImage,layerCount>;

constexpr int tile(int material,int layer) {return firstTile+material*2+layer-1;}

// yj / bkn: the leather base gets the default color, while the overlay is white.
inline QImage leather(QImage base,QImage overlay) {
    base=base.convertToFormat(QImage::Format_ARGB32);
    for(int y=0;y<base.height();++y) for(int x=0;x<base.width();++x) {
        QRgb px=base.pixel(x,y);
        base.setPixel(x,y,qRgba(qRed(px)*160/255,qGreen(px)*101/255,qBlue(px)*64/255,qAlpha(px)));
    }
    QPainter painter(&base);
    painter.drawImage(base.rect(),overlay);
    painter.end();
    return base;
}

template<class Assets>
Textures load(const Assets &assets) {
    Textures result;
    for(int material=0;material<5;++material) for(int layer:{1,2}) {
        QByteArray path="models/armor/"+QByteArray(Armor::textureNames[material])+"_layer_"+QByteArray::number(layer);
        auto sheet=assets.texture(path);
        if(material==Armor::Leather) sheet=leather(sheet,assets.texture(path+"_overlay"));
        result[tile(material,layer)-firstTile]=sheet;
    }
    return result;
}

inline void append(std::vector<Vertex> &mesh,QMatrix4x4 joint,int material,Box box,
                   QVector3D center,bool mirror=false) {
    if(material<0) return;
    const auto &layout=layouts[box];
    const float inflation=box==Hat?1.5f:layout.layer==2?.5f:1.f;
    const QVector3D half(layout.w*.5f+inflation,layout.h*.5f+inflation,layout.d*.5f+inflation);
    joint.translate(center/16);
    joint.scale(mirror?1:-1,-1,1);
    const auto first=mesh.size();
    Skin::cuboid(mesh,joint,half/16,0);
    // Skin::cuboid emits six vertices per face with face-local UVs. ModelBiped
    // maps each face to a rectangle on the same 64x32 armor sheet.
    for(int face=0;face<6;++face) {
        const auto uv=Skin::uv(layout.origin,layout.w,layout.h,layout.d,face);
        for(int index=0;index<6;++index) {
            auto &vertex=mesh[first+face*6+index];
            vertex.u=(uv.x()+vertex.u*uv.width())/64;
            vertex.v=(uv.y()+vertex.v*uv.height())/32;
            vertex.layer=tile(material,layout.layer);
        }
    }
}
}
