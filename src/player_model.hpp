#pragma once
#include "armor_model.hpp"
#include "player_arrows.hpp"

struct PlayerPose {
    float bodyYaw=0,headYaw=0,pitch=0;
    float walkPhase=0,walkAmount=0,age=0,swing=0;
    float capeLift=0,capeSide=0;
    bool crouched=false,blocking=false,drawingBow=false,slim=false,hasCape=false,remote=false,spectator=false;
    int heldItem=0;
    int attachedArrows=0;
    std::int32_t entityId=0;
    std::array<bool,6> layers{};
    // Helmet, chestplate, leggings and boots, using Armor::Material indices.
    std::array<int,4> armor{-1,-1,-1,-1};
};

struct PlayerModel {
    QMatrix4x4 root,head,body,rightArm,leftArm,rightLeg,leftLeg,cape,grip;

    // bjl, bln, bbj, bbr and bct. Keep the original model axes (X left,
    // Y down) through the pivots, including the item layer's attachment.
    static PlayerModel sample(QVector3D feet,const PlayerPose &p) {
        constexpr float pi=std::numbers::pi_v<float>, unit=1.f/16,deg=180/pi;
        PlayerModel model;
        auto &root=model.root;
        root.translate(feet);
        if(p.crouched && p.remote) root.translate(0,-.125f,0);
        root.rotate(180-p.bodyYaw,0,1,0);
        root.scale(-.9375f,-.9375f,.9375f);
        root.translate(0,-1.5078125f,0);
        auto torsoRoot=root;
        if(p.crouched) torsoRoot.translate(0,.2f,0);

        auto joint=[&](QVector3D offset,float pitch,float yaw=0,float roll=0) {
            auto m=torsoRoot;
            m.translate(offset*unit);
            m.rotate(roll*deg,0,0,1);
            m.rotate(yaw*deg,0,1,0);
            m.rotate(pitch*deg,1,0,0);
            return m;
        };
        const float phase=p.walkPhase*.6662f;
        const float walk=p.walkAmount*trig(phase,true),otherWalk=p.walkAmount*trig(phase+pi,true);
        const float swing=std::max(0.f,p.swing);
        const float twist=trig(std::sqrt(swing)*pi*2)*.2f;
        float relax=1-swing;
        relax*=relax;relax*=relax;
        const float strike=trig((1-relax)*pi);
        const float pitch=p.pitch/deg;
        const float rightShoulderX=-5*trig(twist,true),rightShoulderZ=5*trig(twist);
        const float sway=trig(p.age*.09f,true)*.05f+.05f, idle=trig(p.age*.067f)*.05f;
        const int held=p.blocking?3:p.heldItem?1:0;
        float right=otherWalk;
        if(held) right=right*.5f-pi/10*held;
        right-=float(strike*1.2+trig(swing*pi)*-(pitch-.7f)*.75f);
        right+=(p.crouched?.4f:0)+idle;
        float rightYaw=(p.blocking?-pi/6:0)+3*twist;
        float rightRoll=sway-trig(swing*pi)*.4f;
        float left=walk+twist+(p.crouched?.4f:0)-idle,leftYaw=twist;
        if(p.drawingBow) {
            // bbj aimedBow replaces both shoulder rotations; cosmetic and
            // armor layers use the same joints, as does the held-item grip.
            const float headYaw=std::remainder(p.headYaw-p.bodyYaw,360.f)/deg;
            rightYaw=headYaw-.1f;
            leftYaw=headYaw+.5f;
            right=-pi/2+pitch+idle;
            left=-pi/2+pitch-idle;
            rightRoll=sway;
        }
        const float shoulderY=p.slim?2.5f:2.f;

        model.head=joint({0,p.crouched?1.f:0,0},pitch,std::remainder(p.headYaw-p.bodyYaw,360.f)/deg);
        model.body=joint({},p.crouched?.5f:0,twist);
        model.rightArm=joint({rightShoulderX,shoulderY,rightShoulderZ},right,rightYaw,rightRoll);
        model.leftArm=joint({-rightShoulderX,shoulderY,-rightShoulderZ},left,leftYaw,-sway);
        model.rightLeg=joint({-1.9f,p.crouched?9.f:12.f,p.crouched?4.f:.1f},walk*1.4f);
        model.leftLeg=joint({1.9f,p.crouched?9.f:12.f,p.crouched?4.f:.1f},otherWalk*1.4f);

        model.cape=root;
        model.cape.translate(0,0,.125f);
        model.cape.rotate(6+p.capeLift+(p.crouched?25.f:0.f),1,0,0);
        model.cape.rotate(p.capeSide*.5f,0,0,1);
        model.cape.rotate(-p.capeSide*.5f+180,0,1,0);

        // bky: ModelPlayer postRenderArm uses its pivot without the mesh's
        // crouch offset; Alex moves the grip one pixel towards the body.
        model.grip=root;
        model.grip.translate((rightShoulderX+int(p.slim))*unit,shoulderY*unit,rightShoulderZ*unit);
        model.grip.rotate(rightRoll*deg,0,0,1);
        model.grip.rotate(rightYaw*deg,0,1,0);
        model.grip.rotate(right*deg,1,0,0);
        model.grip.translate(-unit,7*unit,unit);
        if(p.crouched) model.grip.translate(0,.203125f,0);
        return model;
    }
    void appendArrows(std::vector<Vertex> &mesh,const PlayerPose &p) const {
        if(p.spectator || p.attachedArrows<=0) return;
        worldgen::detail::JavaRandom rng(std::uint64_t(std::int64_t(p.entityId)));
        QMatrix4x4 layer;
        // bko posts the joints directly, outside bbj's sneaking mesh offset.
        if(p.crouched) layer.translate(root.mapVector({0,-.2f,0}));
        auto translation=[&](float x,float y,float z) {
            auto m=root;m.translate(x/16,y/16,z/16);return m;
        };
        for(int i=0;i<p.attachedArrows;++i) {
            const auto a=PlayerArrows::sample(rng,p.slim);
            using enum PlayerArrows::Part;
            auto m=root;
            switch(a.part) {
            case Head:m=layer*head;break;
            case Hat:if(p.layers[Skin::Head]) m=layer*head;break;
            case Body:m=layer*body;break;
            case Jacket:if(p.layers[Skin::Body]) m=layer*body;break;
            case RightArm:m=layer*rightArm;break;
            case RightSleeve:if(p.layers[Skin::RightArm]) m=layer*rightArm;break;
            case LeftArm:m=layer*leftArm;break;
            case LeftSleeve:if(p.layers[Skin::LeftArm]) m=layer*leftArm;break;
            case RightLeg:m=layer*rightLeg;break;
            case RightTrouser:if(p.layers[Skin::RightLeg]) m=layer*rightLeg;break;
            case LeftLeg:m=layer*leftLeg;break;
            case LeftTrouser:if(p.layers[Skin::LeftLeg]) m=layer*leftLeg;break;
            case UnusedRightArm:m=translation(-5,2,0);break;
            case UnusedLeftArm:m=translation(5,2,0);break;
            case UnusedLeftLeg:m=translation(1.9f,12,0);break;
            case Cape:m=translation(0,p.crouched?2.f:0.f,0);break;
            case Ears:break;
            }
            m.translate(a.point);
            Arrow::appendModel(mesh,m,a.yaw,a.pitch,0,true);
        }
    }
    static QMatrix4x4 heldMatrix(QMatrix4x4 m,const ItemDisplay &display) {
        m.scale(2.f); // bfn doubles blocks, bjh.b doubles generated sprites.
        display.apply(m);
        m.scale(.5f); // bjh.a(zx,boq) uses the centered half-size model.
        return m;
    }
    QMatrix4x4 heldMatrix(const ItemDisplay &display) const {return heldMatrix(grip,display);}
    static void appendHeld(std::vector<Vertex> &mesh,const QMatrix4x4 &matrix,const std::vector<Vertex> &held) {
        static const auto lampA=QVector3D(.2f,1,-.7f).normalized(),lampB=QVector3D(-.2f,1,.7f).normalized();
        for(const auto &v:held) {
            auto pt=matrix.map({v.x,v.y,v.z});
            QVector3D normal;
            const int face=int(v.face);
            if(face>=0) normal[face/2]=face%2?1:-1;
            const float light=face<0?v.light:Hand::lit(matrix.mapVector(normal).normalized(),lampA,lampB);
            mesh.push_back({pt.x(),pt.y(),pt.z(),v.u,v.v,v.layer-Item::heldLayer,light});
        }
    }
    void append(std::vector<Vertex> &mesh,const PlayerPose &p,const ItemDisplay &display,
                const std::vector<Vertex> &held) const {
        auto part=[&](Skin::Part id,QMatrix4x4 m,float x,float y,float z=0) {
            m.translate(x/16,y/16,z/16);
            m.scale(-1,-1,1); // Skin geometry uses X right, Y up.
            const int first=p.remote?Item::RemoteSkinFirst:Skin::firstTile;
            Skin::box(mesh,m,id,0,false,p.slim,first);
            if(p.layers[id]) Skin::box(mesh,m,id,id==Skin::Head?.5f:.25f,true,p.slim,first);
        };
        part(Skin::Head,head,0,-4);
        if(p.spectator) return;
        part(Skin::Body,body,0,6);
        part(Skin::RightLeg,rightLeg,0,6);
        part(Skin::LeftLeg,leftLeg,0,6);
        part(Skin::RightArm,rightArm,p.slim?-.5f:-1.f,4);
        part(Skin::LeftArm,leftArm,p.slim?.5f:1.f,4);
        // bkx uses standard ModelBiped arms on both player skin models.
        QMatrix4x4 shoulder;
        if(p.slim) shoulder.translate(root.mapVector({0,-.5f/16,0}));
        const auto &a=p.armor;
        ArmorModel::append(mesh,head,a[Armor::Helmet],ArmorModel::Head,{0,-4,0});
        ArmorModel::append(mesh,head,a[Armor::Helmet],ArmorModel::Hat,{0,-4,0});
        ArmorModel::append(mesh,body,a[Armor::Chestplate],ArmorModel::Body,{0,6,0});
        ArmorModel::append(mesh,shoulder*rightArm,a[Armor::Chestplate],ArmorModel::Arm,{-1,4,0});
        ArmorModel::append(mesh,shoulder*leftArm,a[Armor::Chestplate],ArmorModel::Arm,{1,4,0},true);
        ArmorModel::append(mesh,body,a[Armor::Leggings],ArmorModel::Waist,{0,6,0});
        ArmorModel::append(mesh,rightLeg,a[Armor::Leggings],ArmorModel::Leg,{0,6,0});
        ArmorModel::append(mesh,leftLeg,a[Armor::Leggings],ArmorModel::Leg,{0,6,0},true);
        ArmorModel::append(mesh,rightLeg,a[Armor::Boots],ArmorModel::Boot,{0,6,0});
        ArmorModel::append(mesh,leftLeg,a[Armor::Boots],ArmorModel::Boot,{0,6,0},true);
        if(p.hasCape) {
            auto m=cape;
            m.translate(0,.5f,-.03125f);
            m.scale(-1,-1,1);
            Skin::cuboid(mesh,m,{5/16.f,8/16.f,.5f/16.f},Skin::capeTile);
        }
        if(p.heldItem) appendHeld(mesh,heldMatrix(display),held);
    }
};
