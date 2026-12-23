#pragma once
#include "resources.hpp"
#include "motion.hpp"
#include "renderer.hpp"
#include "liquid_display.hpp"
#include "inventory.hpp"
#include "survival.hpp"
#include "menu.hpp"
#include "sound.hpp"
#include "inventory_preview.hpp"
#include "creative_menu.hpp"
#include "view.hpp"
#include "animal_model.hpp"
#include "arrow_model.hpp"
#include "arrow_attachment.hpp"
#include "multiplayer.hpp"
#include "spawner_view.hpp"
#include "spawners.hpp"
#include "frozen_surface.hpp"
#include "dispenser.hpp"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QtWidgets>
#include <bit>
#include <cmath>

class Flat {
    using V=QVector3D;
    World terrain;
    Multiplayer::Client *remote=nullptr;
    std::optional<BlockHit> remoteDig;
    std::array<ItemStack,36> serverItems{};
    std::array<ItemStack,4> serverArmor{};
    int remoteWindow=0,remoteChestSlots=0,remoteCookTime=200;
    QString remoteWindowTitle;
    std::array<ItemStack,54> remoteChest{};
    FurnaceState remoteFurnace{};
    std::optional<ItemStack> remoteResult;
    bool mayFly=false;
    float serverFlySpeed=.05f;
    Motion motion;
    Tiles textures;
    QImage cloudsTexture;
    Tripwire::Models tripwireModels;
    ArmorModel::Textures armorTextures;
    std::vector<std::uint32_t> grassColors,foliageColors;
    std::array<ItemDisplay,Item::End> firstPersonDisplay,thirdPersonDisplay,groundDisplay;
    std::array<std::vector<Vertex>,Item::End> itemMeshes;
    std::array<std::vector<Vertex>,3> bowPullMeshes;
    std::vector<Vertex> bowMesh,rocketMesh;
    ItemDisplay bowDisplay;
    std::array<ItemDisplay,ThrownItem::items.size()> thrownDisplay;
    Hand hand;
    Dig dig;
    Particle::System effects{std::bit_cast<std::int64_t>(QRandomGenerator::global()->generate64())};
    Particle::Quality particleQuality=Particle::Quality::All;
    worldgen::detail::JavaRandom displayPositions{QRandomGenerator::global()->generate64()};
    worldgen::detail::JavaRandom liquidDisplayRandom{QRandomGenerator::global()->generate64()};
    LiquidDisplay::Contact playerWater;
    struct EntityContact {LiquidDisplay::Contact contact;int lastTick=0;};
    std::map<std::uint64_t,EntityContact> entityWater;
    Survival survival;
    Breathing::Air air;
    int waterBreathing=0;
    int fatigueTicks=0,fatigueLevel=0;
    struct ImmersionLight {
        int tick=-1,eye=0;
        float fog=1,previousFog=1;
    } immersionLight;
    QImage waterOverlayTexture;
    std::array<QPixmap,16> waterOverlayTiles;
    float waterOverlayFov=70;
    Daylight::Clock daylight;
    Weather::State weather;
    FrozenSurface::Ticks frozenSurface;
    int respiration() const {
        int level=0;
        for(const auto &stack:inventory.armor) if(stack)
            level=std::max(level,Armor::enchantmentLevel(stack,5));
        return level;
    }
    void sampleImmersionLight(int distance) {
        if(immersionLight.tick==tickCount) return;
        const auto feet=motion.feet();
        EntityLight local(terrain);
        const auto lookup=[&](Cell p) {
            const int reduction=Daylight::reduction(daylight.time,weather.sample().daylight());
            if(auto received=terrain.receivedLight(p,reduction)) return *received;
            return local.level(p,reduction);
        };
        const auto legCell=blockAt(feet),eyeCell=blockAt(eye(feet));
        const int feetLight=lookup(legCell);
        immersionLight.eye=legCell==eyeCell?feetLight:lookup(eyeCell);
        const float target=std::lerp(Daylight::brightness(feetLight),1.f,std::clamp(distance/32.f,0.f,1.f));
        const bool first=immersionLight.tick<0;
        const int elapsed=first?1:tickCount-immersionLight.tick;
        const float retain=std::pow(.9f,elapsed);
        immersionLight.previousFog=first?target:std::lerp(target,immersionLight.fog,retain/.9f);
        immersionLight.fog=first?target:std::lerp(target,immersionLight.fog,retain);
        immersionLight.tick=tickCount;
    }
    Animals::Herd animals;
    std::vector<Arrow::Flight> arrows;
    Arrow::Attachments playerArrows;
    std::vector<ThrownItem::Flight> thrownItems;
    std::vector<Tnt::Primed> charges;
    worldgen::detail::JavaRandom blastRandom{0};
    worldgen::detail::JavaRandom dispenserRandom{QRandomGenerator::global()->generate64()};
    Spawners spawners;
    SpawnerView spawnerView;
    std::uint64_t animalSeed=0;
    Sound &sound;
    worldgen::Preset preset=worldgen::Preset::Flat;
    int populationVersion=0;
    bool mapFeatures=true;
    Vec spawnFeet{48.5,4,48.5};
    float fallDistance=0,stepDistance=0;
    int nextStep=1,tickCount=0,highlightTime=0;
    ItemStack lastHighlighted;
    std::map<Cell,Inventory::ChestContents> chests;
    std::map<Cell,Dispenser::Contents> dispensers;
    std::map<Cell,FurnaceState> furnaces;
    void tickFurnaces() {
        for(auto &[cell,furnace]:furnaces) {
            if(!furnace.needsTick()) continue;
            int block=get(cell);
            if(!Item::furnace(block)) continue;
            furnace.tick();
            if(furnace.active()!=Item::litFurnace(block))
                terrain.setLive(cell,Block(Item::furnaceState(Item::furnaceFacing(block),furnace.active())));
        }
    }
    Inventory::ChestContents &chestAt(Cell c) {
        auto [it,created]=chests.try_emplace(c);
        if(created) if(auto *loot=terrain.dungeonChest(c)) {
            for(std::size_t i=0;i<loot->size();++i) {
                const auto &s=(*loot)[i];
                it->second[i]={Item::dungeonItem(s.item),s.count,0,s.enchantments};
            }
        }
        return it->second;
    }
    Dispenser::Contents &dispenserAt(Cell c) {
        auto [it,created]=dispensers.try_emplace(c);
        if(created) if(const auto *stock=terrain.dungeonDispenser(c)) {
            for(std::size_t i=0;i<stock->size();++i) {
                const auto &s=(*stock)[i];
                it->second[i]={Item::dungeonItem(s.item),s.count,0,s.enchantments};
            }
        }
        return it->second;
    }
    void blockSound(int id,bool digging,float volume,float pitch=1.f) {
        if(id==0) return;
        const char *material=id==Item::Grass || id==Item::Lily || id==Item::Mycelium || Item::plant(id) || Item::leaves(id)?"grass":
            Item::planks(id) || Item::log(id) || id==Item::Table || id==Item::Chest ||
            Item::lever(id) || Item::repeater(id) || Item::redstoneTorch(id)?"wood":
            id==Item::Sand || id==Item::RedSand?"sand":(id==Item::Snow || Item::snowLayer(id))?"snow":
            id==Item::Ice || id==Item::PackedIce?(digging?"glass":"stone"):
            id==Item::Dirt || id==Item::CoarseDirt || id==Item::Podzol || id==Item::Gravel?"gravel":"stone";
        sound.play(QString(digging?"dig.":"step.")+material,volume,pitch*((id==Item::GoldBlock || id==Item::RedstoneBlock)?1.5f:1.f));
    }
    // agi: removing either half removes its partner, and only the lower
    // variant determines the drop. Terrain.set is also used for raw save edits.
    void removePlant(Cell c,Block b,bool drop) {
        int kind=terrain.plantKind(c,b);
        terrain.editBlock(c,Item::Air);
        if(b==Item::UpperPlant && kind) {
            --c[1];
            terrain.editBlock(c,Item::Air);
        } else if(Item::doublePlant(b)) {
            Cell upper{c[0],c[1]+1,c[2]};
            if(get(upper)==Item::UpperPlant) terrain.editBlock(upper,Item::Air);
        }
        if(kind==Item::Reeds) {
            Cell upper{c[0],c[1]+1,c[2]};
            if(get(upper)==Item::Reeds) removePlant(upper,Item::Reeds,drop);
        }
        if(drop) dropBrokenPlant(c,kind);
    }
    void dropBrokenPlant(Cell c,int kind) {
        kind=Item::asItem(kind);
        if(!Item::get(kind).id || kind==Item::LargeFern || kind==Item::DeadBush || Item::vine(kind)) return;
        if(kind==Item::TallGrass || kind==Item::Fern || kind==Item::DoubleGrass)
            kind=QRandomGenerator::global()->bounded(8)==0?Item::WheatSeeds:Item::Air;
        if(kind) dropBlockStack(c,{kind,1});
    }
    Particle::Surface blockParticle(Cell c,Block block) const {
        if(!block || Item::liquid(block)) return {};
        int tile=terrain.particleTile(c,block);
        unsigned tint=0xffffff;
        const auto mapped=[&](bool foliage) {
            const int biome=terrain.cached(Animals::chunkAt(c))?terrain.biomeId(c[0],c[2]):worldgen::Plains;
            return (foliage?worldgen::foliageColor(biome,c[0],c[1],c[2],foliageColors):
                            worldgen::grassColor(biome,c[0],c[1],c[2],grassColors))&0xffffff;
        };
        if(block==Item::Grass) tile=Item::Dirt; // grass inherits dirt's particle sprite; beo skips grass tint.
        else if(block==Item::Table) tile=Item::TableSide;
        else if(Item::furnace(block)) tile=Item::FurnaceSide;
        else if(Item::dispenser(block)) tile=(Item::dispenserMeta(block)&7)<2?Item::FurnaceTop:Item::Dispenser;
        else if(Item::redstoneWire(block)) tint=Circuit::tint(Item::wirePower(block));
        else if(block==Item::Podzol || block==Item::Mycelium) tile=Item::Dirt;
        else if(Item::leaves(block) || Item::vine(block)) {
            tint=block==Item::SpruceLeaves?0x619961:block==Item::BirchLeaves?0x80a755:mapped(true);
        } else if(block==Item::TallGrass || block==Item::Fern || block==Item::DoubleGrass || block==Item::LargeFern)
            tint=mapped(false);
        return {tile,1,tint};
    }
    void breakFeedback(Cell c,Block block,float volume=1.f) {
        blockSound(block,true,volume,.8f);
        effects.blockBreak(c,blockParticle(c,block));
    }
    void spillContainer(Cell c,Block block) {
        if(block==Item::Chest) {
            if(openChest==c) inventory.open(false); // clear the span before erasing its storage
            for(auto item:chestAt(c)) scatterSlot(c,item);
            chests.erase(c);
        } else if(Item::dispenser(block)) {
            if(openDispenser==c) inventory.open(false);
            for(const auto &stack:dispenserAt(c)) scatterSlot(c,stack);
            dispensers.erase(c);
        } else if(Item::furnace(block)) {
            if(auto it=furnaces.find(c);it!=furnaces.end()) {
                if(openFurnace==c) inventory.open(false);
                for(auto stack:it->second.contents) scatterSlot(c,stack);
                furnaces.erase(it);
            }
        }
    }
    void destroy(Cell c) {
        const Block block=terrain.get(c);
        const bool silk=Armor::enchantmentLevel(selected(),33)>0;
        breakFeedback(c,block);
        spillContainer(c,block);
        if(Item::plant(block)) {removePlant(c,block,!instant);return;}
        const auto below=terrain.get({c[0],c[1]-1,c[2]});
        const bool water=block==Item::Ice && !instant && !silk && VanillaLight::stopsPrecipitation(below);
        if(Item::tripwire(block) && selected().item==Item::Shears)
            terrain.setCircuitState(c,Item::Tripwire0+(Item::tripwireMeta(block)|Tripwire::disarmed));
        terrain.editBlock(c,water?Item::Water:Item::Air);
        if(block==Item::Spawner) spawnerView.blockChanged(c,Item::Air);
        Cell above{c[0],c[1]+1,c[2]};
        if(Item::plant(get(above))) removePlant(above,get(above),!instant);
        while(get(above)==Item::Cactus) {
            terrain.editBlock(above,Item::Air);
            if(!instant) dropBlockStack(above,{Item::Cactus,1});
            ++above[1];
        }
        if(!instant) {
            survival.exhaust(.025f);
            const bool harvest=Item::canHarvest(block,selected().item);
            if(harvest && (!silk || block==Item::Spawner)) blockExperience(c,block);
            if(block!=Item::Glass && block!=Item::Spawner && Item::canHarvest(block,selected().item)) {
                int item=Item::asItem(block),count=1;
                switch(block) {
                case Item::Grass:case Item::Podzol:case Item::Mycelium:item=Item::Dirt;break;
                case Item::Stone:item=Item::Cobble;break;
                case Item::Clay:item=Item::ClayBall;count=4;break;
                case Item::Gravel:
                    if(!silk && !QRandomGenerator::global()->bounded(10-3*std::min(3,Armor::enchantmentLevel(selected(),35))))
                        item=Item::Flint;
                    break;
                case Item::Snow:item=silk?Item::Snow:Item::Snowball;count=silk?1:4;break;
                case Item::Ice:case Item::PackedIce:item=silk?int(block):Item::Air;break;
                case Item::OakLeaves:item=QRandomGenerator::global()->bounded(200)==0?Item::Apple:Item::Air;break;
                case Item::SpruceLeaves:case Item::BirchLeaves:item=Item::Air;break;
                case Item::CoalOre:item=Item::Coal;break;
                case Item::DiamondOre:item=Item::Diamond;break;
                case Item::RedstoneOre:item=Item::Redstone;count=4+QRandomGenerator::global()->bounded(2);break;
                case Item::LapisOre:item=Item::Lapis;count=4+QRandomGenerator::global()->bounded(5);break;
                }
                if(Item::ore(block)) {
                    if(silk) {item=block;count=1;}
                    else if(item!=block) {
                        const int fortune=Armor::enchantmentLevel(selected(),35);
                        if(block==Item::RedstoneOre) count+=QRandomGenerator::global()->bounded(fortune+1);
                        else if(fortune>0) count*=std::max(1,QRandomGenerator::global()->bounded(fortune+2));
                    }
                }
                if(Item::snowLayer(block)) {item=Item::Snowball;count=Item::snowLayers(block)+1;}
                if(item) for(int i=0;i<count;++i) dropBlockStack(c,{item,1});
            }
            auto &held=selected();
            const auto &tool=Item::get(held.item);
            if(held.item==Item::Shears && Item::tripwire(block)) {
                const int unbreaking=Armor::enchantmentLevel(held,34);
                if(!QRandomGenerator::global()->bounded(unbreaking+1) && ++held.damage>tool.durability) held={};
            } else if(tool.tool!=Item::None && !Tripwire::member(block) &&
                      (held.damage+=tool.tool==Item::Sword?2:1)>tool.durability) held={};
        }
        if(Tripwire::member(block)) settleRedstone();
    }
    Inventory inventory;
    std::array<int,4> armorMaterials() const {
        std::array<int,4> result;
        for(int i=0;i<4;++i)
            result[i]=inventory.armor[i]?Armor::material(inventory.armor[i].item,i):-1;
        return result;
    }
    bool damageWithArmor(float amount,Armor::Damage source,const char *hurtEvent="game.player.hurt") {
        auto hit=survival.incoming(amount);
        if(hit.damage<=0) return false;
        if((source==Armor::Damage::Normal || source==Armor::Damage::Projectile || source==Armor::Damage::Explosion) &&
           hand.guarding && Item::get(selected().item).tool==Item::Sword)
            hit.damage=(hit.damage+1.f)*.5f;
        auto &random=*QRandomGenerator::global();
        const int savedHurt=survival.hurtTime,savedFlash=survival.heartFlash;
        const float previousHealth=survival.previousHealth;
        int broken=survival.damage(hit.damage,source,inventory.armor,random);
        if(!hit.impact) {
            survival.hurtTime=savedHurt;survival.heartFlash=savedFlash;
            survival.previousHealth=previousHealth;
        }
        for(int i=0;i<broken;++i) sound.play("random.break",.8f,.8f+random.generateDouble()*.4f);
        if(hit.impact || dead()) sound.play(dead()?"game.player.die":hurtEvent);
        return hit.impact;
    }
    bool mobHit(Vec from,float damage,int ignite,Armor::Damage source=Armor::Damage::Normal) {
        if((mode!=0 && mode!=2) || dead()) return false;
        const float before=survival.health;
        const bool impact=damageWithArmor(damage,source);
        if(survival.health>=before) return false;
        if(dead()) return true;
        survival.exhaust(.1f);
        survival.burning=std::max(survival.burning,ignite);
        if(!impact) return true;
        auto p=motion.feet();
        double dx=p[0]-from[0],dz=p[2]-from[2],length=std::hypot(dx,dz);
        if(length<.0001) {dx=1;dz=0;length=1;}
        motion.velocity[0]=motion.velocity[0]*.5+dx/length*.4;
        motion.velocity[1]=std::min(.4,motion.velocity[1]*.5+.4);
        motion.velocity[2]=motion.velocity[2]*.5+dz/length*.4;
        return true;
    }
    QImage widgets,icons,inventoryPanel,tablePanel,chestPanel,dispenserPanel,furnacePanel,creativePanel,creativeInventory,creativeTabs;
    std::array<QImage,4> armorIcons;
    enum Page {Backpack, Workbench, ChestPage, DispenserPage, FurnacePage, Creative};
    bool storagePage() const {return inventoryPage==ChestPage || inventoryPage==DispenserPage;}
    Page inventoryPage=Backpack;
    int creativeTab=0;
    // The QObject and its scroll animation belong to the GUI thread. Flat
    // itself can be assembled before the world is handed to that thread.
    std::optional<CreativeMenu> creativeMenu;
    std::optional<Cell> openTable;
    std::optional<Cell> openChest;
    std::optional<Cell> openDispenser;
    std::optional<Cell> openFurnace;
    std::vector<int> spreadSlots;
    int pendingSlot=Inventory::Outside;
    Qt::MouseButton pendingButton=Qt::NoButton;
    QPoint pendingPos;
    bool spreadActive=false;
    Camera camera;
    Sprint sprint;
    float partial=1;
    int slot=0;
    bool slim=false,hasCape=false,showCape=true;
    ItemStack &selected() {return inventory.items[slot];}
    float reach() const {return instant?5.f:4.5f;} // bda.d()
    int get(Cell c) const {return terrain.get(c);}
    float eyeHeight() const {return sneaking?1.54f:1.62f;}
    Vec eye(Vec feet) const {feet[1]+=eyeHeight();return feet;}
    Vec eye() const {return eye(camera.sample(motion.feet(),partial,false).feet);}
    Vec look() const {return lookDirection(camera.yaw,camera.pitch);}
    static V vector(Vec v) {return {float(v[0]),float(v[1]),float(v[2])};}
    static V relative(Vec v,Cell origin) {
        return {float(v[0]-origin[0]),float(v[1]-origin[1]),float(v[2]-origin[2])};
    }
    std::optional<BlockHit> trace(Vec start) const {
        return pickBlock(terrain,start,displacement(start,look(),reach()));
    }
    std::optional<BlockHit> trace() const {return trace(eye());}
    bool sneaking=false;
    float limbPhase=0,limbAmount=0,previousLimbAmount=0;
    int jumpTap=0;
    using Drop=ItemDrop::Entity;
    std::vector<Drop> drops;
    std::vector<ItemDrop::Collection> collections;
    std::vector<Experience::Orb> orbs;
    struct OrbCollection {ItemDrop::CollectionPath path;int value,frame;};
    std::vector<OrbCollection> orbCollections;
    struct ArrowCollection {ItemDrop::CollectionPath path;Arrow::Flight shot;};
    std::vector<ArrowCollection> arrowCollections;
    Experience::Player experience;
    worldgen::detail::JavaRandom xpRandom{QRandomGenerator::global()->generate64()};
    worldgen::detail::JavaRandom bottleRandom{QRandomGenerator::global()->generate64()};
    int nextOrbId=0,playerDeathTicks=-1;
    void spawnExperience(Vec at,int total) {
        while(total>0) {
            const int value=Experience::split(total);
            total-=value;
            nextOrbId=nextOrbId%100+1; // only the target-search phase uses the local serial
            orbs.push_back(Experience::Orb::launch(at,value,nextOrbId,[this]{return xpRandom.unit();}));
        }
    }
    void blockExperience(Cell c,Block block) {
        const int points=Experience::orePoints(block,[this](int n){return xpRandom.integer(n);});
        spawnExperience({c[0]+.5,c[1]+.5,c[2]+.5},points);
    }
    void finishSmeltTake() {
        const auto taken=inventory.takeSmelted();
        if(!taken || remote) return;
        auto at=motion.feet();at[1]+=.5;at[2]+=.5;
        spawnExperience(at,smelting::takeExperience(taken,[this]{return xpRandom.unit();}));
    }
    Vec collectorFeet(std::optional<int> &collector) const {
        if(collector && remote) {
            if(auto it=remote->entities.find(*collector);it!=remote->entities.end()) return it->second.display;
            collector.reset();
        }
        return motion.feet();
    }
    void orbCollection(const Experience::Orb &orb,std::optional<int> collector) {
        const Vec feet=collectorFeet(collector);
        const float a=xpRandom.unitFloat(),b=xpRandom.unitFloat();
        if(remote) remoteSound("random.orb",orb.pos,.2f,((a-b)*.7f+1.f)*2.f);
        else sound.play("random.orb",.1f,.5f*((a-b)*.7f+1.8f));
        orbCollections.push_back({{orb.pos,feet,collector,0},orb.value,orb.frame});
    }
    void tickOrbs(bool playerAlive=true) {
        const Experience::Target target{0,motion.feet(),eyeHeight()};
        const auto players=mode==3 || !playerAlive?std::span<const Experience::Target>{}:std::span(&target,1);
        for(auto &orb:orbs) orb.tick(terrain,true,players,[this]{return xpRandom.unitFloat();},
            [this](const char *event,Vec p,float volume,float pitch){remoteSound(event,p,volume,pitch);});
        std::erase_if(orbs,[](const auto &orb){return !orb.alive();});
    }
    void collectOrbs() {
        if(mode==3 || dead() || experience.cooldown) return;
        const auto contact=SmallEntity::expand(motion.body,{1,.5,1});
        for(auto it=orbs.begin();it!=orbs.end();++it) {
            if(!experience.canCollect(it->delay) || !terrain.cached(SmallEntity::column(it->pos)) ||
               !contact.overlap(it->bounds(it->pos))) continue;
            orbCollection(*it,{});
            experience.collect(it->value,tickCount,[this](float volume){sound.play("random.levelup",volume);});
            orbs.erase(it);
            break;
        }
    }
    worldgen::detail::JavaRandom dropRandom{QRandomGenerator::global()->generate64()};
    void spawnDrop(ItemStack stack,Vec pos,Vec velocity,int delay=0,int age=0,int health=5,int fire=0) {
        if(!stack) return;
        auto state=ItemDrop::MotionState::at(pos,velocity,dropRandom.unitFloat()*2*std::numbers::pi_v<float>);
        state.delay=delay;state.age=age;state.health=health;state.fire=fire;
        drops.push_back({state,stack});
    }
    Vec defaultDropVelocity() {
        return {dropRandom.unitFloat()*.2f-.1f,.2f,dropRandom.unitFloat()*.2f-.1f};
    }
    void dropBlockStack(Cell c,ItemStack stack) {
        Vec pos;
        for(int i=0;i<3;++i) pos[i]=c[i]+.25+dropRandom.unitFloat()*.5f;
        spawnDrop(stack,pos,defaultDropVelocity(),10);
    }
    void scatterSlot(Cell c,ItemStack stack) {
        if(!stack) return;
        Vec pos;
        for(int i=0;i<3;++i) pos[i]=c[i]+(dropRandom.unitFloat()*.8f+.1f);
        while(stack) {
            const auto part=stack.split(10+dropRandom.integer(21));
            spawnDrop(part,pos,{dropRandom.gaussian()*.05f,.2f+dropRandom.gaussian()*.05f,
                               dropRandom.gaussian()*.05f});
        }
    }
    void throwStack(ItemStack stack,bool directed) {
        if(remote) {
            if(stack && instant && directed) remote->creativeSlot(-1,stack);
            return;
        }
        if(!stack) return;
        auto origin=eye(motion.feet());
        origin[1]-=.3f;
        Vec velocity;
        if(directed) {
            auto direction=look();
            const float angle=dropRandom.unitFloat()*std::numbers::pi_v<float>*2;
            const float spread=.02f*dropRandom.unitFloat();
            const float high=dropRandom.unitFloat(),low=dropRandom.unitFloat();
            velocity={direction[0]*.3f+std::cos(double(angle))*spread,
                      direction[1]*.3f+.1f+(high-low)*.1f,
                      direction[2]*.3f+std::sin(double(angle))*spread};
        } else {
            const float speed=dropRandom.unitFloat()*.5f;
            const float angle=dropRandom.unitFloat()*std::numbers::pi_v<float>*2;
            velocity={-trig(angle)*speed,.2f,trig(angle,true)*speed};
        }
        spawnDrop(stack,origin,velocity,40);
    }
    void useBucket(int item) {
        if(mode==2) return;
        const bool empty=item==Item::Bucket;
        const auto start=eye();
        auto hit=pickBlock(terrain,start,displacement(start,look(),5),
                           empty?BlockPick::LiquidSources:BlockPick::BucketPlacement);
        if(!hit) return;
        if(empty) {
            auto source=get(hit->cell);
            if(!Item::liquidSource(source) || !LiquidTicks::inside(hit->cell)) return;
            terrain.editBlock(hit->cell,Item::Air);
            if(instant) return;
            ItemStack filled{Item::lava(source)?Item::LavaBucket:Item::WaterBucket,1};
            auto &held=selected();
            held.take();
            if(!held) held=filled;
            else if(!inventory.pickup(filled)) throwStack(filled,true);
        } else if(terrain.canPourLiquid(hit->previous)) {
            auto pos=hit->previous;
            auto old=get(pos);
            if(Item::plant(old)) removePlant(pos,old,true);
            else if(old==Item::Lily || old==Item::FlowerPot) dropBrokenPlant(pos,old);
            terrain.editBlock(pos,item==Item::LavaBucket?Item::Lava:Item::Water);
            if(!instant) selected()={Item::Bucket,1};
        }
    }
    static ItemStack readStack(const QJsonValue &value) {
        const auto a=value.toArray();
        if(a.size()<2) return {};
        int id=a[0].toInt(),count=std::clamp(a[1].toInt(),0,Item::limit(id));
        if(!count) return {};
        ItemStack result{id,count,std::clamp(a.size()>2?a[2].toInt():0,0,Item::get(id).durability)};
        if(a.size()>3) {
            unsigned n=0;
            for(auto value:a[3].toArray()) {
                const auto pair=value.toArray();
                if(pair.size()!=2 || n==result.enchantments.size()) break;
                int enchant=pair[0].toInt(-1),level=pair[1].toInt();
                if(enchant>=0 && enchant<=62 && level>0 && level<=5)
                    result.enchantments[n++]={std::uint8_t(enchant),std::uint8_t(level)};
            }
        }
        return result;
    }
    static QJsonArray stackData(const ItemStack &s) {
        QJsonArray stack{s.item,s.count,s.damage},enchantments;
        for(auto e:s.enchantments) if(e.level) enchantments.append(QJsonArray{e.id,e.level});
        if(!enchantments.isEmpty()) stack.append(enchantments);
        return stack;
    }
    void itemCollection(ItemStack stack,const ItemDrop::MotionState &item,std::optional<int> collector,Vec feet) {
        const float a=dropRandom.unitFloat(),b=dropRandom.unitFloat();
        remoteSound("random.pop",remote?item.pos:feet,.2f,((a-b)*.7f+1)*2);
        if(stack) collections.push_back({stack,item.pos,feet,collector,item.age,0,item.phase});
    }
    void tickDrops() {
        ItemDrop::tick(drops,terrain,
            [this](const char *event,Vec p,float volume,float pitch){remoteSound(event,p,volume,pitch);},
            [this](Vec p,Vec v){itemSplash(p,v);},[this]{return dropRandom.unitFloat();});
    }
    void collectDrops() {
        if(mode==3 || dead()) return;
        const auto contact=ItemDrop::expand(motion.body,{1,.5,1});
        for(auto &d:drops) {
            if(d.delay!=0 || !terrain.cached(ItemDrop::column(d.pos)) ||
               !contact.overlap(ItemDrop::bounds(d.pos))) continue;
            const auto taken=d.stack;
            if(!inventory.pickup(d.stack,instant)) continue;
            itemCollection(taken,d,{},motion.feet());
        }
        std::erase_if(drops,[](const Drop &d){return !d.stack;});
    }
    static void entityDamageModel(std::vector<Vertex> &mesh,std::size_t start,V feet,float yaw,bool hurt,float death,
                                  float deathAngle=90.f) {
        if(!hurt && death<=0) return;
        QMatrix4x4 transform;
        transform.rotate(-yaw,0,1,0);
        transform.rotate(std::min(1.f,std::sqrt(death*1.6f))*deathAngle,0,0,1);
        transform.rotate(yaw,0,1,0);
        for(auto i=start;i<mesh.size();++i) {
            auto &v=mesh[i];
            if(hurt) v.tint=float(0xff7070);
            if(death>0) {
                auto p=feet+transform.map(V(v.x,v.y,v.z)-feet);
                v.x=p.x();v.y=p.y();v.z=p.z();
            }
        }
    }
    void appendPlayer(std::vector<Vertex> &mesh,Vec feet,Cell origin,const std::array<bool,6> &layers) {
        PlayerPose pose;
        pose.bodyYaw=previousBodyYaw+std::remainder(bodyYaw-previousBodyYaw,360.f)*partial;
        pose.headYaw=camera.yaw;
        pose.pitch=camera.pitch;
        pose.walkPhase=limbPhase-limbAmount*(1-partial);
        pose.walkAmount=std::lerp(previousLimbAmount,limbAmount,partial);
        pose.age=tickCount+partial;
        pose.swing=hand.swingAt(partial);
        pose.crouched=sneaking;
        pose.slim=slim;
        pose.heldItem=selected().item;
        pose.blocking=hand.guarding && Item::get(pose.heldItem).tool==Item::Sword;
        pose.drawingBow=pose.heldItem==Item::Bow && hand.drawingBow();
        pose.attachedArrows=remote?remote->attachedArrows():playerArrows.count;
        pose.entityId=remote?remote->localEntityId():0;
        pose.hasCape=hasCape && showCape;
        pose.layers=layers;
        if constexpr(ArmorModel::inWorldAtlas) pose.armor=armorMaterials();
        auto view=lookDirection(bodyYaw,0);
        pose.capeLift=std::clamp(float(-motion.velocity[1]*14),-6.f,32.f)+
            std::max(0.f,float(motion.velocity[0]*view[0]+motion.velocity[2]*view[2]))*115.f;
        const auto &held=pose.drawingBow?bowPullMeshes[Bow::tile(hand.bowTicks)-Item::BowPull0]:itemMeshes[pose.heldItem];
        const auto model=PlayerModel::sample(relative(feet,origin),pose);
        model.append(mesh,pose,thirdPersonDisplay[pose.heldItem],held);
        model.appendArrows(mesh,pose);
    }
    float previousBodyYaw=0,bodyYaw=0;
public:
    QSet<int> keys;
    bool instant=false,hardcore=false,flying=false,commands=false,doMobSpawning=true,doMobLoot=true,keepInventory=false;
    int mode=0; // survival, creative, adventure, spectator
    int difficulty=2;
    QString name,seed;
    void setParticleQuality(Particle::Quality quality) {
        particleQuality=quality;
        effects.context(motion.feet(),particleQuality);
    }
    void attachServer(Multiplayer::Client &connection) {
        remote=&connection;
        resetRemoteWorld();
    }
    void resetRemoteWorld() {
        terrain.configureRemote();remoteDig.reset();dig.cancel();motion.velocity={};
        spawnerView.clear();effects.clear();collections.clear();orbCollections.clear();arrowCollections.clear();orbs.clear();experience={};
        playerWater={};entityWater.clear();
        air={};
        waterBreathing=fatigueTicks=0;immersionLight={};weather={};
        survival.poison=survival.poisonAmplifier=0;
        inventory={};serverItems={};serverArmor={};hand={};hand.slim=slim;
        remoteWindow=0;remoteChestSlots=0;remoteResult.reset();
    }
    void setWeather(Weather::Kind kind,int seconds) {weather.set(kind,seconds);}
    int randomTickSpeed() const {return frozenSurface.rate;}
    void setRandomTickSpeed(int rate) {frozenSurface.rate=std::clamp(rate,0,FrozenSurface::Ticks::maxSpeed);}
    void remoteWeather(int reason,float value) {weather.packet(reason,value);}
    int dayTime() const {return daylight.time;}
    void setDayTime(qint64 tick) {daylight.set(tick);}
    bool daytimeMoving() const {return daylight.moving;}
    void setDaytimeMoving(bool enabled) {daylight.moving=enabled;}
    void remoteTime(qint64 value) {daylight.fromServer(value);}
    void remoteVelocity(Vec velocity) {motion.velocity=velocity;}
    bool remoteReady() const {
        auto p=blockAt(motion.feet());
        return remote && remote->hasPosition() && terrain.cached({p[0]>>4,p[2]>>4});
    }
    void remoteColumn(Chunk key,bool full,unsigned mask,QByteArrayView bytes,bool sky) {
        if(full && bytes.isEmpty()) {terrain.removeRemoteColumn(key);spawnerView.remove(key);}
        else {
            terrain.receiveRemoteColumn(key,full,std::uint16_t(mask),{bytes.data(),size_t(bytes.size())},sky);
            spawnerView.refresh(key,terrain);
        }
    }
    void remoteBlockChange(Cell cell,unsigned state) {
        terrain.receiveRemoteBlock(cell,state);
        spawnerView.blockChanged(cell,get(cell));
        if(remoteDig && remoteDig->cell==cell && !get(cell)) {
            remoteDig.reset();dig.cancel();
        }
    }
    void remoteItemCollection(ItemStack stack,const ItemDrop::MotionState &item,std::optional<int> collector) {
        if(!remote || !remote->hasPosition()) return;
        Vec feet=motion.feet();
        if(collector) {
            if(auto it=remote->entities.find(*collector);it!=remote->entities.end()) feet=it->second.display;
            else collector.reset();
        }
        itemCollection(stack,item,collector,feet);
    }
    void remoteOrbCollection(const Experience::Orb &orb,std::optional<int> collector) {
        if(remote && remote->hasPosition()) orbCollection(orb,collector);
    }
    void arrowCollection(const Arrow::Flight &shot,std::optional<int> collector) {
        const Vec feet=collectorFeet(collector);
        const float a=dropRandom.unitFloat(),b=dropRandom.unitFloat();
        remoteSound("random.pop",remote?shot.pos:feet,.2f,((a-b)*.7f+1)*2);
        arrowCollections.push_back({{shot.pos,feet,collector,0},shot});
    }
    void remoteExperience(float progress,int level,int total) {
        experience.progress=progress;experience.level=level;experience.total=total;
    }
    void tntSmoke(Vec p) {effects.spawn(Particle::Smoke,p,{},terrain);}
    void arrowParticle(int id,Vec p,Vec v) {effects.spawn(id,p,v,terrain);}
    void arrowHitPlayer() {sound.play("random.successful_hit",.18f,.45f);}
    void rocketSpark(Vec p,Vec velocity) {effects.rocketSpark(p,velocity[1],terrain);}
    void remoteFireworkBurst(Vec p,Vec velocity,const std::vector<Particle::FireworkStar> &stars) {
        if(remoteReady()) effects.launchFireworkBurst(p,velocity,stars);
    }
    void remoteElderCurse() {
        if(!remoteReady()) return;
        const auto pos=motion.feet();
        effects.spawn(Particle::MobAppearance,pos,{},terrain,true);
        remoteSound("mob.guardian.curse",pos,1,1);
    }
    void remoteExplosion(Vec center,float strength,const std::vector<Cell> &cells,Vec impulse) {
        if(remote->hasPosition()) {
            effects.context(motion.feet(),particleQuality);
            effects.explosion(center,strength,cells,terrain);
            // bcy adds this to existing motion, unlike the entity velocity packet.
            motion.velocity=displacement(motion.velocity,impulse);
        }
        for(auto cell:cells) remoteBlockChange(cell,0);
        // Vanilla sends the explosion sound separately (lb -> 0x29).
    }
    void remoteSpawner(Cell cell,Multiplayer::SpawnerData data) {
        if(get(cell)==Item::Spawner) spawnerView.synchronize(cell,std::move(data));
    }
    void remoteSpawnerReset(Cell cell) {spawnerView.resetDelay(cell);}
    static Block particleBlockState(int packed) {
        const unsigned id=unsigned(packed)&4095u,meta=(unsigned(packed)>>12)&15u;
        // afh.d/f packing is different from the section stream's block<<4.
        return id>197 || id==166?Block(Item::Air):remoteBlock((id<<4)|meta);
    }
    void potionSmash(Cell cell,int data) {
        effects.potionSmash(cell,data,potionSurface(data),terrain);
        remoteSound("game.potion.smash",{cell[0]+.5,cell[1]+.5,cell[2]+.5},
                    1.f,.9f+QRandomGenerator::global()->generateDouble()*.1f);
    }
    void dispenserSound(Cell cell,int event) {
        remoteSound(event==1002?"random.bow":"random.click",
                    {cell[0]+.5,cell[1]+.5,cell[2]+.5},1.f,event==1000?1.f:1.2f);
    }
    void remoteWorldEffect(Cell cell,int event,int data,bool global) {
        // 1.8.9 bfr global events are dragon death and Wither spawn sounds.
        if(global || !remoteReady()) return;
        effects.context(motion.feet(),particleQuality);
        const Vec center{cell[0]+.5,cell[1]+.5,cell[2]+.5};
        const double d=Animals::distanceSquared(center,motion.feet());
        if(d>64*64) return; // same radius as the server's effect delivery
        switch(event) {
        case 1000:case 1001:case 1002:dispenserSound(cell,event);break;
        case 1004: // bfr: this event plays the sound only.
            remoteSound("random.fizz",center,.5f,LiquidDisplay::fizzPitch(liquidDisplayRandom));
            break;
        case 2000: effects.directionalSmoke(cell,data,terrain);break;
        case 2001: breakFeedback(cell,particleBlockState(data),float(std::max(0.,1-std::sqrt(d)/16)));break;
        case 2002:potionSmash(cell,data);break;
        case 2004:effects.cageBurst(cell,terrain);break;
        }
    }
    void remoteNoteBlock(Cell cell,int instrument,int pitch) {
        if(!remoteReady() || pitch>24) return;
        // aii: the server's block action carries the already chosen instrument
        // and note. Unlike /particle, this also plays the sound at block center.
        static constexpr const char *sounds[]{"note.harp","note.bd","note.snare","note.hat","note.bassattack"};
        if(instrument<0 || instrument>=int(std::size(sounds))) instrument=0;
        const Vec center{cell[0]+.5,cell[1]+.5,cell[2]+.5};
        remoteSound(sounds[instrument],center,3.f,std::exp2((pitch-12)/12.f));
        effects.context(motion.feet(),particleQuality);
        effects.spawn(Particle::Note,{center[0],cell[1]+1.2,center[2]},{pitch/24.,0,0},terrain);
    }
    static Particle::Surface potionSurface(int meta) {
        return {meta&16384?Item::SplashPotionParticle:Item::DrinkablePotionParticle,1,0xffffff};
    }
    void remoteParticles(const Particle::Packet &packet) {
        if(!remote || !remote->hasPosition()) return;
        effects.context(motion.feet(),particleQuality);
        effects.receive(packet,terrain,[&](int id,Cell c,std::array<int,2> args)->Particle::Surface {
            if(id!=Particle::ItemCrack) return blockParticle(c,particleBlockState(args[0]));
            switch(args[0]) {
            case 332:return {Item::Snowball,1,0xffffff};
            case 341:return {Item::SlimeParticle,1,0xffffff};
            case 373:return potionSurface(args[1]);
            default: {
                const auto stack=Multiplayer::decodeStack(args[0],1,args[1]);
                if(!stack || stack.item>=Item::End) return {};
                if(Item::isBlock(stack.item)) {
                    auto material=blockParticle(c,stack.item);material.tint=0xffffff;return material;
                }
                return {stack.item,1,0xffffff};
            }
            }
        });
    }
    void thrownItemImpact(ThrownItem::Flight &shot,Vec at,bool authoritative) {
        if(shot.item==Item::ExperienceBottle) {
            if(!authoritative) return;
            // xb: the world effect uses the floored cell and the water
            // potion sprite, while XP starts at the actual flight position.
            ThrownItem::bottleImpact(at,bottleRandom,
                [this](Cell c,int data){potionSmash(c,data);},
                [this](Vec p,int total){spawnExperience(p,total);});
        } else if(shot.item==Item::Egg) {
            if(authoritative) if(int count=shot.hatch()) animals.hatchChickens(at,shot.yaw,count,animalSeed);
            for(int i=0;i<8;++i)
                effects.spawn(Particle::ItemCrack,at,shot.shellVelocity(),terrain,false,{Item::Egg,1,0xffffff});
        } else for(int i=0;i<8;++i) effects.spawn(Particle::Snowball,at,{},terrain);
    }
    void thrownItemBubbles(Vec at,Vec speed) {
        for(int i=0;i<4;++i) effects.spawn(Particle::Bubble,at,speed,terrain);
    }
    void thrownItemSplash(Vec at,Vec speed) {
        LiquidDisplay::splash({at,.25,.25},speed,liquidDisplayRandom,
            [&](int id,Vec p,Vec v){effects.spawn(id,p,v,terrain);},
            [&](float volume,float pitch){if(!remote) remoteSound("game.neutral.swim.splash",at,volume,pitch);});
    }
    void itemSplash(Vec at,Vec speed) {
        LiquidDisplay::splash({at,.25,.25},speed,liquidDisplayRandom,
            [&](int id,Vec p,Vec v){effects.spawn(id,p,v,terrain);},
            [&](float volume,float pitch){remoteSound("game.neutral.swim.splash",at,volume,pitch);});
    }
    static Particle::Body bodyOf(const Animals::Mob &mob) {
        const auto b=mob.bounds();
        return {mob.feet(),b.hi[0]-b.lo[0],b.hi[1]-b.lo[1]};
    }
    static std::optional<Particle::Body> bodyOf(const Multiplayer::Entity &e) {
        if(e.object || e.orb) return {};
        if(auto size=AnimalModel::remoteSize(e.kind,e.baby,e.witherSkeleton))
            return Particle::Body{e.display,size->width,size->height};
        return {};
    }
    void remoteMobFeedback(const Multiplayer::Entity &e,int status) {
        if(!remoteReady() || e.object || e.orb) return;
        const bool villager=e.kind==120;
        int type=-1;
        if(villager && status>=12 && status<=14)
            type=status==12?Particle::Heart:status==13?Particle::AngryVillager:Particle::HappyVillager;
        else if(status==18 && (e.kind==90 || e.kind==91 || e.kind==92 || e.kind==93 || e.kind==95 || e.kind==96 ||
                              e.kind==98 || e.kind==100 || e.kind==101)) type=Particle::Heart;
        else if((status==6 || status==7) && (e.kind==95 || e.kind==98 || e.kind==100))
            type=status==7?Particle::Heart:Particle::Smoke;
        if(type<0) return;
        auto body=bodyOf(e);
        if(villager) body=Particle::Body{e.display,e.baby?.3f:.6f,e.baby?.9f:1.8f};
        if(!body && e.kind==98) body=Particle::Body{e.display,e.baby?.3f:.6f,e.baby?.35f:.7f};
        if(!body) return;
        effects.context(motion.feet(),particleQuality);
        effects.mobFeedback(type,*body,villager,terrain);
    }
    void tickLiquidDisplay() {
        const auto player=motion.feet();
        auto spawn=[&](int id,Vec p,Vec v){effects.spawn(id,p,v,terrain);};
        auto play=[&](const char *name,Vec p,float volume,float pitch) {
            remoteSound(QString::fromLatin1(name),p,volume,pitch);
        };
        auto entry=[&](LiquidDisplay::Contact &state,Particle::Body body,Vec velocity,const char *soundEvent) {
            if(!state.entered(LiquidDisplay::waterContact(terrain,body))) return;
            LiquidDisplay::splash(body,velocity,liquidDisplayRandom,spawn,[&](float volume,float pitch) {
                if(soundEvent) play(soundEvent,body.feet,volume,pitch);
            });
        };
        entry(playerWater,{player,.6f,1.8f},motion.velocity,"game.player.swim.splash");
        auto entityEntry=[&](std::uint64_t id,Particle::Body body,Vec velocity,const char *event) {
            if(Animals::distanceSquared(player,body.feet)>20*20) return;
            auto &state=entityWater[id];
            state.lastTick=tickCount;
            entry(state.contact,body,velocity,event);
        };
        if(remote) {
            // The server already supplies sounds for its other entities.
            for(const auto &[id,e]:remote->entities) if(auto body=bodyOf(e)) {
                Vec v;
                for(int k=0;k<3;++k) v[k]=e.display[k]-e.previous[k];
                entityEntry(std::uint32_t(id),*body,v,nullptr);
            }
        } else animals.visible(player,2,[&](const Animals::Mob &mob) {
            entityEntry(mob.serial(),bodyOf(mob),mob.velocity(),
                Animals::hostile(mob.kind)?"game.hostile.swim.splash":"game.neutral.swim.splash");
        });
        std::erase_if(entityWater,[&](const auto &e){return e.second.lastTick!=tickCount;});
        LiquidDisplay::tick(terrain,blockAt(player),displayPositions,liquidDisplayRandom,spawn,play);
    }
    void remoteCritical(int id,bool magic) {
        if(!remoteReady()) return;
        if(auto e=remote->entities.find(id);e!=remote->entities.end()) if(auto body=bodyOf(e->second)) {
            effects.context(motion.feet(),particleQuality);
            effects.critical(std::uint32_t(id),*body,magic,terrain);
        }
    }
    void remotePoison(int ticks,int amplifier) {
        if(ticks) survival.applyPoison(ticks,amplifier);
        else survival.poison=survival.poisonAmplifier=0;
    }
    void remoteWaterBreathing(int ticks) {waterBreathing=ticks;}
    void remoteMiningFatigue(int ticks,int level) {fatigueTicks=ticks;fatigueLevel=level;}
    void remoteAir(int ticks) {
        if(air.synchronize(ticks) && remoteReady()) {
            effects.context(motion.feet(),particleQuality);
            effects.drowning(motion.feet(),motion.velocity,terrain);
        }
    }
    void remoteDrowning(int id) {
        if(!remoteReady()) return;
        const auto e=remote->entities.find(id);
        if(e==remote->entities.end() || !bodyOf(e->second)) return;
        const auto &entity=e->second;
        Vec v;
        for(int i=0;i<3;++i) v[i]=entity.display[i]-entity.previous[i];
        effects.context(motion.feet(),particleQuality);
        effects.drowning(entity.display,v,terrain);
    }
    void remoteSpawnPuff(Vec feet,int id) {
        const auto kind=worldgen::AnimalKind(id);
        if(Animals::traits(kind).width>0 && Animals::distanceSquared(feet,motion.feet())<32*32)
            effects.spawnPuff({feet,Animals::traits(kind).width,Animals::traits(kind).height},terrain);
    }
    void remotePosition(Vec pos,float yaw,float pitch,unsigned flags) {
        auto before=motion.feet();
        for(int i=0;i<3;++i) {
            if(flags&(1u<<i)) pos[i]+=before[i];
            else motion.velocity[i]=0;
        }
        motion.body=Box::player(pos);motion.grounded=false;
        camera.previous=pos;
        camera.yaw=std::remainder(yaw+(flags&8?camera.yaw:0.f),360.f);
        camera.pitch=std::clamp(pitch+(flags&16?camera.pitch:0.f),-90.f,90.f);
        previousBodyYaw=bodyYaw=camera.yaw;
        remote->motionConfirm(pos,camera.yaw,camera.pitch);
    }
    void remoteHealth(float health,int food,float saturation) {
        if(health<survival.health) {
            survival.damage(survival.health-health);
            sound.play(health<=0?"game.player.die":"game.player.hurt");
        }
        survival.health=std::clamp(health,0.f,20.f);
        survival.food=std::clamp(food,0,20);
        survival.saturation=std::clamp(saturation,0.f,float(survival.food));
    }
    void remoteAbilities(int mask,float speed) {
        mayFly=mask&4;flying=mask&2;serverFlySpeed=std::clamp(speed,.001f,1.f);
    }
    void remoteSlot(int window,int index,ItemStack stack) {
        if(window==-2 && index>=0 && index<9) {
            if(slot!=index) {stopUse();cancelDig();slot=index;}
            return;
        }
        if(window==-1 && index==-1) {inventory.cursor=stack;return;}
        if(window==0) {
            if(index>=5 && index<9) inventory.armor[index-5]=serverArmor[index-5]=stack;
            else if(index>=9 && index<45) {
                int local=index>=36?index-36:index;
                if(local==slot && hand.drawingBow() && !inventory.items[local].same(stack)) stopUse();
                inventory.items[local]=serverItems[local]=stack;
            } else if(!remoteWindow && !instant) {
                if(index==0) remoteResult=stack;
                if(index>=1 && index<=4) inventory.grid[index-1]=stack;
            }
        } else if(window==remoteWindow) {
            const int first=storagePage()?remoteChestSlots:inventoryPage==FurnacePage?3:10;
            if(index>=first && index<first+36) {
                int local=index-first;
                local=local<27?local+9:local-27;
                inventory.items[local]=serverItems[local]=stack;
            } else if(index>=0 && index<first) {
                if(storagePage()) remoteChest[index]=stack;
                else if(inventoryPage==FurnacePage) remoteFurnace.contents[index]=stack;
                else if(index==0) remoteResult=stack;
                else inventory.grid[index-1]=stack;
            }
        }
    }
    bool remoteOpenWindow(int id,const QString &kind,QString title,int slotCount) {
        if(!id) return false;
        if(kind=="minecraft:crafting_table") {
            inventoryPage=Workbench;inventory.open(true);
        } else if((kind=="minecraft:chest" || kind=="minecraft:container") && (slotCount==27 || slotCount==54)) {
            inventoryPage=ChestPage;remoteChestSlots=slotCount;remoteChest={};
            inventory.openChest(std::span(remoteChest).first(slotCount));
        } else if(kind=="minecraft:dispenser" && slotCount==9) {
            inventoryPage=DispenserPage;remoteChestSlots=slotCount;remoteChest={};
            inventory.openChest(std::span(remoteChest).first(slotCount));
        } else if(kind=="minecraft:furnace" && slotCount==3) {
            inventoryPage=FurnacePage;remoteFurnace={};remoteCookTime=200;
            inventory.openFurnace(remoteFurnace);
        } else {remote->closeWindow(id);return false;}
        remoteWindow=id;remoteWindowTitle=std::move(title);
        inventory.cursor={};inventory.grid={};remoteResult.reset();
        return true;
    }
    bool remoteCloseWindow(int id) {
        if(id!=remoteWindow || !id) return false;
        remoteWindow=0;remoteChestSlots=0;remoteResult.reset();
        return true;
    }
    void remoteWindowProperty(int window,int property,int value) {
        if(!window || window!=remoteWindow || inventoryPage!=FurnacePage) return;
        switch(property) {
        case 0:remoteFurnace.burn=std::max(0,value);break;
        case 1:remoteFurnace.fuelTime=std::max(0,value);break;
        case 2:remoteFurnace.cook=std::max(0,value);break;
        case 3:remoteCookTime=std::max(1,value);break;
        }
    }
    void remoteSound(const QString &name,Vec position,float volume,float pitch) {
        auto p=motion.feet();
        double distance=std::hypot(p[0]-position[0],p[1]-position[1],p[2]-position[2]);
        sound.play(name,std::clamp(volume,0.f,4.f)*float(std::clamp(1-distance/(16*std::max(1.f,volume)),0.,1.)),
                   std::clamp(pitch,.05f,4.f));
    }
    void syncCreativeSlots() {
        if(!remote || !instant || remoteWindow) return;
        for(int i=0;i<36;++i) if(serverItems[i]!=inventory.items[i]) {
            remote->creativeSlot(i<9?i+36:i,inventory.items[i]);
            serverItems[i]=inventory.items[i];
        }
        for(int i=0;i<4;++i) if(serverArmor[i]!=inventory.armor[i]) {
            remote->creativeSlot(i+5,inventory.armor[i]);
            serverArmor[i]=inventory.armor[i];
        }
    }
    static QByteArray presetName(worldgen::Preset type) {
        switch(type) {
        case worldgen::Preset::Normal:return "default";
        case worldgen::Preset::LargeBiomes:return "largeBiomes";
        case worldgen::Preset::Amplified:return "amplified";
        default:return "flat";
        }
    }
    static worldgen::Preset savedPreset(const QJsonValue &value) {
        auto type=value.toString();
        if(type=="default") return worldgen::Preset::Normal;
        if(type=="largeBiomes") return worldgen::Preset::LargeBiomes;
        if(type=="amplified") return worldgen::Preset::Amplified;
        return worldgen::Preset::Flat;
    }
    void jumpPressed() {
        if(remote?!mayFly:!instant) return;
        if(jumpTap) {
            flying=!flying;jumpTap=0;motion.velocity[1]=0;
            if(remote) remote->flying(flying);
        }
        else jumpTap=7;
    }
    void setMode(int next) {
        mode=next;
        instant=mode==1;
        flying=mode==3;
        stopUse(); cancelDig();
    }
    void resetMeshes() {terrain.dirty.clear();}
    void capeVisible(bool visible) {showCape=visible;}
    void skin(const Skin &chosen,bool sleeve) {
        chosen.upload(textures);
        slim=chosen.slim;
        hasCape=!chosen.cape.isNull();
        hand.slim=slim;
        for(int i=0;i<6;++i) {
            auto base=chosen.face(Skin::RightArm,i);
            QPainter p(&base);
            if(sleeve) p.drawImage(0,0,chosen.face(Skin::RightArm,i,true));
            p.end();
            textures[i+13]=base;
        }
    }
    bool playerState(const QJsonObject &data,std::stop_token stop={}) {
        preset=savedPreset(data.value("generator"));
        auto seedValue=seed.toLongLong();
        animalSeed=std::uint64_t(seedValue);
        animals.restore(data.value("animals").toObject(),animalSeed);
        playerArrows={};
        arrows.clear();
        for(const auto &entry:data.value("arrows").toArray()) {
            if(auto shot=Arrow::Flight::restore(entry.toObject())) arrows.push_back(std::move(*shot));
        }
        thrownItems.clear();
        for(int item:ThrownItem::items)
            for(const auto &entry:data.value(ThrownItem::saveKey(item)).toArray())
                if(auto shot=ThrownItem::Flight::restore(entry.toObject(),item,animalSeed^thrownItems.size())) thrownItems.push_back(*shot);
        blastRandom=worldgen::detail::JavaRandom(std::uint64_t(seedValue)^0x6578706c6f6465ULL);
        const auto blastState=data.value("blastRandom").toInteger(-1);
        if(blastState>=0 && blastState<(1LL<<48)) blastRandom.restoreRawState(blastState);
        charges.clear();
        for(const auto &entry:data.value("primedTnt").toArray()) {
            const auto a=entry.toArray();
            if(a.size()!=8) continue;
            Tnt::Primed charge;
            bool valid=true;
            for(int i=0;i<3;++i) {
                charge.pos[i]=a[i].toDouble(INFINITY);charge.velocity[i]=a[i+3].toDouble(INFINITY);
                valid&=std::abs(charge.pos[i])<=30'000'000 && std::abs(charge.velocity[i])<=16.;
            }
            charge.fuse=a[6].toInt(-1);
            if(!valid || charge.pos[1]<-64 || charge.pos[1]>4096 || charge.fuse<0 || charge.fuse>80) continue;
            charge.previous=charge.pos;
            charge.playerIgnited=a[7].toBool();
            charges.push_back(charge);
        }
        doMobSpawning=data.value("doMobSpawning").toBool(true);
        doMobLoot=data.value("doMobLoot").toBool(true);
        keepInventory=data.value("keepInventory").toBool(false);
        daylight.set(data.value("dayTime").toInteger(0));
        daylight.moving=data.value("doDaylightCycle").toBool(true);
        const auto atmospheric=data.value("weather").toObject();
        auto timer=[&](const char *key){return std::clamp(atmospheric.value(key).toInt(),0,20000000);};
        weather.clearTime=timer("clearTime");
        weather.rainTime=timer("rainTime");
        weather.thunderTime=timer("thunderTime");
        weather.raining=atmospheric.value("raining").toBool();
        weather.thundering=atmospheric.value("thundering").toBool();
        weather.rng=Weather::Random(std::uint64_t(seedValue)^0x736b795f74696d65ULL);
        auto random=atmospheric.value("random").toInteger(-1);
        if(random>=0 && random<(1LL<<48)) weather.rng.restoreRawState(std::uint64_t(random));
        weather.restoreStrengths();
        frozenSurface=FrozenSurface::Ticks(std::uint64_t(seedValue));
        setRandomTickSpeed(data.value("randomTickSpeed").toInt(3));
        const auto frost=atmospheric.value("surfaceRandom").toInteger(-1);
        if(frost>=0 && frost<(1LL<<48)) frozenSurface.chance.restoreRawState(std::uint64_t(frost));
        const auto locations=atmospheric.value("surfaceLocations").toInteger(-1);
        if(locations>=0 && locations<=UINT32_MAX) frozenSurface.locations=std::uint32_t(locations);
        survival.burning=std::clamp(data.value("playerFire").toInt(),0,12000);
        air.restore(data.value("playerAir").toInt(Breathing::full));
        survival.hunger=std::clamp(data.value("playerHunger").toInt(),0,600);
        survival.applyPoison(std::clamp(data.value("playerPoison").toInt(),0,32767),
                             std::clamp(data.value("playerPoisonAmplifier").toInt(),0,255));
        populationVersion=data.value("populationVersion").toInt(data.value("orePopulation").toBool()?1:0);
        mapFeatures=data.value("mapFeatures").toBool(true);
        terrain.configure(seedValue,preset,populationVersion,mapFeatures);
        auto savedSpawn=data.value("spawn").toArray();
        if(savedSpawn.size()==3 && std::abs(savedSpawn[0].toDouble())<=30000000 &&
           std::abs(savedSpawn[2].toDouble())<=30000000 && savedSpawn[1].toDouble()>=0 && savedSpawn[1].toDouble()<=256)
            spawnFeet={savedSpawn[0].toDouble(),savedSpawn[1].toDouble(),savedSpawn[2].toDouble()};
        else {
            auto [x,y,z]=terrain.spawn(seedValue,stop);
            if(stop.stop_requested()) return false;
            spawnFeet={x+.5,double(y),z+.5};
        }
        motion.body=Box::player(spawnFeet);
        camera.previous=spawnFeet;
        auto edits=data.value("edits").toArray();
        for(auto entry:edits) {
            if(stop.stop_requested()) return false;
            const auto a=entry.toArray();
            if(a.size()!=4) continue;
            Cell c{a[0].toInt(),a[1].toInt(),a[2].toInt()};
            int id=a[3].toInt(-1);
            if((id==0 || Item::isBlock(id) || id==Item::Lily || id==Item::UpperPlant) && std::abs(double(c[0]))<=30000000 && std::abs(double(c[2]))<=30000000) {
                terrain.set(c,id==Item::SnowLayerItem?Block(Item::SnowLayer1):Block(id));
                if(id==Item::FlowingLava && !data.contains("liquidTicks")) terrain.resumeLiquid(c,30);
            }
        }
        for(const auto &value:data.value("liquidTicks").toArray()) {
            if(stop.stop_requested()) return false;
            const auto tick=value.toArray();
            if(tick.size()!=4) continue;
            terrain.resumeLiquid({tick[0].toInt(),tick[1].toInt(-1),tick[2].toInt()},tick[3].toInt());
        }
        for(const auto &value:data.value("plateTicks").toArray()) {
            if(stop.stop_requested()) return false;
            const auto tick=value.toArray();
            if(tick.size()!=4) continue;
            Cell c{tick[0].toInt(),tick[1].toInt(-1),tick[2].toInt()};
            if(LiquidTicks::inside(c) && get(c)==Item::PressedStonePlate) terrain.circuits.resume(c,tick[3].toInt(20));
        }
        for(const auto &value:data.value("componentTicks").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=value.toArray();
            if(a.size()!=6) continue;
            const Cell c{a[0].toInt(),a[1].toInt(-1),a[2].toInt()};
            if(LiquidTicks::inside(c)) terrain.circuits.resumeComponent(c,a[3].toInt(),a[4].toInt(),a[5].toInt());
        }
        for(const auto &value:data.value("tripwireTicks").toArray()) {
            if(stop.stop_requested()) return false;
            const auto tick=value.toArray();
            if(tick.size()!=5) continue;
            const Cell c{tick[0].toInt(),tick[1].toInt(-1),tick[2].toInt()};
            if(!LiquidTicks::inside(c)) continue;
            const auto b=get(c);
            const bool hook=tick[3].toBool();
            if(hook?Item::tripwireHook(b):Item::tripwire(b) && (Item::tripwireMeta(b)&Tripwire::pressed))
                terrain.tripwires.resume(c,hook,tick[4].toInt(Tripwire::delay));
        }
        auto tripwirePosition=[](const QJsonArray &a) {
            return Cell{a[0].toInt(),a[1].toInt(-1),a[2].toInt()};
        };
        auto tripwirePositionValid=[](Cell c) {
            return LiquidTicks::inside(c) && std::abs(double(c[0]))<=30000000 && std::abs(double(c[2]))<=30000000;
        };
        for(const auto &value:data.value("tripwireChanges").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=value.toArray();
            if(a.size()!=5) continue;
            const auto c=tripwirePosition(a);
            if(tripwirePositionValid(c)) terrain.tripwires.resumeChange(c,a[3].toInt(),a[4].toInt());
        }
        for(const auto &value:data.value("tripwireSupports").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=value.toArray();
            if(a.size()!=3) continue;
            const auto c=tripwirePosition(a);
            if(tripwirePositionValid(c)) terrain.tripwires.resumeSupport(c);
        }
        if(const auto raw=data.value("dispenserRandom").toInteger(-1);raw>=0 && raw<(1LL<<48))
            dispenserRandom.restoreRawState(raw);
        for(const auto &entry:data.value("dispenserTicks").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=entry.toArray();
            if(a.size()!=4) continue;
            const Cell c{a[0].toInt(),a[1].toInt(-1),a[2].toInt()};
            if(LiquidTicks::inside(c)) terrain.circuits.resumeDispenser(c,a[3].toInt(4));
        }
        for(const auto &entry:data.value("dispensers").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=entry.toArray();
            if(a.size()!=4) continue;
            const Cell c{a[0].toInt(),a[1].toInt(-1),a[2].toInt()};
            const auto stacks=a[3].toArray();
            if(!LiquidTicks::inside(c) || stacks.size()!=9 || !Item::dispenser(get(c))) continue;
            auto &contents=dispensers[c];
            for(int i=0;i<9;++i) contents[i]=readStack(stacks[i]);
        }
        auto liquidRandom=data.value("liquidRandom").toInteger(-1);
        if(liquidRandom>=0) terrain.restoreLiquidRandom(std::uint64_t(liquidRandom));
        spawners.restore(animalSeed,data.value("spawnerRandom").toInteger(-1));
        for(const auto &entry:data.value("spawners").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=entry.toArray();
            if(a.size()==5) terrain.restoreCage({a[0].toInt(),a[1].toInt(-1),a[2].toInt()},a[3].toInt(20),a[4].toBool());
        }
        for(const auto &entry:data.value("chests").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=entry.toArray();
            if(a.size()!=5) continue;
            Cell c{a[0].toInt(),a[1].toInt(),a[2].toInt()};
            if(!World::inside(c) || std::abs(double(c[0]))>=30000000 || std::abs(double(c[2]))>=30000000 ||
               terrain.get(c)!=Item::Chest) continue;
            const auto contents=a[4].toArray();
            if(contents.size()!=27) continue;
            if(int facing=a[3].toInt();facing>=2 && facing<=5) terrain.orientChest(c,facing);
            for(int i=0;i<27;++i) chests[c][i]=readStack(contents[i]);
        }
        for(const auto &entry:data.value("furnaces").toArray()) {
            const auto a=entry.toArray();
            if(a.size()!=7) continue;
            Cell c{a[0].toInt(),a[1].toInt(-1),a[2].toInt()};
            if(!LiquidTicks::inside(c)) continue;
            int block=get(c);
            const auto contents=a[6].toArray();
            if(!Item::furnace(block) || contents.size()!=3) continue;
            auto &f=furnaces[c];
            f.burn=std::clamp(a[3].toInt(),0,20000);
            f.fuelTime=std::clamp(a[4].toInt(),f.burn,20000);
            f.cook=std::clamp(a[5].toInt(),0,FurnaceState::cookTime-1);
            for(int i=0;i<3;++i) f.contents[i]=readStack(contents[i]);
            if(Item::litFurnace(block)!=f.active())
                terrain.set(c,Block(Item::furnaceState(Item::furnaceFacing(block),f.active())));
        }
        auto pos=data.value("position").toArray();
        if(pos.size()==3 && std::abs(pos[0].toDouble())<=30000000 && std::abs(pos[2].toDouble())<=30000000) {
            motion.body=Box::player({pos[0].toDouble(),std::clamp(pos[1].toDouble(),-64.,4096.),pos[2].toDouble()});
            camera.previous=motion.feet();
        }
        auto inventoryData=data.value("inventory").toArray();
        if(inventoryData.size()==36) for(int i=0;i<36;++i) inventory.items[i]=readStack(inventoryData[i]);
        const auto equipment=data.value("armor").toArray();
        if(equipment.size()==4) for(int i=0;i<4;++i) {
            auto stack=readStack(equipment[i]);
            if(stack && Item::get(stack.item).armor==i) inventory.armor[i]=stack;
        }
        for(const auto &value:data.value("drops").toArray()) {
            if(stop.stop_requested()) return false;
            auto a=value.toArray();
            if(a.size()<8 || a.size()>11) continue;
            Vec pos{a[1].toDouble(),a[2].toDouble(),a[3].toDouble()};
            if(std::abs(pos[0])>30000001 || std::abs(pos[2])>30000001 || pos[1]<-64 || pos[1]>4096) continue;
            const auto speed=[&](int k){return std::clamp(a[k].toDouble(),-10.,10.);};
            const auto age=std::clamp(a[7].toInt(),-32768,5999);
            // Old saves used age > 40 for all drops, including block loot.
            const int delay=a.size()>9?std::clamp(a[9].toInt(),0,32767):std::max(0,41-std::max(0,age));
            spawnDrop(readStack(a[0]),pos,{speed(4),speed(5),speed(6)},delay,age,
                      a.size()>8?std::clamp(a[8].toInt(5),1,5):5,
                      a.size()>10?std::clamp(a[10].toInt(),-1,32767):0);
        }
        const auto xp=data.value("experience").toObject();
        experience.level=std::max(0,xp.value("level").toInt());
        experience.total=std::max(0,xp.value("total").toInt());
        experience.progress=std::clamp(float(xp.value("progress").toDouble()),0.f,1.f);
        playerDeathTicks=std::clamp(xp.value("deathTicks").toInt(-1),-1,20);
        for(const auto &value:data.value("experienceOrbs").toArray()) {
            if(stop.stop_requested()) return false;
            const auto a=value.toArray();
            if(a.size()!=9) continue;
            Experience::Orb orb;
            orb.last=orb.pos={a[0].toDouble(),a[1].toDouble(),a[2].toDouble()};
            if(std::abs(orb.pos[0])>30000001 || std::abs(orb.pos[2])>30000001 || orb.pos[1]<-64 || orb.pos[1]>4096) continue;
            for(int axis=0;axis<3;++axis) orb.velocity[axis]=std::clamp(a[3+axis].toDouble(),-10.,10.);
            orb.age=std::clamp(a[6].toInt(),-32768,5999);
            orb.health=std::clamp(a[7].toInt(5),1,255);
            orb.value=std::clamp(a[8].toInt(),0,32767);
            nextOrbId=nextOrbId%100+1;orb.id=nextOrbId;
            orb.size=.25; // pp( world ) used by the Java save loader.
            orbs.push_back(orb);
        }
        slot=std::clamp(data.value("slot").toInt(),0,8);
        hand.item=selected().item;
        camera.yaw=std::fmod(data.value("yaw").toDouble(),360.);
        camera.pitch=std::clamp(data.value("pitch").toDouble(20),-90.,90.);
        previousBodyYaw=bodyYaw=camera.yaw;
        survival.health=std::clamp(data.value("health").toDouble(20),0.,20.);
        if(!dead()) playerDeathTicks=-1;
        else if(playerDeathTicks<0) playerDeathTicks=20; // Older saves already reached the death screen.
        survival.food=std::clamp(data.value("food").toInt(20),0,20);
        survival.saturation=std::clamp(data.value("saturation").toDouble(5),0.,double(survival.food));
        flying=mode==3 || (instant && data.value("flying").toBool());
        return !stop.stop_requested();
    }
    QJsonObject saveState() const {
        auto p=motion.feet();
        QJsonArray edits,items,armor,entities,containers,liquidTicks,smelters,projectiles,cages,tnt,plateTicks,xpOrbs;
        QJsonArray dispenserInventory,dispenserTicks,componentTicks,tripwireTicks,tripwireChanges,tripwireSupports;
        std::array<QJsonArray,ThrownItem::items.size()> thrown;
        for(const auto &orb:orbs) if(orb.alive())
            xpOrbs.append(QJsonArray{orb.pos[0],orb.pos[1],orb.pos[2],orb.velocity[0],orb.velocity[1],orb.velocity[2],
                                     orb.age,orb.health,orb.value});
        for(const auto &shot:arrows) if(!shot.gone) projectiles.append(shot.save());
        for(const auto &shot:thrownItems) if(!shot.gone)
            if(const int i=ThrownItem::variant(shot.item);i>=0) thrown[i].append(shot.save());
        for(const auto &charge:charges) if(!charge.gone)
            tnt.append(QJsonArray{charge.pos[0],charge.pos[1],charge.pos[2],
                                  charge.velocity[0],charge.velocity[1],charge.velocity[2],charge.fuse,charge.playerIgnited});
        terrain.edits([&](Cell c,Block block){edits.append(QJsonArray{c[0],c[1],c[2],int(block)});});
        terrain.pendingLiquids([&](Cell c,int delay){liquidTicks.append(QJsonArray{c[0],c[1],c[2],delay});});
        terrain.circuits.saved([&](Cell c,int delay){plateTicks.append(QJsonArray{c[0],c[1],c[2],delay});});
        terrain.circuits.savedComponents([&](Cell c,int family,int delay,int priority) {
            componentTicks.append(QJsonArray{c[0],c[1],c[2],family,delay,priority});
        });
        terrain.circuits.savedDispensers([&](Cell c,int delay){dispenserTicks.append(QJsonArray{c[0],c[1],c[2],delay});});
        terrain.tripwires.saved([&](Cell c,bool hook,int delay) {
            tripwireTicks.append(QJsonArray{c[0],c[1],c[2],hook,delay});
        });
        terrain.tripwires.saveChanges([&](Cell c,int old,int next) {
            tripwireChanges.append(QJsonArray{c[0],c[1],c[2],old,next});
        });
        terrain.tripwires.saveSupports([&](Cell c){tripwireSupports.append(QJsonArray{c[0],c[1],c[2]});});
        terrain.savedCages([&](Cell c,int delay,bool placed){cages.append(QJsonArray{c[0],c[1],c[2],delay,placed});});
        for(auto item:inventory.items) items.append(stackData(item));
        for(auto item:inventory.armor) armor.append(stackData(item));
        for(const auto &d:drops) entities.append(QJsonArray{stackData(d.stack),d.pos[0],d.pos[1],d.pos[2],
                                                            d.velocity[0],d.velocity[1],d.velocity[2],d.age,d.health,d.delay,d.fire});
        // If a save occurs while a container is open, restore its transient
        // slots as drops, as if the container had been closed normally.
        auto saveTransient=[&](ItemStack item) {
            if(item) entities.append(QJsonArray{stackData(item),p[0],p[1]+1.32,p[2],0,.2,0,0,5,40,0});
        };
        saveTransient(inventory.cursor);
        for(auto item:inventory.grid) saveTransient(item);
        for(const auto &[c,contents]:chests) {
            QJsonArray stacks;
            for(const auto &s:contents) stacks.append(stackData(s));
            containers.append(QJsonArray{c[0],c[1],c[2],terrain.isPlacedChest(c)?terrain.chestFacing(c):0,stacks});
        }
        for(const auto &[c,f]:furnaces) {
            if(!f.burn && !f.cook && !f.contents[0] && !f.contents[1] && !f.contents[2]) continue;
            QJsonArray contents;
            for(const auto &stack:f.contents) contents.append(stackData(stack));
            smelters.append(QJsonArray{c[0],c[1],c[2],f.burn,f.fuelTime,f.cook,contents});
        }
        for(const auto &[c,contents]:dispensers) {
            QJsonArray stacks;
            for(const auto &s:contents) stacks.append(stackData(s));
            dispenserInventory.append(QJsonArray{c[0],c[1],c[2],stacks});
        }
        QJsonObject state{{"format",1},{"name",name},{"seed",seed},{"creative",instant},{"mode",mode},{"hardcore",hardcore},
                {"generator",QString::fromUtf8(presetName(preset))},{"populationVersion",populationVersion},
                {"mapFeatures",mapFeatures},
                {"spawn",QJsonArray{spawnFeet[0],spawnFeet[1],spawnFeet[2]}},
                {"commands",commands},{"difficulty",difficulty},{"doMobSpawning",doMobSpawning},
                {"doMobLoot",doMobLoot},{"keepInventory",keepInventory},
                {"experience",QJsonObject{{"level",experience.level},{"total",experience.total},
                  {"progress",experience.progress},{"deathTicks",playerDeathTicks}}},{"experienceOrbs",xpOrbs},
                {"dayTime",daylight.time},{"doDaylightCycle",daylight.moving},{"randomTickSpeed",frozenSurface.rate},
                {"weather",QJsonObject{{"clearTime",weather.clearTime},{"rainTime",weather.rainTime},
                    {"thunderTime",weather.thunderTime},{"raining",weather.raining},
                    {"thundering",weather.thundering},{"random",qint64(weather.rng.rawState())},
                    {"surfaceRandom",qint64(frozenSurface.chance.rawState())},{"surfaceLocations",qint64(frozenSurface.locations)}}},
                {"playerFire",survival.burning},{"playerAir",air.ticks},{"playerHunger",survival.hunger},{"position",QJsonArray{p[0],p[1],p[2]}},
                {"playerPoison",survival.poison},{"playerPoisonAmplifier",survival.poison?survival.poisonAmplifier:0},
                {"yaw",camera.yaw},{"pitch",camera.pitch},{"health",survival.health},{"food",survival.food},
                {"saturation",survival.saturation},{"edits",edits},{"inventory",items},{"armor",armor},{"drops",entities},
                {"chests",containers},{"furnaces",smelters},{"dispensers",dispenserInventory},{"slot",slot},{"flying",flying},{"liquidTicks",liquidTicks},
                {"componentTicks",componentTicks},{"dispenserTicks",dispenserTicks},{"dispenserRandom",qint64(dispenserRandom.rawState())},
                {"liquidRandom",qint64(terrain.liquidRandomState())},{"animals",animals.save()},{"arrows",projectiles},
                {"primedTnt",tnt},{"blastRandom",qint64(blastRandom.rawState())},{"plateTicks",plateTicks},
                {"tripwireTicks",tripwireTicks},{"tripwireChanges",tripwireChanges},{"tripwireSupports",tripwireSupports},
                {"spawners",cages},{"spawnerRandom",spawners.randomState()}};
        for(std::size_t i=0;i<thrown.size();++i) state[ThrownItem::saveKey(ThrownItem::items[i])]=thrown[i];
        return state;
    }
    bool dead() const {return survival.health==0;}
    bool prepareStart(const auto &cancelled,const auto &progress) const {
        if(!terrain.natural()) return !cancelled();
        const auto pos=blockAt(motion.feet());
        const int x=pos[0]>>4,z=pos[2]>>4;
        int count=0;
        progress(0);
        for(int r=0;r<=2;++r) for(int dx=-r;dx<=r;++dx) for(int dz=-r;dz<=r;++dz) {
            if(std::max(std::abs(dx),std::abs(dz))!=r) continue;
            if(cancelled()) return false;
            terrain.warm({x+dx,z+dz});
            progress(++count*100/25);
        }
        return !cancelled();
    }
    void stopUse() {
        // Changing stacks cancels wn's active use instead of releasing a shot.
        if(remote && (hand.guarding || hand.eating>0)) remote->dig(5);
        hand.guarding=false;hand.eating=0;hand.bowTicks=-1;
    }
    void releaseUse() {
        if(!hand.drawingBow()) {stopUse();return;}
        const int ticks=std::exchange(hand.bowTicks,-1);
        if(dead() || mode==3 || selected().item!=Item::Bow) return;
        if(remote) {
            remote->movement(motion.feet(),camera.yaw,camera.pitch,motion.grounded,sneaking,sprint.remaining!=0);
            remote->dig(5);
        }
        auto &bow=selected();
        auto ammo=Bow::ammo(inventory.items);
        const bool unlimited=Bow::unlimited(instant,bow);
        const float draw=Bow::charge(float(ticks));
        if(!Bow::releases(draw) || (!unlimited && ammo==inventory.items.end())) return;
        auto &random=*QRandomGenerator::global();
        sound.play("random.bow",1,Bow::pitch(float(random.generateDouble()),draw));
        if(remote) return; // Inventory and arrow are authoritative on the server.
        arrows.push_back(Arrow::Flight::player(eye(motion.feet()),camera.yaw,camera.pitch,draw,bow,instant,random.generate64()));
        if(!unlimited) ammo->take();
        if(!instant && !random.bounded(Bow::level(bow,34)+1) && ++bow.damage>Item::get(Item::Bow).durability) {
            bow={};
            sound.play("random.break",.8f,.8f+float(random.generateDouble())*.4f);
        }
    }
    static int packetSide(const BlockHit &hit) {
        constexpr int negative[]{4,0,2};
        return negative[hit.axis]+(hit.previous[hit.axis]>hit.cell[hit.axis]);
    }
    void cancelDig() {
        if(remoteDig) {
            if(remote) remote->dig(1,remoteDig->cell,packetSide(*remoteDig));
            remoteDig.reset();
        }
        dig.cancel();
    }
    void drop(bool stack) {
        if(mode==3 || !selected()) return;
        stopUse(); cancelDig();
        if(remote) {remote->dig(stack?3:4);return;}
        throwStack(selected().split(stack?selected().count:1),true);
    }
    void beginPlayerDeath() {
        if(remote || !dead() || playerDeathTicks>=0) return;
        playerDeathTicks=0;
        if(keepInventory) return;
        for(auto &stack:inventory.items) throwStack(std::exchange(stack,{}),false);
        for(auto &stack:inventory.armor) throwStack(std::exchange(stack,{}),false);
    }
    bool pendingPlayerDeath() const {return !remote && dead() && playerDeathTicks<20;}
    bool tickPlayerDeath() {
        if(!pendingPlayerDeath()) return false;
        beginPlayerDeath();
        tickOrbs(false);
        if(++playerDeathTicks!=20) return false;
        if(!keepInventory && doMobLoot) spawnExperience(motion.feet(),experience.lostOnDeath());
        return true;
    }
    void respawn() {
        if(remote) {remote->respawn();return;}
        if(pendingPlayerDeath()) return;
        if(!keepInventory) experience={};
        else experience.cooldown=0;
        playerDeathTicks=-1;
        effects.clear();collections.clear();orbCollections.clear();arrowCollections.clear();playerWater={};entityWater.clear();
        motion={};
        camera={};
        playerArrows={};
        motion.body=Box::player(spawnFeet);
        camera.previous=spawnFeet;
        sneaking=false;
        previousBodyYaw=bodyYaw=limbPhase=limbAmount=previousLimbAmount=0;
        sprint={};
        survival={};
        air={};
        waterBreathing=fatigueTicks=0;immersionLight={};
        fallDistance=stepDistance=0;
        nextStep=1;
        hand={};
        hand.slim=slim;
        hand.item=selected().item;
        stopUse();
        dig.cancel();
    }
    explicit Flat(const Resources &assets,Sound &audio):sound(audio) {
        loadResources(assets);
        terrain.setLiquidFeedback([this](Cell c) {
            effects.context(motion.feet(),particleQuality);
            LiquidDisplay::fizz(c,liquidDisplayRandom,
                [&](int id,Vec p,Vec v){effects.spawn(id,p,v,terrain);},
                [&](const char *name,Vec p,float volume,float pitch){remoteSound(QString::fromLatin1(name),p,volume,pitch);});
        });
    }
    void loadResources(const Resources &assets) {
        tripwireModels=Tripwire::Models::load(assets);
        Skin defaultRemote;
        defaultRemote.pixels=assets.originalTexture("entity/steve");
        if(!defaultRemote.pixels.isNull()) defaultRemote.uploadFaces(textures,Item::RemoteSkinFirst);
        widgets=assets.texture("gui/widgets");
        icons=assets.texture("gui/icons");
        waterOverlayTexture=assets.texture("misc/underwater");
        cloudsTexture=assets.texture("environment/clouds");
        textures[Item::RainWeatherTile]=assets.texture("environment/rain");
        textures[Item::SnowWeatherTile]=assets.texture("environment/snow");
        textures[Item::SnowyGrassSide]=assets.texture("blocks/grass_side_snowed");
        waterOverlayTiles={};
        inventoryPanel=assets.texture("gui/container/inventory");
        tablePanel=assets.texture("gui/container/crafting_table");
        chestPanel=assets.texture("gui/container/generic_54");
        dispenserPanel=assets.texture("gui/container/dispenser");
        furnacePanel=assets.texture("gui/container/furnace");
        creativePanel=assets.texture("gui/container/creative_inventory/tab_items");
        creativeInventory=assets.texture("gui/container/creative_inventory/tab_inventory");
        creativeTabs=assets.texture("gui/container/creative_inventory/tabs");
        const char *parts[]={"helmet","chestplate","leggings","boots"};
        for(int i=0;i<4;++i) armorIcons[i]=assets.texture("items/empty_armor_slot_"+QByteArray(parts[i]));
        armorTextures=ArmorModel::load(assets);
        if constexpr(ArmorModel::inWorldAtlas)
            std::copy(armorTextures.begin(),armorTextures.end(),textures.begin()+ArmorModel::firstTile);
        textures[Item::TableTop]=assets.texture("blocks/crafting_table_top");
        textures[Item::TableSide]=assets.texture("blocks/crafting_table_side");
        textures[Item::FurnaceSide]=assets.texture("blocks/furnace_side");
        textures[Item::FurnaceTop]=assets.texture("blocks/furnace_top");
        textures[Item::DispenserFrontVertical]=assets.texture("blocks/dispenser_front_vertical");
        textures[Item::TripwireTexture]=assets.texture("blocks/trip_wire");
        textures[Item::RepeaterOffTile]=assets.texture("blocks/repeater_off");
        textures[Item::RepeaterOnTile]=assets.texture("blocks/repeater_on");
        textures[Item::RepeaterSlabTile]=assets.texture("blocks/stone_slab_top");
        textures[Item::UnlitRedstoneTorchTile]=assets.texture("blocks/redstone_torch_off");
        textures[Item::FurnaceLitFront]=assets.texture("blocks/furnace_front_on");
        textures[Item::CauldronTop]=assets.texture("blocks/cauldron_top");
        textures[Item::CauldronInner]=assets.texture("blocks/cauldron_inner");
        textures[Item::CauldronBottom]=assets.texture("blocks/cauldron_bottom");
        AnimalModel::load(textures,assets);
        textures[Item::ParticleSheet]=assets.texture("particle/particles");
        textures[Item::FootprintParticle]=assets.texture("particle/footprint");
        textures[Item::BarrierParticle]=assets.texture("items/barrier");
        textures[Item::GuardianElderTile]=assets.texture("entity/guardian_elder");
        textures[Item::FireworkRocketTile]=assets.texture("items/fireworks");
        rocketMesh=hand.tool(textures[Item::FireworkRocketTile]);
        for(auto &v:rocketMesh) {v.layer=Item::FireworkRocketTile;v.face=-1;}
        textures[Item::ExperienceOrbTile]=assets.texture("entity/experience_orb");
        textures[Item::ExplosionParticle]=assets.texture("entity/explosion");
        textures[Item::RedstoneCross]=assets.texture("blocks/redstone_dust_cross");
        textures[Item::RedstoneLine]=assets.texture("blocks/redstone_dust_line");
        textures[Item::RedstoneCrossOverlay]=assets.texture("blocks/redstone_dust_cross_overlay");
        textures[Item::RedstoneLineOverlay]=assets.texture("blocks/redstone_dust_line_overlay");
        textures[Item::SlimeParticle]=assets.texture("items/slimeball");
        textures[Item::DrinkablePotionParticle]=assets.texture("items/potion_bottle_drinkable");
        textures[Item::SplashPotionParticle]=assets.texture("items/potion_bottle_splash");
        textures[Item::SandstoneTop]=assets.texture("blocks/sandstone_top");
        textures[Item::SandstoneBottom]=assets.texture("blocks/sandstone_bottom");
        textures[Item::TntTop]=assets.texture("blocks/tnt_top");
        textures[Item::TntBottom]=assets.texture("blocks/tnt_bottom");
        textures[Item::PodzolSide]=assets.texture("blocks/dirt_podzol_side");
        textures[Item::MyceliumSide]=assets.texture("blocks/mycelium_side");
        textures[Item::RedSandstoneTop]=assets.texture("blocks/red_sandstone_top");
        textures[Item::RedSandstoneBottom]=assets.texture("blocks/red_sandstone_bottom");
        auto liquidFrame=[&](const char *path) {
            auto strip=assets.texture(path);
            return strip.copy(0,0,strip.width(),std::min(strip.width(),strip.height()));
        };
        textures[Item::Water]=liquidFrame("blocks/water_still");
        textures[Item::WaterFlowTile]=liquidFrame("blocks/water_flow");
        textures[Item::Lava]=liquidFrame("blocks/lava_still");
        textures[Item::FlowingLava]=liquidFrame("blocks/lava_flow");
        textures[Skin::shadowTile]=assets.texture("misc/shadow");
        const char *names[]={"grass_side","dirt","stone","cobblestone","planks_oak","brick","sand","log_oak","gold_block","bedrock","grass_top","log_oak_top"};
        for(int i=1;i<=12;++i) {
            textures[i]=assets.texture("blocks/"+QByteArray(names[i-1]));
        }
        // aeo(1) plains biome, ady grass color, adl.a(double,double).
        constexpr double temperature=.8f,rainfall=.4f;
        auto map=assets.texture("colormap/grass");
        auto foliage=assets.texture("colormap/foliage");
        if(map.size()!=QSize(256,256) || foliage.size()!=QSize(256,256))
            throw std::runtime_error("Invalid biome colormap");
        grassColors.resize(65536);
        foliageColors.resize(65536);
        for(int y=0;y<256;++y) for(int x=0;x<256;++x) {
            grassColors[x+y*256]=map.pixel(x,y);
            foliageColors[x+y*256]=foliage.pixel(x,y);
        }
        auto tint=map.pixel(int((1-temperature)*255),int((1-rainfall*temperature)*255));
        auto overlay=assets.texture("blocks/grass_side_overlay");
        textures[Item::GrassSideUntinted]=textures[1];
        textures[Item::GrassTopUntinted]=textures[11];
        textures[Item::GrassSideOverlay]=overlay;
        for(QImage *image:{&textures[11],&overlay}) {
            for(int y=0;y<image->height();++y) for(int x=0;x<image->width();++x) {
                QRgb px=image->pixel(x,y);
                image->setPixel(x,y,qRgba(qRed(px)*qRed(tint)/255,qGreen(px)*qGreen(tint)/255,
                                          qBlue(px)*qBlue(tint)/255,qAlpha(px)));
            }
        }
        for(const auto &def:Item::catalog) {
            if(def.id>10) textures[def.id]=assets.texture(def.texture);
            if(def.armor>=0 && Armor::material(def.id,def.armor)==Armor::Leather)
                textures[def.id]=ArmorModel::leather(textures[def.id],assets.texture(QByteArray(def.texture)+"_overlay"));
        }
        textures[Item::ItemGlintTile]=assets.texture("misc/enchanted_item_glint");
        textures[Item::SpruceLogTop]=assets.texture("blocks/log_spruce_top");
        textures[Item::BirchLogTop]=assets.texture("blocks/log_birch_top");
        textures[Item::OakLeavesWorld]=textures[Item::OakLeaves];
        textures[Item::TallGrassWorld]=textures[Item::TallGrass];
        textures[Item::FernWorld]=textures[Item::Fern];
        textures[Item::ReedsWorld]=assets.texture("blocks/reeds");
        textures[Item::VineWorld]=textures[Item::Vine];
        textures[Item::CactusTop]=assets.texture("blocks/cactus_top");
        textures[Item::CactusBottom]=assets.texture("blocks/cactus_bottom");
        textures[Item::PumpkinTop]=assets.texture("blocks/pumpkin_top");
        textures[Item::PumpkinFace]=assets.texture("blocks/pumpkin_face_off");
        const char *varieties[]={"sunflower","syringa","grass","fern","rose","paeonia"};
        for(int i=0;i<6;++i) {
            QByteArray path="blocks/double_plant_"+QByteArray(varieties[i]);
            textures[Item::DoublePlantBottom+i]=assets.texture(path+"_bottom");
            textures[Item::DoublePlantTop+i]=assets.texture(path+"_top");
        }
        textures[Item::SunflowerFront]=assets.texture("blocks/double_plant_sunflower_front");
        textures[Item::SunflowerBack]=assets.texture("blocks/double_plant_sunflower_back");
        // baz's 14-pixel lid and base share the single chest texture.
        auto chest=textures[Item::Chest].scaled(64,64,Qt::IgnoreAspectRatio,Qt::FastTransformation);
        auto chestSide=[&](int x,bool latch) {
            QImage image(14,14,QImage::Format_RGBA8888);
            image.fill(Qt::transparent);
            QPainter p(&image);
            p.drawImage(QRect(0,0,14,4),chest,QRect(x,14,14,5));
            p.drawImage(0,4,chest, x,33,14,10);
            if(latch) p.drawImage(6,3,chest,1,1,2,4);
            return image;
        };
        textures[Item::Chest]=chestSide(14,true);
        textures[Item::ChestSide]=chestSide(0,false);
        textures[Item::ChestTop]=chest.copy(14,0,14,14);
        textures[Item::ChestBottom]=chest.copy(28,19,14,14);
        for(int i=0;i<10;i++)
            textures[19+i]=assets.texture("blocks/destroy_stage_"+QByteArray::number(i));
        auto vec=[](const QJsonValue &value,QVector3D fallback) {
            const auto array=value.toArray();
            if(array.size()!=3) return fallback;
            return QVector3D(array[0].toDouble(),array[1].toDouble(),array[2].toDouble());
        };
        auto readDisplay=[&](const QJsonObject &entry) {
            ItemDisplay display{vec(entry.value("rotation"),{}),vec(entry.value("translation"),{})/16,
                                vec(entry.value("scale"),{1,1,1})};
            for(int axis=0;axis<3;++axis) {
                display.rotation[axis]=std::isfinite(display.rotation[axis])?std::remainder(display.rotation[axis],360.f):0;
                display.translation[axis]=std::clamp(display.translation[axis],-1.5f,1.5f);
                display.scale[axis]=std::clamp(display.scale[axis],-4.f,4.f);
            }
            return display;
        };
        const auto bow=QJsonDocument::fromJson(assets.read("models/item/bow.json")).object();
        const auto bowThird=bow.value("display").toObject().value("thirdperson").toObject();
        bowDisplay=bowThird.isEmpty()?ItemDisplay{{5,80,-45},{.75f/16,0,.25f/16},{1,1,1}}:readDisplay(bowThird);
        thrownDisplay={};
        Hand bowItem;bowItem.item=Item::SkeletonBowTile;
        bowMesh=bowItem.tool(textures[Item::SkeletonBowTile]);
        for(int i=0;i<3;++i) {
            bowItem.item=Item::BowPull0+i;
            textures[bowItem.item]=assets.texture("items/bow_pulling_"+QByteArray::number(i));
            bowPullMeshes[i]=bowItem.tool(textures[bowItem.item]);
        }
        for(const auto &def:Item::catalog) {
            Hand item;
            item.item=def.id;
            QByteArray path="item/"+QByteArray(def.model);
            bool firstFound=false,thirdFound=false,groundFound=false,fixedFound=!ThrownItem::supported(item.item);
            firstPersonDisplay[item.item]={};
            thirdPersonDisplay[item.item]={};
            groundDisplay[item.item]={};
            for(int depth=0;depth<16 && !path.isEmpty() && !path.startsWith("builtin/");++depth) {
                auto model=QJsonDocument::fromJson(assets.read("models/"+path+".json")).object();
                auto display=model.value("display").toObject();
                if(!fixedFound && display.value("fixed").isObject()) {
                    thrownDisplay[ThrownItem::variant(item.item)]=readDisplay(display.value("fixed").toObject());
                    fixedFound=true;
                }
                if(!firstFound && display.value("firstperson").isObject()) {
                    firstPersonDisplay[item.item]=readDisplay(display.value("firstperson").toObject());
                    firstFound=true;
                }
                if(!thirdFound && display.value("thirdperson").isObject()) {
                    thirdPersonDisplay[item.item]=readDisplay(display.value("thirdperson").toObject());
                    thirdFound=true;
                }
                if(!groundFound && display.value("ground").isObject()) {
                    groundDisplay[item.item]=readDisplay(display.value("ground").toObject());
                    groundFound=true;
                }
                if(firstFound && thirdFound && groundFound && fixedFound) break;
                path=model.value("parent").toString().toUtf8();
                if(path.startsWith("minecraft:")) path.remove(0,10);
                if(path.contains(':') || path.contains("..") || path.startsWith('/')) break;
            }
            itemMeshes[item.item]=Item::sprite(item.item)?item.tool(textures[item.item]):item.geometry();
        }
        QPainter painter(&textures[1]);
        painter.drawImage(textures[1].rect(),overlay);
        painter.end();
        auto tintTexture=[](QImage &image,QColor color) {
            for(int y=0;y<image.height();++y) for(int x=0;x<image.width();++x) {
                auto px=image.pixel(x,y);
                image.setPixel(x,y,qRgba(qRed(px)*color.red()/255,qGreen(px)*color.green()/255,
                                          qBlue(px)*color.blue()/255,qAlpha(px)));
            }
        };
        tintTexture(textures[Item::Lily],QColor(0x208030));
        tintTexture(textures[Item::OakLeaves],QColor(4764952)); // adj.c
        tintTexture(textures[Item::Vine],QColor(4764952));
        tintTexture(textures[Item::SpruceLeaves],QColor(6396257)); // adj.a
        tintTexture(textures[Item::BirchLeaves],QColor(8431445)); // adj.b
        for(int id:{Item::TallGrass,Item::Fern,Item::DoubleGrass,Item::LargeFern})
            tintTexture(textures[id],QColor(map.pixel(127,127)));
    }
    void swapResources(Flat &other) {
        std::swap(textures,other.textures);
        std::swap(cloudsTexture,other.cloudsTexture);
        std::swap(tripwireModels,other.tripwireModels);
        std::swap(armorTextures,other.armorTextures);
        std::swap(grassColors,other.grassColors);
        std::swap(foliageColors,other.foliageColors);
        std::swap(firstPersonDisplay,other.firstPersonDisplay);
        std::swap(thirdPersonDisplay,other.thirdPersonDisplay);
        std::swap(groundDisplay,other.groundDisplay);
        std::swap(thrownDisplay,other.thrownDisplay);
        std::swap(itemMeshes,other.itemMeshes);
        std::swap(bowPullMeshes,other.bowPullMeshes);
        std::swap(widgets,other.widgets);
        std::swap(icons,other.icons);std::swap(inventoryPanel,other.inventoryPanel);
        std::swap(tablePanel,other.tablePanel);std::swap(creativePanel,other.creativePanel);
        std::swap(chestPanel,other.chestPanel);std::swap(furnacePanel,other.furnacePanel);
        std::swap(dispenserPanel,other.dispenserPanel);
        std::swap(creativeInventory,other.creativeInventory);std::swap(creativeTabs,other.creativeTabs);
        std::swap(armorIcons,other.armorIcons);
    }
    int tileSize() const {
        int size=16;
        for(const auto &texture:textures) size=std::max({size,texture.width(),texture.height()});
        return int(std::bit_ceil(unsigned(std::min(size,128))));
    }
    QByteArray info() const {
        auto [x,y,z]=motion.feet();
        auto c=blockAt({x,y,z});
        int quadrant=(int(std::floor(camera.yaw/90+.5f))%4+4)%4;
        const char *facing[]={"south (Towards positive Z)","west (Towards negative X)","north (Towards negative Z)","east (Towards positive X)"};
        auto hit=trace();
        auto biome=worldgen::biome(terrain.biomeId(c[0],c[2])).name;
        QString result=QString("XYZ: %1 / %2 / %3\nBlock: %4 %5 %6\nChunk: %7 %8 %9 in %10 %11 %12\nFacing: %13 (%14 / %15)\nBiome: %16\nHealth: %17  Food: %18  Saturation: %19")
            .arg(x,0,'f',3).arg(y,0,'f',5).arg(z,0,'f',3).arg(c[0]).arg(c[1]).arg(c[2])
            .arg(c[0]&15).arg(c[1]&15).arg(c[2]&15).arg(c[0]>>4).arg(c[1]>>4).arg(c[2]>>4)
            .arg(facing[quadrant]).arg(std::remainder(camera.yaw,360.f),0,'f',1).arg(camera.pitch,0,'f',1)
            .arg(QString::fromLatin1(biome.data(),biome.size()))
            .arg(survival.health).arg(survival.food).arg(survival.saturation,0,'f',1);
        if(hit) result+=QString("\nLooking at: %1 %2 %3").arg(hit->cell[0]).arg(hit->cell[1]).arg(hit->cell[2]);
        return result.toUtf8();
    }
    void look(QPoint d,float sensitivity) {camera.turn(d.x(),d.y(),sensitivity);}
    void interpolate(float t) {partial=t;}
    std::optional<Cell> pointedBlock() const {if(auto hit=trace()) return hit->cell;return {};}
    void select(int n) {
        n=(n+9)%9;
        if(n==slot) return;
        stopUse();cancelDig();slot=n;
        if(remote) remote->select(n);
    }
    void scroll(int n) {select(slot+n);}
    double entityReach(Vec start,const std::optional<BlockHit> &hit) const {
        double limit=instant?6.:3.;
        if(hit) limit=std::min(limit,std::hypot(hit->point[0]-start[0],hit->point[1]-start[1],hit->point[2]-start[2]));
        return limit;
    }
    std::optional<int> remoteTarget(Vec start,double limit) const {
        auto direction=look();
        std::optional<int> result;
        for(const auto &[id,entity]:remote->entities) {
            if(entity.object || entity.dying) continue;
            const auto size=AnimalModel::remoteSize(entity.kind,entity.baby,entity.witherSkeleton);
            if(!size) continue;
            auto pos=entity.display;
            for(int i=0;i<3;++i) pos[i]=std::lerp(entity.previous[i],pos[i],partial);
            auto bounds=Box::player(pos,size->width*.5f);
            bounds.hi[1]=pos[1]+size->height;
            if(auto near=pickEntity(bounds,start,direction,limit)) {limit=*near;result=id;}
        }
        return result;
    }
    void useThrownItem() {
        const auto item=selected().item;
        auto *random=QRandomGenerator::global();
        if(!instant) selected().take();
        sound.play("random.bow",.5f,ThrownItem::pitch(float(random->generateDouble())));
        if(!remote) thrownItems.push_back(ThrownItem::Flight::launch(eye(motion.feet()),camera.yaw,camera.pitch,random->generate64(),item));
    }
    bool beginBow() {
        if(!Bow::canDraw(instant,inventory.items)) return false;
        hand.bowTicks=0;
        cancelDig();
        return true;
    }
    static bool consumesBowClick(Block b) {
        return b==Item::Chest || b==Item::Table || Item::furnace(b) || Item::dispenser(b) || b==Item::Cauldron ||
               Item::lever(b) || Item::repeater(b);
    }
    static bool instantCircuitBreak(Block b) {
        return Tripwire::member(b) || Item::repeater(b) || Item::redstoneTorch(b);
    }
    bool remoteEdit(Qt::MouseButton button,bool repeat) {
        if(!remoteReady() || mode==3) return false;
        auto eyes=eye();
        auto hit=trace(eyes);
        double distance=entityReach(eyes,hit);
        syncCreativeSlots();
        remote->select(slot);
        remote->movement(motion.feet(),camera.yaw,camera.pitch,motion.grounded,sneaking,sprint.remaining!=0);
        if(button==Qt::LeftButton) {
            if(hand.drawingBow()) return false;
            if(auto entity=remoteTarget(eyes,distance)) {
                cancelDig();
                if(!repeat) {hand.swing();remote->swing();remote->entity(*entity,1);}
                return false;
            }
            hand.swing();remote->swing();
            if(hit && !(instant && Item::get(selected().item).tool==Item::Sword)) {
                cancelDig();
                remote->dig(0,hit->cell,packetSide(*hit));
                const auto block=get(hit->cell);
                if(!instant && !instantCircuitBreak(block)) remoteDig=hit;
                else if(block && block!=Item::Bedrock) {
                    breakFeedback(hit->cell,block);
                    if(instantCircuitBreak(block)) dig.delay=5;
                }
            }
        } else if(button==Qt::RightButton) {
            if(hand.drawingBow()) return false;
            const bool throwItem=ThrownItem::supported(selected().item);
            const bool bow=selected().item==Item::Bow;
            if(auto entity=remoteTarget(eyes,distance)) {
                remote->entity(*entity,0);
                const int kind=remote->entities.at(*entity).kind;
                // With a thrown item, ua's wolf interaction can sit the wolf
                // on the server but returns false on the client. Horse
                // interactions still consume the click (tp).
                if((!throwItem && !bow) || kind==int(Animals::Horse)) return false;
                hit.reset(); // Unhandled entity interaction falls through to item use.
            }
            if(throwItem || bow) {
                if(hit) {
                    remote->rightClick(hit->cell,packetSide(*hit),selected(),hit->point);
                    const auto b=get(hit->cell);
                    if(!sneaking && consumesBowClick(b)) {
                        hand.swing();remote->swing();return false;
                    }
                }
                remote->rightClick({-1,-1,-1},255,selected(),{-1,-1,-1});
                if(bow) beginBow();
                else useThrownItem();
                return false;
            }
            if(hit) remote->rightClick(hit->cell,packetSide(*hit),selected(),hit->point);
            else if(selected()) remote->rightClick({-1,-1,-1},255,selected(),{-1,-1,-1});
            if(hit) {hand.swing();remote->swing();}
            if(!hand.usingItem() && Item::get(selected().item).tool==Item::Sword) hand.guarding=true;
            if(!hand.usingItem() && Hand::food(selected().item) && survival.food<20)
                hand.eating=32;
        }
        return false;
    }
    void attackAnimal(Animals::Mob &mob) {
        const auto &tool=Item::get(selected().item);
        // wn uses the sum of the player's one base point and the held
        // attribute modifier (aay/za), not the tooltip's modifier alone.
        float damage=tool.tool==Item::Sword?5+tool.tier:tool.tool==Item::Axe?4+tool.tier:
                     tool.tool==Item::Pick?3+tool.tier:tool.tool==Item::Shovel?2+tool.tier:1;
        const bool critical=fallDistance>0 && !motion.grounded && !flying && !Item::water(get(blockAt(motion.feet())));
        if(critical) damage*=1.5f;
        if(!mob.attack(damage,motion.feet(),sprint.remaining!=0)) return;
        if(critical) effects.critical(mob.serial(),bodyOf(mob),false,terrain);
        survival.exhaust(.3f);
        if(!instant && tool.tool!=Item::None && (selected().damage+=tool.tool==Item::Sword?1:2)>tool.durability)
            selected()={};
        animalHurt(mob);
    }
    void animalHurt(const Animals::Mob &mob) {
        if(auto event=Animals::hurtSound(mob.kind,mob.alive())) sound.play(event,1.f,1.f);
        if(!mob.alive()) dropAnimal(mob);
    }
    void dropAnimal(const Animals::Mob &mob) {
        if(!doMobLoot || (mob.kind==Animals::Chicken && mob.juvenile())) return;
        auto pos=mob.feet();pos[1]+=.3;
        auto drop=[&](int id,int count) {if(count) spawnDrop({id,count},pos,defaultDropVelocity(),10);};
        auto &random=*QRandomGenerator::global();
        using enum worldgen::AnimalKind;
        switch(mob.kind) {
        case Pig:drop(mob.burning()?Item::CookedPork:Item::Pork,1+random.bounded(3));break;
        case Sheep:drop(Item::WhiteWool,1);drop(mob.burning()?Item::CookedMutton:Item::Mutton,1+random.bounded(2));break;
        case Cow:case Mooshroom:drop(Item::Leather,random.bounded(3));drop(mob.burning()?Item::Steak:Item::Beef,1+random.bounded(3));break;
        case Chicken:drop(Item::Feather,random.bounded(3));drop(mob.burning()?Item::CookedChicken:Item::RawChicken,1);break;
        case Rabbit:drop(Item::RabbitHide,random.bounded(2));drop(mob.burning()?Item::CookedRabbit:Item::RabbitMeat,random.bounded(2));break;
        case Horse:drop(Item::Leather,random.bounded(3));break;
        case Zombie:drop(Item::RottenFlesh,random.bounded(3));break;
        case Skeleton:drop(Item::Arrow,random.bounded(3));drop(Item::Bone,random.bounded(3));break;
        case Spider:case CaveSpider:
            drop(Item::String,random.bounded(3));
            if(mob.recentlyHitByPlayer() && !random.bounded(3)) drop(Item::SpiderEye,1);
            break;
        default:break;
        }
    }
    bool edit(Qt::MouseButton button,bool repeat=false) {
        if(remote) return remoteEdit(button,repeat);
        if(mode==3 || hand.usingItem()) return false;
        int item=selected().item;
        const auto eyes=eye();
        auto h=trace(eyes);
        if(button==Qt::LeftButton) {
            if(auto mob=animals.target(eyes,look(),entityReach(eyes,h),partial)) {
                cancelDig();
                if(!repeat) {hand.swing();attackAnimal(*mob);}
                return false;
            }
            hand.swing();
            if(h) {
                const auto b=get(h->cell);
                if(instant && Item::get(item).tool!=Item::Sword && b!=Item::Bedrock) destroy(h->cell);
                else if(mode==0 && !dig.delay && instantCircuitBreak(b)) {
                    // bda.b destroys zero-hardness blocks on mouse-down,
                    // including clicks shorter than a single game tick.
                    dig.cancel();dig.delay=5;destroy(h->cell);
                }
            }
            return false;
        }
        if(button==Qt::RightButton && h && get(h->cell)==Item::Table && (!sneaking || !item)) {
            openTable=h->cell;
            openInventory(true);
            return true;
        }
        if(button==Qt::RightButton && h && get(h->cell)==Item::Chest && (!sneaking || !item)) {
            auto c=h->cell;
            if(Item::occludes(get({c[0],c[1]+1,c[2]}))) return false;
            openChest=c;
            inventoryPage=ChestPage;
            inventory.openChest(chestAt(c));
            sound.play("random.chestopen",.5f,1.f);
            return true;
        }
        if(button==Qt::RightButton && h && Item::furnace(get(h->cell)) && (!sneaking || !item)) {
            openFurnace=h->cell;
            inventoryPage=FurnacePage;
            inventory.openFurnace(furnaces[h->cell]);
            return true;
        }
        if(button==Qt::RightButton && h && Item::dispenser(get(h->cell)) && (!sneaking || !item)) {
            openDispenser=h->cell;
            inventoryPage=DispenserPage;
            inventory.openChest(dispenserAt(*openDispenser));
            return true;
        }
        if(button==Qt::RightButton && h && (!sneaking || !item)) {
            const auto b=get(h->cell);
            if(Item::lever(b) || (mode!=2 && Item::repeater(b))) {
                if(Item::lever(b)) {
                    const int meta=Item::leverMeta(b)^8;
                    terrain.setLive(h->cell,Item::Lever0+meta);
                    const auto [x,y,z]=h->cell;
                    remoteSound("random.click",{x+.5,y+.5,z+.5},.3f,meta&8?.6f:.5f);
                } else {
                    terrain.setLive(h->cell,Item::repeaterState((Item::repeaterMeta(b)+4)&15,Item::poweredRepeater(b)));
                }
                settleRedstone();
                hand.swing();
                return false;
            }
        }
        if(button==Qt::RightButton && (item==Item::Bucket || item==Item::WaterBucket || item==Item::LavaBucket)) {
            useBucket(item);
            return false;
        }
        if(button==Qt::RightButton && ThrownItem::supported(item)) {
            if(!h || sneaking || get(h->cell)!=Item::Cauldron) useThrownItem();
            return false;
        }
        if(button==Qt::RightButton && item==Item::Bow) {
            if(!h || sneaking || !consumesBowClick(get(h->cell))) beginBow();
            return false;
        }
        if(button==Qt::RightButton && h && !sneaking && item==Item::FlintAndSteel && get(h->cell)==Item::Tnt) {
            // ake consumes durability only in survival. The actual server
            // handles the same action via the ordinary right-click packet.
            primeTnt(h->cell,true);
            auto &tool=selected();
            const int unbreaking=Armor::enchantmentLevel(tool,34);
            if(!instant && !QRandomGenerator::global()->bounded(unbreaking+1) &&
               ++tool.damage>Item::get(item).durability) tool={};
            hand.swing();
            return false;
        }
        if(button==Qt::RightButton && item==Item::Lily && mode!=2) {
            auto end=displacement(eye(),look(),reach());
            // Lily placement is handled below with the water-targeting ray.
            if(auto water=pickBlock(terrain,eye(),end,true);water && get(water->cell)==Item::Water &&
                water->axis==1 && water->previous[1]==water->cell[1]+1 && !get(water->previous) && World::inside(water->previous)) {
                terrain.editBlock(water->previous,Item::Lily);
                if(!instant) selected().take();
                hand.swing();
            }
            return false;
        }
        if(button==Qt::RightButton && item && item!=Item::Redstone && item!=Item::String && item!=Item::Repeater && !Item::isBlock(item)) {
            if(inventory.equipHeld(slot)) {
                dig.cancel();
                return false;
            }
            hand.guarding=Item::get(item).tool==Item::Sword;
            if(Hand::food(item) && survival.food<20) hand.eating=32;
            if(hand.usingItem()) dig.cancel();
            return false;
        }
        if(!h) return false;
        if(button==Qt::MiddleButton) {
            int id=Item::asItem(terrain.plantKind(h->cell,get(h->cell)));
            if(!id) return false;
            for(int i=0;i<9;i++) if(inventory.items[i].item==id) {select(i);return false;}
            for(int i=9;i<36;++i) if(inventory.items[i].item==id) {
                std::swap(inventory.items[i],selected());
                return false;
            }
            if(instant && Item::limit(id)) selected()={id,Item::limit(id)};
        }
        if(mode!=2 && button==Qt::RightButton && (Item::isBlock(item) || item==Item::Redstone || item==Item::String || item==Item::Repeater)) {
            Cell place=h->cell;
            Block target=get(place);
            if(item==Item::SnowLayerItem) {
                // aav first tries to thicken the clicked/adjacent layer.
                if(!(Item::snowLayer(target) && h->axis==1 && h->previous[1]==place[1]+1) &&
                   !Item::replaceable(target)) place=h->previous;
                const Block existing=get(place);
                const Cell below{place[0],place[1]-1,place[2]};
                if(!LiquidTicks::inside(place) || !VanillaLight::supportsSnow(get(below))) return false;
                int next=Item::SnowLayer1;
                if(Item::snowLayer(existing) && existing!=Item::SnowLayer8) {
                    if(motion.body.overlap(Box::block(place,existing))) return false;
                    next=existing+1;
                } else if(!Item::replaceable(existing) || Item::liquid(existing)) return false;
                if(Item::plant(existing)) removePlant(place,existing,false);
                terrain.editBlock(place,Block(next));
                blockSound(next,true,.5f,.8f);
                if(!instant) selected().take();
                hand.swing();
                return false;
            }
            if(target==Item::UpperPlant) target=terrain.plantKind(place,target);
            if(!Item::replaceable(target)) place=h->previous;
            Block replaced=get(place);
            int kind=terrain.plantKind(place,replaced);
            if(!World::inside(place) || !Item::replaceable(kind)) return false;
            Cell above{place[0],place[1]+1,place[2]};
            const Cell below{place[0],place[1]-1,place[2]};
            const int support=get(below);
            constexpr Cell neighbors[]={{0,0,-1},{1,0,0},{0,0,1},{-1,0,0}};
            if(item==Item::DeadBush) {
                if(support!=Item::Dirt && support!=Item::CoarseDirt && support!=Item::Podzol && support!=Item::Sand &&
                   support!=Item::RedSand && support!=Item::HardenedClay && !(support>=Item::WhiteClay && support<=Item::RedClay)) return false;
            } else if(item==Item::Reeds) {
                if(support!=Item::Reeds) {
                    if(support!=Item::Sand && support!=Item::RedSand && (!Item::plantSoil(support))) return false;
                    bool water=false;
                    for(auto d:neighbors) water|=Item::water(get({below[0]+d[0],below[1],below[2]+d[2]}));
                    if(!water) return false;
                }
            } else if(Item::plant(item) && item!=Item::Vine && !Item::plantSoil(support)) return false;
            if(item==Item::Cactus) {
                if(support!=Item::Cactus && support!=Item::Sand && support!=Item::RedSand) return false;
                for(auto d:neighbors) if(Item::solid(get({place[0]+d[0],place[1],place[2]+d[2]}))) return false;
            }
            if(item==Item::Pumpkin && !(Item::occludes(support) || support==Item::Ice)) return false;
            if((item==Item::Redstone || item==Item::Repeater || Item::stonePlate(item)) &&
               !Circuit::supports(support,Item::stonePlate(item))) return false;
            const int facing=int(std::floor(camera.yaw/90+.5f))&3;
            int mounted=0;
            if(item==Item::Lever || item==Item::RedstoneTorch) {
                mounted=Circuit::mountingState([&](Cell c){return get(c);},place,Circuit::faces[packetSide(*h)],
                                               facing,item==Item::RedstoneTorch);
                if(!mounted) return false;
            }
            int hook=0;
            if(item==Item::TripwireHook) {
                const auto face=packetSide(*h);
                if(face<2) return false;
                const auto dir=Circuit::faces[face];
                if(!VanillaLight::normalCube(get(Circuit::add(place,Tripwire::opposite(dir))))) return false;
                for(int k=0;k<4;++k) if(Item::horizontalFacing[k]==dir) hook=Item::Hook0+k;
            }
            int vineMeta=0;
            if(item==Item::Vine) {
                if(place!=h->previous || h->axis==1 || !Item::occludes(get(h->cell))) return false;
                vineMeta=h->axis==0?(h->cell[0]>place[0]?8:2):(h->cell[2]>place[2]?1:4);
            }
            if(Item::doublePlant(item) && (!World::inside(above) ||
               (get(above) && !(Item::doublePlant(replaced) && get(above)==Item::UpperPlant)))) return false;
            if(!Item::solid(item) || !motion.body.overlap(Box::block(place,item))) {
                if(Item::plant(replaced)) removePlant(place,replaced,false);
                terrain.editBlock(place,item==Item::Pumpkin?Item::fromPumpkinMeta((facing+2)&3):
                            item==Item::Vine?Item::fromVineMeta(vineMeta):
                            item==Item::Furnace?Item::furnaceState((4-facing)&3,false):
                            item==Item::Dispenser?Item::dispenserState(Dispenser::facing(place,eye(motion.feet()),facing)):
                            mounted?mounted:item==Item::Repeater?Item::repeaterState((facing+2)&3):
                            item==Item::TripwireHook?hook:item==Item::String?Item::Tripwire0:
                            item==Item::Redstone?Item::RedstoneWire0:item);
                if(item==Item::Repeater) terrain.circuits.placedRepeater([&](Cell c){return get(c);},place);
                if(Item::doublePlant(item)) terrain.editBlock(above,Item::UpperPlant);
                if(item==Item::Chest) {
                    static constexpr int front[]={2,5,3,4};
                    terrain.orientChest(place,front[facing]);
                    chests.try_emplace(place);
                }
                if(item==Item::Dispenser) dispensers.try_emplace(place);
                if(item!=Item::Redstone) blockSound(item,true,.5f,.8f);
                if(!instant) selected().take();
                hand.swing();
                settleRedstone();
            }
        }
        return false;
    }
    void tickArrows(int distance) {
        const auto player=motion.feet();
        const auto playerChunk=Animals::chunkAt(player);
        for(auto &shot:arrows) {
            const auto [x,z]=Animals::chunkAt(shot.pos);
            if(std::max(std::abs(x-playerChunk.first),std::abs(z-playerChunk.second))>distance+1) continue;
            shot.tick(terrain,[&](Vec from,Vec to,std::optional<std::uint64_t> ignore) {
                auto target=animals.arrowTarget(from,to,ignore);
                if((mode==0 || mode==2) && !dead() && ignore!=Arrow::localShooter)
                    if(auto t=Arrow::entityIntercept(motion.body,from,to);t && (!target || *t<target->distance))
                        target=Animals::Herd::ArrowTarget{nullptr,*t};
                return target;
            },[&](Animals::Herd::ArrowTarget target,int damage) {
                if(!target.mob) {
                    Vec source=shot.pos;
                    animals.visible(player,2,[&](const Animals::Mob &mob){if(mob.serial()==shot.shooter) source=mob.feet();});
                    if(shot.fire) {
                        int protection=0;
                        for(const auto &armor:inventory.armor) protection=std::max(protection,Armor::enchantmentLevel(armor,1));
                        survival.burning=std::max(survival.burning,100-int(100*(protection*.15f)));
                    }
                    const bool hit=mobHit(source,float(damage),0,Armor::Damage::Projectile);
                    if(hit) {playerArrows.hit();shot.applyPunch(motion.velocity);}
                    return hit;
                }
                if(shot.fire) target.mob->ignite(100);
                if(!damage || !target.mob->attack(float(damage),shot.pos,false,false,shot.shooter==Arrow::localShooter)) return false;
                target.mob->arrowPunch(shot);
                animalHurt(*target.mob);
                return true;
            },[&](Vec pos,float pitch) {
                const double range=std::sqrt(Animals::distanceSquared(player,pos));
                if(range<16) sound.play("random.bowhit",1.f-float(range/16),pitch);
            },[&](int particle,Vec pos,Vec velocity){effects.spawn(particle,pos,velocity,terrain);},[&](Cell cell) {
                // ake's arrow callback runs at contact before water clears fire.
                if(shot.fire && shot.embeddedBlock==Item::Tnt) primeTnt(cell,shot.shooter==Arrow::localShooter);
            });
        }
        std::erase_if(arrows,[](const auto &shot){return shot.gone;});
    }
    void collectArrows() {
        if(mode==3 || dead()) return;
        std::erase_if(arrows,[&](const auto &shot) {
            if(!shot.collectible(motion.body,instant)) return false;
            ItemStack stack{Item::Arrow,1};
            if(shot.pickup==1 && !inventory.pickup(stack)) return false;
            arrowCollection(shot,{});
            return true;
        });
    }
    void tickThrownItems(int distance) {
        const auto player=motion.feet();
        const auto [cx,cz]=Animals::chunkAt(player);
        for(auto &shot:thrownItems) {
            const auto [x,z]=Animals::chunkAt(shot.pos);
            if(std::max(std::abs(x-cx),std::abs(z-cz))>distance+1) continue;
            shot.tick(terrain,true,[&](Vec from,Vec to,bool omitThrower) {
                const auto hit=animals.arrowTarget(from,to,{});
                if(!omitThrower && mode!=3 && !dead())
                    if(auto t=Arrow::entityIntercept(motion.body,from,to);t && (!hit || *t<hit->distance)) return true;
                if(!hit) return false;
                // wx/wz call the damage path even for ordinary mobs with zero
                // damage. pr can still apply knockback, hurt time and aggro.
                if(shot.item!=Item::ExperienceBottle &&
                   hit->mob->attack(0,shot.hasThrower?player:shot.pos,false,false,shot.hasThrower))
                    animalHurt(*hit->mob);
                return true;
            },[&](Vec at){thrownItemImpact(shot,at,true);},[&](Vec at,Vec v){thrownItemBubbles(at,v);},[&](Vec at,Vec v){thrownItemSplash(at,v);});
        }
        std::erase_if(thrownItems,[](const auto &shot){return shot.gone;});
    }
    void primeTnt(Cell c,bool player,bool chain=false) {
        terrain.editBlock(c,Item::Air);
        startTnt(c,player,chain);
    }
    void startTnt(Cell c,bool player,bool chain=false) {
        const Vec feet{c[0]+.5,double(c[1]),c[2]+.5};
        const auto angle=float(QRandomGenerator::global()->generateDouble()*
                               std::numbers::pi_v<float>*2.);
        auto charge=Tnt::Primed::launch(feet,angle,chain?10+blastRandom.integer(20):80);
        charge.playerIgnited=player;
        charges.push_back(charge);
        if(!chain) remoteSound("game.tnt.primed",feet,1,1);
    }
    void dispense(Cell c) {
        auto &contents=dispenserAt(c);
        const int selectedSlot=Dispenser::choose(contents,dispenserRandom);
        if(selectedSlot<0) {dispenserSound(c,1001);return;}
        auto &stack=contents[selectedSlot];
        const auto dir=Circuit::faces[Item::dispenserMeta(get(c))&7];
        const auto front=Circuit::add(c,dir);
        auto feedback=[&](int event) {
            dispenserSound(c,event);
            effects.directionalSmoke(c,Dispenser::smoke(dir),terrain);
        };
        auto eject=[&](ItemStack item) {
            worldgen::detail::JavaRandom throwRandom(dispenserRandom.longBits());
            auto [at,velocity]=Dispenser::ordinary(c,dir,throwRandom);
            spawnDrop(item,at,velocity,0);
        };
        int event=1000;
        const int item=stack.item,equipment=Item::get(item).armor;
        if(item==Item::Arrow) {
            arrows.push_back(Dispenser::arrow(c,dir,dispenserRandom.longBits()));
            stack.take();event=1002;
        } else if(ThrownItem::supported(item)) {
            thrownItems.push_back(Dispenser::thrown(c,dir,item,dispenserRandom.longBits()));
            stack.take();event=1002;
        } else if(item==Item::Tnt) {
            startTnt(front,false);
            stack.take();
        } else if(item==Item::FlintAndSteel) {
            if(get(front)==Item::Tnt && LiquidTicks::inside(front)) primeTnt(front,false);
            else event=1001; // standalone fire placement needs the fire block and its scheduled updates
        } else if(item==Item::Pumpkin) {
            // kb only consumes the pumpkin when it can complete a golem,
            // whose construction and entity behavior are still unported.
            event=1001;
        } else if((item==Item::WaterBucket || item==Item::LavaBucket) && terrain.canPourLiquid(front)) {
            const int old=get(front);
            if(Item::plant(old)) removePlant(front,old,true);
            else if(old==Item::Lily || old==Item::FlowerPot) dropBrokenPlant(front,old);
            terrain.editBlock(front,item==Item::LavaBucket?Item::Lava:Item::Water);
            stack={Item::Bucket,1};
        } else if(item==Item::Bucket && LiquidTicks::inside(front) && Item::liquidSource(get(front))) {
            const ItemStack filled{Item::lava(get(front))?Item::LavaBucket:Item::WaterBucket,1};
            terrain.editBlock(front,Item::Air);
            stack.take();
            if(!stack) stack=filled;
            else if(auto it=std::find_if(contents.begin(),contents.end(),[](const auto &s){return !s;});it!=contents.end())
                *it=filled;
            else {eject(filled);feedback(1000);}
        } else if(equipment>=0 && mode!=3 && !dead() && !inventory.armor[equipment] &&
                  motion.body.overlap(Box::block(front,Item::Stone))) {
            inventory.armor[equipment]=stack.split(1);
        } else {
            eject(stack.split(1));
            // kb delegates failed full buckets to cn.a before emitting the
            // outer behavior's own event pair.
            if(item==Item::WaterBucket || item==Item::LavaBucket) feedback(1000);
        }
        feedback(event);
    }
    void tripwireSound(Cell c,Tripwire::Sound event) {
        const Vec at{c[0]+.5,c[1]+.1,c[2]+.5};
        using enum Tripwire::Sound;
        if(event==Detach) remoteSound("random.bowhit",at,.4f,1.2f/(.9f+.2f*QRandomGenerator::global()->generateDouble()));
        else remoteSound("random.click",at,.4f,event==Engage?.6f:event==Release?.5f:.7f);
    }
    void settleRedstone() {
        terrain.tripwires.flush(terrain,[&](Cell c,int item){dropBlockStack(c,{item,1});},
                               [&](Cell c,Tripwire::Sound event){tripwireSound(c,event);});
        terrain.circuits.settle(terrain,[&](Cell c,int item) {
            dropBlockStack(c,{item,1});
        },[&](Cell c){primeTnt(c,false);});
    }
    void tickRedstone(int distance) {
        settleRedstone();
        std::set<Cell> occupied,tripwireContact;
        auto contact=[&](const Box &body,bool plates,bool lines) {
            auto lo=blockAt(body.lo),hi=blockAt(body.hi);
            for(int x=lo[0];x<=hi[0];++x)
                for(int z=lo[2];z<=hi[2];++z) {
                    const Chunk column{x>>4,z>>4};
                    const bool wires=lines && terrain.tripwires.hasWire(column) && terrain.cached(column);
                    for(int y=lo[1];y<=hi[1];++y) {
                        const Cell c{x,y,z};
                        if(plates && terrain.circuits.hasPlate(c) &&
                           body.overlap({{x+.125,double(y),z+.125},{x+.875,y+.25,z+.875}})) occupied.insert(c);
                        if(wires) if(const auto b=get(c);Item::tripwire(b) && body.overlap(Box::block(c,b)))
                            tripwireContact.insert(c);
                    }
                }
        };
        if(mode!=3 && !dead()) contact(motion.body,true,true);
        // Unlike stone plates, aki tests ordinary entities too. The current
        // roster has no aI()-immune bat (tk).
        std::map<Chunk,unsigned> contacts;
        const auto center=Animals::chunkAt(motion.feet());
        const int radius=std::min(Animals::PassiveSpawn::radius,distance+1);
        terrain.circuits.nearPlateColumns(center,radius,[&](Chunk c){contacts[c]|=1;});
        terrain.tripwires.nearWireColumns(center,radius,[&](Chunk c){contacts[c]|=2;});
        for(auto [c,flags]:contacts)
            if(terrain.cached(c)) animals.inChunk(c,[&](const Animals::Mob &mob){contact(mob.bounds(),flags&1,flags&2);});
        if(terrain.tripwires.hasWires()) {
            for(const auto &drop:drops) if(drop.stack) contact(ItemDrop::bounds(drop.pos),false,true);
            for(const auto &orb:orbs) if(orb.alive()) contact(orb.bounds(orb.pos),false,true);
            for(const auto &arrow:arrows) if(!arrow.gone) contact(arrow.bounds(arrow.pos),false,true);
            for(const auto &item:thrownItems) if(!item.gone) contact(item.bounds(item.pos),false,true);
            for(const auto &charge:charges) if(!charge.gone) contact(Tnt::Primed::bounds(charge.pos),false,true);
        }
        terrain.circuits.tickPlates(terrain,occupied,[&](Cell c,bool on) {
            remoteSound("random.click",{c[0]+.5,c[1]+.1,c[2]+.5},.3f,on?.6f:.5f);
        });
        terrain.tripwires.tick(terrain,tripwireContact,[&](Cell c,int item){dropBlockStack(c,{item,1});},
                              [&](Cell c,Tripwire::Sound event){tripwireSound(c,event);});
        settleRedstone();
        terrain.circuits.tickComponents(terrain,[&](Cell c){dispense(c);},[&](Cell c) {
            remoteSound("random.fizz",{c[0]+.5,c[1]+.5,c[2]+.5},.5f,LiquidDisplay::fizzPitch(liquidDisplayRandom));
            for(int i=0;i<5;++i) {
                Vec at{};
                for(int j=0;j<3;++j) at[j]=c[j]+.2+.6*liquidDisplayRandom.unit();
                effects.spawn(Particle::Smoke,at,{},terrain);
            }
        },[&]{settleRedstone();});
        settleRedstone();
    }
    void dropBlastBlock(Cell c,Block block) {
        // adi drops blocks with chance 1 / strength and fortune zero. Mining
        // bonuses, held-tool wear, snow harvest callbacks and digging
        // exhaustion don't belong to this path.
        int item=Item::asItem(block),count=1;
        switch(block) {
        case Item::Grass:case Item::Mycelium:case Item::Podzol:item=Item::Dirt;break;
        case Item::Stone:item=Item::Cobble;break;
        case Item::Clay:item=Item::ClayBall;count=4;break;
        case Item::Gravel:if(!blastRandom.integer(10)) item=Item::Flint;break;
        case Item::OakLeaves:case Item::BirchLeaves:case Item::SpruceLeaves:
            item=block==Item::OakLeaves && !blastRandom.integer(200)?Item::Apple:Item::Air;break;
        case Item::CoalOre:item=Item::Coal;break;
        case Item::DiamondOre:item=Item::Diamond;break;
        case Item::RedstoneOre:item=Item::Redstone;count=4+blastRandom.integer(2);break;
        case Item::LapisOre:item=Item::Lapis;count=4+blastRandom.integer(5);break;
        case Item::Snow:case Item::SnowLayerItem:case Item::Glass:case Item::Ice:case Item::PackedIce:case Item::Spawner:
            return;
        }
        if(Item::liquid(block) || Item::snowLayer(block) || Item::plant(block) || !Item::get(item).id) return;
        for(int i=0;i<count;++i) if(blastRandom.unitFloat()<=.25f) {
            Vec at;
            for(int axis=0;axis<3;++axis) at[axis]=c[axis]+.25+blastRandom.unitFloat()*.5;
            spawnDrop({item,1},at,defaultDropVelocity(),10);
        }
    }
    void explodeTnt(Vec center,bool player) {
        constexpr float strength=4;
        const auto cells=Tnt::affected(terrain,center,strength,blastRandom);
        auto hit=[&](Box bounds,Vec at,float eyes) {return Tnt::impact(terrain,center,strength,bounds,at,eyes);};
        const Vec playerFeet=motion.feet();
        // Entity exposure uses the still intact world. Creative players
        // are immune to damage, but the local blast can still move them.
        if(mode!=3 && !dead()) {
            if(auto h=hit(motion.body,playerFeet,eyeHeight())) {
                if(!instant) {
                    const float before=survival.health;
                    float damage=float(h->damage);
                    if(!player) {
                        if(difficulty==0) damage=0;
                        else if(difficulty==1) damage=damage*.5f+1.f;
                        else if(difficulty==3) damage=damage*1.5f;
                    }
                    // pr applies its ordinary shove from the attacker first.
                    // When TNT's owner hits themself, pr samples a direction.
                    if(damageWithArmor(damage,Armor::Damage::Explosion) && player) {
                        double dx,dz,len;
                        auto &random=*QRandomGenerator::global();
                        do {
                            dx=(random.generateDouble()-random.generateDouble())*.01;
                            dz=(random.generateDouble()-random.generateDouble())*.01;
                            len=std::hypot(dx,dz);
                        } while(len<.01);
                        motion.velocity[0]=motion.velocity[0]*.5+dx/len*.4f;
                        motion.velocity[1]=std::min(double(.4f),motion.velocity[1]*.5+.4f);
                        motion.velocity[2]=motion.velocity[2]*.5+dz/len*.4f;
                    }
                    if(before!=survival.health) survival.exhaust(.3f);
                }
                int blastProtection=0;
                for(const auto &armor:inventory.armor)
                    blastProtection=std::max(blastProtection,Armor::enchantmentLevel(armor,3));
                const double power=std::hypot(h->impulse[0],h->impulse[1],h->impulse[2]);
                if(power>0) motion.velocity=displacement(motion.velocity,h->impulse,
                    1.-std::floor(power*(blastProtection*.15f))/power);
            }
        }
        // Phase A also hits item entities already in the world. Run before
        // either mob deaths or block destruction can spawn new drops.
        std::erase_if(drops,[&](Drop &drop) {
            const auto at=drop.pos;
            if(auto h=hit(ItemDrop::bounds(at),at,0.f)) {
                drop.health-=h->damage;
                for(int k=0;k<3;++k) drop.velocity[k]+=h->impulse[k];
            }
            return drop.health<=0;
        });
        std::erase_if(orbs,[&](Experience::Orb &orb) {
            if(auto h=hit(orb.bounds(orb.pos),orb.pos,0)) {
                orb.health-=h->damage;
                orb.velocity=displacement(orb.velocity,h->impulse);
            }
            return !orb.alive();
        });
        animals.nearBlast(center,[&](Animals::Mob &mob) {
            if(!mob.alive()) return;
            if(auto h=hit(mob.bounds(),mob.feet(),mob.eyeHeight())) {
                if(mob.attack(float(h->damage),playerFeet,false,false,player,player)) animalHurt(mob);
                mob.addImpulse(h->impulse);
            }
        });
        for(auto &charge:charges) if(!charge.gone)
            if(auto h=hit(Tnt::Primed::bounds(charge.pos),charge.pos,0))
                charge.velocity=displacement(charge.velocity,h->impulse);
        for(auto &shot:thrownItems) if(!shot.gone)
            if(auto h=hit(shot.bounds(shot.pos),shot.pos,0)) shot.velocity=displacement(shot.velocity,h->impulse);
        for(auto &shot:arrows) if(!shot.gone)
            if(auto h=hit(shot.bounds(shot.pos),shot.pos,0)) shot.velocity=displacement(shot.velocity,h->impulse);
        const float a=blastRandom.unitFloat(),b=blastRandom.unitFloat();
        remoteSound("random.explode",center,4.f,(1.f+(a-b)*.2f)*.7f);
        effects.explosion(center,strength,cells,terrain);
        for(auto c:cells) {
            const Block block=get(c);
            if(!block) continue;
            if(block==Item::Tnt) {primeTnt(c,player,true);continue;}
            spillContainer(c,block);
            dropBlastBlock(c,block);
            blockExperience(c,block);
            if(Item::plant(block) || block==Item::UpperPlant) {
                const int plant=terrain.plantKind(c,block);
                removePlant(c,block,false);
                if(blastRandom.unitFloat()<=.25f) dropBrokenPlant(c,plant);
            } else {
                terrain.editBlock(c,Item::Air);
                if(block==Item::Spawner) spawnerView.blockChanged(c,Item::Air);
                const Cell above{c[0],c[1]+1,c[2]};
                const Block supported=get(above);
                if((Item::plant(supported) || supported==Item::Cactus) && !cells.contains(above))
                    removePlant(above,supported,true);
            }
        }
    }
    void tickTnt(int distance) {
        const Vec feet=motion.feet();
        for(size_t index=0,count=charges.size();index<count;++index) {
            auto &charge=charges[index];
            auto [x,z]=Animals::chunkAt(charge.pos);
            auto [px,pz]=Animals::chunkAt(feet);
            if(std::max(std::abs(x-px),std::abs(z-pz))>distance+1) continue;
            // Don't let an explosion or support notification synchronously
            // pull chunks onto the render thread at the streaming boundary.
            bool ready=true;
            const auto near=blockAt(charge.pos);
            for(int cx=(near[0]-10)>>4;cx<=(near[0]+10)>>4;++cx)
                for(int cz=(near[2]-10)>>4;cz<=(near[2]+10)>>4;++cz) ready&=terrain.cached({cx,cz});
            if(!ready) {charge.previous=charge.pos;continue;}
            if(charge.tick(terrain,[&](Vec pos){tntSmoke(pos);})) {
                const Vec center=charge.center();
                const bool player=charge.playerIgnited;
                // A chain can append charges and reallocate the vector.
                explodeTnt(center,player);
            }
        }
        std::erase_if(charges,[](const auto &charge){return charge.gone;});
    }
    void tick(bool digging,int distance,bool fancy) {
        effects.context(motion.feet(),particleQuality);
        std::erase_if(collections,[](ItemDrop::Collection &p){return ++p.ticks>=ItemDrop::Collection::lifetime;});
        std::erase_if(orbCollections,[](auto &c){return ++c.path.ticks>=ItemDrop::CollectionPath::lifetime;});
        std::erase_if(arrowCollections,[](auto &c){return ++c.path.ticks>=ItemDrop::CollectionPath::lifetime;});
        if(dead()) {hand.bowTicks=-1;return;}
        auto cageAmbience=[&](Vec pos){effects.cage(pos,terrain);};
        if(remote) {
            remote->tickEntities(terrain,mode==3?std::nullopt:
                                 std::optional{Experience::Target{0,motion.feet(),eyeHeight()}});
            syncCreativeSlots();
            if(!remoteReady()) return;
            spawnerView.tick(motion.feet(),distance,mode==3,cageAmbience);
        }
        ++tickCount;
        if(hand.drawingBow() && (selected().item!=Item::Bow || ++hand.bowTicks>=Bow::maxUse)) stopUse();
        daylight.tick();
        if(!remote) weather.tick();
        if(waterBreathing>0 && waterBreathing<32767) --waterBreathing;
        if(fatigueTicks>0 && fatigueTicks<32767) --fatigueTicks;
        if(!remote) {
            playerArrows.tick();
            // ack: Respiration uses the largest equipment level. It can
            // skip air loss, but it never postpones recovery in fresh air.
            if(air.tick(Breathing::eyesInWater(terrain,eye(motion.feet())),instant || mode==3,respiration(),
                        [](int n){return QRandomGenerator::global()->bounded(n);})) {
                effects.drowning(motion.feet(),motion.velocity,terrain);
                damageWithArmor(2,Armor::Damage::Drowning);
            }
            if(dead()) return;
            survival.tickPoison([&] {
                if(!instant && mode!=3) damageWithArmor(1,Armor::Damage::Magic);
            });
            if(!instant && mode!=3 && survival.burning) {
                auto waterProbe=motion.feet();waterProbe[1]+=.4;
                const auto cell=blockAt(waterProbe);
                const auto fluid=get(cell);
                if(Item::water(fluid) && waterProbe[1]<cell[1]+Item::liquidSurface(fluid))
                    survival.burning=0;
                else {
                    if(survival.burning%20==0) damageWithArmor(1,Armor::Damage::OnFire);
                    --survival.burning;
                }
            }
            if(dead()) return;
            tickFurnaces();
            terrain.tickLiquids([this](Cell c,Block b){dropBrokenPlant(c,b);});
            frozenSurface.tick(terrain,Animals::chunkAt(motion.feet()),distance,weather.rain,[this](Cell c,int n) {
                for(int i=0;i<n;++i) dropBlockStack(c,{Item::Snowball,1});
            });
            animals.tick(terrain,motion.feet(),mode!=3,animalSeed,blockAt(spawnFeet),
                         distance,doMobSpawning,difficulty,daylight.time,mode==0 || mode==2,[&](const char *event,float volume) {
                sound.play(QString::fromLatin1(event),volume);
            },[&](Animals::Melee hit){
                if(mobHit(hit.from,hit.damage,hit.fire) && hit.poison && !dead()) survival.applyPoison(hit.poison);
            },
            [&](const Animals::Mob &mob){dropAnimal(mob);},&arrows,float(motion.body.hi[1]-motion.body.lo[1]),eyeHeight(),
            [&](Vec feet,Vec velocity){effects.drowning(feet,velocity,terrain);},[&](const Animals::Mob &mob) {
                if(doMobLoot) spawnExperience(mob.feet(),mob.deathExperience([this](int n){return xpRandom.integer(n);}));
            },[&](Vec at,float pitch) {
                remoteSound("mob.chicken.plop",at,1.f,pitch);
                spawnDrop({Item::Egg,1},at,defaultDropVelocity(),10);
            });
            tickArrows(distance);
            tickThrownItems(distance);
            tickRedstone(distance);
            tickTnt(distance);
            if(dead()) return;
            if(mode!=3) animals.pushPlayer(motion);
            std::set<Cell> activeCages;
            spawners.tick(terrain,animals,motion.feet(),mode==3?nullptr:&motion.body,distance,daylight.time,difficulty,
                animalSeed,[&](Cell c,worldgen::AnimalKind kind,int delay,bool reset) {
                    activeCages.insert(c);
                    spawnerView.observeLocal(c,kind,delay);
                    if(reset) spawnerView.resetDelay(c);
                },[&](Cell c,Vec feet,worldgen::AnimalKind kind) {
                    effects.cageBurst(c,terrain);
                        effects.spawnPuff({feet,Animals::traits(kind).width,Animals::traits(kind).height},terrain);
                });
            spawnerView.retainLocal(activeCages);
            spawnerView.tick(motion.feet(),distance,mode==3,cageAmbience);
        }
        // avo: 40 ticks on a new held stack, then fade during the last 10.
        if(selected() && (!lastHighlighted || selected().item!=lastHighlighted.item)) highlightTime=40;
        else if(highlightTime>0) --highlightTime;
        lastHighlighted=selected();
        sneaking=keys.contains(Qt::Key_Shift);
        float health=survival.health;
        if(jumpTap) --jumpTap;
        if(!remote) {
            tickDrops();
            tickOrbs();
            experience.tick();
            if(!instant && mode!=3) survival.tick(difficulty);
        } else {
            survival.tickPoison([]{});
            if(survival.hurtTime) --survival.hurtTime;
            if(survival.heartFlash) --survival.heartFlash;
        }
        if(survival.health<health) sound.play("game.player.hurt");
        if(hand.eating>0) {
            if(hand.eating<=25 && hand.eating%4==0) sound.play("random.eat",.6f);
            if(--hand.eating==0 && !remote) {
                auto nutrition=Item::nutrition(selected().item);
                survival.eat(nutrition.food,nutrition.saturation);
                if(selected().item==Item::RottenFlesh && QRandomGenerator::global()->generateDouble()<.8)
                    survival.hunger=600;
                if(selected().item==Item::SpiderEye) survival.applyPoison(100);
                selected().take();
                sound.play("random.burp",.5f,.95f);
            }
        }
        hand.follow(camera.yaw,camera.pitch);
        tickLiquidDisplay();
        if(weather.rain>0 && (!remote || remote->worldDimension()==0))
            Weather::impacts(terrain,weather,blockAt(motion.feet()),tickCount,fancy,int(particleQuality),
                [&](bool lava,Vec p){effects.spawn(lava?Particle::Smoke:Particle::Droplet,p,{},terrain);},
                [&](Vec p,float volume,float pitch){remoteSound("ambient.weather.rain",p,volume,pitch);});
        std::vector<Particle::PlayerMotion> nearbyPlayers;
        if(mode!=3) nearbyPlayers.push_back({motion.feet(),motion.velocity[1]});
        if(remote) for(const auto &[_,e]:remote->entities) {
            if(e.playerUuid.isEmpty() || e.dying) continue;
            auto playerMode=remote->playerModes.find(e.playerUuid);
            if(playerMode==remote->playerModes.end() || playerMode->second!=3)
                nearbyPlayers.push_back({e.display,e.display[1]-e.previous[1]});
        }
        effects.tick(terrain,[&](std::uint64_t id)->std::optional<Particle::Body> {
            if(remote) {
                auto e=remote->entities.find(std::bit_cast<std::int32_t>(std::uint32_t(id)));
                return e!=remote->entities.end()?bodyOf(e->second):std::nullopt;
            }
            std::optional<Particle::Body> body;
            animals.visible(motion.feet(),2,[&](const Animals::Mob &mob){if(mob.serial()==id) body=bodyOf(mob);});
            return body;
        },nearbyPlayers,[&](const char *name,Vec p,float volume,float pitch) {
            const auto viewer=motion.feet();
            const auto d=std::sqrt(Animals::distanceSquared(viewer,p));
            sound.play(QString::fromLatin1(name),std::max(0.f,float(1-d/(16*volume))),pitch);
        });
        const Particle::Body player{motion.feet(),.6,1.8};
        if(remote) {
            effects.status(player,remote->playerParticles,terrain);
            for(const auto &[_,e]:remote->entities)
                if(e.particles.color) if(auto body=bodyOf(e)) effects.status(*body,e.particles,terrain);
        } else if(survival.poison || survival.hunger) {
            unsigned color=survival.poison?5149489u:5797459u;
            if(survival.poison && survival.hunger) {
                auto avg=[](unsigned a,unsigned b){return ((a&0xfefefe)>>1)+((b&0xfefefe)>>1)+(a&b&0x010101);};
                color=avg(5149489,5797459);
            }
            effects.status(player,{color},terrain);
        }
        if(dig.delay) --dig.delay;
        if(remote && digging && mode==0 && !hand.usingItem()) {
            auto hit=trace(eye(motion.feet()));
            if(!hit || remoteTarget(eye(motion.feet()),entityReach(eye(motion.feet()),hit))) cancelDig();
            else if(!dig.delay) {
                if(!remoteDig || remoteDig->cell!=hit->cell) {
                    cancelDig();
                    remote->dig(0,hit->cell,packetSide(*hit));remoteDig=hit;
                }
                int id=get(hit->cell);
                effects.blockHit(terrain,hit->cell,hit->previous,hit->axis,Block(id),blockParticle(hit->cell,Block(id)));
                hand.swing();
                if(dig.advance(hit->cell,id,motion.grounded,selected().item,fatigueTicks?fatigueLevel:-1)) {
                    remote->dig(2,hit->cell,packetSide(*hit));remoteDig.reset();
                    if(id && id!=Item::Bedrock) breakFeedback(hit->cell,Block(id));
                }
            }
        } else if(!remote && digging && mode==0 && !hand.usingItem()) {
            const auto eyes=eye(motion.feet());
            if(auto h=trace(eyes);h && !animals.target(eyes,look(),entityReach(eyes,h),partial)) {
                int id=get(h->cell);
                effects.blockHit(terrain,h->cell,h->previous,h->axis,Block(id),blockParticle(h->cell,Block(id)));
                hand.swing();
                if(!dig.delay && (dig.target!=h->cell || tickCount%4==0))
                    blockSound(id,false,.25f,.5f);
                if(dig.advance(h->cell,id,motion.grounded,selected().item)) destroy(h->cell);
            } else dig.cancel();
        }
        hand.tick(selected().item);
        float forward=int(keys.contains(Qt::Key_W))-int(keys.contains(Qt::Key_S));
        float left=int(keys.contains(Qt::Key_A))-int(keys.contains(Qt::Key_D));
        bool sneak=sneaking;
        auto before=motion.feet();
        bool sneakOnGround=sneak && motion.grounded;
        bool canSprint=survival.food>6 && !hand.usingItem();
        bool fast=sprint.update(forward>0 && canSprint,keys.contains(Qt::Key_Control),sneak,motion.grounded,motion.blocked);
        if(hand.usingItem()) {left*=.2f;forward*=.2f;}
        bool jump=keys.contains(Qt::Key_Space);
        auto collides=[this](Cell c) -> int {
            if(remote && !terrain.cached({c[0]>>4,c[2]>>4})) return Item::Stone;
            auto id=get(c);
            return Item::hasSolidCollision(id)?id:0;
        };
        if(!instant && jump && motion.grounded && motion.jumpDelay<=1) survival.exhaust(fast?.8f:.2f);
        if(flying) {
            V fwd=vector(lookDirection(camera.yaw,0));
            V side(fwd.z(),0,-fwd.x());
            float speed=(fast?.55f:.26f)*(remote?serverFlySpeed/.05f:1.f);
            auto desired=(fwd*forward+side*left)*speed;
            motion.velocity={motion.velocity[0]*.55+desired.x()*.45,(int(jump)-int(sneak))*.27,motion.velocity[2]*.55+desired.z()*.45};
            motion.move([&](Cell c){return mode!=3?collides(c):0;},false);
        } else {
            auto legs=blockAt({before[0],before[1]+.4,before[2]});
            int liquid=get(legs);
            auto medium=before[1]+.4>=legs[1]+Item::liquidSurface(liquid)?Motion::Medium::Air:
                Item::water(liquid)?Motion::Medium::Water:Item::lava(liquid)?Motion::Medium::Lava:Motion::Medium::Air;
            int under=get(blockAt({before[0],before[1]-.01,before[2]}));
            motion.tick(collides,left,forward,camera.yaw,jump,fast,sneak,medium,
                        under==Item::Ice || under==Item::PackedIce?.98f:.6f);
            if(medium!=Motion::Medium::Air) fallDistance=0;
            if(!remote && medium==Motion::Medium::Lava && !instant && !survival.hurtTime) {
                damageWithArmor(4,Armor::Damage::Lava);
            }
        }

        camera.advance(before,motion,fast,sneakOnGround);
        auto [x,y,z]=motion.feet();
        if(!remote && !instant && mode!=3 && !survival.hurtTime) {
            // pk's in-block callback includes the gap beside the cactus
            // collision box.
            const auto &body=motion.body;
            bool prickled=false;
            for(int cx=int(std::floor(body.lo[0]+.001));cx<=int(std::floor(body.hi[0]-.001)) && !prickled;++cx)
                for(int cy=int(std::floor(body.lo[1]+.001));cy<=int(std::floor(body.hi[1]-.001)) && !prickled;++cy)
                    for(int cz=int(std::floor(body.lo[2]+.001));cz<=int(std::floor(body.hi[2]-.001));++cz)
                        if(get({cx,cy,cz})==Item::Cactus) {prickled=true;break;}
            if(prickled) {
                damageWithArmor(1,Armor::Damage::Normal);
            }
        }
        float moved=float(std::hypot(x-before[0],z-before[2]));
        previousLimbAmount=limbAmount;
        limbAmount+=(std::min(1.f,moved*4)-limbAmount)*.4f;
        limbPhase+=limbAmount;
        previousBodyYaw=bodyYaw;
        float desired=moved>.05f?float(std::atan2(z-before[2],x-before[0])*180/std::numbers::pi)-90:bodyYaw;
        if(hand.swingProgress>0) desired=camera.yaw;
        bodyYaw+=std::remainder(desired-bodyYaw,360.f)*.3f;
        float relativeYaw=std::clamp(std::remainder(camera.yaw-bodyYaw,360.f),-75.f,75.f);
        bodyYaw=camera.yaw-relativeYaw;
        if(relativeYaw*relativeYaw>2500) bodyYaw+=relativeYaw*.2f;
        if(motion.grounded) {
            auto below=get({int(std::floor(x)),int(std::floor(y-.2)),int(std::floor(z))});
            int damage=int(std::ceil(fallDistance-3.f));
            if(!remote && !instant && damage>0) {
                damageWithArmor(damage,Armor::Damage::Fall,damage>4?"game.player.hurt.fall.big":"game.player.hurt.fall.small");
                blockSound(below,false,.5f,.75f);
            }
            fallDistance=0;
            survival.exhaust(std::round(moved*100.f)*.01f*(fast?.1f:.01f));
        } else if(y<before[1]) {
            fallDistance+=float(before[1]-y);
        }
        const bool swimming=playerWater.wet.value_or(false);
        if(!sneak && (motion.grounded || (swimming && !flying))) {
            stepDistance+=moved*.6f;
            if(stepDistance>nextStep) {
                const auto cell=blockAt({x,y-.2f,z});
                const auto below=LiquidDisplay::cached(terrain,cell)?get(cell):Block(Item::Air);
                if(below) {
                    nextStep=int(stepDistance)+1;
                    if(swimming && !flying) {
                        const float high=liquidDisplayRandom.unitFloat(),low=liquidDisplayRandom.unitFloat();
                        sound.play("game.player.swim",LiquidDisplay::soundVolume(motion.velocity,.35f),
                                   1.f+(high-low)*.4f);
                    }
                    if(!Item::liquid(below)) blockSound(below,false,.15f);
                }
            }
        }
        if(!remote && mode!=3 && y<-64 && !survival.hurtTime) {
            survival.damage(4);
            sound.play(dead()?"game.player.die":"game.player.hurt");
        }
        if(remote) remote->movement(motion.feet(),camera.yaw,camera.pitch,motion.grounded,sneaking,fast);
        else {collectDrops();collectOrbs();collectArrows();}
    }
    const QImage &cloudTexture() const {return cloudsTexture;}
    void render(Renderer &renderer,QRhiCommandBuffer *cb,QRhiRenderTarget *rt,float aspect,bool bobbing,float fov,
                bool showTarget,int perspective,bool hitboxes,int distance,int effect,
                const std::array<bool,6> &layers,bool compactHeldItems,bool fancy,int clouds) {
        auto view=camera.sample(motion.feet(),partial,bobbing,fov);
        if(survival.hurtTime>0) {
            float t=(survival.hurtTime-partial)/10.f;
            view.roll-=trig(t*t*t*t*std::numbers::pi_v<float>)*14.f;
        }
        const auto eyes=eye(view.feet);
        std::optional<Cell> selection;
        if(showTarget && mode!=3) if(auto hit=trace(eyes)) {
            const double range=entityReach(eyes,hit);
            const bool entity=remote?remoteTarget(eyes,range).has_value():animals.target(eyes,look(),range,partial)!=nullptr;
            if(!entity) selection=hit->cell;
        }
        auto cameraView=worldView(terrain,eyes,camera.yaw,camera.pitch,perspective);
        const auto medium=Immersion::cameraMedium(terrain,cameraView.eye,cameraView.yaw,cameraView.pitch,perspective==0);
        waterOverlayFov=medium==Immersion::Water?60.f:70.f;
        if(medium!=Immersion::Air || (!perspective && Breathing::eyesInWater(terrain,eye(motion.feet()))==true))
            sampleImmersionLight(distance);
        const auto fog=Immersion::fog(medium,medium==Immersion::Water?respiration():0,waterBreathing>0,
                                     std::lerp(immersionLight.previousFog,immersionLight.fog,partial));
        const auto base=blockAt(cameraView.eye);
        const Cell origin{(base[0]>>8)*256,(base[1]>>8)*256,(base[2]>>8)*256};
        const auto eyeLocal=relative(cameraView.eye,origin);
        hand.lookYaw=camera.yaw;
        hand.lookPitch=camera.pitch;
        std::vector<Vertex> model;
        if(perspective && !dead() && mode!=3) appendPlayer(model,view.feet,origin,layers);
        const auto viewLook=vector(lookDirection(cameraView.yaw,cameraView.pitch));
        EntityLight particleLight(terrain);
        const int particleSkyReduction=Daylight::reduction(daylight.time,weather.sample().daylight());
        // bef/bdo brighten the sky channel as they age; bds samples local
        // world light without the general scene multiplier.
        auto particles=effects.geometry(viewLook,partial,origin,cameraView.yaw,[&](Cell pos,int boost) {
            if(const auto level=terrain.receivedLight(pos,particleSkyReduction,0,boost)) return Daylight::brightness(*level);
            const int sky=particleLight.skyLevel(pos),block=particleLight.level(pos,15);
            return Daylight::brightness(std::max(block,std::min(sky+boost,15)-particleSkyReduction));
        });
        effects.appendAppearances(particles.translucent,view.feet,cameraView.eye,origin,camera.yaw,camera.pitch,partial);
        std::vector<Vertex> dropMeshes;
        spawnerView.append(model,cameraView.eye,origin,partial,distance);
        std::vector<Vertex> debugLines;
        auto add=[&](V point,float color){debugLines.push_back({point.x(),point.y(),point.z(),0,0,color,1});};
        auto box=[&](V lo,V hi){
            for(int axis=0;axis<3;++axis) for(int corner=0;corner<4;++corner) {
                V pt=lo;
                if(corner&1) pt[(axis+1)%3]=hi[(axis+1)%3];
                if(corner&2) pt[(axis+2)%3]=hi[(axis+2)%3];
                add(pt,-2); pt[axis]=hi[axis]; add(pt,-2);
            }
        };
        std::vector<Vertex> shadows;
        auto shadow=[&](Vec center,float radius,float opacity) {
            const auto [x,y,z]=center;
            auto dx=x-cameraView.eye[0],dy=y-cameraView.eye[1],dz=z-cameraView.eye[2];
            const float strength=float(1-(dx*dx+dy*dy+dz*dz)/256)*opacity;
            if(strength<=0) return;
            for(int by=int(std::floor(y-radius));by<=int(std::floor(y));++by)
                for(int bx=int(std::floor(x-radius));bx<=int(std::floor(x+radius));++bx)
                    for(int bz=int(std::floor(z-radius));bz<=int(std::floor(z+radius));++bz) {
                        if(!terrain.cached({bx>>4,bz>>4}) || !terrain.get({bx,by-1,bz}) || terrain.get({bx,by,bz})) continue;
                        float alpha=std::clamp(float(strength-(y-by)*.5)*.5f,0.f,1.f);
                        for(int k:{0,1,2,2,1,3}) {
                            int px=bx+(k&1),pz=bz+(k>>1);
                            shadows.push_back({float(px-origin[0]),by-origin[1]+.015625f,float(pz-origin[2]),
                                float(.5+(x-px)/(2*radius)),float(.5+(z-pz)/(2*radius)),-8,alpha});
                        }
                    }
        };
        animals.visible(cameraView.eye,distance,[&](const Animals::Mob &mob) {
            auto pose=mob.pose(partial);
            const auto start=model.size();
            const bool skeleton=mob.kind==Animals::Skeleton;
            QMatrix4x4 grip;
            AnimalModel::append(model,pose,origin,skeleton?&grip:nullptr);
            if(skeleton) PlayerModel::appendHeld(model,PlayerModel::heldMatrix(grip,bowDisplay),bowMesh);
            entityDamageModel(model,start,relative(pose.feet,origin),pose.yaw,mob.hurt(),mob.dying(partial));
            const auto bounds=mob.interpolatedBounds(partial);
            const float width=float(bounds.hi[0]-bounds.lo[0]),height=float(bounds.hi[1]-bounds.lo[1]);
            if(mob.burning()) AnimalModel::flames(model,pose.feet,origin,cameraView.yaw,width,height);
            shadow(pose.feet,width*.5f,1);
            if(hitboxes) {
                V center=relative(pose.feet,origin);
                float r=width*.5f;
                box(center-V(r,0,r),center+V(r,height,r));
            }
        });
        auto drawArrow=[&](const Arrow::Flight &shot) {
            if(shot.gone || Animals::distanceSquared(shot.pos,cameraView.eye)>64*64) return;
            Arrow::append(model,shot,origin,partial);
            Vec at;
            for(int i=0;i<3;++i) at[i]=std::lerp(shot.previous[i],shot.pos[i],partial);
            if(shot.fire) AnimalModel::flames(model,at,origin,cameraView.yaw,.5f,.5f);
            if(hitboxes) {
                const auto bounds=shot.bounds(at);
                box(relative(bounds.lo,origin),relative(bounds.hi,origin));
            }
        };
        if(!remote) for(const auto &shot:arrows) drawArrow(shot);
        auto drawThrownItem=[&](const ThrownItem::Flight &shot) {
            if(shot.gone || Animals::distanceSquared(shot.pos,cameraView.eye)>=64*64) return;
            Vec pos;
            for(int i=0;i<3;++i) pos[i]=std::lerp(shot.previous[i],shot.pos[i],partial);
            // bkc: render the FIXED item model at half scale, facing the
            // camera even in front-facing third person.
            QMatrix4x4 transform;
            transform.translate(relative(pos,origin));
            transform.scale(.5f);
            transform.rotate(-cameraView.yaw,0,1,0);
            transform.rotate(cameraView.pitch,1,0,0);
            thrownDisplay[ThrownItem::variant(shot.item)].apply(transform);
            for(auto &v:itemMeshes[shot.item]) {
                const auto p=transform.map(V(v.x,v.y,v.z));
                dropMeshes.push_back({p.x(),p.y(),p.z(),v.u,v.v,v.layer-Item::heldLayer,v.light});
            }
            if(hitboxes) {
                const auto bounds=shot.bounds(pos);
                box(relative(bounds.lo,origin),relative(bounds.hi,origin));
            }
        };
        auto drawTnt=[&](const Tnt::Primed &charge) {
            if(charge.gone || Animals::distanceSquared(charge.pos,cameraView.eye)>=64*64) return;
            Vec pos;
            for(int i=0;i<3;++i) pos[i]=std::lerp(charge.previous[i],charge.pos[i],partial);
            const auto center=relative(displacement(pos,{0,.5,0}),origin);
            const float scale=charge.scale(partial),flash=charge.blink(partial);
            // bkf draws the terrain block model about its center.
            for(const auto &v:itemMeshes[Item::Tnt]) {
                const auto p=center+scale*V(v.x,v.y,v.z);
                dropMeshes.push_back({p.x(),p.y(),p.z(),v.u,v.v,v.layer-Item::heldLayer,v.light,-10.f-flash});
            }
            shadow(pos,.5f,1);
            if(hitboxes) {
                const auto bounds=Tnt::Primed::bounds(pos);
                box(relative(bounds.lo,origin),relative(bounds.hi,origin));
            }
        };
        if(!remote) for(const auto &charge:charges) drawTnt(charge);
        if(!remote) for(const auto &shot:thrownItems) drawThrownItem(shot);
        if(perspective && !dead() && mode!=3) {
            shadow(view.feet,.5f,1);
            if(survival.burning) AnimalModel::flames(model,view.feet,origin,cameraView.yaw,.6f,1.8f);
        }
        auto drawDrop=[&](const ItemStack &stack,Vec pos,float frame,float phase,bool collecting=false) {
            // pk.a(double): the average extent of an item AABB is .25,
            // so the vanilla entity distance limit is 64 * .25 blocks.
            // bdw draws the collection effect directly, without this check.
            if(!collecting && Animals::distanceSquared(pos,cameraView.eye)>=16*16) return;
            const V point=relative(pos,origin);
            const bool block=!Item::sprite(stack.item);
            const auto &display=groundDisplay[stack.item];
            const int count=stack.count>48?5:stack.count>32?4:stack.count>16?3:stack.count>1?2:1;
            // bjf: stable spread from new Random(187L) for the extra block
            // copies; flat generated sprites instead spread along their depth.
            static const V spread[]={{},{.07211214f,.02491744f,-.01848757f},
                {-.00257576f,.07685645f,.13639349f},{-.02669013f,-.08350791f,.06762895f},
                {-.08549709f,.05365375f,.07709196f}};
            QMatrix4x4 base;
            base.translate(point+V(0,trig(frame/10+phase)*.1f+.1f+.25f*display.scale.y(),0));
            base.rotate(qRadiansToDegrees(frame/20+phase),0,1,0);
            for(int index=0;index<count;++index) {
                auto m=base;
                if(block) {
                    m.translate(spread[index]);
                    m.scale(.5f);
                } else {
                    m.translate(0,0,.046875f*(display.scale.z()*index-.5f*(count-1)));
                }
                display.apply(m);
                m.scale(.5f);
                for(auto &v:itemMeshes[stack.item]) {
                    auto p=m.map(V(v.x,v.y,v.z));
                    dropMeshes.push_back({p.x(),p.y(),p.z(),v.u,v.v,v.layer-Item::heldLayer,v.light});
                }
            }
            if(!collecting) {
                shadow(pos,.15f,.75f);
                if(hitboxes) box(point-V(.125f,0,.125f),point+V(.125f,.25f,.125f));
            }
        };
        const double yawAngle=cameraView.yaw*std::numbers::pi/180;
        const V orbRight(float(-std::cos(yawAngle)),0,float(-std::sin(yawAngle)));
        const V orbUp=V::crossProduct(orbRight,viewLook);
        const int skyReduction=Daylight::reduction(daylight.time,weather.sample(partial).daylight());
        EntityLight orbLight(terrain);
        std::map<Cell,float> orbLights;
        auto drawOrb=[&](int value,int frame,Vec pos,double size,bool collecting=false) {
            if(!collecting && (std::abs(pos[0]-cameraView.eye[0])>64 || std::abs(pos[2]-cameraView.eye[2])>64 ||
                              !terrain.cached(SmallEntity::column(pos)))) return;
            const int tile=Experience::tileIndex(value);
            const float u=(tile%4)/4.f,v=(tile/4)/4.f;
            const float phase=(frame+partial)/2.f;
            const int red=int((trig(phase)+1)*.5f*255),blue=int((trig(phase+float(4*std::numbers::pi/3))+1)*.1f*255);
            auto lightCell=pos;lightCell[1]+=size*.85;
            const Cell lightAt=blockAt(lightCell);
            auto [light,inserted]=orbLights.try_emplace(lightAt);
            if(inserted) {
                const bool sky=!remote || remote->worldDimension()==0;
                if(const auto packed=terrain.receivedLight(lightAt,skyReduction,7)) light->second=Daylight::brightness(*packed);
                else {
                    int level=sky?orbLight.level(lightAt,skyReduction):0;
                    for(int n=15;n>std::max(level,7);--n)
                        if(orbLight.blockAtLeast(lightAt,n-7)) {level=n;break;}
                    light->second=Daylight::brightness(std::max(7,level));
                }
            }
            const auto point=relative(pos,origin);
            for(int k:{0,1,2,2,1,3}) {
                const auto p=point+orbRight*((k&1)?.15f:-.15f)+orbUp*((k>>1)?-.075f:.225f);
                particles.solid.push_back({p.x(),p.y(),p.z(),u+(k&1)*.25f,v+(k>>1)*.25f,
                                           float(Item::ExperienceOrbTile),light->second,-12.f,
                                           float((red<<16)|0xff00|blue)});
            }
            if(!collecting) {
                shadow(pos,.15f,.75f);
                if(hitboxes) box(point-V(size*.5,0,size*.5),point+V(size*.5,size,size*.5));
            }
        };
        auto renderOrb=[&](const Experience::Orb &orb) {
            if(!orb.alive()) return;
            Vec pos;
            for(int i=0;i<3;++i) pos[i]=std::lerp(orb.last[i],orb.pos[i],partial);
            drawOrb(orb.value,orb.frame,pos,orb.size);
        };
        for(const auto &orb:orbs) renderOrb(orb);
        for(const auto &d:drops) {
            Vec pos;
            for(int i=0;i<3;++i) pos[i]=std::lerp(d.last[i],d.pos[i],partial);
            drawDrop(d.stack,pos,d.age+partial,d.phase);
        }
        if(remote) for(const auto &[id,e]:remote->entities) {
            if(e.orb) {renderOrb(*e.orb);continue;}
            if(e.tnt) {drawTnt(*e.tnt);continue;}
            if(e.arrow) {drawArrow(*e.arrow);continue;}
            if(e.thrown) {drawThrownItem(*e.thrown);continue;}
            Vec pos;
            for(int i=0;i<3;++i) pos[i]=e.drop?std::lerp(e.drop->last[i],e.drop->pos[i],partial):
                                             std::lerp(e.previous[i],e.display[i],partial);
            if(e.object==76) {
                if(Animals::distanceSquared(cameraView.eye,pos)<4096) {
                    QMatrix4x4 transform;
                    transform.translate(relative(pos,origin));
                    transform.rotate(-cameraView.yaw,0,1,0);
                    transform.rotate(cameraView.pitch,1,0,0);
                    transform.scale(.5f);
                    for(auto v:rocketMesh) {
                        const auto point=transform.map({v.x,v.y,v.z});
                        v.x=point.x();v.y=point.y();v.z=point.z();
                        dropMeshes.push_back(v);
                    }
                }
                continue;
            }
            if(e.dying>=20) continue;
            if(std::abs(pos[0]-cameraView.eye[0])>distance*16 || std::abs(pos[2]-cameraView.eye[2])>distance*16)
                continue;
            if(e.object==2) {
                if(e.held && e.drop) drawDrop(e.held,pos,e.drop->age+partial,e.drop->phase);
                continue;
            }
            const auto size=AnimalModel::remoteSize(e.kind,e.baby,e.witherSkeleton);
            if(!size) continue;
            const auto start=model.size();
            const auto &[width,height,shadowRadius,deathAngle]=*size;
            std::array<int,4> armor;
            for(int i=0;i<4;++i) armor[i]=e.armor[3-i]?Armor::material(e.armor[3-i].item,i):-1;
            const bool skeletonBow=e.kind==int(Animals::Skeleton) && e.held.item==Item::Bow;
            const bool drawBow=!e.kind && e.held.item==Item::Bow && e.useTicks>=0;
            const auto &heldDisplay=skeletonBow?bowDisplay:thirdPersonDisplay[e.held.item];
            const auto &heldMesh=skeletonBow?bowMesh:drawBow?bowPullMeshes[Bow::tile(e.useTicks)-Item::BowPull0]:itemMeshes[e.held.item];
            if(!e.kind) {
                PlayerPose pose;
                pose.remote=true;pose.bodyYaw=e.yaw;pose.headYaw=e.headYaw;pose.pitch=e.pitch;
                pose.walkPhase=e.phase;pose.walkAmount=e.walk;pose.age=tickCount+partial;
                pose.swing=e.swing?std::clamp((6-e.swing+partial)/6.f,0.f,1.f):0;
                pose.crouched=e.crouch;pose.heldItem=e.held.item;
                const auto gameMode=remote->playerModes.find(e.playerUuid);
                pose.spectator=gameMode!=remote->playerModes.end() && gameMode->second==3;
                if(pose.spectator && mode!=3) continue;
                for(int i=0;i<6;++i) pose.layers[i]=pose.spectator?i==Skin::Head:bool(e.modelParts&(1u<<Skin::modelPartBits[i]));
                pose.drawingBow=drawBow;
                pose.blocking=e.useTicks>=0 && Item::get(e.held.item).tool==Item::Sword;
                pose.armor=armor;
                pose.entityId=id;pose.attachedArrows=e.attachedArrows;
                const auto player=PlayerModel::sample(relative(pos,origin),pose);
                player.append(model,pose,heldDisplay,heldMesh);
                entityDamageModel(model,start,relative(pos,origin),e.yaw,e.hurt || e.dying,
                                  e.dying?(e.dying+partial)/20.f:0.f,deathAngle);
                const auto layersStart=model.size();
                player.appendArrows(model,pose);
                if(e.dying) entityDamageModel(model,layersStart,relative(pos,origin),e.yaw,false,
                                            (e.dying+partial)/20.f,deathAngle);
            } else {
                auto kind=worldgen::AnimalKind(e.kind);
                AnimalPose pose{kind,pos,e.yaw,std::remainder(e.headYaw-e.yaw,360.f),e.pitch,e.phase-e.walk*(1-partial),e.walk};
                pose.baby=e.baby;pose.villager=e.villager;pose.age=tickCount+partial;
                pose.swing=e.swing?std::clamp((6-e.swing+partial)/6.f,0.f,1.f):0.f;
                pose.witherSkeleton=e.witherSkeleton;
                const bool equipped=kind==Animals::Skeleton && bool(e.held);
                QMatrix4x4 grip;
                AnimalModel::append(model,pose,origin,equipped?&grip:nullptr,armor);
                if(equipped) PlayerModel::appendHeld(model,PlayerModel::heldMatrix(grip,heldDisplay),heldMesh);
                entityDamageModel(model,start,relative(pos,origin),e.yaw,e.hurt || e.dying,
                                  e.dying?(e.dying+partial)/20.f:0.f,deathAngle);
            }
            if(e.burning) AnimalModel::flames(model,pos,origin,cameraView.yaw,width,height);
            shadow(pos,shadowRadius,1);
            if(hitboxes) {
                V center=relative(pos,origin);
                box(center-V(width*.5f,0,width*.5f),center+V(width*.5f,height,width*.5f));
            }
        }
        for(auto &pickup:collections) {
            Vec feet=view.feet;
            if(pickup.collector && remote) {
                if(auto it=remote->entities.find(*pickup.collector);it!=remote->entities.end())
                    for(int i=0;i<3;++i) pickup.collectorFeet[i]=std::lerp(it->second.previous[i],it->second.display[i],partial);
                feet=pickup.collectorFeet;
            }
            drawDrop(pickup.stack,pickup.sample(feet,partial),pickup.itemAge+partial,pickup.phase,true);
        }
        for(auto &pickup:orbCollections) {
            auto &path=pickup.path;
            Vec feet=view.feet;
            if(path.collector && remote) {
                if(auto it=remote->entities.find(*path.collector);it!=remote->entities.end())
                    for(int i=0;i<3;++i) path.collectorFeet[i]=std::lerp(it->second.previous[i],it->second.display[i],partial);
                feet=path.collectorFeet;
            }
            drawOrb(pickup.value,pickup.frame,path.sample(feet,partial),.5,true);
        }
        if(hitboxes && perspective && mode!=3 && !dead()) {
            V feet=relative(view.feet,origin);
            box(feet-V(.3f,0,.3f),feet+V(.3f,1.8f,.3f));
            V e=relative(eyes,origin);
            add(e,-4);add(e+vector(look())*2,-4);
        }
        V damaged;
        for(auto &pickup:arrowCollections) {
            auto &path=pickup.path;
            auto feet=view.feet;
            if(path.collector && remote) {
                if(auto it=remote->entities.find(*path.collector);it!=remote->entities.end())
                    for(int i=0;i<3;++i) path.collectorFeet[i]=std::lerp(it->second.previous[i],it->second.display[i],partial);
                feet=path.collectorFeet;
            }
            auto snapshot=pickup.shot;
            snapshot.pos=snapshot.previous=path.sample(feet,partial);
            drawArrow(snapshot);
        }
        if(dig.target) {
            const auto &c=*dig.target;
            damaged=V(c[0]-origin[0],c[1]-origin[1],c[2]-origin[2]);
        }
        hand.firstPerson=firstPersonDisplay[hand.item];
        hand.compactHeldItems=compactHeldItems;
        const auto conditions=remote && remote->worldDimension()!=0?Weather::Strength{}:weather.sample(partial);
        const auto precipitation=Weather::geometry(terrain,view.feet,blockAt(motion.feet()),origin,
                                                   tickCount,partial,conditions.rain,fancy);
        renderer.draw(cb,rt,terrain,textures,origin,eyeLocal,view,cameraView.yaw,cameraView.pitch,damaged,aspect,
                      hand,partial,dig.stage(),showTarget && !perspective && mode!=3,selection,particles,dropMeshes,model,shadows,debugLines,
                      distance,effect,perspective==0,grassColors,foliageColors,daylight.time,medium,fog,conditions,precipitation,tripwireModels,
                      cloudsTexture,remote && remote->worldDimension()!=0?0:clouds,tickCount);
    }
    bool hasWaterOverlay(int perspective) const {
        return !perspective && mode!=3 && Breathing::eyesInWater(terrain,eye(motion.feet()))==true;
    }
    void paintWaterOverlay(QPainter &p,const QRect &viewport,int perspective) {
        if(viewport.isEmpty() || !hasWaterOverlay(perspective)) return;
        const int level=immersionLight.eye;
        auto &tile=waterOverlayTiles[level];
        if(tile.isNull()) {
            QImage tinted(waterOverlayTexture.size(),QImage::Format_ARGB32);
            const float brightness=Daylight::brightness(level);
            for(int y=0;y<tinted.height();++y) {
                const auto *src=reinterpret_cast<const QRgb*>(waterOverlayTexture.constScanLine(y));
                auto *dst=reinterpret_cast<QRgb*>(tinted.scanLine(y));
                for(int x=0;x<tinted.width();++x) {
                    const auto pixel=src[tinted.width()-1-x];
                    dst[x]=qRgba(qRound(qRed(pixel)*brightness),qRound(qGreen(pixel)*brightness),
                                 qRound(qBlue(pixel)*brightness),qAlpha(pixel));
                }
            }
            tile=QPixmap::fromImage(tinted);
        }
        // bfn.e draws a quad from -1 to +1 at z=-.5. The UVs
        // repeat four times across that projected quad, with reversed U.
        const double size=2.*viewport.height()/std::tan(waterOverlayFov*std::numbers::pi/360.);
        const auto repeat=[](float angle) {const double uv=angle/64.;return uv-std::floor(uv);};
        const double x=viewport.x()+(viewport.width()-size)*.5,y=viewport.y()+(viewport.height()-size)*.5;
        p.save();
        p.setClipRect(viewport,Qt::IntersectClip);
        p.setOpacity(.5);
        const double sx=size/(4*tile.width()),sy=size/(4*tile.height());
        p.translate(x,y);
        p.scale(sx,sy);
        p.drawTiledPixmap(QRectF(0,0,4*tile.width(),4*tile.height()),tile,
                          QPointF(repeat(camera.yaw)*tile.width(),repeat(camera.pitch)*tile.height()));
        p.restore();
    }
    void paintStack(QPainter &p,Font &font,ItemStack stack,QPoint pos) const {
        if(!stack) return;
        if(!Item::sprite(stack.item)) {
            // bjh's GUI cube transform: 16x16 slot, scale 20, rotate X 210
            // and Y -135, then the renderer's centered half-size block mesh.
            QMatrix4x4 m;
            m.translate(pos.x()+8,pos.y()+8,0);
            m.scale(10,10,-10);
            m.rotate(210,1,0,0); m.rotate(-135,0,1,0);
            for(int axis:{0,2,1}) {
                QVector3D normal;normal[axis]=1;
                int sign=m.mapVector(normal).z()>0?1:-1;
                QPolygonF source,target;
                source<<QPointF(0,0)<<QPointF(1,0)<<QPointF(1,1)<<QPointF(0,1);
                for(auto uv:source) {
                    QVector3D pt;pt[axis]=sign*.5f;
                    pt[axis==0?2:0]=uv.x()-.5;
                    pt[axis==1?2:1]=.5-uv.y();
                    auto screen=m.map(pt);
                    target<<QPointF(screen.x(),screen.y());
                }
                QTransform transform;
                if(QTransform::quadToQuad(source,target,transform)) {
                    p.save();p.setWorldTransform(transform,true);
                    p.drawImage(QRectF(0,0,1,1),textures[Item::tile(stack.item,axis,sign)]);
                    if(axis!=1) p.fillRect(QRectF(0,0,1,1),QColor(0,0,0,axis==0?75:40));
                    p.restore();
                }
            }
        } else if(stack.item==Item::ExperienceBottle) {
            p.drawImage(QRect(pos,QSize(16,16)),
                        ItemGlint::icon(textures[stack.item],textures[Item::ItemGlintTile],ItemGlint::millis()));
        } else p.drawImage(QRect(pos,QSize(16,16)),textures[stack.item]);
        if(stack.damage && Item::get(stack.item).durability) {
            float left=1.f-float(stack.damage)/Item::get(stack.item).durability;
            p.fillRect(QRect(pos+QPoint(2,13),QSize(13,2)),Qt::black);
            p.fillRect(QRect(pos+QPoint(2,13),QSize(qRound(left*13),1)),QColor::fromHsvF(left/3,1,1));
        }
        if(stack.count>1) {
            QByteArray count=QByteArray::number(stack.count);
            font.draw(p,pos.x()+16-font.width(count),pos.y()+9,count);
        }
    }
    void hud(QPainter &p,Font &font,const Language &language,int w,int h,bool crosshair,bool highlight) const {
        if(mode==3) return;
        if(crosshair) p.drawImage(w/2-7,h/2-7,icons,0,0,16,16);
        p.drawImage(w/2-91,h-22,widgets,0,0,182,22);
        p.drawImage(w/2-92+20*slot,h-23,widgets,0,22,24,22);
        for(int i=0;i<9;++i) paintStack(p,font,inventory.items[i],{w/2-88+20*i,h-19});
        if(highlight && highlightTime>0 && lastHighlighted) {
            p.save();p.setOpacity(std::min(1.f,highlightTime/10.f));
            font.draw(p,w/2,h-(instant?45:59),language(Item::get(lastHighlighted.item).label),0xffffff,true);
            p.restore();
        }
        if(instant) return;
        p.drawImage(w/2-91,h-29,icons,0,64,182,5);
        const int filled=int(experience.progress*183);
        if(filled>0) p.drawImage(w/2-91,h-29,icons,0,69,filled,5);
        if(experience.level>0) {
            const auto value=QByteArray::number(experience.level);
            for(const QPoint offset:{QPoint{-1,0},{1,0},{0,-1},{0,1}})
                font.draw(p,w/2+offset.x(),h-35+offset.y(),value,0,true,false);
            font.draw(p,w/2,h-35,value,0x80ff20,true,false);
        }
        const bool flash=survival.heartFlash>0 && survival.heartFlash/3%2==1;
        const int health=int(std::ceil(survival.health)),previousHealth=int(std::ceil(survival.previousHealth));
        const int poison=survival.poison?36:0;
        const int armor=Armor::rating(inventory.armor);
        QRandomGenerator shake(quint32(tickCount)*312871u);
        for(int i=9;i>=0;--i) {
            int x=w/2-91+i*8,y=h-39;
            if(armor>0) {
                int points=armor-i*2;
                p.drawImage(x,y-10,icons,points>=2?34:points==1?25:16,9,9,9);
            }
            if(health<=4) y+=shake.bounded(2);
            p.drawImage(x,y,icons,flash?25:16,0,9,9);
            int last=previousHealth-i*2;
            if(flash && last>0) p.drawImage(x,y,icons,poison+(last>=2?70:79),0,9,9);
            int points=health-i*2;
            if(points>0) p.drawImage(x,y,icons,poison+(points>=2?52:61),0,9,9);
        }
        for(int i=0;i<10;++i) {
            int x=w/2+91-i*8-9,y=h-39;
            if(survival.saturation<=0 && tickCount%(survival.food*3+1)==0) y+=shake.bounded(3)-1;
            p.drawImage(x,y,icons,16,27,9,9);
            int points=survival.food-i*2;
            if(points>0) p.drawImage(x,y,icons,points>=2?52:61,27,9,9);
        }
        if(Breathing::eyesInWater(terrain,eye(motion.feet()))==true) {
            const int intact=air.intactBubbles(),total=air.bubbles();
            for(int i=0;i<total;++i) p.drawImage(w/2+91-i*8-9,h-49,icons,i<intact?16:25,18,9,9);
        }
    }
    int chestRows() const {return remoteChestSlots==54?6:3;}
    QSize inventorySize() const {return inventoryPage==Creative?QSize(195,136):
        QSize(176,inventoryPage==ChestPage?114+18*chestRows():166);}
    void openInventory(bool table=false) {
        inventoryPage=table?Workbench:instant?Creative:Backpack;
        inventory.open(table);
        if(inventoryPage==Creative) {
            if(!creativeMenu) creativeMenu.emplace();
            creativeMenu->reset(creativeItems());
        }
        if(!table) openTable.reset();
    }
    bool inventoryAvailable() const {
        if(!openTable && !openChest && !openFurnace && !openDispenser) return true;
        auto c=openFurnace?*openFurnace:openChest?*openChest:openDispenser?*openDispenser:*openTable;
        auto feet=motion.feet();
        double d=0;
        for(int i=0;i<3;++i) d+=(feet[i]-c[i]-.5)*(feet[i]-c[i]-.5);
        const int id=get(c);
        return d<=64 && (openFurnace?Item::furnace(id):openDispenser?Item::dispenser(id):id==(openChest?Item::Chest:Item::Table));
    }
    void closeInventory() {
        cancelInventoryPointer();
        if(creativeMenu) creativeMenu->detach();
        if(remote) {
            syncCreativeSlots();inventory.close();
            if(remoteWindow || inventoryPage==Backpack) remote->closeWindow(remoteWindow);
            remoteWindow=0;remoteChestSlots=0;remoteResult.reset();serverItems=inventory.items;serverArmor=inventory.armor;
        }
        else for(auto s:inventory.close()) throwStack(s,false);
        openTable.reset();
        if(openChest) sound.play("random.chestclosed",.5f,1.f);
        openChest.reset();
        openFurnace.reset();
        openDispenser.reset();
    }
    void cancelInventoryPointer() {
        pendingButton=Qt::NoButton;spreadSlots.clear();spreadActive=false;
        if(creativeMenu) creativeMenu->cancelDrag();
    }
private:
    static constexpr int Catalog=300, Trash=200;
    bool creativeEquipment() const {return inventoryPage==Creative && creativeTab==5;}
    static QRect creativeTabRect(int t) {
        return t==5?QRect(167,132,28,32):QRect(29*(t==6?5:t),-28,28,32);
    }
    std::span<const int> creativeItems() const {
        static const auto tabs=[] {
            std::array<std::vector<int>,7> items;
            for(const auto &def:Item::catalog) {
                int tab=Item::creativeRedstone(def.id)?6:def.block?0:def.armor>=0 || def.tool==Item::Sword || def.id==Item::Bow || def.id==Item::Arrow?3:
                        def.tool!=Item::None || def.id==Item::FlintAndSteel || def.id==Item::Shears?2:Hand::food(def.id)?4:1;
                items[tab].push_back(def.id);
            }
            return items;
        }();
        return tabs[creativeTab];
    }
    std::vector<std::pair<int,QRect>> inventorySlots() const {
        std::vector<std::pair<int,QRect>> result;
        auto add=[&](int i,int x,int y){result.emplace_back(i,QRect(x,y,16,16));};
        bool table=inventoryPage==Workbench,creative=inventoryPage==Creative,equipment=creativeEquipment();
        if(inventoryPage==ChestPage) {
            for(int i=0;i<9*chestRows();++i) add(Inventory::ChestSlots+i,8+18*(i%9),18+18*(i/9));
        } else if(inventoryPage==DispenserPage) {
            for(int i=0;i<9;++i) add(Inventory::ChestSlots+i,62+18*(i%3),17+18*(i/3));
        } else if(inventoryPage==FurnacePage) {
            add(Inventory::FurnaceInput,56,17);
            add(Inventory::FurnaceFuel,56,53);
            add(Inventory::FurnaceOutput,116,35);
        } else if(!creative) {
            int size=inventory.size();
            add(Inventory::Result,table?124:144,table?35:36);
            for(int i=0;i<size*size;++i) add(Inventory::Grid+i,(table?30:88)+18*(i%size),(table?17:26)+18*(i/size));
            if(!table) for(int i=0;i<4;++i) add(Inventory::Armor+i,8,8+i*18);
        } else if(equipment) {
            for(int i=0;i<4;++i) add(Inventory::Armor+i,9+(i/2)*54,6+(i%2)*27);
            add(Trash,173,112);
        } else {
            auto items=creativeMenu->visibleItems();
            for(int i=0;i<int(items.size());++i)
                add(Catalog+items[i],9+18*(i%CreativeMenu::columns),
                    18+18*(i/CreativeMenu::columns)-creativeMenu->offset());
        }
        for(int i=0;i<36;++i) {
            if(i>=9 && creative && !equipment) break;
            int extra=inventoryPage==ChestPage?1+18*(chestRows()-3):0;
            add(i,(creative?9:8)+18*(i%9),extra+(i<9?(creative?112:142):(creative?54:84)+18*((i-9)/9)));
        }
        return result;
    }
    int inventoryHit(QPoint p) const {
        for(const auto &[i,r]:inventorySlots()) if(r.adjusted(-1,-1,1,1).contains(p) &&
            (!isCatalog(i) || CreativeMenu::viewport.contains(p))) return i;
        return QRect(QPoint(),inventorySize()).contains(p)?-1:Inventory::Outside;
    }
    ItemStack catalogStack(int i,int count=1) const {
        int id=i-Catalog;
        return Item::get(id).id?ItemStack{id,std::min(count,Item::limit(id))}:ItemStack{};
    }
    // Catalog slots are virtual and can't be used as destinations or dragged.
    static bool isCatalog(int index) {return index>Catalog && index<Catalog+Item::End;}
    bool networkContainer() const {return remote && inventoryPage!=Creative;}
    int packetSlot(int index) const {
        if(index==Inventory::Outside) return index;
        if(index==Inventory::Result) return 0;
        if(index>=Inventory::Grid && index<Inventory::Armor) return index-Inventory::Grid+1;
        if(index>=Inventory::Armor && index<Inventory::Armor+4) return index-Inventory::Armor+5;
        if(storagePage() && index>=Inventory::ChestSlots) return index-Inventory::ChestSlots;
        if(inventoryPage==FurnacePage && index>=Inventory::FurnaceInput) return index-Inventory::FurnaceInput;
        if(index<0 || index>=36) return -1;
        if(!remoteWindow) return index<9?index+36:index;
        const int base=inventoryPage==Workbench?10:inventoryPage==FurnacePage?3:remoteChestSlots;
        return base+(index<9?index+27:index-9);
    }
    ItemStack slotDisplay(int index) const {
        return index==Inventory::Result && networkContainer() && remoteResult?*remoteResult:inventory.display(index);
    }
    void containerClick(int index,Qt::MouseButton button,bool shift) {
        bool right=button==Qt::RightButton;
        if(networkContainer()) {
            if(button!=Qt::LeftButton && !right) return;
            int wire=packetSlot(index);
            if(wire<0 && wire!=Inventory::Outside) return;
            auto old=slotDisplay(index);
            if(index==Inventory::Result && old!=inventory.result()) {
                // The crafting display comes from the server. Don't predict a
                // recipe that Quartz cannot model, including its remainders.
                return;
            }
            if(shift && index==Inventory::Result) {
                // The next recipe can yield an identical stack. Use the
                // transfer result, rather than the visible slot difference.
                auto taken=inventory.shiftCraft();
                remote->windowClick(remoteWindow,wire,right,1,taken);
            } else {
                if(index==Inventory::Outside) inventory.toss(index,!right);
                else inventory.click(index,right,shift);
                if(!shift || old!=inventory.display(index)) remote->windowClick(remoteWindow,wire,right,shift?1:0,old);
            }
            if(index>=Inventory::Grid && index<=Inventory::Result) remoteResult.reset();
            return;
        }
        if(isCatalog(index)) {
            auto s=catalogStack(index);
            if(!s) return;
            if(button==Qt::MiddleButton) {
                if(!inventory.cursor) inventory.cursor={s.item,Item::limit(s.item)};
            } else if(!inventory.cursor) inventory.cursor={s.item,shift?Item::limit(s.item):1};
            else if(!inventory.cursor.same(s)) inventory.cursor={};
            else if(right) inventory.cursor.take();
            else inventory.cursor.count=shift?Item::limit(s.item):std::min(Item::limit(s.item),inventory.cursor.count+1);
        } else if(index==Trash && creativeEquipment()) {
            inventory.cursor={};
            if(shift) {inventory.items={}; inventory.armor={};}
        } else if(index==Inventory::Outside) {
            throwStack(inventory.toss(index,!right),true);
        } else if(index>=0 && button==Qt::MiddleButton) {
            auto s=inventory.display(index);
            if(instant && !inventory.cursor && s) {inventory.cursor=s;inventory.cursor.count=Item::limit(s.item);}
        } else if(index>=0) inventory.click(index,right,shift);
        finishSmeltTake();
    }
public:
    void paintInventory(QPainter &p,Font &font,const Language &language,QPoint cursor,
                        const std::array<bool,6> &layers,bool advanced,QSize bounds,QPoint origin) {
        auto player=[&](QRect viewport) {
            PlayerPose pose;
            pose.heldItem=inventory.items[slot].item;
            pose.layers=layers;
            pose.slim=slim;
            pose.spectator=mode==3;
            pose.hasCape=hasCape && showCape;
            pose.attachedArrows=remote?remote->attachedArrows():playerArrows.count;
            pose.entityId=remote?remote->localEntityId():0;
            pose.armor=armorMaterials();
            paintPlayerPreview(p,viewport,cursor,pose,thirdPersonDisplay[pose.heldItem],itemMeshes[pose.heldItem],
                               textures,armorTextures);
        };
        if(inventoryPage==Creative) {
            // Screenshots also paint this menu, using an image instead of the live overlay.
            if(auto *widget=dynamic_cast<QWidget *>(p.device()))
                creativeMenu->showOn(widget);
            constexpr int iconsByTab[]={Item::Bricks,Item::Stick,Item::IronPick,Item::GoldSword,Item::Apple,Item::Bedrock,Item::Redstone};
            auto tab=[&](int t) {
                auto r=creativeTabRect(t);
                p.drawImage(r.topLeft(),creativeTabs,QRect((t==6?5:t)*28,(t==creativeTab?32:0)+(t==5?64:0),28,32));
                paintStack(p,font,{iconsByTab[t],1},r.topLeft()+QPoint(6,t==5?7:9));
            };
            for(int t=0;t<7;++t) if(t!=creativeTab) tab(t);
            p.drawImage(0,0,creativeEquipment()?creativeInventory:creativePanel,0,0,195,136);
            tab(creativeTab);
            const char *labels[]={"itemGroup.buildingBlocks","itemGroup.materials","itemGroup.tools",
                "itemGroup.combat","itemGroup.food","inventory.binSlot","itemGroup.redstone"};
            if(!creativeEquipment()) {
                font.draw(p,8,6,language(labels[creativeTab]),0x404040,false,false);
                p.drawImage(creativeMenu->thumb(),creativeTabs,QRect(creativeMenu->canScroll()?232:244,0,12,15));
            } else player({28,5,30,44});
        } else if(inventoryPage==ChestPage) {
            int split=17+18*chestRows();
            p.drawImage(0,0,chestPanel,0,0,176,split);
            p.drawImage(0,split,chestPanel,0,126,176,96);
            auto title=remoteWindowTitle.isEmpty()?language("container.chest"):remoteWindowTitle.toUtf8();
            font.draw(p,8,6,font.crop(title,160),0x404040,false,false);
            font.draw(p,8,split+3,language("container.inventory"),0x404040,false,false);
        } else if(inventoryPage==DispenserPage) {
            p.drawImage(0,0,dispenserPanel,0,0,176,166);
            auto title=remoteWindowTitle.isEmpty() || remoteWindowTitle=="container.dispenser"?
                language("container.dispenser"):remoteWindowTitle.toUtf8();
            font.draw(p,88,6,font.crop(title,160),0x404040,true,false);
            font.draw(p,8,72,language("container.inventory"),0x404040,false,false);
        } else if(inventoryPage==FurnacePage) {
            p.drawImage(0,0,furnacePanel,0,0,176,166);
            font.draw(p,88,6,language("container.furnace"),0x404040,true,false);
            font.draw(p,8,72,language("container.inventory"),0x404040,false,false);
            auto it=openFurnace?furnaces.find(*openFurnace):furnaces.end();
            if(remote || it!=furnaces.end()) {
                const auto &f=remote?remoteFurnace:it->second;
                if(f.active()) {
                    int scale=std::clamp(f.burn*13/std::max(1,f.fuelTime),0,13);
                    p.drawImage(56,48-scale,furnacePanel,176,12-scale,14,scale+1);
                }
                p.drawImage(79,34,furnacePanel,176,14,std::clamp(f.cook*24/(remote?remoteCookTime:FurnaceState::cookTime),0,24)+1,16);
            }
        } else if(inventoryPage==Workbench) {
            p.drawImage(0,0,tablePanel,0,0,176,166);
            font.draw(p,28,6,language("container.crafting"),0x404040,false,false);
            font.draw(p,8,72,language("container.inventory"),0x404040,false,false);
        } else {
            p.drawImage(0,0,inventoryPanel,0,0,176,166);
            font.draw(p,86,16,language("container.crafting"),0x404040,false,false);
            player({26,8,50,67});
        }
        bool showSpread=spreadActive && spreadSlots.size()>1;
        ItemStack carried=inventory.cursor,hover;
        for(const auto &[i,r]:inventorySlots()) {
            bool catalog=isCatalog(i);
            if(catalog) {p.save();p.setClipRect(CreativeMenu::viewport,Qt::IntersectClip);}
            auto stack=catalog?catalogStack(i):slotDisplay(i);
            if(showSpread && std::find(spreadSlots.begin(),spreadSlots.end(),i)!=spreadSlots.end()) {
                auto preview=inventory.spreadPreview(i,int(spreadSlots.size()),pendingButton==Qt::RightButton);
                carried.take(preview.count-stack.count);
                stack=preview;
                p.fillRect(r,QColor(255,255,255,100));
            }
            if(!stack && i>=Inventory::Armor && i<Inventory::Armor+4)
                p.drawImage(r.topLeft(),armorIcons[i-Inventory::Armor]);
            paintStack(p,font,stack,r.topLeft());
            if(r.adjusted(-1,-1,1,1).contains(cursor) && (!catalog || CreativeMenu::viewport.contains(cursor))) {
                hover=stack;
                p.fillRect(r,QColor(255,255,255,128));
            }
            if(catalog) p.restore();
        }
        paintStack(p,font,carried,cursor-QPoint(8,8));
        if(!inventory.cursor && (hover || (creativeEquipment() && inventoryHit(cursor)==Trash))) {
            QByteArray title=hover?language(Item::get(hover.item).label):language("inventory.binSlot");
            auto id=hover?Item::get(hover.item):Item::Definition{};
            std::vector<QByteArray> details;
            for(auto entry:hover.enchantments) {
                if(!entry.level) break;
                if(auto key=enchantmentKey(entry.id))
                    details.push_back(language(key)+" "+language("enchantment.level."+QByteArray::number(entry.level)));
            }
            if(advanced && hover) {
                QByteArray detail;
                if(id.durability) detail=QByteArray::number(id.durability-hover.damage)+" / "+QByteArray::number(id.durability)+"  ";
                detail+="(#"+QByteArray::number(id.vanilla).rightJustified(4,'0')+")";
                details.push_back(detail);
            }
            int textWidth=font.width(title);
            for(const auto &detail:details) textWidth=std::max(textWidth,font.width(detail));
            int width=textWidth+8;
            int height=16+(details.empty()?0:1+10*int(details.size()));
            auto corner=cursor+QPoint(10,-12);
            if(corner.x()+origin.x()+width>bounds.width()) corner.setX(cursor.x()-width-10);
            corner.setX(std::max(corner.x(),-origin.x()));
            corner.setY(std::clamp(corner.y(),-origin.y(),std::max(-origin.y(),bounds.height()-origin.y()-height)));
            p.fillRect(QRect(corner,QSize(width,height)),QColor(16,4,26,244));
            p.setPen(QColor(80,0,145,175));p.drawRect(QRect(corner+QPoint(1,1),QSize(width-3,height-3)));
            font.draw(p,corner.x()+4,corner.y()+4,title,hover.item==Item::EnchantedBook?0xffff55:0xffffff);
            for(int i=0;i<int(details.size());++i)
                font.draw(p,corner.x()+4,corner.y()+15+10*i,details[i],0xaaaaaa);
        }
    }
    void inventoryPress(QPoint pos,Qt::MouseButton button,bool shift) {
        cancelInventoryPointer();
        if(inventoryPage==Creative && button==Qt::LeftButton) {
            for(int i=0;i<7;++i) if(creativeTabRect(i).contains(pos) && (pos.y()<0 || pos.y()>=136)) {
                creativeTab=i;
                creativeMenu->reset(creativeItems());
                return;
            }
            if(!creativeEquipment() && creativeMenu->press(pos)) return;
        }
        int hit=inventoryHit(pos);
        if(shift || !inventory.cursor || button==Qt::MiddleButton || hit<0 || hit==Trash || isCatalog(hit) || hit==Inventory::Result) {
            containerClick(hit,button,shift);
        } else {
            pendingSlot=hit;
            pendingPos=pos;
            pendingButton=button;
        }
    }
    void inventoryMove(QPoint pos,Qt::MouseButtons buttons) {
        if(creativeMenu && creativeMenu->move(pos,buttons.testFlag(Qt::LeftButton))) return;
        if(pendingButton==Qt::NoButton || !buttons.testFlag(pendingButton)) return;
        int hit=inventoryHit(pos);
        if(pos!=pendingPos && hit!=pendingSlot) spreadActive=true;
        if(!spreadActive) return;
        for(int i:{pendingSlot,hit}) if(inventory.canSpread(i) && spreadSlots.size()<std::size_t(inventory.cursor.count)
            && std::find(spreadSlots.begin(),spreadSlots.end(),i)==spreadSlots.end()) spreadSlots.push_back(i);
    }
    void inventoryRelease(Qt::MouseButton button) {
        if(button==Qt::LeftButton && creativeMenu) creativeMenu->cancelDrag();
        if(button!=pendingButton) return;
        if(spreadActive && !spreadSlots.empty()) {
            bool right=button==Qt::RightButton;
            if(networkContainer()) {
                remote->windowClick(remoteWindow,Inventory::Outside,right?4:0,5);
                for(auto i:spreadSlots) remote->windowClick(remoteWindow,packetSlot(i),right?5:1,5);
                remote->windowClick(remoteWindow,Inventory::Outside,right?6:2,5);
                remoteResult.reset();
            }
            inventory.spread(spreadSlots,right);
        }
        else if(!spreadActive) containerClick(pendingSlot,button,false);
        cancelInventoryPointer();
    }
    void inventoryWheel(int pixels,int angle,int scale) {
        if(inventoryPage==Creative && !creativeEquipment() && creativeMenu) creativeMenu->wheel(pixels,angle,scale);
    }
    void inventoryDouble(QPoint pos,Qt::MouseButton button,bool shift) {
        int hit=inventoryHit(pos);
        if(button==Qt::LeftButton && !shift && inventory.cursor && hit>=0 && (hit<Inventory::Result ||
            (inventoryPage==ChestPage && hit>=Inventory::ChestSlots && hit<Inventory::ChestSlots+9*chestRows()) ||
            (inventoryPage==DispenserPage && hit>=Inventory::ChestSlots && hit<Inventory::ChestSlots+9) ||
            (inventoryPage==FurnacePage && hit>=Inventory::FurnaceInput && hit<=Inventory::FurnaceOutput))) {
            cancelInventoryPointer();
            if(networkContainer()) remote->windowClick(remoteWindow,packetSlot(hit),0,6);
            inventory.collect(hit);
            finishSmeltTake();
        } else inventoryPress(pos,button,shift);
    }
    void inventoryKey(QPoint pos,int key,bool control) {
        int i=inventoryHit(pos);
        if(networkContainer()) {
            int p=packetSlot(i);
            if(p<0) return;
            if(key>=Qt::Key_1 && key<=Qt::Key_9) {
                if(i==Inventory::Result && slotDisplay(i)!=inventory.result()) return;
                remote->windowClick(remoteWindow,p,key-Qt::Key_1,2);
                inventory.number(i,key-Qt::Key_1);remoteResult.reset();
            } else if(key==Qt::Key_Q && !inventory.cursor) {
                if(i==Inventory::Result && slotDisplay(i)!=inventory.result()) return;
                remote->windowClick(remoteWindow,p,control?1:0,4);
                inventory.toss(i,control);remoteResult.reset();
            }
            return;
        }
        if(key>=Qt::Key_1 && key<=Qt::Key_9) {
            int hot=key-Qt::Key_1;
            if(isCatalog(i)) inventory.items[hot]=catalogStack(i,64);
            else inventory.number(i,hot);
        }
        if(key==Qt::Key_Q) {
            auto s=isCatalog(i)?catalogStack(i,control?64:1):inventory.toss(i,control);
            throwStack(s,true);
        }
        finishSmeltTake();
    }
};
