#pragma once
#include "animal_model.hpp"
#include "multiplayer.hpp"
#include <QRandomGenerator>
#include <string_view>

// add / all / bhh keep this countdown and rotation client-side.
class SpawnerView {
    struct Cage {
        Multiplayer::SpawnerData data;
        double previous=0,angle=0;
    };
    std::map<Chunk,std::map<Cell,Cage>> cages;
    static int species(QStringView name) {
        using enum worldgen::AnimalKind;
        static constexpr std::pair<std::u16string_view,worldgen::AnimalKind> names[]{
            {u"Skeleton",Skeleton},{u"Spider",Spider},{u"CaveSpider",CaveSpider},{u"Zombie",Zombie},
            {u"Pig",Pig},{u"Sheep",Sheep},{u"Cow",Cow},{u"Chicken",Chicken},{u"Wolf",Wolf},{u"Witch",Witch},
            {u"MushroomCow",Mooshroom},{u"EntityHorse",Horse},{u"Rabbit",Rabbit}
        };
        for(auto [key,kind]:names)
            if(name==QStringView(key)) return int(kind);
        return 0;
    }
    static Vec center(Cell cell) {return {cell[0]+.5,cell[1]+.5,cell[2]+.5};}
    static double random() {return QRandomGenerator::global()->generateDouble();}
    template<class Self,class F> static void near(Self &self,Vec eye,int radius,const F &visit) {
        const auto [cx,cz]=Animals::chunkAt(eye);
        for(int x=cx-radius;x<=cx+radius;++x) for(int z=cz-radius;z<=cz+radius;++z) {
            auto it=self.cages.find({x,z});
            if(it!=self.cages.end())
                for(auto &[cell,cage]:it->second) visit(cell,cage);
        }
    }
public:
    void clear() {cages.clear();}
    void remove(Chunk chunk) {cages.erase(chunk);}
    void refresh(Chunk chunk,const World &world) {
        if(auto it=cages.find(chunk);it!=cages.end()) {
            std::erase_if(it->second,[&](const auto &entry) {return world.get(entry.first)!=Item::Spawner;});
            if(it->second.empty()) cages.erase(it);
        }
    }
    void blockChanged(Cell cell,Block id) {
        if(id==Item::Spawner) return;
        const auto it=cages.find(Animals::chunkAt(cell));
        if(it==cages.end()) return;
        it->second.erase(cell);
        if(it->second.empty()) cages.erase(it);
    }
    void synchronize(Cell cell,Multiplayer::SpawnerData data) {
        cages[Animals::chunkAt(cell)][cell].data=std::move(data);
    }
    void observeLocal(Cell cell,worldgen::AnimalKind kind,int delay) {
        using enum worldgen::AnimalKind;
        const auto name=kind==Skeleton?u"Skeleton":kind==Zombie?u"Zombie":kind==Spider?u"Spider":u"Pig";
        auto &cage=cages[Animals::chunkAt(cell)][cell];
        if(cage.data.mob!=QStringView(name)) cage={{QString(name),delay},0,0};
    }
    void retainLocal(const std::set<Cell> &active) {
        for(auto it=cages.begin();it!=cages.end();) {
            std::erase_if(it->second,[&](const auto &entry){return !active.contains(entry.first);});
            if(it->second.empty()) it=cages.erase(it);else ++it;
        }
    }
    void resetDelay(Cell cell) {
        if(auto it=cages.find(Animals::chunkAt(cell));it!=cages.end())
            if(auto record=it->second.find(cell);record!=it->second.end())
                record->second.data.delay=record->second.data.minDelay;
    }
    void tick(Vec player,int distance,bool spectator,const auto &spawnParticle) {
        near(*this,player,std::min(distance+1,4),[&](Cell cell,Cage &cage) {
            auto &data=cage.data;
            cage.previous=cage.angle;
            const auto range=double(data.playerRange);
            if(spectator || (range>=0 && Animals::distanceSquared(center(cell),player)>=range*range)) return;
            spawnParticle({cell[0]+random(),cell[1]+random(),cell[2]+random()});
            if(data.delay>0) --data.delay;
            cage.angle=std::fmod(cage.angle+1000.f/(std::max(-1,data.delay)+200.f),360.);
        });
    }
    void append(std::vector<Vertex> &models,Vec eye,Cell origin,
                float partial,int distance) const {
        near(*this,eye,std::min(distance,4),[&](Cell cell,const Cage &cage) {
            if(Animals::distanceSquared(center(cell),eye)>=64*64) return; // akw render range
            const auto kind=species(cage.data.mob);
            if(!kind) return;
            AnimalPose pose{worldgen::AnimalKind(kind),center(cell)};
            pose.baby=cage.data.baby;pose.villager=cage.data.villager;pose.witherSkeleton=cage.data.wither;
            const auto count=models.size();
            AnimalModel::append(models,pose,cell);
            // bhh draws an unequipped preview, centered, pitched and spun.
            QMatrix4x4 m;
            m.translate(cell[0]-origin[0]+.5f,cell[1]-origin[1]+.4f,cell[2]-origin[2]+.5f);
            m.rotate(float(std::lerp(cage.previous,cage.angle,partial)*10),0,1,0);
            m.rotate(-30,1,0,0);
            m.translate(0,-.4f,0);
            m.scale(.4375f);
            m.translate(-.5f,-.5f,-.5f);
            for(auto i=count;i<models.size();++i) {
                auto &v=models[i];
                const auto p=m.map({v.x,v.y,v.z});v.x=p.x();v.y=p.y();v.z=p.z();
            }
        });
    }
};
