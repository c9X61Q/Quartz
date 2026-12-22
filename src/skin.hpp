#pragma once
#include <QImageReader>
#include <QPainter>
#include <QMatrix4x4>
#include <QSaveFile>
#include "hand.hpp"

// PlayerModel / ModelBox in 1.8.9: the outer rectangles are independent
// layers, and the left limbs on legacy skins mirror the right limbs.
class Skin {
public:
    enum Part {Head,Body,RightArm,LeftArm,RightLeg,LeftLeg};
    static constexpr std::array<int,6> modelPartBits{6,1,3,2,5,4}; // wo / watcher 10
    struct Layout { QPoint base,outer; int w,h,d; };
    static constexpr int firstTile=34;
    static constexpr int tile(Part part,int face,bool outer=false) {
        return firstTile+12*part+6*outer+face;
    }
    static constexpr Layout parts[]={
        {{0,0},{32,0},8,8,8}, {{16,16},{16,32},8,12,4},
        {{40,16},{40,32},4,12,4}, {{32,48},{48,48},4,12,4},
        {{0,16},{0,32},4,12,4}, {{16,48},{0,48},4,12,4}
    };
    static constexpr int capeTile=106,shadowTile=112,totalTiles=Item::TotalTiles;
    QImage pixels,cape;
    static QImage readCape(const QString &path) {
        QImageReader reader(path,"png");
        auto size=reader.size();
        if(size.width()<64 || size.width()>1024 || size.width()!=2*size.height()) return {};
        return reader.read().scaled(64,32,Qt::IgnoreAspectRatio,Qt::FastTransformation).convertToFormat(QImage::Format_ARGB32);
    }
    bool slim=false;
    static constexpr bool arm(Part part) {return part==RightArm || part==LeftArm;}
    static Layout layout(Part part,bool slim) {
        auto result=parts[part];
        if(slim && arm(part)) result.w=3;
        return result;
    }
    static QImage read(const QString &path) {
        QImageReader reader(path,"png");
        if(!valid(reader.size())) return {};
        return reader.read().convertToFormat(QImage::Format_ARGB32);
    }
    static bool valid(QSize size) {
        return size==QSize(64,32) || size==QSize(64,64);
    }
    static QRect uv(QPoint p,int w,int h,int d,int face) {
        // negative X, positive X, bottom, top, front, back
        const QRect boxes[]={{d+w,d,d,h},{0,d,d,h},{d+w,0,w,d},{d,0,w,d},{d,d,w,h},{2*d+w,d,w,h}};
        return boxes[face].translated(p);
    }
    QImage face(Part part,int face,bool outer=false) const {
        auto layout=Skin::layout(part,slim);
        const bool legacy=pixels.height()==32;
        const bool mirror=legacy && (part==LeftArm || part==LeftLeg);
        if(legacy && outer && part!=Head) {
            QImage transparent(4,4,QImage::Format_ARGB32);
            transparent.fill(Qt::transparent);
            return transparent;
        }
        if(mirror) layout=parts[part==LeftArm?RightArm:RightLeg];
        auto image=pixels.copy(uv(outer?layout.outer:layout.base,layout.w,layout.h,layout.d,
                                  mirror && face<2?1-face:face));
        if(mirror) image=image.mirrored(true,false);
        if(!outer) for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x)
            image.setPixel(x,y,image.pixel(x,y)|0xff000000);
        // Older launchers sometimes stored an entirely opaque legacy hat.
        if(legacy && outer && part==Head) {
            bool opaque=true;
            for(int y=0;y<16 && opaque;++y) for(int x=32;x<64;++x)
                if(qAlpha(pixels.pixel(x,y))<128) {opaque=false;break;}
            if(opaque) image.fill(Qt::transparent);
        }
        return image;
    }
    void preview(QPainter &p,QPoint center,int zoom,const std::array<bool,6> &outer) const {
        auto part=[&](Part part,int x,int y) {
            auto data=layout(part,slim);
            QRect area(center+QPoint(x*zoom,y*zoom),QSize(data.w*zoom,data.h*zoom));
            p.drawImage(area,face(part,4));
            if(outer[part]) p.drawImage(area.adjusted(-1,-1,1,1),face(part,4,true));
        };
        part(Head,-4,0); part(Body,-4,8);
        part(RightArm,slim?-7:-8,8); part(LeftArm,4,8);
        part(RightLeg,-4,20); part(LeftLeg,0,20);
    }
    template<class Tiles> void upload(Tiles &textures) const {
        uploadFaces(textures,firstTile);
        if(!cape.isNull()) {
            for(int f=0;f<6;++f) textures[capeTile+f]=cape.copy(uv({0,0},10,16,1,f));
        } else {
            QImage transparent(1,1,QImage::Format_ARGB32);
            transparent.fill(Qt::transparent);
            for(int f=0;f<6;++f) textures[capeTile+f]=transparent;
        }
    }
    template<class Tiles> void uploadFaces(Tiles &textures,int first) const {
        for(int part=0;part<6;++part) for(int faceIndex=0;faceIndex<6;++faceIndex)
            for(bool outer:{false,true})
                textures[first+tile(Part(part),faceIndex,outer)-firstTile]=face(Part(part),faceIndex,outer);
    }
    static void box(std::vector<Vertex> &out,QMatrix4x4 matrix,Part part,
                    float inflation,bool outer,bool slim=false,int first=firstTile) {
        auto dims=layout(part,slim);
        cuboid(out,matrix,{(dims.w*.5f+inflation)/16,(dims.h*.5f+inflation)/16,(dims.d*.5f+inflation)/16},
               first+tile(part,0,outer)-firstTile);
    }
    static void cuboid(std::vector<Vertex> &out,const QMatrix4x4 &matrix,QVector3D half,int firstFace) {
        static const QVector3D light0=QVector3D(.2f,1,-.7f).normalized();
        static const QVector3D light1=QVector3D(-.2f,1,.7f).normalized();
        for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
            int face=axis*2+(sign>0);
            QVector3D normal;
            normal[axis]=sign;
            normal=matrix.mapVector(normal).normalized();
            // avc.b(): ambient plus the two entity lights in world space.
            auto cosine=[&](QVector3D light){return std::max(0.f,QVector3D::dotProduct(normal,light));};
            float brightness=std::min(1.f,.4f+.6f*(cosine(light0)+cosine(light1)));
            for(int k:{0,1,2,2,1,3}) {
                int u=k&1,v=k>>1;
                QVector3D pt;
                pt[axis]=half[axis]*sign;
                pt[axis==0?2:0]=(2*u-1)*half[axis==0?2:0];
                pt[axis==1?2:1]=(1-2*v)*half[axis==1?2:1];
                // bcr/bbs UVs after converting from model X left, Y down.
                int mirrored=axis==0?sign>0:axis==1 || sign<0;
                auto world=matrix.map(pt);
                out.push_back({world.x(),world.y(),world.z(),float(u^mirrored),
                    float(v),float(firstFace+face),brightness});
            }
        }
    }
};
