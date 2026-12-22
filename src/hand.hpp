#pragma once
#include "bow.hpp"
#include "camera.hpp"
#include "items.hpp"
#include <QMatrix4x4>
#include <optional>
#include <QImage>

struct ItemDisplay {
    QVector3D rotation,translation,scale{1,1,1};
    void apply(QMatrix4x4 &m) const {
        m.translate(translation);
        m.rotate(rotation.y(),0,1,0);
        m.rotate(rotation.x(),1,0,0);
        m.rotate(rotation.z(),0,0,1);
        m.scale(scale);
    }
};

struct Hand {
    bool slim=false;
    bool compactHeldItems=false;
    static constexpr int pick=29,shovel=30,sword=31,bread=32,apple=33;
    static bool food(int item) {return Item::nutrition(item).food>0;}
    bool guarding=false;
    int eating=0,bowTicks=-1;
    bool drawingBow() const {return bowTicks>=0;}
    bool usingItem() const {return guarding || eating>0 || drawingBow();}
    int texture() const {return item==Item::Bow && drawingBow()?Bow::tile(bowTicks):item;}
    int item=1;
    float previousYaw=0,previousPitch=20,yaw=0,pitch=20;
    float lookYaw=0,lookPitch=20;
    void follow(float y,float p) {
        previousYaw=yaw;
        previousPitch=pitch;
        yaw+=(y-yaw)*.5f;
        pitch+=(p-pitch)*.5f;
    }
    ItemDisplay firstPerson;
    int age=7;
    float previousSwing=0,swingProgress=0;
    float equip=1,previous=1;
    void swing() {if(age>=3) age=0;}
    void tick(int selected) {
        previousSwing=swingProgress;
        if(age<7) ++age;
        swingProgress=age<=6?(age-1)/6.f:0.f;
        previous=equip;
        equip+=std::clamp((selected==item?1.f:0.f)-equip,-.4f,.4f);
        if(equip<.1f) item=selected;
    }
    float swingAt(float partial) const {
        float change=swingProgress-previousSwing;
        if(change<0) change+=1;
        return previousSwing+change*partial;
    }
    // bfn: first-person item and bare right-arm transforms.
    QMatrix4x4 transform(const Camera::View &view,float partial) const {
        // pr.l(partial) treats a reset as the end of the previous swing.
        float progress=swingAt(partial);
        bool chewing=eating>0 && food(item);
        const bool pulling=drawingBow() && item==Item::Bow;
        if((guarding && Item::get(item).tool==Item::Sword) || chewing || pulling) progress=0;
        float lowered=1-(previous+(equip-previous)*partial);
        constexpr float pi=std::numbers::pi_v<float>;
        float root=std::sqrt(progress)*pi;
        float a=trig(root),b=trig(root*2),c=trig(progress*pi),d=trig(progress*progress*pi);
        QMatrix4x4 m;
        m.translate(view.tx,view.ty,0);
        m.rotate(view.roll,0,0,1);
        m.rotate(view.nod,1,0,0);
        m.rotate((lookPitch-std::lerp(previousPitch,pitch,partial))*.1f,1,0,0);
        m.rotate((lookYaw-std::lerp(previousYaw,yaw,partial))*.1f,0,1,0);
        if(item) {
            if(chewing) {
                // bfn.a(bet, float): eat/drink transform before the idle grip.
                float remaining=eating-partial+1.f;
                float ratio=remaining/32.f;
                if(ratio<.8f) m.translate(0,std::abs(trig(remaining*pi/4,true)*.1f),0);
                float amount=1-std::pow(ratio,27.f);
                m.translate(amount*.6f,amount*-.5f,0);
                m.rotate(amount*90,0,1,0);
                m.rotate(amount*10,1,0,0);
                m.rotate(amount*30,0,0,1);
            }
            m.translate(-.4f*a,.2f*b,-.2f*c);
            m.translate(.56f,-.52f-.6f*lowered,-.71999997f);
            m.rotate(45-20*d,0,1,0);
            m.rotate(-20*a,0,0,1);
            m.rotate(-80*a,1,0,0);
            m.scale(.4f);
            if(pulling) {
                // bfn.a(float, bet): after the idle grip, before the model's display transform.
                m.rotate(-18,0,0,1);
                m.rotate(-12,0,1,0);
                m.rotate(-8,1,0,0);
                m.translate(-.9f,.2f,0);
                const float elapsed=bowTicks+partial-1.f;
                const float draw=Bow::charge(elapsed);
                if(draw>.1f) m.translate(0,trig((elapsed-.1f)*1.3f)*(draw-.1f)*.01f,0);
                m.translate(0,0,draw*.1f);
                m.scale(1,1,1+draw*.2f);
            }
            if(Item::get(item).tool==Item::Sword && guarding) {
                m.translate(-.5f,.2f,0);
                m.rotate(30,0,1,0);
                m.rotate(-80,1,0,0);
                m.rotate(60,0,0,1);
            }
            // bfn doubles GUI-3D models; bjh.b doubles generated sprites.
            // Both do so before the display translation and centered half-scale.
            // The optional compact view restores Quartz's old sprite transform.
            if(!compactHeldItems || Item::isBlock(item) || item==Item::Bow) m.scale(2.f);
            firstPerson.apply(m);
            m.scale(.5f);
        } else {
            m.translate(-.3f*a,.4f*b,-.4f*c);
            m.translate(.64000005f,-.6f-.6f*lowered,-.71999997f);
            m.rotate(45+70*a,0,1,0);
            m.rotate(-20*d,0,0,1);
            m.translate(-1,3.6f,3.5f);
            m.rotate(120,0,0,1);
            m.rotate(200,1,0,0);
            m.rotate(-135,0,1,0);
            m.translate(5.6f,0,0);
            m.scale(1/16.f);
            m.translate(-5,2,0);
            m.rotate(qRadiansToDegrees(.1f),0,0,1);
            m.translate(-1,4,0);
            m.scale(slim?3:4,12,4);
        }
        return m;
    }
    QMatrix4x4 matrix(float aspect,const Camera::View &view,float partial) const {
        QMatrix4x4 projection;
        projection.perspective(70,aspect,.05f,160);
        return projection*transform(view,partial);
    }
    // avc: standard item lighting uses two normalized diffuse lights plus ambient.
    static float lit(QVector3D normal,QVector3D a,QVector3D b) {
        return std::min(1.f,.4f+.6f*(std::max(0.f,QVector3D::dotProduct(normal,a))+
                                     std::max(0.f,QVector3D::dotProduct(normal,b))));
    }
    // bgp: extrude the visible pixels between z=7.5 and z=8.5.
    std::vector<Vertex> tool(const QImage &sprite) const {
        const auto shape=sprite.width()>64 || sprite.height()>64?sprite.scaled(64,64):sprite;
        const int w=shape.width(),h=shape.height();
        std::vector<Vertex> result;
        auto opaque=[&](int x,int y){
            return shape.valid(x,y) && qAlpha(shape.pixel(x,y))>25;
        };
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            if(!opaque(x,y)) continue;
            for(int axis=0;axis<3;++axis) for(int sign:{-1,1}) {
                if(axis==0 && opaque(x+sign,y)) continue;
                if(axis==1 && opaque(x,y-sign)) continue;
                for(int i:{0,1,2,2,1,3}) {
                    QVector3D p;
                    p[axis]=sign*.5f;
                    p[(axis+1)%3]=(i&1)-.5f;
                    p[(axis+2)%3]=(i>>1)-.5f;
                    p.setX((p.x()+x+.5f)/w-.5f);
                    p.setY(.5f-(y+.5f-p.y())/h);
                    p.setZ(p.z()/16);
                    result.push_back({p.x(),p.y(),p.z(),(x+.5f)/w,(y+.5f)/h,
                                      float(Item::heldLayer+item),axis==2?1.f:.7f,float(axis*2+(sign>0))});
                }
            }
        }
        return result;
    }
    std::vector<Vertex> geometry() const {
        std::vector<Vertex> result;
        for(int axis=0;axis<3;axis++) for(int sign:{-1,1}) {
            int tile=item?Item::tile(item,axis,sign):13+axis*2+(sign>0);
            float light=axis==1?(sign>0?1.f:.55f):axis==0?.72f:.88f;
            for(int k:{0,1,2,2,1,3}) {
                int u=k&1,v=k>>1;
                QVector3D p;
                p[axis]=sign*.5f;
                p[axis==0?2:0]=u-.5f;
                p[axis==1?2:1]=.5f-v;
                if(item==Item::Cactus && axis!=1) p[axis]*=.875f;
                float texV=item?v:1-v;
                if(item==Item::SnowLayerItem) {
                    p.setY((p.y()+.5f)*.125f-.5f);
                    if(axis!=1) texV=.875f+texV*.125f;
                }
                result.push_back({p.x(),p.y(),p.z(),float(u),texV,float(tile+Item::heldLayer),light,float(axis*2+(sign>0))});
            }
        }
        return result;
    }
};

