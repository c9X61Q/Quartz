#include "tripwire_model.hpp"
#include "resources.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <map>
#include <numbers>
#include <stdexcept>

namespace Tripwire {
namespace {
constexpr std::array<const char *,6> faceNames{"down","up","north","south","west","east"};
constexpr std::array<std::array<int,3>,6> normals{{
    {0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}
}};
// bfj's corner indices, bit 0 picking max X, bit 1 max Y, bit 2 max Z.
constexpr int corners[][4]={{4,0,1,5},{2,6,7,3},{3,1,0,2},{6,4,5,7},{2,0,4,6},{7,5,1,3}};

std::array<float,3> point(const QJsonArray &a) {
    return {float(a[0].toDouble()/16),float(a[1].toDouble()/16),float(a[2].toDouble()/16)};
}
template<class T> void turn(std::array<T,3> &p,int xTurns,int yTurns,T center) {
    for(int i=0;i<xTurns;++i) {
        const auto y=p[1];p[1]=p[2];p[2]=2*center-y;
    }
    for(int i=0;i<yTurns;++i) {
        const auto x=p[0];p[0]=2*center-p[2];p[2]=x;
    }
}
QJsonObject json(const Resources &resources,const QByteArray &path,bool original) {
    auto result=QJsonDocument::fromJson(original?resources.original(path):resources.read(path)).object();
    if(result.isEmpty()) throw std::runtime_error(("Invalid block model resource: "+path).constData());
    return result;
}
int tileFor(QString key,const QJsonObject &textures) {
    for(int i=0;i<16 && key.startsWith('#');++i) key=textures.value(key.mid(1)).toString();
    if(key=="blocks/trip_wire") return Item::TripwireTexture;
    if(key=="blocks/trip_wire_source") return Item::TripwireHook;
    if(key=="blocks/planks_oak") return Item::Planks;
    if(key=="blocks/cobblestone") return Item::Cobble;
    if(key=="blocks/lever") return Item::Lever;
    if(key=="blocks/bedrock") return Item::Bedrock;
    if(key=="blocks/repeater_off") return Item::RepeaterOffTile;
    if(key=="blocks/repeater_on") return Item::RepeaterOnTile;
    if(key=="blocks/stone_slab_top") return Item::RepeaterSlabTile;
    if(key=="blocks/redstone_torch_on") return Item::RedstoneTorch;
    if(key=="blocks/redstone_torch_off") return Item::UnlitRedstoneTorchTile;
    return 0;
}
Models::Model bake(const QJsonObject &model,int xTurns,int yTurns) {
    Models::Model result;
    const auto textures=model.value("textures").toObject();
    const auto elements=model.value("elements").toArray();
    for(auto entry:elements) {
        const auto element=entry.toObject();
        const auto lo=point(element.value("from").toArray()),hi=point(element.value("to").toArray());
        const auto rotation=element.value("rotation").toObject();
        const auto origin=point(rotation.value("origin").toArray());
        const QString axisName=rotation.value("axis").toString();
        const int axis=axisName=="x"?0:axisName=="y"?1:axisName=="z"?2:-1;
        const auto rad=rotation.value("angle").toDouble()*std::numbers::pi/180.;
        const float sine=std::sin(rad),cosine=std::cos(rad);
        const float rescale=rotation.value("rescale").toBool()?
            1/std::max(.1f,std::abs(cosine)):1.f;
        const auto faces=element.value("faces").toObject();
        for(int side=0;side<6;++side) {
            const auto face=faces.value(faceNames[side]).toObject();
            if(face.isEmpty()) continue;
            const int tile=tileFor(face.value("texture").toString(),textures);
            auto uv=face.value("uv").toArray();
            if(!tile) throw std::runtime_error("Unknown texture in circuit block model");
            if(uv.isEmpty()) {
                const auto x=lo[0]*16,y=lo[1]*16,z=lo[2]*16;
                const auto X=hi[0]*16,Y=hi[1]*16,Z=hi[2]*16;
                switch(side) {
                case 0: uv={x,16-Z,X,16-z};break;
                case 1: uv={x,z,X,Z};break;
                case 2: uv={16-X,16-Y,16-x,16-y};break;
                case 3: uv={x,16-Y,X,16-y};break;
                case 4: uv={z,16-Y,Z,16-y};break;
                case 5: uv={16-Z,16-Y,16-z,16-y};break;
                }
            }
            if(uv.size()!=4) throw std::runtime_error("Invalid UV in circuit block model");
            ModelFace quad{};
            quad.tile=tile;
            const auto cull=face.value("cullface").toString();
            for(int i=0;i<6;++i) if(cull==faceNames[i]) quad.cull=normals[i];
            turn(quad.cull,xTurns,yTurns,0);
            auto facing=normals[side];
            turn(facing,xTurns,yTurns,0);
            quad.shade=!element.value("shade").toBool(true)?1.f:facing[1]>0?1.f:
                         facing[1]<0?127/255.f:facing[0]?.6f:.8f;
            const int uvRotation=((face.value("rotation").toInt()/90)%4+4)%4;
            for(int i=0;i<4;++i) {
                auto &v=quad.corners[i];
                const int mask=corners[side][i];
                for(int k=0;k<3;++k) v.pos[k]=(mask&(1<<k))?hi[k]:lo[k];
                if(axis>=0) {
                    const int a=(axis+1)%3,b=(axis+2)%3;
                    const float u=v.pos[a]-origin[a],w=v.pos[b]-origin[b];
                    v.pos[a]=origin[a]+rescale*(u*cosine-w*sine);
                    v.pos[b]=origin[b]+rescale*(u*sine+w*cosine);
                }
                turn(v.pos,xTurns,yTurns,.5f);
                const int f=(i+uvRotation)%4;
                v.u=uv[f<2?0:2].toDouble()/16;
                v.v=uv[f==0 || f==3?1:3].toDouble()/16;
            }
            result.push_back(quad);
        }
    }
    return result;
}

Models loadModels(const Resources &resources,bool original) {
    const auto wire=json(resources,"blockstates/tripwire.json",original).value("variants").toObject();
    const auto hook=json(resources,"blockstates/tripwire_hook.json",original).value("variants").toObject();
    std::map<QByteArray,QJsonObject> cache;
    auto loadModel=[&](auto &&self,QByteArray path,int depth)->QJsonObject {
        if(path.startsWith("minecraft:")) path.remove(0,10);
        for(const auto &part:path.split('/')) {
            if(part.isEmpty() || part=="." || part=="..")
                throw std::runtime_error("Invalid block model path");
            for(char c:part) if(!((c>='a' && c<='z') || (c>='0' && c<='9') || c=='_' || c=='-' || c=='.'))
                throw std::runtime_error("Invalid block model path");
        }
        if(depth>16) throw std::runtime_error("Circular block model inheritance");
        if(auto it=cache.find(path);it!=cache.end()) return it->second;
        const auto child=json(resources,"models/"+path+".json",original);
        const auto parent=child.value("parent").toString().toUtf8();
        QJsonObject merged=parent.isEmpty()?QJsonObject{}:self(self,parent,depth+1);
        auto textures=merged.value("textures").toObject();
        const auto overlay=child.value("textures").toObject();
        for(auto it=overlay.begin();it!=overlay.end();++it) textures.insert(it.key(),it.value());
        if(child.contains("elements")) merged.insert("elements",child.value("elements"));
        merged.insert("textures",textures);
        cache.emplace(path,merged);
        return merged;
    };
    const auto model=[&](QJsonValue variant) {
        const auto spec=variant.toObject();
        if(spec.isEmpty()) throw std::runtime_error("Missing circuit block model variant");
        auto path=spec.value("model").toString().toUtf8();
        if(path.startsWith("minecraft:")) path.remove(0,10);
        auto turns=[&](const char *axis){return ((spec.value(axis).toInt()/90)%4+4)%4;};
        return bake(loadModel(loadModel,"block/"+path,0),turns("x"),turns("y"));
    };
    auto bit=[](int flags,int mask){return flags&mask?"true":"false";};
    Models result;
    for(int i=0;i<64;++i) {
        const auto key=QString("attached=%1,east=%2,north=%3,south=%4,suspended=%5,west=%6")
            .arg(bit(i,32),bit(i,2),bit(i,1),bit(i,4),bit(i,16),bit(i,8));
        result.lines[i]=model(wire.value(key));
    }
    constexpr const char *directions[]{"south","west","north","east"};
    for(int i=0;i<32;++i) {
        const auto key=QString("attached=%1,facing=%2,powered=%3,suspended=%4")
            .arg(bit(i,4),directions[i&3],bit(i,8),bit(i,16));
        result.hooks[i]=model(hook.value(key));
    }
    auto variants=[&](const char *name) {
        return json(resources,"blockstates/"+QByteArray(name)+".json",original).value("variants").toObject();
    };
    const auto lever=variants("lever");
    constexpr const char *mounts[]{"down_x","east","west","south","north","up_z","up_x","down_z"};
    for(int i=0;i<16;++i)
        result.levers[i]=model(lever.value(QString("facing=%1,powered=%2").arg(mounts[i&7],bit(i,8))));
    for(int on=0;on<2;++on) {
        const auto repeater=variants(on?"powered_repeater":"unpowered_repeater");
        for(int i=0;i<32;++i) {
            const auto key=QString("delay=%1,facing=%2,locked=%3").arg((i>>2&3)+1).arg(directions[i&3],bit(i,16));
            result.repeaters[(i&15)+on*16+(i&16)*2]=model(repeater.value(key));
        }
        const auto torch=variants(on?"redstone_torch":"unlit_redstone_torch");
        for(int i=0;i<5;++i)
            result.torches[i+on*5]=model(torch.value(QString("facing=%1").arg(i==4?"up":mounts[i+1])));
    }
    const auto complete=[](const auto &models) {
        for(const auto &m:models) if(m.empty()) throw std::runtime_error("Missing redstone block model variant");
    };
    complete(result.levers);complete(result.repeaters);complete(result.torches);
    return result;
}
}
Models Models::load(const Resources &resources) {
    try {return loadModels(resources,false);}
    catch(const std::runtime_error &) {
        // Model overrides can name new textures outside Quartz's atlas.
        // Use the original geometry while keeping the pack's texture overrides.
        return loadModels(resources,true);
    }
}
}
