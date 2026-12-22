#pragma once
#include "armor_model.hpp"
#include "animals.hpp"

namespace AnimalModel {
using enum worldgen::AnimalKind;
inline constexpr const char *sheets[]={
    "entity/sheep/sheep","entity/sheep/sheep_fur","entity/pig/pig","entity/cow/cow","entity/chicken",
    "entity/rabbit/brown","entity/wolf/wolf","entity/horse/horse_white","entity/cow/mooshroom","entity/witch",
    "entity/zombie/zombie","entity/zombie/zombie_villager","blocks/fire_layer_0","blocks/fire_layer_1",
    "entity/spider/spider","entity/spider/cave_spider","entity/spider_eyes",
    "entity/skeleton/skeleton","entity/skeleton/wither_skeleton","items/bow_standby","entity/arrow"
};
static_assert(std::size(sheets)==Item::AnimalTileCount);
inline void load(auto &tiles,const auto &assets) {
    for(unsigned i=0;i<std::size(sheets);++i) {
        auto tile=assets.texture(sheets[i]);
        if((i==12 || i==13) && !tile.isNull()) tile=tile.copy(0,0,tile.width(),std::min(tile.height(),tile.width()));
        tiles[Item::AnimalTileFirst+i]=std::move(tile);
    }
}

struct Size {float width,height,shadow,deathAngle=90.f;};
inline std::optional<Size> remoteSize(int id,bool baby,bool wither) {
    if(!id) return Size{.6f,1.8f,.5f};
    const auto kind=worldgen::AnimalKind(id);
    switch(kind) {
    case Spider:return Size{1.4f,.9f,1.f,180.f}; // wc, bka
    case CaveSpider:return Size{.7f,.5f,.7f,180.f}; // vm, bil
    case Skeleton:return wither?Size{.72f,2.535f,.5f}:Size{.6f,1.8f,.5f}; // pk, wa.m
    default: break;
    }
    const auto t=Animals::traits(kind);
    if(!t.width) return {};
    const float scale=baby?.5f:1.f;
    return Size{t.width*scale,t.height*scale,t.width*scale*.5f};
}

inline void flames(std::vector<Vertex> &out,Vec feet,Cell origin,float yaw,float width,float height) {
    const float radians=yaw*std::numbers::pi_v<float>/180;
    const QVector3D right(trig(radians,true),0,trig(radians));
    const QVector3D back(-right.z(),0,right.x());
    const QVector3D base(feet[0]-origin[0],feet[1]-origin[1],feet[2]-origin[2]);
    for(float y=0,scale=width*1.4f; y<height; y+=scale*.7f,scale*=.9f) {
        int layer=int(std::round(y/(width*.8f)))&1;
        const auto center=base+QVector3D(0,y,0)+back*(scale*.12f);
        for(int i:{0,1,2,2,1,3}) {
            const int u=i&1,v=i>>1;
            const auto p=center+right*((u-.5f)*scale)+QVector3D(0,(1-v)*scale*1.4f,0);
            out.push_back({p.x(),p.y(),p.z(),float(u^layer),float(v),float(Item::FireTile+layer),1.f,-5.f});
        }
        if(scale<.03f) break;
    }
}

// bcr/bbs: use the ModelBox unwrap on the complete texture sheet, keeping
// one layer per sheet even when multiple model parts share a rectangle.
inline void append(std::vector<Vertex> &out,const AnimalPose &animal,Cell origin,QMatrix4x4 *grip=nullptr,
                   const std::array<int,4> &armor={-1,-1,-1,-1}) {
    QMatrix4x4 root;
    root.translate(float(animal.feet[0]-origin[0]),float(animal.feet[1]-origin[1]),float(animal.feet[2]-origin[2]));
    root.rotate(180.f-animal.yaw,0,1,0);
    root.scale(-1/16.f,-1/16.f,1/16.f);
    root.translate(0,-24,0);
    int sheet=0,wide=64,high=32;
    float material=-1.f;
    auto joint=[](QMatrix4x4 matrix,QVector3D pivot,float pitch,float yaw,float roll) {
        matrix.translate(pivot);
        matrix.rotate(roll,0,0,1);matrix.rotate(yaw,0,1,0);matrix.rotate(pitch,1,0,0);
        return matrix;
    };
    auto box=[&](QPoint uv,QVector3D pivot,QVector3D lo,int w,int h,int d,
                 float pitch=0,float yaw=0,float roll=0,float inflation=0,bool mirror=false) {
        auto model=joint(root,pivot,pitch,yaw,roll);
        const QVector3D size(w,h,d),expansion(inflation,inflation,inflation);
        const QVector3D min=lo-expansion,max=lo+size+expansion;
        for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
            int face=2*axis+(sign>0);
            // Model coordinates have their positive Y pointing down.
            auto tex=Skin::uv(uv,w,h,d,axis==0 && mirror?face^1:axis==1?face^1:face);
            const bool flip=(axis==0?sign<0:axis==1?false:sign>0)^mirror;
            QVector3D normal;
            normal[axis]=sign;
            normal=model.mapVector(normal).normalized();
            static const auto lampA=QVector3D(.2f,1,-.7f).normalized(),lampB=QVector3D(-.2f,1,.7f).normalized();
            const auto light=std::min(1.f,.4f+.6f*(std::max(0.f,QVector3D::dotProduct(normal,lampA))+
                                                   std::max(0.f,QVector3D::dotProduct(normal,lampB))));
            for(int i:{0,1,2,2,1,3}) {
                int u=i&1,v=i>>1;
                QVector3D p=min;
                if(sign>0) p[axis]=max[axis];
                if(u) p[axis==0?2:0]=max[axis==0?2:0];
                if(v) p[axis==1?2:1]=max[axis==1?2:1];
                auto pos=model.map(p);
                out.push_back({pos.x(),pos.y(),pos.z(),float(tex.x()+(u^flip)*tex.width())/wide,
                               float(tex.y()+v*tex.height())/high,float(Item::AnimalTileFirst+sheet),light,material});
            }
        }
    };
    auto stride=[&](bool reverse) {
        return Animals::degrees(trig(animal.limbPhase*.6662f,true)*1.4f*animal.limbAmount)*(reverse?-1:1);
    };
    auto quadrupedLegs=[&](int length) {
        for(int x:{-3,3}) for(int z:{-5,7})
            box({0,16},{float(x),float(24-length),float(z)},{-2,0,-2},4,length,4,stride((x<0)==(z<0)));
    };
    const float hp=animal.headPitch,hy=animal.headYaw;
    switch(animal.kind) {
    case Sheep: // bbw and bbv
        box({0,0},{0,6+9*animal.graze,-8},{-3,-4,-6},6,6,8,hp,hy);
        box({28,8},{0,5,2},{-4,-10,-7},8,16,6,90);
        quadrupedLegs(12);
        sheet=1;
        box({0,0},{0,6+9*animal.graze,-8},{-3,-4,-4},6,6,6,hp,hy,0,.6f);
        box({28,8},{0,5,2},{-4,-10,-7},8,16,6,90,0,0,1.75f);
        for(int x:{-3,3}) for(int z:{-5,7})
            box({0,16},{float(x),12,float(z)},{-2,0,-2},4,6,4,stride((x<0)==(z<0)),0,0,.5f);
        break;
    case Pig: // bbq
        sheet=2;
        box({0,0},{0,12,-6},{-4,-4,-8},8,8,8,hp,hy);
        box({16,16},{0,12,-6},{-2,0,-9},4,3,1,hp,hy);
        box({28,8},{0,11,2},{-5,-10,-7},10,16,8,90);
        quadrupedLegs(6);
        break;
    case Cow:case Mooshroom: // bbb
        sheet=animal.kind==Cow?3:8;
        box({0,0},{0,4,-8},{-4,-4,-6},8,8,6,hp,hy);
        for(int x:{-5,4}) box({22,0},{0,4,-8},{float(x),-5,-4},1,3,1,hp,hy);
        box({18,4},{0,5,2},{-6,-10,-7},12,18,10,90);
        box({52,0},{0,5,2},{-2,2,-8},4,6,1,90);
        quadrupedLegs(12);
        break;
    case Chicken: { // bba leaves the chick's head full size but offsets it.
        sheet=4;
        const auto adult=root;
        if(animal.baby) root.translate(0,5,2);
        box({0,0},{0,15,-4},{-2,-6,-2},4,6,3,hp,hy);
        box({14,0},{0,15,-4},{-2,-4,-4},4,2,2,hp,hy);
        box({14,4},{0,15,-4},{-1,-2,-3},2,2,2,hp,hy);
        if(animal.baby) {
            root=adult;
            root.scale(.5f);
            root.translate(0,24,0);
        }
        box({0,9},{0,16,0},{-3,-4,-3},6,8,6,90);
        box({26,0},{-2,19,1},{-1,0,-3},3,5,3,stride(false));
        box({26,0},{1,19,1},{-1,0,-3},3,5,3,stride(true));
        box({24,13},{-4,13,0},{0,0,-3},1,4,6,0,0,Animals::degrees(animal.flap));
        box({24,13},{4,13,0},{-1,0,-3},1,4,6,0,0,-Animals::degrees(animal.flap));
        break;
    }
    case Rabbit: // bbu adult rest pose
        sheet=5;
        root.scale(.6f);
        root.translate(0,16,0);
        box({0,0},{0,19,8},{-3,-2,-10},6,5,10,-20);
        box({32,0},{0,16,-1},{-2.5f,-4,-5},5,4,5,hp,hy);
        box({52,0},{0,16,-1},{-2.5f,-9,-1},2,5,1,hp,hy-15);
        box({58,0},{0,16,-1},{.5f,-9,-1},2,5,1,hp,hy+15);
        box({32,9},{0,16,-1},{-.5f,-2.5f,-5.5f},1,1,1,hp,hy);
        box({52,6},{0,20,7},{-1.5f,-1.5f,0},3,3,2,-20);
        for(int sign:{-1,1}) {
            box({sign>0?26:8,24},{sign*3.f,17.5f,3.7f},{-1,5.5f,-3.7f},2,1,7,50*animal.hop);
            box({sign>0?30:16,15},{sign*3.f,17.5f,3.7f},{-1,0,0},2,4,5,-20+50*animal.hop);
            box({sign>0?8:0,15},{sign*3.f,17,-1},{-1,0,-1},2,7,2,-10-40*animal.hop);
        }
        break;
    case Wolf: // bcm
        sheet=6;
        box({0,0},{-1,13.5f,-7},{-3,-3,-2},6,6,4,hp,hy);
        box({16,14},{-1,13.5f,-7},{-3,-5,0},2,2,1,hp,hy);
        box({16,14},{-1,13.5f,-7},{1,-5,0},2,2,1,hp,hy);
        box({0,10},{-1,13.5f,-7},{-1.5f,0,-5},3,3,4,hp,hy);
        box({18,14},{0,14,2},{-4,-2,-3},6,9,6,90);
        box({21,0},{-1,14,-3},{-4,-3,-3},8,6,7,90);
        for(float x:{-2.5f,.5f}) for(float z:{-4.f,7.f})
            box({0,18},{x,16,z},{-1,0,-1},2,8,2,stride((x<0)==(z<0)));
        box({9,18},{-1,12,8},{-1,0,-1},2,8,2,55,stride(false)*.45f);
        break;
    case Horse: // bbh, neutral adult pose without tack
        sheet=7;wide=128;high=128;
        box({0,34},{0,11,9},{-5,-8,-19},10,10,24);
        box({0,0},{0,4,-10},{-2.5f,-10,-1.5f},5,5,7,30);
        box({24,18},{0,4,-10},{-2,-10,-7},4,3,6,30);
        box({24,27},{0,4,-10},{-2,-7,-6.5f},4,2,5,30);
        box({0,12},{0,4,-10},{-2.05f,-9.8f,-2},4,14,8,30);
        for(int sign:{-1,1}) {
            box({0,0},{0,4,-10},{sign>0?.45f:-2.45f,-12,4},2,3,1,30);
            int hind=sign>0?78:96,front=sign>0?44:60;
            float x=sign>0?-2.5f:-1.5f,fx=sign>0?-1.9f:-1.1f;
            const float rearSwing=stride(sign<0),frontSwing=-rearSwing;
            box({hind,29},{sign*4.f,9,11},{x,-2,-2.5f},4,9,5,rearSwing);
            box({hind,43},{sign*4.f,9,11},{x+.5f,7,-1.5f},3,5,3,rearSwing);
            box({hind,51},{sign*4.f,9,11},{x,12.1f,-2},4,3,4,rearSwing);
            box({front,29},{sign*4.f,9,-8},{fx,-1,-2.1f},3,8,4,frontSwing);
            box({front,41},{sign*4.f,9,-8},{fx,7,-1.6f},3,5,3,frontSwing);
            box({front,51},{sign*4.f,9,-8},{fx-.5f,12.1f,-2.1f},4,3,4,frontSwing);
        }
        box({44,0},{0,3,14},{-1,-1,0},2,2,3,-25);
        box({38,7},{0,3,14},{-1.5f,-2,3},3,4,7,-25);
        break;
    case Witch: // bck/bci
        sheet=9;high=128;
        root.translate(0,3,0);
        box({0,0},{},{-4,-10,-4},8,10,8);
        box({24,0},{0,-2,0},{-1,-1,-6},2,4,2);
        box({0,0},{0,-2,0},{0,3,-6.75f},1,1,1,0,0,0,-.25f);
        box({16,20},{},{-4,0,-3},8,12,6);
        box({0,38},{},{-4,0,-3},8,18,6,0,0,0,.5f);
        for(int x:{-2,2}) box({0,22},{float(x),12,0},{-2,0,-2},4,12,4,stride(x<0));
        for(int x:{-8,4}) box({44,22},{0,3,-1},{float(x),-2,-2},4,8,4,-43);
        box({40,38},{0,3,-1},{-4,2,-2},8,4,4,-43);
        box({0,64},{-5,-10.03125f,-5},{0,0,0},10,2,10);
        box({0,76},{-3.25f,-14.03f,-3},{0,0,0},7,4,7,-3,0,1.5f);
        box({0,87},{-1.5f,-18.03f,-1},{0,0,0},4,4,4,-9,0,4.5f);
        box({0,95},{.25f,-20.03f,1},{0,0,0},1,2,1,-21,0,10.5f,.25f);
        break;
    case Spider:case CaveSpider: { // bce, bka, bil, blf
        constexpr float pi=std::numbers::pi_v<float>;
        sheet=animal.kind==Spider?14:15;
        const float scale=animal.kind==Spider?1.f:.7f;
        root.translate(0,24,0);
        root.scale(scale);
        root.translate(0,-24.125f,0); // bjo's -1.5078125 in world units, after scaling
        material=-16.f-(Item::AnimalTileFirst+16); // Additive eyes on the same UVs.
        box({32,4},{0,15,-3},{-4,-4,-8},8,8,8,hp,hy);
        box({0,0},{0,15,0},{-3,-3,-3},6,6,6);
        box({0,12},{0,15,9},{-5,-4,-6},10,8,12);
        constexpr float angle[]{2.f,1.f,-1.f,-2.f};
        for(int row=0;row<4;++row) {
            const float phase=animal.limbPhase*.6662f, offset=pi*.5f*(row==1?2:row==2?1:row);
            const float yaw=angle[row]*pi/8-trig(phase*2+offset,true)*.4f*animal.limbAmount;
            const float roll=(row==0 || row==3?-pi/4:-pi/4*.74f)+std::abs(trig(phase+offset)*.4f)*animal.limbAmount;
            for(int side:{-1,1})
                box({18,0},{side*4.f,15,float(2-row)},{side<0?-15.f:-1.f,-1,-1},16,2,2,0,
                    Animals::degrees(-side*yaw),Animals::degrees(-side*roll));
        }
        break;
    }
    case Skeleton: { // bca / bcn / bbj / bjx; the equipment follows bky.
        sheet=animal.witherSkeleton?18:17;
        const float scale=animal.witherSkeleton?1.2f:1.f;
        root.translate(0,24,0);
        root.scale(scale);
        root.translate(0,-24.125f,0);
        box({0,0},{},{-4,-8,-4},8,8,8,hp,hy);
        box({32,0},{},{-4,-8,-4},8,8,8,hp,hy,0,.5f);
        constexpr float pi=std::numbers::pi_v<float>;
        const float swing=trig(animal.swing*pi),ease=trig((1-(1-animal.swing)*(1-animal.swing))*pi);
        const float twist=trig(std::sqrt(animal.swing)*pi*2)*.2f;
        box({16,16},{},{-4,0,-2},8,12,4,0,Animals::degrees(twist));
        const float sway=trig(animal.age*.09f,true)*.05f+.05f, idle=trig(animal.age*.067f)*.05f;
        auto armorJoint=[&](QVector3D p,float a=0,float y=0,float r=0) {
            auto m=joint(root,p,a,y,r);m.scale(16.f);return m;
        };
        ArmorModel::append(out,armorJoint({},hp,hy),armor[Armor::Helmet],ArmorModel::Head,{0,-4,0});
        ArmorModel::append(out,armorJoint({},hp,hy),armor[Armor::Helmet],ArmorModel::Hat,{0,-4,0});
        ArmorModel::append(out,armorJoint({},0,Animals::degrees(twist)),armor[Armor::Chestplate],ArmorModel::Body,{0,6,0});
        ArmorModel::append(out,armorJoint({},0,Animals::degrees(twist)),armor[Armor::Leggings],ArmorModel::Waist,{0,6,0});
        for(int side:{-1,1}) {
            const QVector3D shoulder(side*5*trig(twist,true),2,-side*5*trig(twist));
            const float pitch=Animals::degrees(-pi/2-swing*1.2f+ease*.4f-side*idle)+(animal.witherSkeleton?hp:0);
            const float yaw=animal.witherSkeleton?hy+Animals::degrees(side*.1f+(side>0?.4f:0)):
                Animals::degrees(side*(.1f-swing*.6f));
            const float roll=Animals::degrees(-side*sway);
            // bcn overrides the biped arm angles after applying its swing pivots.
            box({40,16},shoulder,{-1,-2,-1},2,12,2,pitch,yaw,roll,0,side>0);
            const QVector3D hip(side*2.f,12,.1f);
            box({0,16},hip,{-1,0,-1},2,12,2,stride(side>0),0,0,0,side>0);
            ArmorModel::append(out,armorJoint(shoulder,pitch,yaw,roll),armor[Armor::Chestplate],
                               ArmorModel::Arm,{float(side),4,0},side>0);
            auto leg=armorJoint({side*1.9f,12,.1f},stride(side>0));
            ArmorModel::append(out,leg,armor[Armor::Leggings],ArmorModel::Leg,{0,6,0},side>0);
            ArmorModel::append(out,leg,armor[Armor::Boots],ArmorModel::Boot,{0,6,0},side>0);
            if(side<0 && grip) {
                *grip=armorJoint(shoulder,pitch,yaw,roll);
                grip->translate(-.0625f,.4375f,.0625f);
            }
        }
        break;
    }
    case Zombie: { // bcn / bbj, or bcj for a zombie villager
        sheet=animal.villager?11:10;high=64;
        const auto adult=root;
        if(animal.baby) {root.scale(.75f);root.translate(0,16,0);}
        if(animal.villager) {
            box({0,32},{},{-4,-10,-4},8,10,8,hp,hy);
            box({24,32},{},{-1,-3,-6},2,4,2,hp,hy);
        } else box({0,0},{},{-4,-8,-4},8,8,8,hp,hy);
        root=adult;
        if(animal.baby) {root.scale(.5f);root.translate(0,24,0);}
        box({32,0},{},{-4,-8,-4},8,8,8,hp,hy,0,.5f);
        box({16,16},{},{-4,0,-2},8,12,4);
        const float pi=std::numbers::pi_v<float>;
        const float swing=trig(animal.swing*pi),ease=trig((1-(1-animal.swing)*(1-animal.swing))*pi);
        const float arm=-pi/2-swing*1.2f+ease*.4f;
        const float roll=trig(animal.age*.09f,true)*.05f+.05f;
        const float pitch=trig(animal.age*.067f)*.05f;
        for(int side:{-1,1}) {
            box({40,16},{side*5.f,2,0},{side<0?-3.f:-1.f,-2,-2},4,12,4,
                Animals::degrees(arm-side*pitch),Animals::degrees(side*(.1f-swing*.6f)),
                Animals::degrees(-side*roll),0,side>0);
            box({0,16},{side*1.9f,12,0},{-2,0,-2},4,12,4,stride(side>0),0,0,0,side>0);
        }
        break;
    }
    }
}
}