struct Dig {
    std::optional<Cell> target;
    float progress=0;
    int delay=0;
    void cancel() {target.reset();progress=0;}
    int stage() const {return int(progress*10)-1;}
    // afh.a and wn.b: block strength, harvestability and potion modifiers.
    bool advance(Cell cell,int id,bool grounded,int item=0,int fatigue=-1) {
        if(delay>0) return false;
        if(target!=cell) {cancel();target=cell;}
        constexpr float hardness[]={0,.6f,.5f,1.5f,2,2,2,.5f,2,3,-1};
        if(id==Item::Lily || Item::plant(id)) {cancel();delay=5;return true;}
        if(!Item::isBlock(id) || id==Item::Bedrock || Item::liquid(id)) return false;
        float strength=id<=Item::Bedrock?hardness[id]:(id==Item::Table || id==Item::Chest)?2.5f:
            id==Item::MossyCobble?2.f:(Item::furnace(id) || Item::dispenser(id))?3.5f:id==Item::Glass?.3f:
            id==Item::Spawner?5.f:id==Item::Obsidian?50.f:
            Item::ore(id)?3.f:Item::rockVariant(id)?1.5f:
            Item::sandstone(id) || id==Item::RedSandstone?.8f:
            id==Item::RedstoneBlock?5.f:
            id==Item::Tnt || Item::redstoneWire(id) || Item::tripwire(id) || Item::tripwireHook(id) ||
            Item::repeater(id) || Item::redstoneTorch(id)?0.0f:Item::snowLayer(id)?.1f:Item::stonePlate(id)?.5f:
            id==Item::Gravel || id==Item::Mycelium || id==Item::Clay?.6f:Item::leaves(id) || id==Item::Snow?.2f:
            Item::log(id)?2.f:Item::pumpkin(id)?1.f:id==Item::Cactus?.4f:
            Item::pickRequired(id)?1.25f:.5f;
        if(strength==0) {cancel();delay=5;return true;}
        const auto &tool=Item::get(item);
        bool fast=(Item::pickRequired(id) && tool.tool==Item::Pick) ||
            ((id==Item::Grass || id==Item::Dirt || id==Item::Sand || id==Item::CoarseDirt || id==Item::Podzol ||
              id==Item::Mycelium || id==Item::RedSand || id==Item::Gravel || id==Item::Clay || id==Item::Snow || Item::snowLayer(id)) && tool.tool==Item::Shovel) ||
            ((Item::planks(id) || Item::log(id) || id==Item::Table || id==Item::Chest || Item::pumpkin(id)) && tool.tool==Item::Axe);
        float speed=fast?tool.speed:tool.tool==Item::Sword?1.5f:1.f;
        if(fatigue>=0) {
            constexpr float penalty[]{.3f,.09f,.0027f,.00081f};
            speed*=penalty[std::min(fatigue,3)];
        }
        progress+=(grounded?speed:speed/5.f)/strength/(Item::canHarvest(id,item)?30.f:100.f);
        if(progress<1) return false;
        cancel();
        delay=5;
        return true;
    }
};
