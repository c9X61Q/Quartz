#include "flat.hpp"
#include "controls.hpp"
#include "saves.hpp"
#include "pointer.hpp"
#include "loading.hpp"
#include "shader_post.hpp"
#include "shader_pack_job.hpp"
#include "chat.hpp"
#include "server_browser.hpp"
#include <QRhiWidget>
#include <QCommandLineParser>
#include <QDesktopServices>

class Overlay : public QWidget {
public:
    using QWidget::QWidget;
    std::function<void(QPainter&)> draw;
    void paintEvent(QPaintEvent*) override {QPainter p(this); draw(p);}
};

class StartupScreen final : public QWidget {
    QElapsedTimer elapsed;
    QImage logo;
    bool chinese;
    int lastPhase=-1;
public:
    explicit StartupScreen(bool zh):chinese(zh) {
        setWindowTitle("Quartz");
        setMinimumSize(320,240);
        resize(854,480);
        elapsed.start();
    }
    bool minimumDisplayTimeElapsed() const {return elapsed.elapsed()>=208;}
    void setLogo(QImage image) {logo=std::move(image);update();}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),Qt::white);
        const int scale=std::max(1,std::min(width()/320,height()/240));
        if(!logo.isNull()) {
            const QSize size=QSize(256,256)*scale;
            p.drawImage(QRect(QPoint((width()-size.width())/2,(height()-size.height())/2),size),logo);
        } else {
            p.setPen(QColor(68,68,68));
            QFont f=p.font();f.setBold(true);f.setPixelSize(25*scale);p.setFont(f);
            p.drawText(rect().adjusted(0,0,0,-18*scale),Qt::AlignCenter,"Quartz");
        }
        const int y=height()-30*scale,x=(width()-100*scale)/2;
        QFont f=p.font();f.setBold(false);f.setPixelSize(10*scale);p.setFont(f);
        p.setPen(QColor(80,80,80));
        p.drawText(QRect(0,y-18*scale,width(),14*scale),Qt::AlignCenter,
                   chinese?QStringLiteral("正在启动…"):QStringLiteral("Starting…"));
        p.fillRect(x,y,100*scale,2*scale,QColor(219,219,219));
        const int phase=int(elapsed.elapsed()/40)%41;
        p.fillRect(x+std::min(phase,40-phase)*4*scale,y,20*scale,2*scale,QColor(201,43,43));
        if(phase!=lastPhase && qEnvironmentVariableIsSet("QUARTZ_LOADING_TRACE")) qInfo()<<"Startup animation painted:"<<phase;
        lastPhase=phase;
    }
};

// Native text editing provides cursor motion, clipboard and IME; only its paint
// uses Minecraft's text box and bitmap font.
class Field : public QLineEdit {
public:
    using QLineEdit::QLineEdit;
    Font *font=nullptr;
    int scale=1,at=0;
    bool chat=false;
    QElapsedTimer blink;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.scale(scale,scale);
        int w=width()/scale,h=height()/scale;
        if(chat) p.fillRect(0,0,w,12,QColor(0,0,0,128));
        else {
            p.fillRect(0,0,w,h,QColor(160,160,160));
            p.fillRect(1,1,w-2,h-2,Qt::black);
        }
        if(!font) return;
        const int inset=chat?2:4;
        p.setClipRect(inset,0,std::max(0,w-inset*2),h);
        auto prefix=text().left(cursorPosition());
        int cursor=font->width(prefix.toUtf8());
        at=std::clamp(at,cursor-w+10,cursor);
        at=std::max(at,0);
        int x=inset-at,y=(h-8)/2;
        if(hasSelectedText()) {
            int start=font->width(text().left(selectionStart()).toUtf8());
            p.fillRect(x+start,y-1,font->width(selectedText().toUtf8()),10,QColor(45,65,170));
        }
        font->draw(p,x,y,text().toUtf8(),0xe0e0e0,false,chat);
        if(hasFocus() && blink.elapsed()%1000<500 && !hasSelectedText()) {
            if(chat && cursorPosition()==text().size()) font->draw(p,x+cursor,y,"_",0xe0e0e0);
            else p.fillRect(x+cursor,y-1,1,9,QColor(208,208,208));
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(e->button()!=Qt::LeftButton || !font) {QLineEdit::mousePressEvent(e);return;}
        setFocus();
        blink.restart();
        int target=int(e->position().x()/scale)+at-(chat?2:4),index=0;
        while(index<text().size() && font->width(text().left(index+1).toUtf8())<=target) ++index;
        setCursorPosition(index);
    }
    void keyPressEvent(QKeyEvent *e) override {blink.restart();QLineEdit::keyPressEvent(e);}
};

class Game final : public QRhiWidget {
    enum Screen {Title,WorldList,Create,More,Play,Pause,InventoryPage,Death,Options,Video,SoundPage,
                 SkinLayers,ControlPage,LanguagePage,PackPage,ShaderPage,ChatSettings,Chat,ModePicker,WorldLoading,
                 ServerList,DirectConnect,ServerForm,ServerDelete,ConnectingServer,ServerError};
    enum Action {Single=1,Multi,Realms,Quit,TitleOptions,Resume,Leave,Respawn,Done,NewWorld,OpenWorld,
        Rename,Delete,Copy,MakeWorld,CancelCreate,ChangeMode,MoreOptions,BackCreate,Commands,ChangeType,MapFeatures,Distance,
        Fov,Sensitivity,Bobbing,ParticleSetting,GraphicsQuality,CloudSetting,GuiScale,Invert,FullScreen,MaxFramerate,VSync,
        CompactHeldItems,OpenSkin,OpenSecret,OpenSound,OpenStream,
        OpenVideo,OpenControls,OpenLanguage,OpenChatSettings,OpenPack,OpenSnooper,RealmNotices,
        Difficulty,ImportPack,ClearPack,OpenShaders,ShaderFolder,ShaderZip,ShaderToggle,ShaderClear,Master,Blocks,Players,WeatherVolume,
        English,Chinese,Unicode,ChatVisible,ChatColors,ChatLinks,ChatPrompt,ChatOpacity,ChatWidth,ChatScale,ChatFocused,ChatUnfocused,
        ResetKeys,ConnectServer,JoinServer,OpenDirect,AddServer,EditServer,DeleteServer,ConfirmServerDelete,SaveServer,RefreshServers,
        WorldRow=1000,PartToggle=3500,Bind=4000,ResetBind=5000,ServerRow=6500};
    struct Button {QRect rect; QByteArray label; int id; bool enabled=true;};
    Pointer pointer;
    Overlay overlay{this};
    Field field{this},hostField{this};
    std::optional<Renderer> renderer;
    std::shared_ptr<const Post::Pack> shaderPack;
    std::unique_ptr<Post::Pipeline> post;
    QSize failedPostSize;
    QString shaderError;
    struct ShaderLoad {
        QString path;
        bool remember=false,commandLine=false;
        int paintedPhase=-1;
        QElapsedTimer elapsed;
        std::unique_ptr<Post::PackJob> job;
        std::shared_ptr<const Post::Pack> candidate;
    } shaderLoad;
    QTimer shaderLoadTimer;
    bool packEnabled=true;
    int shaderFrameCounter=0;
    QSettings prefs{"Quartz","Game"};
    QString jar,pack;
    Resources assets;
    Sound sound;
    Panorama sky{assets};
    Font font{assets};
    Language language{assets,jar};
    QImage title=assets.texture("gui/title/minecraft"),widgets=assets.texture("gui/widgets"),dirt;
    Saves saves;
    Controls controls{prefs};
    QList<Saves::Entry> worlds;
    QString savePath,worldName,seedInput;
    int selectedWorld=-1,listOffset=0,newMode=0,controlOffset=0,rebinding=-1;
    bool newCommands=false,manualCommands=false,newMapFeatures=true;
    worldgen::Preset newType=worldgen::Preset::Normal;
    Skin skin;
    QString playerName="Steve",profileSkin,profileCape;
    bool profileSlim=false;
    std::array<bool,6> skinLayers{};
    bool showCape=prefs.value("skin/cape",true).toBool();
    QByteArray splash;
    QTimer timer,frameTimer;
    QElapsedTimer elapsed,frameClock;
    QList<Button> buttons;
    QRect listArea;
    Screen screen=Title,optionsFrom=Title;
    int scale=1,guiScale=std::clamp(prefs.value("guiScale",0).toInt(),0,3);
    float sensitivity=std::clamp(prefs.value("sensitivity",.5).toFloat(),0.f,1.f);
    int fov=std::clamp(prefs.value("fov",70).toInt(),30,110);
    int distance=std::clamp(prefs.value("distance",5).toInt(),2,16);
    // Vanilla's slider uses 10 FPS steps, with 260 representing no cap.
    int maxFramerate=10*std::clamp(prefs.value("maxFramerate",120).toInt()/10,1,26);
    bool fancyGraphics=prefs.value("fancyGraphics",true).toBool();
    int cloudSetting=std::clamp(prefs.value("clouds",2).toInt(),0,2);
    bool bobbing=prefs.value("bobbing",true).toBool(),hideHud=false,invert=prefs.value("invert",false).toBool();
    int particleSetting=std::clamp(prefs.value("particles",0).toInt(),0,2);
    bool compactHeldItems=prefs.value("compactHeldItems",false).toBool();
    bool debug=false,profiler=false,frameGraph=false,hitboxes=false,f3Down=false,f3Combo=false;
    bool pauseOnBlur=prefs.value("pauseOnBlur",true).toBool(),advanced=prefs.value("advancedTooltips",false).toBool();
    int chatMode=std::clamp(prefs.value("chatMode",prefs.value("chatVisible",true).toBool()?0:2).toInt(),0,2);
    bool chatColors=prefs.value("chatColors",true).toBool(),chatLinks=prefs.value("chat/links",true).toBool();
    bool chatPrompt=prefs.value("chat/prompt",true).toBool();
    float chatOpacity=1,chatWidth=1,chatScale=1,chatFocused=1,chatUnfocused=.44366196f;
    bool shaderEnabled=false,smooth=false,forceUnicode=prefs.value("unicode",false).toBool();
    int perspective=0,effect=0,pendingMode=0,lastMode=1,graphPage=0;
    QPointF smoothDelta;
    int dragging=0,breakDelay=0,placeDelay=0,frames=0,fps=0;
    Qt::MouseButtons held;
    std::unique_ptr<Multiplayer::Client> network;
    QString serverInput=prefs.value("lastServer","127.0.0.1:25565").toString();
    QString networkError,serverTitle,serverAddress;
    ServerBrowser servers;
    int serverEditing=-1;
    QImage serverIcon,serverPingIcons,serverSelectIcons;
    bool respawnRequested=false;
    std::unique_ptr<Flat> world;
    std::unique_ptr<LoadingJob<std::unique_ptr<Flat>>> worldJob;
    QElapsedTimer worldLoadClock;
    int lastWorldLoadPaint=-1;
    Screen loadFrom=WorldList;
    QString pendingSave;
    QJsonObject pendingNewWorld;
    bool cancellingWorld=false;
    QHash<int,int> down;
    Chat::History messages;
    QStringList chatHistory,completions;
    QString chatDraft,completionRequest;
    int historyIndex=0,completionCursor=0,completionStart=0,completionEnd=0,completionIndex=0;
    bool waitingCompletion=false;
    std::array<float,120> frameTimes{};
    size_t frameIndex=0;
    qint64 lastTick=0,deathMenuAt=0,lastSave=0,nextFps=0,debugCrashAt=0;
    float tickMs=0,renderMs=0;

    QByteArray trKey(QByteArray key) const {return language(key);}
    QByteArray toggle(QByteArray key,bool value) const {
        return trKey(key)+": "+trKey(value?"options.on":"options.off");
    }
    static const char *modeKey(int mode) {
        static const char *keys[]={"gameMode.survival","gameMode.creative","gameMode.adventure","gameMode.spectator"};
        return keys[std::clamp(mode,0,3)];
    }
    int logicalWidth() const {return (width()+scale-1)/scale;}
    int logicalHeight() const {return (height()+scale-1)/scale;}
    QPoint inventoryOrigin() const {
        auto size=world->inventorySize();
        return {(logicalWidth()-size.width())/2,(logicalHeight()-size.height())/2};
    }
    bool inGame() const {return world && screen==Play && !world->dead();}
    bool textScreen() const {return screen==Create || screen==More || screen==Chat || screen==DirectConnect || screen==ServerForm;}
    void scheduleFrame() {
        if(!inGame() || !isVisible() || isMinimized() || frameTimer.isActive()) return;
        // Coast on the normal Qt event loop when uncapped. Only request the
        // next frame once the preceding one has reached the backing store.
        const qint64 remaining=maxFramerate==260?0:
            (1000000000LL+maxFramerate-1)/maxFramerate-frameClock.nsecsElapsed();
        frameTimer.start(int((std::max(0LL,remaining)+999999)/1000000));
    }
    void capture(bool active) {
        held={}; dragging=0; smoothDelta={}; down.clear();
        if(world) {world->cancelDig();world->stopUse();world->keys.clear();}
        pointer.capture(this,active);
        breakDelay=placeDelay=0;
        timer.setInterval(active?8:33);
        if(active) setCursor(Qt::BlankCursor); else unsetCursor();
        lastTick=elapsed.elapsed();
    }
    void go(Screen next) {
        if(screen==InventoryPage && next!=InventoryPage && world) world->closeInventory();
        if(screen==Chat && next!=Chat) {messages.close();waitingCompletion=false;completions.clear();}
        if(screen==ServerList && next!=ServerList) servers.stop();
        if(screen!=ServerList && next==ServerList) servers.start();
        if(screen==DirectConnect && next!=DirectConnect) prefs.setValue("lastServer",field.text().trimmed());
        screen=next;
        buttons.clear();
        if(textScreen()) {
            field.chat=screen==Chat;
            if(screen==DirectConnect) serverInput=prefs.value("lastServer","127.0.0.1:25565").toString();
            field.setMaxLength(screen==Chat?100:screen==DirectConnect?128:screen==ServerForm?64:32);
            field.setText(screen==Create?worldName:screen==More?seedInput:screen==DirectConnect?serverInput:
                          screen==ServerForm?serverTitle:QString());
            field.at=0;
            field.blink.restart();
            field.show();
        } else {
            field.hide();
            setFocus();
        }
        if(screen==ServerForm) {
            hostField.setMaxLength(128);hostField.setText(serverAddress);hostField.at=0;
            hostField.blink.restart();hostField.show();
        } else hostField.hide();
        capture(next==Play || next==ModePicker);
        if(!inGame()) frameTimer.stop();
        layoutField();
        if(textScreen()) field.setFocus();
        overlay.update();
        update();
    }
    void layoutField() {
        if(!textScreen()) return;
        field.scale=scale;
        int w=logicalWidth(),h=logicalHeight();
        auto rect=screen==Chat?QRect(2,h-14,w-4,12):QRect(w/2-100,screen==DirectConnect?116:screen==ServerForm?66:59,200,20);
        if(screen==Create || screen==More) rect=QRect(w/2-101,59,202,22);
        field.setGeometry(QRect(rect.topLeft()*scale,rect.size()*scale));
        if(screen==ServerForm) {
            hostField.scale=scale;hostField.setGeometry((w/2-100)*scale,106*scale,200*scale,20*scale);
        }
    }
    void notification(QByteArray message) {
        Chat::Line line;
        Chat::Style style;
        if(message.startsWith("[Debug]")) style.color=0xffff55;
        Chat::legacy(line,QString::fromUtf8(message),style);
        messages.add(std::move(line),elapsed.elapsed(),font,screen==Chat,1);
    }
    void refreshDirt() {
        dirt=assets.texture("gui/options_background").scaled(32,32);
        try {serverIcon=assets.texture("misc/unknown_server");} catch(const std::exception &) {serverIcon={};}
        serverPingIcons=assets.texture("gui/icons");
        serverSelectIcons=assets.texture("gui/server_selection");
        for(int y=0;y<dirt.height();++y) for(int x=0;x<dirt.width();++x) {
            auto px=dirt.pixel(x,y);
            dirt.setPixel(x,y,qRgb(qRed(px)*64/255,qGreen(px)*64/255,qBlue(px)*64/255));
        }
    }
    void applyProfileSkin() {
        auto pixels=profileSkin.isEmpty()?QImage():Skin::read(profileSkin);
        skin.slim=!pixels.isNull() && profileSlim;
        skin.pixels=pixels.isNull()?assets.originalTexture("entity/steve"):std::move(pixels);
        skin.cape=profileCape.isEmpty()?QImage():Skin::readCape(profileCape);
        if(world) {
            world->skin(skin,skinLayers[Skin::RightArm]);
            world->capeVisible(showCape);
        }
        renderer.reset();
    }
    void loadPack(const QString &path,bool debugReload=false) {
        try {
            Resources next(jar,path);
            Panorama panorama(next);
            Font sanity(next);
            auto nextTitle=next.texture("gui/title/minecraft"),nextWidgets=next.texture("gui/widgets");
            next.texture("gui/options_background");
            Language nextLanguage(next,jar);
            nextLanguage.zh=language.zh;
            // Stage world textures on a copy so a broken pack leaves the live world usable.
            if(world) {
                Flat candidate(next,sound);
                world->swapResources(candidate);
            }
            assets=std::move(next);
            sky=std::move(panorama);
            font=Font(assets);
            language=std::move(nextLanguage);
            title=std::move(nextTitle);widgets=std::move(nextWidgets);
            refreshDirt();
            applyProfileSkin();
            pack=path;
            prefs.setValue("pack",pack);
            if(debugReload) notification("[Debug]: Reloaded resource packs");
        } catch(const std::exception &e) {
            if(debugReload) notification(QByteArray("[Debug]: ")+e.what());
            else QMessageBox::warning(this,"资源包",QString::fromUtf8(e.what()));
        }
    }
    void saveError() {QMessageBox::warning(this,"保存","无法写入 Quartz 的本地存档目录。");}
    bool saveWorld(bool report=false) {
        if(!world || savePath.isEmpty()) return true;
        lastSave=elapsed.elapsed();
        if(Saves::write(savePath,world->saveState())) return true;
        if(report) saveError();
        else notification("无法自动保存世界");
        return false;
    }
    void listWorlds() {
        worlds=saves.list();
        selectedWorld=worlds.empty()?-1:0;
        listOffset=0;
        go(WorldList);
    }
    int serverSkinMask() const {
        int mask=showCape?1:0;
        for(int i=0;i<6;++i) if(skinLayers[i]) mask|=1<<Skin::modelPartBits[i];
        return mask;
    }
    void sendClientSettings() {
        if(network && network->loggedIn())
            network->controls(distance,serverSkinMask(),language.zh?"zh_CN":"en_US",chatMode,chatColors);
    }
    void endServer(Screen next,QString reason={}) {
        world.reset();renderer.reset();network.reset();
        respawnRequested=false;messages.clear();networkError=std::move(reason);
        go(next);
    }
    void beginServer() {
        if(world || network) return;
        auto address=Multiplayer::Address::parse(serverInput);
        if(!address) {
            networkError=language.zh?QStringLiteral("请输入有效的服务器地址。"):QStringLiteral("Enter a valid server address.");
            go(ServerError);
            return;
        }
        chatHistory.clear();chatDraft.clear();
        worldLoadClock.start();
        go(ConnectingServer);
        try {
            auto next=std::make_unique<Flat>(assets,sound);
            next->skin(skin,skinLayers[Skin::RightArm]);
            next->capeVisible(showCape);
            next->name=serverInput.trimmed();
            auto connection=std::make_unique<Multiplayer::Client>(*address,playerName);
            next->attachServer(*connection);
            world=std::move(next);
            world->setParticleQuality(Particle::Quality(particleSetting));
            network=std::move(connection);
            renderer.reset();savePath.clear();failedPostSize={};
            perspective=0;debug=false;profiler=false;frameGraph=false;hideHud=false;messages.clear();
            respawnRequested=false;lastMode=1;deathMenuAt=0;
            auto &events=network->events;
            events.mode=[this](int mode,int difficulty,bool hardcore) {
                if(screen==InventoryPage) go(Play);
                world->setMode(mode);
                if(difficulty>=0) {
                    world->hardcore=hardcore;
                    world->difficulty=std::clamp(difficulty,0,3);
                    sendClientSettings();
                }
            };
            events.position=[this](Vec p,float yaw,float pitch,unsigned flags) {
                world->remotePosition(p,yaw,pitch,flags);
            };
            events.column=[this](Chunk key,bool full,unsigned mask,QByteArrayView data,bool sky) {
                world->remoteColumn(key,full,mask,data,sky);
            };
            events.block=[this](Cell where,unsigned state){world->remoteBlockChange(where,state);};
            events.spawner=[this](Cell where,Multiplayer::SpawnerData data){world->remoteSpawner(where,std::move(data));};
            events.spawnerReset=[this](Cell where){world->remoteSpawnerReset(where);};
            events.worldEffect=[this](Cell where,int event,int data,bool global){world->remoteWorldEffect(where,event,data,global);};
            events.noteBlock=[this](Cell where,int instrument,int pitch){world->remoteNoteBlock(where,instrument,pitch);};
            events.particles=[this](const Particle::Packet &packet){world->remoteParticles(packet);};
            events.explosion=[this](Vec center,float strength,const std::vector<Cell> &cells,Vec impulse) {
                world->remoteExplosion(center,strength,cells,impulse);
            };
            events.tntSmoke=[this](Vec p){world->tntSmoke(p);};
            events.rocketSpark=[this](Vec p,Vec v){world->rocketSpark(p,v);};
            events.fireworkBurst=[this](Vec p,Vec v,const std::vector<Particle::FireworkStar> &stars) {
                world->remoteFireworkBurst(p,v,stars);
            };
            events.elderCurse=[this]{world->remoteElderCurse();};
            events.miningFatigue=[this](int ticks,int level){world->remoteMiningFatigue(ticks,level);};
            events.itemCollection=[this](ItemStack stack,const ItemDrop::MotionState &item,std::optional<int> collector) {
                world->remoteItemCollection(stack,item,collector);
            };
            events.orbCollection=[this](const Experience::Orb &orb,std::optional<int> collector) {
                world->remoteOrbCollection(orb,collector);
            };
            events.arrowCollection=[this](const Arrow::Flight &shot,std::optional<int> collector) {
                world->arrowCollection(shot,collector);
            };
            events.arrowParticle=[this](int particle,Vec p,Vec v) {
                world->arrowParticle(particle,p,v);
            };
            events.arrowHitPlayer=[this]{world->arrowHitPlayer();};
            events.experience=[this](float progress,int level,int total){world->remoteExperience(progress,level,total);};
            events.itemSplash=[this](Vec p,Vec speed){world->itemSplash(p,speed);};
            events.thrownItemImpact=[this](ThrownItem::Flight &shot,Vec at){world->thrownItemImpact(shot,at,false);};
            events.thrownItemBubbles=[this](Vec at,Vec speed){world->thrownItemBubbles(at,speed);};
            events.thrownItemSplash=[this](Vec at,Vec speed){world->thrownItemSplash(at,speed);};
            events.critical=[this](int id,bool magic){world->remoteCritical(id,magic);};
            events.mobFeedback=[this](const Multiplayer::Entity &e,int status){world->remoteMobFeedback(e,status);};
            events.poison=[this](int ticks,int amplifier){world->remotePoison(ticks,amplifier);};
            events.waterBreathing=[this](int ticks){world->remoteWaterBreathing(ticks);};
            events.air=[this](int ticks){world->remoteAir(ticks);};
            events.drowning=[this](int id){world->remoteDrowning(id);};
            events.spawnPuff=[this](Vec where,int id){world->remoteSpawnPuff(where,id);};
            events.health=[this](float health,int food,float saturation){world->remoteHealth(health,food,saturation);};
            events.velocity=[this](Vec speed){world->remoteVelocity(speed);};
            events.abilities=[this](int flags,float fly,float){world->remoteAbilities(flags,fly);};
            events.slot=[this](int window,int slot,ItemStack stack){world->remoteSlot(window,slot,stack);};
            events.openWindow=[this](int id,QString kind,QString title,int slotCount) {
                if(screen==InventoryPage) go(Play);
                if(world->remoteOpenWindow(id,kind,std::move(title),slotCount)) go(InventoryPage);
                else notification(language.zh?"此容器界面尚未支持":"This container is not yet supported.");
            };
            events.closeWindow=[this](int id) {
                if(world->remoteCloseWindow(id) && screen==InventoryPage) go(Play);
            };
            events.windowProperty=[this](int id,int property,int value){world->remoteWindowProperty(id,property,value);};
            events.chat=[this](QString json,int channel) {
                if(channel==2 || chatMode==0 || (chatMode==1 && channel==1))
                    messages.add(Chat::decode(json,language),elapsed.elapsed(),font,screen==Chat,channel);
            };
            events.completions=[this](QStringList list) {
                if(!waitingCompletion || screen!=Chat || field.text()!=completionRequest || field.cursorPosition()!=completionCursor) return;
                waitingCompletion=false;
                completions=std::move(list);completionIndex=0;
                applyCompletion();
            };
            events.sound=[this](QString event,Vec at,float volume,float pitch){world->remoteSound(event,at,volume,pitch);};
            events.time=[this](qint64 time){world->remoteTime(time);};
            events.weather=[this](int reason,float value){world->remoteWeather(reason,value);};
            events.resetWorld=[this] {
                go(ConnectingServer);
                world->resetRemoteWorld();renderer.reset();
                worldLoadClock.start();
            };
        } catch(const std::exception &ex) {endServer(ServerError,QString::fromUtf8(ex.what()));}
    }
    void openWorld(const QString &path,QJsonObject initial={}) {
        if(worldJob) return;
        loadFrom=screen;
        pendingSave=path;
        pendingNewWorld=initial;
        cancellingWorld=false;
        lastWorldLoadPaint=-1;
        worldLoadClock.start();
        go(WorldLoading);
        try {
            worldJob=std::make_unique<LoadingJob<std::unique_ptr<Flat>>>(
                [path,initial=std::move(initial),assets=assets,skin=skin,sleeve=skinLayers[Skin::RightArm],
                 cape=showCape,audio=&sound](std::stop_token stop,std::atomic_int &progress) -> std::unique_ptr<Flat> {
                    auto state=initial.isEmpty()?Saves::read(path):initial;
                    if(stop.stop_requested()) return {};
                    if(state.value("format").toInt()!=1) throw std::runtime_error("Could not read the world save.");
                    auto next=std::make_unique<Flat>(assets,*audio);
                    next->skin(skin,sleeve);
                    next->capeVisible(cape);
                    next->name=state.value("name").toString();
                    next->seed=state.value("seed").toString();
                    next->commands=state.value("commands").toBool();
                    next->hardcore=state.value("hardcore").toBool();
                    next->difficulty=next->hardcore?3:std::clamp(state.value("difficulty").toInt(2),0,3);
                    next->setMode(std::clamp(state.value("mode").toInt(state.value("creative").toBool()?1:0),0,3));
                    if(!next->playerState(state,stop)) return {};
                    if(!next->prepareStart([&]{return stop.stop_requested();},[&](int value){progress.store(value);})) return {};
                    return next;
                });
        } catch(const std::exception &e) {
            go(loadFrom);
            QMessageBox::critical(this,"世界",QString::fromUtf8(e.what()));
        }
    }
    void finishWorldLoad() {
        if(!worldJob || !worldJob->ready()) return;
        auto job=std::move(worldJob);
        auto path=std::exchange(pendingSave,{});
        auto initial=std::exchange(pendingNewWorld,{});
        try {
            auto next=job->take();
            if(cancellingWorld || !next) {
                go(loadFrom);
                if(qEnvironmentVariableIsSet("QUARTZ_LOADING_TRACE")) qInfo()<<"World loading cancelled";
                return;
            }
            if(!initial.isEmpty()) {
                QDir dir=QFileInfo(path).dir();
                QDir parent=QFileInfo(dir.absolutePath()).dir();
                // Refuse to replace a save created by another client while generating.
                if(!parent.mkpath(".") || !parent.mkdir(dir.dirName())) {go(loadFrom);saveError();return;}
                if(!Saves::write(path,initial)) {QDir().rmdir(dir.absolutePath());go(loadFrom);saveError();return;}
            }
            world=std::move(next);
            world->setParticleQuality(Particle::Quality(particleSetting));
            renderer.reset();
            failedPostSize={};
            savePath=std::move(path);
            perspective=0;debug=false;profiler=false;frameGraph=false;
            messages.clear(); lastSave=elapsed.elapsed(); hideHud=false;lastMode=world->mode==1?0:1;
            deathMenuAt=lastTick=elapsed.elapsed();
            go(world->dead()?Death:Play);
        } catch(const std::exception &e) {
            go(loadFrom);
            if(!cancellingWorld) QMessageBox::critical(this,"世界",QString::fromUtf8(e.what()));
        }
    }
    void createWorld() {
        if(worldName.trimmed().isEmpty()) return;
        auto folder=saves.folder(worldName);
        auto path=saves.root.filePath(folder+"/world.json");
        QJsonObject state{{"format",1},{"name",worldName.trimmed()},{"seed",Saves::seed(seedInput)},
                          {"generator",QString::fromUtf8(Flat::presetName(newType))},{"populationVersion",worldgen::currentPopulationVersion},
                          {"mapFeatures",newMapFeatures},
                          {"mode",newMode==2?1:0},{"hardcore",newMode==1},{"commands",newMode!=1 && newCommands}};
        openWorld(path,std::move(state));
    }
    void leave() {
        if(network) {endServer(ServerList);return;}
        if(!saveWorld(true)) return;
        world.reset();renderer.reset();savePath.clear();messages.clear();
        go(Title);
    }
    void showCreate(const QJsonObject &copy={}) {
        worldName=copy.isEmpty()?QString::fromUtf8(trKey("selectWorld.newWorld")):
            QString::fromUtf8(trKey("selectWorld.newWorld.copyOf")).replace("%s",copy.value("name").toString());
        worldName=worldName.left(32);
        seedInput=copy.value("seed").toString();
        newMode=copy.value("hardcore").toBool()?1:(copy.value("mode").toInt()==1?2:0);
        newCommands=copy.value("commands").toBool();
        newMapFeatures=copy.value("mapFeatures").toBool(true);
        newType=copy.isEmpty()?worldgen::Preset::Normal:Flat::savedPreset(copy.value("generator"));
        manualCommands=false;
        go(Create);
    }
    void screenshot() {
        auto image=grabFramebuffer();
        const bool haveFrame=world && !image.isNull();
        if(!haveFrame) {image=QImage(size(),QImage::Format_RGB32);image.fill(Qt::black);}
        const QSize display=size();
        {
            QPainter p(&image);
            p.scale(image.width()/double(display.width()),image.height()/double(display.height()));
            paintOverlay(p);
            if(field.isVisible()) {
                p.translate(field.pos());
                field.render(&p);
            }
        }
        QDir folder(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/screenshots");
        auto base=QDateTime::currentDateTime().toString("yyyy-MM-dd_HH.mm.ss");
        QString file=base+".png";
        for(int i=2;folder.exists(file);++i) file=base+"_"+QString::number(i)+".png";
        if(folder.mkpath(".") && image.save(folder.filePath(file),"PNG")) {
            notification("Saved screenshot as "+file.toUtf8());
            qInfo()<<"Screenshot:"<<folder.filePath(file);
        } else notification("Could not save screenshot");
    }
    void selectShaders(std::shared_ptr<const Post::Pack> selected,bool remember,
                       std::unique_ptr<Post::Pipeline> prepared={}) {
        shaderPack=std::move(selected);
        post=std::move(prepared);
        failedPostSize={};
        shaderError.clear();
        packEnabled=true;
        if(remember) prefs.setValue("shaderPack",shaderPack?shaderPack->path:QString{});
        if(shaderPack) qInfo()<<"OptiFine shader pack loaded:"<<shaderPack->path;
        update();
    }
    bool loadingShaders() const {return shaderLoad.job || shaderLoad.candidate;}
    void shaderLoadFailed(const QString &message) {
        shaderError=message;
        if(shaderLoad.commandLine) {
            qCritical().noquote()<<message;
            QCoreApplication::exit(1);
        } else qWarning().noquote()<<"Shader pack could not be loaded:"<<message;
        overlay.update();
    }
    void pollShaderPack() {
        if(!shaderLoad.job || !shaderLoad.job->ready() || shaderLoad.elapsed.elapsed()<144) return;
        shaderLoadTimer.stop();
        try {
            shaderLoad.candidate=shaderLoad.job->take();
            shaderLoad.job.reset();
            update();
        } catch(const std::exception &ex) {
            shaderLoad.job.reset();
            shaderLoadFailed(QString::fromUtf8(ex.what()));
        }
        overlay.update();
    }
    void applyPendingShaders(QRhiRenderTarget *output,float frameSeconds) {
        if(!shaderLoad.candidate) return;
        auto candidate=std::move(shaderLoad.candidate);
        std::unique_ptr<Post::Pipeline> prepared;
        if(world) {
            if(!renderer) renderer.emplace(rhi(),world->tileSize());
            if(candidate->world) {
                if(!renderer->prepareWorldPack(output,candidate,elapsed.elapsed()/1000.f,
                                               frameSeconds,shaderFrameCounter,world->dayTime())) {
                    shaderLoadFailed("Could not create Mellow world passes.");
                    return;
                }
            } else {
                prepared=std::make_unique<Post::Pipeline>(rhi(),candidate);
                if(!prepared->create(output)) {
                    shaderLoadFailed("Could not create shader pack GPU passes.");
                    return;
                }
                qInfo()<<"OptiFine shader pack applied:"<<rhi()->backendName()<<output->pixelSize();
            }
        }
        selectShaders(std::move(candidate),shaderLoad.remember,std::move(prepared));
        overlay.update();
    }
    void chooseShaders(bool zip) {
        if(loadingShaders()) return;
        auto path=zip?QFileDialog::getOpenFileName(this,"Choose OptiFine shader ZIP",{},"Shader packs (*.zip)")
                     :QFileDialog::getExistingDirectory(this,"Choose OptiFine shader pack folder");
        if(!path.isEmpty()) startShaderPackLoad(path,true);
    }
    void paintShaderLoad(QPainter &p,int w,int h,int y=-1) {
        if(!loadingShaders()) return;
        const int barWidth=std::min(226,w-12), x=(w-barWidth)/2;
        if(y<0) y=h-46;
        const QByteArray message=QByteArray(language.zh?"正在编译光影：":"Compiling shader pack: ")+
            QFileInfo(shaderLoad.path).fileName().toUtf8();
        p.fillRect(x-4,y-4,barWidth+8,23,QColor(15,16,20,232));
        font.draw(p,w/2,y,font.crop(message,barWidth),0xffffff,true,false);
        p.fillRect(x,y+12,barWidth,3,QColor(78,83,94));
        const int phase=int(shaderLoad.elapsed.elapsed()/48);
        const int travel=barWidth-26;
        const int offset=(phase*13)%(2*travel);
        p.fillRect(x+std::min(offset,2*travel-offset),y+12,26,3,QColor(137,201,255));
        if(phase!=shaderLoad.paintedPhase && qEnvironmentVariableIsSet("QUARTZ_SHADER_LOAD_TRACE"))
            qInfo()<<"Shader loading animation painted:"<<phase;
        shaderLoad.paintedPhase=phase;
    }
    void toggleShaders() {
        if(!shaderPack) {shaderEnabled=!shaderEnabled;return;}
        packEnabled=!packEnabled;
        failedPostSize={};
        shaderError.clear();
        update();
    }
    void cycleShader() {
        if(!world) return;
        effect=(effect+1)%4;
        shaderEnabled=effect!=0;
        const char *names[]={"Off","Invert","Desaturate","Green"};
        notification(QByteArray("Super Secret Settings: ")+names[effect]);
    }
    void fullscreen() {isFullScreen()?showNormal():showFullScreen();}
    void receiveChat(QString line) {
        line=line.trimmed();
        if(line.isEmpty()) return;
        if(chatHistory.isEmpty() || chatHistory.last()!=line) chatHistory.append(line);
        if(network) {network->chat(line);return;}
        if(!line.startsWith('/')) {notification("<"+playerName.toUtf8()+"> "+line.toUtf8());return;}
        const auto words=line.split(' ',Qt::SkipEmptyParts);
        if(words[0]=="/seed") notification("Seed: "+world->seed.toUtf8());
        else if(words[0]=="/help") notification("/help, /seed, /gamemode, /difficulty, /gamerule, /time, /weather");
        else if(!world->commands) notification("You do not have permission to use this command");
        else if(words[0]=="/gamemode" && words.size()==2 && !world->hardcore) {
            auto value=words[1].toLower();
            const QStringList modes={"survival","creative","adventure","spectator"};
            int mode=modes.indexOf(value);
            if(mode<0 && value.size()==1 && value[0]>='0' && value[0]<='3') mode=value.toInt();
            if(mode>=0) switchMode(mode);
            else notification("Usage: /gamemode <survival|creative|adventure|spectator>");
        } else if(words[0]=="/difficulty" && words.size()==2 && !world->hardcore) {
            const QStringList levels={"peaceful","easy","normal","hard"};
            int level=levels.indexOf(words[1].toLower());
            if(level<0 && words[1].size()==1 && words[1][0]>='0' && words[1][0]<='3') level=words[1].toInt();
            if(level>=0) {world->difficulty=level;notification("Difficulty set to "+levels[level].toUtf8());}
            else notification("Usage: /difficulty <peaceful|easy|normal|hard>");
        } else if(words[0]=="/time") {
            bool ok=false;
            auto tick=words.value(2).toLongLong(&ok);
            if(words.size()==3 && words[1]=="set") {
                if(words[2]=="day") {tick=1000;ok=true;}
                if(words[2]=="night") {tick=13000;ok=true;}
                if(ok && tick>=0) {
                    world->setDayTime(tick);
                    notification("Set the time to "+QByteArray::number(tick));
                    saveWorld();return;
                }
            }
            notification("Usage: /time set <day|night|ticks>");
        } else if(words[0]=="/weather") {
            const QStringList kinds={"clear","rain","thunder"};
            const int kind=kinds.indexOf(words.value(1).toLower());
            bool valid=true;
            const int seconds=words.size()==3?words[2].toInt(&valid):300+QRandomGenerator::global()->bounded(600);
            if(kind<0 || words.size()>3) notification(trKey("commands.weather.usage"));
            else if(!valid) {
                auto message=trKey("commands.generic.num.invalid");
                notification(message.replace("%s",words[2].toUtf8()));
            } else if(seconds<1 || seconds>1000000) {
                auto message=trKey(seconds<1?"commands.generic.num.tooSmall":"commands.generic.num.tooBig");
                if(auto i=message.indexOf("%s");i>=0) message.replace(i,2,QByteArray::number(seconds));
                notification(message.replace("%s",seconds<1?"1":"1000000"));
            } else {
                world->setWeather(Weather::Kind(kind),seconds);
                notification(trKey("commands.weather."+kinds[kind].toUtf8()));
                saveWorld();
            }
        } else if(words[0]=="/gamerule") {
            if(words.size()==1) {notification("doMobSpawning, doMobLoot, keepInventory, doDaylightCycle, randomTickSpeed");return;}
            const bool daylight=words[1]=="doDaylightCycle";
            const auto rule=words[1].toUtf8();
            bool *toggle=rule=="doMobSpawning"?&world->doMobSpawning:rule=="doMobLoot"?&world->doMobLoot:
                         rule=="keepInventory"?&world->keepInventory:nullptr;
            if(rule=="randomTickSpeed") {
                bool valid=false;
                const int rate=words.value(2).toInt(&valid);
                if(words.size()==2) notification(rule+" = "+QByteArray::number(world->randomTickSpeed()));
                else if(words.size()==3 && valid && rate>=0 && rate<=FrozenSurface::Ticks::maxSpeed) {
                    world->setRandomTickSpeed(rate);
                    notification(trKey("commands.gamerule.success"));
                    saveWorld();
                } else notification("Usage: /gamerule randomTickSpeed [0–4096]");
                return;
            }
            if((!daylight && !toggle) || words.size()>3)
                notification("Usage: /gamerule <doMobSpawning|doMobLoot|keepInventory|doDaylightCycle|randomTickSpeed> [value]");
            else if(words.size()==2)
                notification(rule+( (daylight?world->daytimeMoving():*toggle)?" = true":" = false"));
            else if(words[2]=="true" || words[2]=="false") {
                if(daylight) world->setDaytimeMoving(words[2]=="true");
                else *toggle=words[2]=="true";
                notification(trKey("commands.gamerule.success"));
                saveWorld();
            } else notification("Usage: /gamerule "+rule+" [true|false]");
        } else notification("Unknown command. Try /help");
    }
    void switchMode(int mode) {
        if(!world || mode==world->mode || world->hardcore) return;
        lastMode=world->mode;
        world->setMode(mode);
        notification("Set own game mode to "+trKey(modeKey(mode)));
        saveWorld();
    }

public:
    void connectFromCommandLine(QString address,QString name) {
        if(QRegularExpression("^[A-Za-z0-9_]{1,16}$").match(name).hasMatch()) playerName=std::move(name);
        serverInput=std::move(address);
        beginServer();
    }
    // GUI thread entry point; call once the client window is ready to paint.
    void restoreShaderPack(QString commandLine={}) {
        const bool explicitPack=!commandLine.isEmpty();
        startShaderPackLoad(explicitPack?commandLine:prefs.value("shaderPack").toString(),false,explicitPack);
    }
    void startShaderPackLoad(const QString &path,bool remember,bool commandLine=false) {
        if(path.isEmpty() || loadingShaders()) return;
        shaderLoad.path=path;
        shaderLoad.remember=remember;shaderLoad.commandLine=commandLine;
        shaderLoad.paintedPhase=-1;shaderError.clear();
        shaderLoad.elapsed.start();
        try {shaderLoad.job=std::make_unique<Post::PackJob>(path);}
        catch(const std::exception &ex) {shaderLoadFailed(QString::fromUtf8(ex.what()));return;}
        shaderLoadTimer.start(32);
        overlay.update();
    }
    explicit Game(QString path,bool vulkan,QString resourcePack,Resources loaded,Sound loadedAudio):
        jar(std::move(path)),pack(std::move(resourcePack)),assets(std::move(loaded)),sound(std::move(loadedAudio)) {
        setApi(vulkan?Api::Vulkan:Api::OpenGL);
        connect(&shaderLoadTimer,&QTimer::timeout,this,[this]{pollShaderPack();overlay.update();});
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this]{
            shaderLoadTimer.stop();
            shaderLoad.job.reset();
        });
        setWindowTitle("Minecraft 1.8.9 • Quartz");
        setMinimumSize(320,240);resize(854,480);
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        overlay.setAttribute(Qt::WA_TransparentForMouseEvents);
        overlay.draw=[this](QPainter &p){paintOverlay(p);};
        for(auto *f:{&field,&hostField}) {f->hide();f->font=&font;f->installEventFilter(this);}
        servers.load(prefs);
        chatOpacity=chatPreference("opacity",1);chatWidth=chatPreference("width",1);
        chatScale=chatPreference("scale",1);chatFocused=chatPreference("focused",1);
        chatUnfocused=chatPreference("unfocused",.44366196f);
        connect(&hostField,&QLineEdit::textChanged,this,[this](const QString &value) {
            if(screen==ServerForm) serverAddress=value;
            overlay.update();
        });
        connect(&field,&QLineEdit::textChanged,this,[this](const QString &value){
            if(screen==Create) worldName=value;
            if(screen==More) seedInput=value;
            if(screen==DirectConnect) serverInput=value;
            if(screen==ServerForm) serverTitle=value;
            overlay.update();
        });
        pointer.turn=[this](QPoint delta){
            if(!inGame()) return;
            if(invert) delta.setY(-delta.y());
            if(smooth) smoothDelta+=delta;
            else world->look(delta,sensitivity);
        };
        auto lines=assets.read("texts/splashes.txt").trimmed().split('\n');
        splash=lines.at(QRandomGenerator::global()->bounded(int(lines.size()))).trimmed();
        language.zh=prefs.value("language","zh_CN").toString()=="zh_CN";
        refreshDirt();
        sound.master=std::clamp(prefs.value("volume/master",1).toFloat(),0.f,1.f);
        sound.blocks=std::clamp(prefs.value("volume/blocks",1).toFloat(),0.f,1.f);
        sound.weather=std::clamp(prefs.value("volume/weather",1).toFloat(),0.f,1.f);
        sound.players=std::clamp(prefs.value("volume/players",1).toFloat(),0.f,1.f);
        for(int i=0;i<6;++i) skinLayers[i]=prefs.value("skin/layer"+QString::number(i),true).toBool();
        auto env=QProcessEnvironment::systemEnvironment();
        const QRegularExpression validName(R"(\A[A-Za-z0-9_]{1,16}\z)");
        auto offlineName=env.value("QUARTZ_OFFLINE_NAME");
        if(validName.match(offlineName).hasMatch()) playerName=offlineName;
        auto name=env.value("QUARTZ_PROFILE_NAME");
        auto id=env.value("QUARTZ_PROFILE_ID");
        if(QRegularExpression(R"(\A[a-fA-F0-9]{32}\z)").match(id).hasMatch() &&
           validName.match(name).hasMatch()) {
            playerName=name;
            profileSkin=env.value("QUARTZ_PROFILE_SKIN");
            profileCape=env.value("QUARTZ_PROFILE_CAPE");
            profileSlim=env.value("QUARTZ_PROFILE_SLIM")=="1";
        }
        applyProfileSkin();
        elapsed.start();frameClock.start();
        frameTimer.setSingleShot(true);
        frameTimer.setTimerType(Qt::PreciseTimer);
        connect(&frameTimer,&QTimer::timeout,this,[this]{
            if(!inGame() || !isVisible() || isMinimized()) return;
            // The normal HUD changes on input/ticks. The frame graph and
            // the underwater texture still follow every rendered frame.
            if(debug || world->hasWaterOverlay(perspective)) overlay.update();
            update();
        });
        connect(this,&QRhiWidget::frameSubmitted,this,[this]{scheduleFrame();});
        connect(&timer,&QTimer::timeout,this,[this]{step();});
        timer.setTimerType(Qt::PreciseTimer);
        timer.start(33);
    }
    void step() {
        if(network) {
            network->poll();
            if(!network->error().isEmpty()) {
                auto error=network->error();
                qWarning()<<"Java 1.8.9 disconnected:"<<error;
                endServer(ServerError,error);
                return;
            }
            if(screen==ConnectingServer) {
                if(world->remoteReady() && !world->dead()) {
                    respawnRequested=false;
                    qInfo()<<"Java 1.8.9 ready:"<<serverInput<<"downloaded columns:"<<network->receivedColumns();
                    go(Play);
                } else {overlay.update();update();return;}
            } else if(world->dead() && screen!=Death) {
                deathMenuAt=elapsed.elapsed()+1000;
                go(Death);
            } else if(screen==Death && respawnRequested && world->remoteReady() && !world->dead()) {
                respawnRequested=false;go(Play);
            }
        }
        if(screen==WorldLoading) {
            finishWorldLoad();
            overlay.update();update();
            return;
        }
        const auto now=elapsed.elapsed();
        if(debugCrashAt && now>=debugCrashAt) {
            saveWorld();
            QDir reports(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/crash-reports");
            reports.mkpath(".");
            QFile report(reports.filePath("crash-"+QDateTime::currentDateTime().toString("yyyy-MM-dd_HH.mm.ss")+".txt"));
            if(report.open(QIODevice::WriteOnly)) {
                report.write("Manually triggered debug crash (F3+C)\n");
                if(world) report.write(world->info()+"\n");
            }
            QApplication::exit(1);
            return;
        }
        if(world && !world->dead() && (network || (screen!=Pause && !(screen>=Options && screen<=ChatSettings)))) {
            QElapsedTimer tick;tick.start();
            if(inGame() && smooth) {
                QPoint step(qRound(smoothDelta.x()*.18),qRound(smoothDelta.y()*.18));
                smoothDelta-=step;
                world->look(step,sensitivity);
            }
            lastTick=std::max(lastTick,now-500);
            while(now-lastTick>=50) {
                world->tick(held.testFlag(Qt::LeftButton),distance,fancyGraphics);
                if(screen==InventoryPage && !world->inventoryAvailable()) go(Play);
                if(world->dead()) {
                    world->beginPlayerDeath();
                    deathMenuAt=now+1000;
                    lastTick=now;
                    go(Death);
                    saveWorld();
                    break;
                }
                if(breakDelay) --breakDelay;
                if(placeDelay) --placeDelay;
                if(world->instant && held.testFlag(Qt::LeftButton) && !breakDelay) edit(Qt::LeftButton,true);
                else if(held.testFlag(Qt::RightButton) && !placeDelay) edit(Qt::RightButton);
                lastTick+=50;
            }
            tickMs=tick.nsecsElapsed()/1e6f;
        }
        if(world && screen==Death && world->pendingPlayerDeath()) {
            lastTick=std::max(lastTick,now-500);
            while(now-lastTick>=50 && world->pendingPlayerDeath()) {
                lastTick+=50;
                if(world->tickPlayerDeath()) saveWorld();
            }
        }
        if(world && now-lastSave>=15000) saveWorld();
        if(now>=nextFps) {fps=frames;frames=0;nextFps=now+1000;}
        if(inGame()) {
            overlay.update();
            scheduleFrame();
            return;
        }
        overlay.update();
        if(field.isVisible()) field.update();
        if(hostField.isVisible()) hostField.update();
        update();
    }
    void resizeEvent(QResizeEvent *e) override {
        QRhiWidget::resizeEvent(e);
        overlay.setGeometry(rect());
        layoutField();
    }
    void closeEvent(QCloseEvent *e) override {if(saveWorld(true)) e->accept();else e->ignore();}
    void releaseResources() override {renderer.reset();post.reset();failedPostSize={};}
    void render(QRhiCommandBuffer *cb) override {
        ++frames;
        const float frameSeconds=frameClock.nsecsElapsed()/1e9f;
        frameTimes[frameIndex++%frameTimes.size()]=frameSeconds*1000.f;
        frameClock.restart();
        applyPendingShaders(renderTarget(),frameSeconds);
        if(!world || screen==ConnectingServer) {
            cb->beginPass(renderTarget(),Qt::black,{1,0});
            cb->endPass();
            return;
        }
        QElapsedTimer sample;sample.start();
        auto output=renderTarget();
        const auto size=output->pixelSize();
        if(size.isEmpty()) return;
        if(shaderPack && packEnabled && !shaderPack->world) {
            if((!post || !post->matches(shaderPack,output)) && failedPostSize!=size) {
                auto candidate=std::make_unique<Post::Pipeline>(rhi(),shaderPack);
                if(candidate->create(output)) {
                    post=std::move(candidate);
                    shaderError.clear();
                    failedPostSize={};
                    qInfo()<<"OptiFine shader pack applied:"<<rhi()->backendName()<<size;
                } else {
                    post.reset();
                    failedPostSize=size;
                    shaderError="Could not create GPU passes. Rendering without the pack.";
                    qWarning()<<shaderError<<shaderPack->path;
                }
            }
        } else post.reset();
        auto target=post?post->sceneTarget():output;
        if(!renderer) renderer.emplace(rhi(),world->tileSize());
        bool worldPackActive=false;
        if(shaderPack && shaderPack->world && packEnabled && failedPostSize!=size) {
            worldPackActive=renderer->prepareWorldPack(output,shaderPack,elapsed.elapsed()/1000.f,
                                                       frameSeconds,shaderFrameCounter,world->dayTime());
            if(!worldPackActive) {
                failedPostSize=size;
                shaderError="Could not create Mellow world passes. Rendering without the pack.";
                qWarning()<<shaderError<<shaderPack->path;
            } else if(!failedPostSize.isEmpty()) {
                failedPostSize={};
                shaderError.clear();
            }
        }
        if(!worldPackActive) {renderer->clearWorldPack();renderer->prepare(target,world->cloudTexture());}
        if(screen==Play || screen==ModePicker || screen==Chat || screen==InventoryPage)
            world->interpolate(std::clamp((elapsed.elapsed()-lastTick)/50.f,0.f,1.f));
        if(post) post->clearSceneColors(cb,Renderer::clearColor());
        world->render(*renderer,cb,target,float(size.width())/size.height(),bobbing,fov,!hideHud && !world->dead(),
                      perspective,hitboxes,distance,!shaderPack && shaderEnabled?effect:0,skinLayers,compactHeldItems,
                      fancyGraphics,cloudSetting);
        if(post) post->draw(cb,output,elapsed.elapsed()/1000.f,frameSeconds,shaderFrameCounter);
        shaderFrameCounter=(shaderFrameCounter+1)%720720;
        renderMs=sample.nsecsElapsed()/1e6f;
    }
    void button(int x,int y,int w,QByteArray label,int id,bool enabled=true,int h=20) {
        buttons.append({{x,y,w,h},std::move(label),id,enabled});
    }
    bool slider(int id) const {return (id>=ChatOpacity && id<=ChatUnfocused) || id==Sensitivity || id==Fov || id==Master || id==Blocks || id==Players || id==WeatherVolume || id==Distance || id==MaxFramerate;}
    float ratio(int id) const {
        switch(id) {
        case ChatOpacity:return chatOpacity;
        case ChatWidth:return chatWidth;
        case ChatScale:return chatScale;
        case ChatFocused:return chatFocused;
        case ChatUnfocused:return chatUnfocused;
        case Sensitivity:return sensitivity;
        case Fov:return (fov-30)/80.f;
        case Master:return sound.master;
        case Blocks:return sound.blocks;
        case Players:return sound.players;
        case WeatherVolume:return sound.weather;
        case Distance:return (distance-2)/14.f;
        case MaxFramerate:return (maxFramerate-10)/250.f;
        default:return 0;
        }
    }
    void drawButtons(QPainter &p) {
        const QPoint mouse=mapFromGlobal(QCursor::pos())/scale;
        for(const auto &[r,label,id,enabled]:buttons) {
            if((id>=WorldRow && id<PartToggle) || id>=ServerRow) continue;
            bool over=enabled && r.contains(mouse);
            int v=enabled?(over && !slider(id)?86:66):46;
            if(slider(id)) v=46;
            int left=r.width()/2,right=r.width()-left;
            p.drawImage(r.x(),r.y(),widgets,0,v,left,20);
            p.drawImage(r.x()+left,r.y(),widgets,200-right,v,right,20);
            if(slider(id)) {
                int x=r.x()+qRound(ratio(id)*(r.width()-8));
                p.drawImage(x,r.y(),widgets,0,66,4,20);
                p.drawImage(x+4,r.y(),widgets,196,66,4,20);
            }
            font.draw(p,r.center().x()+1,r.y()+6,font.crop(label,r.width()-6),
                      enabled?(over && !slider(id)?0xffffa0:0xe0e0e0):0xa0a0a0,true);
        }
    }
    void drawDebug(QPainter &p,int w,int h) {
        QByteArray info="Minecraft 1.8.9 (Quartz)\n"+QByteArray::number(fps)+" fps ("+
            QByteArray::number(distance)+" chunks)\n\n"+world->info();
        int y=2;
        auto text=[&](int x,int at,const QByteArray &s){
            p.fillRect(x-1,at-1,font.width(s)+2,10,QColor(80,80,80,144));
            font.draw(p,x,at,s,0xe0e0e0,false,false);
        };
        for(const auto &line:info.split('\n')) {
            if(!line.isEmpty()) text(2,y,line);
            y+=10;
        }
        y=2;
        const QList<QByteArray> right={
            api()==Api::Vulkan?"Backend: Vulkan":"Backend: OpenGL",
            "Display: "+QByteArray::number(width())+"x"+QByteArray::number(height()),
            "CPU: "+QByteArray::number(QThread::idealThreadCount())+" logical threads",
            "Native C++20 client"};
        for(const auto &line:right) {
            int x=w-font.width(line)-2;
            if(x>w/2 && w>380) text(x,y,line);
            y+=10;
        }
        if(frameGraph) {
            int x=0;
            for(size_t i=0;i<frameTimes.size();++i) {
                int bar=std::clamp(int(frameTimes[(frameIndex+i)%frameTimes.size()]),0,60);
                p.fillRect(x++,h-bar-31,1,bar,bar>32?Qt::red:bar>17?Qt::yellow:Qt::green);
            }
            p.fillRect(0,h-48,120,1,QColor(200,200,200));
            font.draw(p,2,h-43,"60 FPS");
        }
        if(profiler) {
            float total=std::max(tickMs+renderMs,.001f);
            const QList<QByteArray> items={"[0] root","[1] tick  "+QByteArray::number(tickMs,'f',2)+" ms",
                "[2] render  "+QByteArray::number(renderMs,'f',2)+" ms"};
            int left=w-120,top=h-85,angle=int(tickMs/total*5760);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(80,190,110));p.drawPie(left+57,top-41,54,34,0,angle);
            p.setBrush(QColor(100,150,255));p.drawPie(left+57,top-41,54,34,angle,5760-angle);
            for(int i=0;i<items.size();++i) if(!graphPage || !i || i==graphPage)
                text(left,top+i*11,items[i]);
        }
    }
    float chatPreference(const char *key,float fallback) const {
        return std::clamp(prefs.value(QString("chat/")+key,fallback).toFloat(),0.f,1.f);
    }
    float chatZoom() const {return std::max(.1f,chatScale);}
    void paintChat(QPainter &p,int w,int h,bool full) {
        int width=std::min(int(40+280*chatWidth),w-6);
        int rows=std::max(1,std::min(int(20+160*(full?chatFocused:chatUnfocused))/9,int((h-32)/(9*chatZoom()))));
        messages.layout(font,int(width/chatZoom()),rows);
        messages.paint(p,font,h,chatZoom(),chatOpacity,full,chatColors,elapsed.elapsed());
    }
    void applyCompletion() {
        if(completions.isEmpty()) return;
        field.setSelection(completionStart,completionEnd-completionStart);
        field.insert(completions[completionIndex++%completions.size()]);
        completionEnd=field.cursorPosition();
    }
    void tabComplete() {
        if(!completions.isEmpty()) {applyCompletion();return;}
        if(waitingCompletion) return;
        completionRequest=field.text();completionCursor=field.cursorPosition();
        auto prefix=completionRequest.left(completionCursor);
        completionEnd=completionCursor;
        completionStart=prefix.lastIndexOf(' ')+1;
        if(prefix.trimmed().isEmpty()) return;
        if(network) {
            waitingCompletion=true;
            network->complete(prefix,world->pointedBlock());
        } else {
            if(!prefix.startsWith('/')) return;
            QStringList choices;
            const auto before=prefix.left(completionStart);
            if(before.isEmpty()) {
                choices={"/help","/seed"};
                if(world->commands) choices.append({"/gamemode","/difficulty","/gamerule","/time","/weather"});
            } else if(world->commands && before=="/gamerule ")
                choices={"doMobSpawning","doMobLoot","keepInventory","doDaylightCycle","randomTickSpeed"};
            else if(world->commands && (before=="/gamerule doMobSpawning " || before=="/gamerule doDaylightCycle " ||
                                       before=="/gamerule doMobLoot " || before=="/gamerule keepInventory "))
                choices={"true","false"};
            else if(world->commands && before=="/weather ") choices={"clear","rain","thunder"};
            else if(world->commands && before=="/time ") choices={"set"};
            else if(world->commands && before=="/time set ") choices={"day","night"};
            for(const auto &option:choices)
                if(option.startsWith(prefix.mid(completionStart),Qt::CaseInsensitive)) completions.append(option);
            completionIndex=0;applyCompletion();
        }
    }
    int serverRows() const {return std::max(1,(logicalHeight()-96)/36);}
    void joinSelectedServer() {
        if(const auto *e=servers.row(servers.selected)) {
            serverInput=e->address;beginServer();
        }
    }
    void openServerForm(bool edit) {
        if(edit && !servers.editable()) return;
        if(!edit && servers.saved.size()>=128) return;
        serverEditing=edit?servers.selected:-1;
        serverTitle=edit?servers.saved[serverEditing].name:QString::fromUtf8(trKey("selectServer.defaultName"));
        serverAddress=edit?servers.saved[serverEditing].address:QString();
        go(ServerForm);
    }
    bool validServerForm() const {
        return !serverTitle.trimmed().isEmpty() && Multiplayer::Address::parse(serverAddress).has_value();
    }
    void saveServerForm() {
        if(!validServerForm()) return;
        ServerBrowser::Entry e{serverTitle.trimmed(),serverAddress.trimmed(),{},false,false};
        if(serverEditing<0) {
            servers.selected=servers.saved.size();servers.saved.append(std::move(e));
        } else servers.saved[serverEditing]=std::move(e);
        servers.store(prefs);servers.move(0,serverRows());go(ServerList);
    }
    void paintServerRows(QPainter &p,int w,int h) {
        listArea={0,32,w,h-96};
        p.drawTiledPixmap(listArea,QPixmap::fromImage(dirt),QPoint(0,listArea.top()+servers.scroll*36));
        const auto cursor=mapFromGlobal(QCursor::pos())/scale;
        QByteArray hint;
        p.save();p.setClipRect(listArea);
        const int rowWidth=220,left=w/2-rowWidth/2+2;
        for(int line=servers.scroll;line<=servers.size() && (line-servers.scroll)*36<listArea.height();++line) {
            const int y=36+(line-servers.scroll)*36;
            const int i=servers.entryIndex(line);
            const auto *e=servers.row(i);
            if(!e) {
                font.draw(p,w/2,y+5,trKey("lanServer.scanning"),0xffffff,true);
                const char *dots[]={"O o o","o O o","o o O","o O o"};
                font.draw(p,w/2,y+17,dots[(elapsed.elapsed()/150)%4],0x808080,true);
                continue;
            }
            if(i==servers.selected) {
                p.fillRect(left-2,y-2,rowWidth,36,QColor(128,128,128));
                p.fillRect(left-1,y-1,rowWidth-2,34,Qt::black);
            }
            const bool local=i>=servers.saved.size();
            auto image=e->status && !e->status->icon.isNull()?e->status->icon:serverIcon;
            if(!image.isNull()) p.drawImage(QRect(left,y,32,32),image);
            else p.fillRect(left,y,32,32,QColor(32,32,32));
            font.draw(p,left+35,y+1,font.crop(local?trKey("lanServer.title"):e->name.toUtf8(),150));
            if(local) {
                font.draw(p,left+35,y+12,font.crop(e->name.toUtf8(),180),0x808080);
                font.draw(p,left+35,y+22,font.crop(e->address.toUtf8(),180),0x303030);
            } else if(e->status) {
                auto &status=*e->status;
                bool versionMatch=status.protocol==47;
                auto count=versionMatch?QByteArray::number(status.online)+"/"+QByteArray::number(status.maximum):status.version.toUtf8();
                font.draw(p,left+rowWidth-17-font.width(count),y+1,count,versionMatch?0x808080:0xff5555);
                auto description=Chat::decode(status.description,language);
                for(auto &part:description) if(part.style.color==0xffffff) part.style.color=0x808080;
                auto rows=Chat::wrap(description,font,180);
                for(int k=0;k<std::min(2,int(rows.size()));++k) Chat::draw(p,font,left+35,y+12+k*9,rows[k]);
                int latency=status.latency;
                int bars=!versionMatch?5:latency<0?5:latency<150?0:latency<300?1:latency<600?2:latency<1000?3:4;
                p.drawImage(left+rowWidth-15,y,serverPingIcons,0,176+8*bars,10,8);
                if(QRect(left+rowWidth-15,y,10,8).contains(cursor))
                    hint=!versionMatch?QByteArray(status.protocol>47?"Client out of date!":"Server out of date!"):
                         latency<0?QByteArray("(no connection)"):QByteArray::number(latency)+"ms";
            } else {
                font.draw(p,left+35,y+12,QByteArray(e->fetched?(language.zh?"无法连接到服务器":"Can't connect to server."):(language.zh?"正在查询…":"Pinging...")),
                          e->fetched?0xaa0000:0x808080);
                const int phase=(elapsed.elapsed()/100+line*2)&7;
                p.drawImage(left+rowWidth-15,y,serverPingIcons,e->fetched?0:10,176+8*(e->fetched?5:std::min(phase,8-phase)),10,8);
                if(QRect(left+rowWidth-15,y,10,8).contains(cursor)) hint=e->fetched?"(no connection)":"Pinging...";
            }
            const QRect row(left-2,y-2,rowWidth,36);
            if(row.contains(cursor) && listArea.contains(cursor)) {
                p.fillRect(left,y,32,32,QColor(0,0,0,160));
                const auto at=cursor-QPoint(left,y);
                p.drawImage(left,y,serverSelectIcons,0,at.x()>16 && at.x()<32 && at.y()>=0 && at.y()<32?32:0,32,32);
                if(!local && i>0)
                    p.drawImage(left,y,serverSelectIcons,96,at.x()>=0 && at.x()<16 && at.y()>=0 && at.y()<16?32:0,32,32);
                if(!local && i+1<servers.saved.size())
                    p.drawImage(left,y,serverSelectIcons,64,at.x()>=0 && at.x()<16 && at.y()>=16 && at.y()<32?32:0,32,32);
            }
            button(row.x(),row.y(),row.width(),{},ServerRow+i,true,row.height());
        }
        p.restore();
        if(!hint.isEmpty() && listArea.contains(cursor)) {
            const int width=font.width(hint),x=std::clamp(cursor.x()+12,4,std::max(4,w-width-5)),y=cursor.y()-12;
            p.fillRect(x-3,y-3,width+6,14,QColor(16,0,16,240));
            font.draw(p,x,y,hint);
        }
    }
    void paintModePicker(QPainter &p,int w,int h) {
        const int x=w/2-62,y=h/2-32;
        p.fillRect(x,y,124,64,QColor(25,25,25,215));
        font.draw(p,w/2,y+8,trKey(modeKey(pendingMode)),0xffffff,true);
        for(int i=0;i<4;++i) {
            int bx=x+10+i*27;
            p.fillRect(bx,y+24,23,22,i==pendingMode?QColor(255,238,123):QColor(105,105,105));
            p.fillRect(bx+1,y+25,21,20,QColor(45,45,45));
            static const char *items[]={"items/iron_sword","blocks/grass_top","items/map_empty","items/ender_eye"};
            // Create these icons once per resource set, outside input or render state.
            if(modeIcons[i].isNull()) {
                try {modeIcons[i]=assets.texture(items[i]);} catch(...) {}
            }
            p.drawImage(QRect(bx+4,y+27,16,16),modeIcons[i]);
        }
        font.draw(p,w/2,y+51,"[ F4 ]",0xffff55,true);
    }
    std::array<QImage,4> modeIcons;
    void paintOverlay(QPainter &p) {
        font.unicode=language.zh || forceUnicode;
        scale=std::max(1,std::min({width()/320,height()/240,guiScale?guiScale:1000}));
        if(font.unicode && scale>1 && scale%2) --scale;
        layoutField();
        int w=logicalWidth(),h=logicalHeight(),mid=w/2,top=h/4+48;
        buttons.clear();
        listArea={};
        if(screen==Title) {
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(rect(),sky.render(elapsed.elapsed()/50.,double(width())/height()));
            p.setRenderHint(QPainter::SmoothPixmapTransform,false);
        }
        if(world && screen!=ConnectingServer) world->paintWaterOverlay(p,rect(),perspective);
        p.scale(scale,scale);
        auto label=[&](int x,int y,QByteArray key,int color=0xffffff,bool center=true){
            font.draw(p,x,y,trKey(key),color,center);
        };
        auto text=[&](int x,int y,QByteArray value,int color=0xa0a0a0){
            font.draw(p,x,y,font.crop(value,w-x-2),color,false,false);
        };
        auto right=mid+5,left=mid-155,oy=h/6;
        auto pair=[&](int row,bool column,QByteArray key,int id,bool enabled=true) {
            button(column?right:left,oy+42+24*row,150,trKey(key),id,enabled);
        };
        auto done=[&](int y=-1){button(mid-100,y<0?h-28:y,200,trKey("gui.done"),Done);};
        bool gameScreen=screen==Play || screen==Pause || screen==Death || screen==InventoryPage || screen==Chat || screen==ModePicker;
        if(!gameScreen && screen!=Title && (!world || screen==ConnectingServer))
            p.drawTiledPixmap(QRect(0,0,w,h),QPixmap::fromImage(dirt));
        if(world && !hideHud && screen!=ConnectingServer) {
            world->hud(p,font,language,w,h,inGame() && !debug,screen==Play);
            if(debug && (screen==Play || screen==Chat)) drawDebug(p,w,h);
            if(screen==Play || screen==Chat) {
                if(chatMode!=2) paintChat(p,w,h,screen==Chat);
                messages.paintAction(p,font,w,h,elapsed.elapsed(),chatColors);
                if(screen==Chat && chatMode!=2) {
                    const auto at=mapFromGlobal(QCursor::pos())/scale;
                    const auto style=messages.clicked(font,at,h,chatZoom());
                    if(!style.hover.isNull() && !style.hover.isUndefined()) {
                        Chat::Line tooltip;
                        Chat::component(tooltip,style.hover,language);
                        const auto rows=Chat::wrap(tooltip,font,std::min(230,w-24));
                        if(!rows.isEmpty()) {
                            int width=0;
                            const auto shown=std::min(int(rows.size()),std::max(1,(h-20)/10));
                            for(int i=0;i<shown;++i) {
                                int row=0;for(const auto &part:rows[i]) row+=Chat::width(font,part);
                                width=std::max(width,row);
                            }
                            const int x=std::clamp(at.x()+12,4,std::max(4,w-width-5));
                            const int y=std::clamp(at.y()-12,4,std::max(4,h-18-shown*10));
                            const QRect box(x-3,y-4,width+6,shown*10+6);
                            p.fillRect(box,QColor(16,0,16,240));
                            p.setPen(QColor(80,0,138,190));p.drawRect(box.adjusted(0,0,-1,-1));
                            for(int i=0;i<shown;++i) Chat::draw(p,font,x,y+i*10,rows[i],chatColors);
                        }
                    }
                }
            }
            if(world->keys.contains(Qt::Key_Tab) && screen==Play) {
                if(network && !network->players.empty()) {
                    QStringList names;
                    for(const auto &[_,name]:network->players) names<<name;
                    names.sort(Qt::CaseInsensitive);
                    const int rows=std::max(1,std::min(20,(h-20)/11));
                    const int cols=std::max(1,std::min(4,(w-8)/100));
                    const int shown=std::min(int(names.size()),rows*cols);
                    const int used=(shown+rows-1)/rows;
                    for(int i=0;i<shown;++i) {
                        int x=mid-50*used+(i/rows)*100,y=10+(i%rows)*11;
                        p.fillRect(x,y,98,10,QColor(0,0,0,120));
                        font.draw(p,x+3,y+1,font.crop(names[i].toUtf8(),92),0xffffff);
                    }
                } else {
                    p.fillRect(mid-38,10,76,14,QColor(0,0,0,120));
                    font.draw(p,mid,13,playerName.toUtf8(),0xffffff,true);
                }
            }
        }
        if(world && screen!=Play && screen!=Chat && screen!=ModePicker && screen!=ConnectingServer)
            p.fillRect(0,0,w,h,QColor(0,0,0,145));

        switch(screen) {
        case Title: {
            for(auto color:{Qt::white,Qt::black}) {
                QLinearGradient gradient(0,0,0,h);
                QColor tint(color); tint.setAlpha(128);
                gradient.setColorAt(color==Qt::white?0:1,tint);
                tint.setAlpha(0); gradient.setColorAt(color==Qt::white?1:0,tint);
                p.fillRect(0,0,w,h,gradient);
            }
            p.drawImage(mid-155,30,title,0,0,155,44);
            p.drawImage(mid,30,title,0,45,155,44);
            p.save();p.translate(mid+90,70);p.rotate(-20);
            double pulse=(1.8-.1*fabs(sin(elapsed.elapsed()*.0062831853)))*100/(font.width(splash)+32);
            p.scale(pulse,pulse);font.draw(p,0,-8,splash,0xffff00,true);p.restore();
            font.draw(p,2,h-10,"Minecraft 1.8.9");
            const QByteArray copyright="Copyright Mojang AB. Do not distribute!";
            font.draw(p,w-font.width(copyright)-2,h-10,copyright);
            button(mid-100,top,200,trKey("menu.singleplayer"),Single);
            button(mid-100,top+24,200,trKey("menu.multiplayer"),Multi);
            button(mid-100,top+48,200,trKey("menu.online"),Realms,false);
            button(mid-100,top+84,98,trKey("menu.options"),TitleOptions);
            button(mid+2,top+84,98,trKey("menu.quit"),Quit);
            button(mid-124,top+84,20,"★",OpenLanguage);
            break;
        }
        case WorldList: {
            label(mid,20,"selectWorld.title");
            listArea={0,32,w,h-96};
            p.fillRect(listArea,QColor(0,0,0,140));
            int count=std::max(1,listArea.height()/36);
            for(int i=listOffset;i<worlds.size() && i<listOffset+count;++i) {
                int y=34+(i-listOffset)*36;
                QRect area(mid-110,y,220,34);
                if(selectedWorld==i) {p.fillRect(area,QColor(130,130,130)); p.fillRect(area.adjusted(1,1,-1,-1),Qt::black);}
                font.draw(p,mid-105,y+3,font.crop(worlds[i].name.toUtf8(),210));
                auto info=Saves::read(worlds[i].path);
                auto mode=info.value("hardcore").toBool()?trKey("gameMode.hardcore"):trKey(modeKey(info.value("mode").toInt()));
                font.draw(p,mid-105,y+14,QFileInfo(worlds[i].path).dir().dirName().toUtf8()+
                           " ("+worlds[i].modified.toString("yyyy-MM-dd HH:mm").toUtf8()+")",0x808080);
                font.draw(p,mid-105,y+24,mode,0x808080);
                button(area.x(),area.y(),area.width(),{},WorldRow+i,true,34);
            }
            bool selected=selectedWorld>=0 && selectedWorld<worlds.size();
            button(left,h-52,150,trKey("selectWorld.select"),OpenWorld,selected);
            button(right,h-52,150,trKey("selectWorld.create"),NewWorld);
            button(left,h-28,72,trKey("selectWorld.rename"),Rename,selected);
            button(left+78,h-28,72,trKey("selectWorld.delete"),Delete,selected);
            button(right,h-28,72,trKey("selectWorld.recreate"),Copy,selected);
            button(right+78,h-28,72,trKey("gui.cancel"),Done);
            break;
        }
        case ServerList:
            paintServerRows(p,w,h);
            label(mid,20,"multiplayer.title");
            button(mid-154,h-52,100,trKey("selectServer.select"),JoinServer,servers.row(servers.selected));
            button(mid-50,h-52,100,trKey("selectServer.direct"),OpenDirect);
            button(mid+54,h-52,100,trKey("selectServer.add"),AddServer,servers.saved.size()<128);
            button(mid-154,h-28,70,trKey("selectServer.edit"),EditServer,servers.editable());
            button(mid-74,h-28,70,trKey("selectServer.delete"),DeleteServer,servers.editable());
            button(mid+4,h-28,70,trKey("selectServer.refresh"),RefreshServers);
            button(mid+80,h-28,75,trKey("gui.cancel"),Done);
            break;
        case ServerForm:
            label(mid,17,"addServer.title");
            text(mid-100,53,trKey("addServer.enterName"));
            text(mid-100,94,trKey("addServer.enterIp"));
            button(mid-100,h/4+114,200,trKey("addServer.add"),SaveServer,validServerForm());
            button(mid-100,h/4+138,200,trKey("gui.cancel"),Done);
            break;
        case ServerDelete:
            label(mid,70,"selectServer.deleteQuestion");
            if(auto *entry=servers.row(servers.selected))
                font.draw(p,mid,90,font.crop("'"+entry->name.toUtf8()+"' "+trKey("selectServer.deleteWarning"),w-20),0xffffff,true);
            button(mid-155,h/6+96,150,trKey("selectServer.deleteButton"),ConfirmServerDelete);
            button(mid+5,h/6+96,150,trKey("gui.cancel"),Done);
            break;
        case DirectConnect:
            label(mid,20,"selectServer.direct");
            text(mid-100,100,trKey("addServer.enterIp"));
            button(mid-100,h/4+108,200,trKey("selectServer.select"),ConnectServer,Multiplayer::Address::parse(serverInput).has_value());
            button(mid-100,h/4+132,200,trKey("gui.cancel"),Done);
            break;
        case ConnectingServer: {
            label(mid,h/2-32,network && network->loggedIn()?"multiplayer.downloadingTerrain":"connect.connecting");
            font.draw(p,mid,h/2-12,font.crop(serverInput.toUtf8(),w-8),0xaaaaaa,true);
            const int phase=(worldLoadClock.elapsed()/52)%21;
            p.fillRect(mid-50,h/2+3,100,2,QColor(128,128,128));
            p.fillRect(mid-50+(phase<11?phase:20-phase)*9,h/2+3,10,2,Qt::white);
            button(mid-100,h/2+34,200,trKey("gui.cancel"),Done);
            break;
        }
        case ServerError: {
            label(mid,h/2-46,"connect.failed");
            auto message=networkError.simplified().toUtf8();
            int y=h/2-26;
            while(!message.isEmpty() && y<h/2+18) {
                auto part=font.crop(message,w-24);
                if(part.isEmpty()) break;
                font.draw(p,mid,y,part,0xffffff,true);
                message=message.mid(part.size()).trimmed();y+=11;
            }
            button(mid-100,h/2+28,200,trKey("gui.back"),Done);
            break;
        }
        case Create: case More: {
            label(mid,20,"selectWorld.create");
            button(left,h-28,150,trKey("selectWorld.create"),MakeWorld,!worldName.trimmed().isEmpty());
            button(right,h-28,150,trKey("gui.cancel"),CancelCreate);
            if(screen==Create) {
                text(mid-100,47,trKey("selectWorld.enterName"));
                text(mid-100,85,trKey("selectWorld.resultFolder")+" "+saves.folder(worldName).toUtf8());
                const char *modes[]={"survival","hardcore","creative"};
                QByteArray key="selectWorld.gameMode."+QByteArray(modes[newMode]);
                button(mid-75,115,150,trKey("selectWorld.gameMode")+": "+trKey(key),ChangeMode);
                text(mid-100,137,trKey(key+".line1"));
                text(mid-100,149,trKey(key+".line2"));
                button(mid-75,187,150,trKey("selectWorld.moreWorldOptions"),MoreOptions);
            } else {
                text(mid-100,47,trKey("selectWorld.enterSeed"));
                text(mid-100,85,trKey("selectWorld.seedInfo"));
                const bool canGenerateStructures=newType!=worldgen::Preset::Flat;
                button(left,100,150,trKey("selectWorld.mapFeatures")+" "+
                    trKey(canGenerateStructures && newMapFeatures?"options.on":"options.off"),MapFeatures,canGenerateStructures);
                button(right,100,150,trKey("selectWorld.mapType")+" "+trKey("generator."+Flat::presetName(newType)),ChangeType);
                if(newType==worldgen::Preset::Amplified) text(right,123,trKey("generator.amplified.info"));
                button(left,151,150,trKey("selectWorld.allowCommands")+" "+trKey(newCommands && newMode!=1?"options.on":"options.off"),Commands,newMode!=1);
                button(right,151,150,trKey("selectWorld.bonusItems")+" "+trKey("options.off"),0,false);
                text(left+5,172,trKey("selectWorld.allowCommands.info"));
                button(mid-75,187,150,trKey("gui.done"),BackCreate);
            }
            break;
        }
        case Pause:
            label(mid,h/4-16,"menu.game");
            button(mid-100,h/4+8,200,trKey("menu.returnToGame"),Resume);
            button(mid-100,h/4+32,98,trKey("gui.achievements"),0,false);
            button(mid+2,h/4+32,98,trKey("gui.stats"),0,false);
            button(mid-100,h/4+56,98,trKey("menu.options"),TitleOptions);
            button(mid+2,h/4+56,98,trKey("menu.shareToLan"),0,false);
            button(mid-100,h/4+80,200,trKey("menu.returnToMenu"),Leave);
            break;
        case Death: {
            p.fillRect(0,0,w,h,QColor(90,20,18,115));
            p.save();p.scale(2,2);label(mid/2,30,world->hardcore?"deathScreen.title.hardcore":"deathScreen.title");p.restore();
            const bool enabled=elapsed.elapsed()>=deathMenuAt && !world->pendingPlayerDeath();
            button(mid-100,h/4+72,200,trKey("deathScreen.respawn"),Respawn,enabled && !world->hardcore);
            button(mid-100,h/4+96,200,trKey("deathScreen.titleScreen"),Leave,enabled);
            break;
        }
        case InventoryPage: {
            p.save();
            auto origin=inventoryOrigin();p.translate(origin);
            auto pos=mapFromGlobal(QCursor::pos())/scale-origin;
            world->paintInventory(p,font,language,pos,skinLayers,advanced,{w,h},origin);
            p.restore();
            break;
        }
        case ModePicker:paintModePicker(p,w,h);break;
        case Options: {
            label(mid,15,"options.title");
            auto f=fov==70?trKey("options.fov.min"):fov==110?trKey("options.fov.max"):QByteArray::number(fov);
            button(left,oy-12,150,trKey("options.fov")+": "+f,Fov);
            if(world) {
                const char *levels[]={"peaceful","easy","normal","hard"};
                auto value=trKey(world->hardcore?QByteArray("options.difficulty.hardcore"):QByteArray("options.difficulty.")+levels[world->difficulty]);
                button(right,oy-12,150,trKey("options.difficulty")+": "+value,Difficulty,!world->hardcore && !network);
            } else button(right,oy-12,150,toggle("options.realmsNotifications",prefs.value("realmsNotices",true).toBool()),RealmNotices);
            pair(0,false,"options.skinCustomisation",OpenSkin);
            pair(0,true,"Super Secret Settings...",OpenSecret,bool(world));
            pair(1,false,"options.sounds",OpenSound);
            pair(1,true,"options.stream",OpenStream,false);
            pair(2,false,"options.video",OpenVideo);
            pair(2,true,"options.controls",OpenControls);
            pair(3,false,"options.language",OpenLanguage);
            pair(3,true,"options.chat.title",OpenChatSettings);
            pair(4,false,"options.resourcepack",OpenPack);
            pair(4,true,"options.snooper.view",OpenSnooper,false);
            done(oy+168);
            break;
        }
        case Video: {
            label(mid,15,"options.videoTitle");
            const char *sizes[]={"options.guiScale.auto","options.guiScale.small","options.guiScale.normal","options.guiScale.large"};
            button(left,oy-12,150,trKey("options.renderDistance")+": "+QByteArray::number(distance),Distance);
            button(right,oy-12,150,trKey("options.guiScale")+": "+trKey(sizes[guiScale]),GuiScale);
            button(left,oy+12,150,toggle("options.viewBobbing",bobbing),Bobbing);
            button(right,oy+12,150,toggle("options.fullscreen",isFullScreen()),FullScreen);
            auto handLabel=QByteArray(language.zh?"紧凑手持":"Compact Held Items");
            button(left,oy+36,150,handLabel+": "+trKey(compactHeldItems?"options.on":"options.off"),CompactHeldItems);
            button(right,oy+36,150,language.zh?"光影包…":"Shader Packs…",OpenShaders);
            const char *particleLevels[]={"options.particles.all","options.particles.decreased","options.particles.minimal"};
            button(left,oy+60,150,trKey("options.particles")+": "+trKey(particleLevels[particleSetting]),ParticleSetting);
            button(right,oy+60,150,trKey("soundCategory.weather")+": "+
                   trKey(fancyGraphics?"options.graphics.fancy":"options.graphics.fast"),GraphicsQuality);
            auto fpsLimit=maxFramerate==260?(language.zh?QByteArray("无限制"):trKey("options.framerateLimit.max")):
                QByteArray::number(maxFramerate)+" FPS";
            button(left,oy+84,150,(language.zh?QByteArray("最大帧率"):trKey("options.framerateLimit"))+": "+fpsLimit,MaxFramerate);
            const auto vsync=prefs.value("vsync",true).toBool();
            button(right,oy+84,150,(language.zh?QByteArray("垂直同步"):QByteArray("VSync"))+": "+
                   trKey(vsync?"options.on":"options.off")+(language.zh?"（重启生效）":" (Restart)"),VSync);
            const char *cloudLevels[]={"options.off","options.graphics.fast","options.graphics.fancy"};
            button(left,oy+108,150,trKey("options.renderClouds")+": "+trKey(cloudLevels[cloudSetting]),
                   CloudSetting);
            done();
            break;
        }
        case ShaderPage: {
            label(mid,15,language.zh?"光影包":"Shader Packs");
            auto name=shaderPack?QFileInfo(shaderPack->path).fileName().toUtf8():QByteArray(language.zh?"未选择":"No pack selected");
            text(left,oy-6,name,0xffffff);
            button(left,oy+12,150,language.zh?"选择文件夹":"Choose Folder…",ShaderFolder,!loadingShaders());
            button(right,oy+12,150,language.zh?"选择 ZIP":"Choose ZIP…",ShaderZip,!loadingShaders());
            button(left,oy+36,150,(language.zh?QByteArray("光影"):QByteArray("Shaders"))+": "+
                trKey(packEnabled && shaderPack?"options.on":"options.off"),ShaderToggle,bool(shaderPack));
            button(right,oy+36,150,language.zh?"移除光影包":"Clear Pack",ShaderClear,bool(shaderPack) && !loadingShaders());
            if(loadingShaders()) paintShaderLoad(p,w,h,oy+66);
            else if(!shaderError.isEmpty()) text(left,oy+62,shaderError.toUtf8(),0xff7766);
            done();
            break;
        }
        case SoundPage: {
            label(mid,15,"options.sounds.title");
            auto volume=[&](QByteArray key,int id) {
                return trKey(key)+": "+(ratio(id)==0?trKey("options.off"):QByteArray::number(qRound(ratio(id)*100))+"%");
            };
            button(left,40,310,volume("soundCategory.master",Master),Master);
            button(left,70,150,volume("soundCategory.block",Blocks),Blocks);
            button(right,70,150,volume("soundCategory.player",Players),Players);
            button(left,94,150,volume("soundCategory.weather",WeatherVolume),WeatherVolume);
            done();
            break;
        }
        case SkinLayers: {
            label(mid,20,"options.skinCustomisation.title");
            const char *parts[]={"cape","jacket","left_sleeve","right_sleeve","left_pants_leg","right_pants_leg","hat"};
            const int layer[]={-1,Skin::Body,Skin::LeftArm,Skin::RightArm,Skin::LeftLeg,Skin::RightLeg,Skin::Head};
            for(int i=0;i<7;++i)
                button(i%2?right:left,oy+24*(i/2),150,
                       toggle("options.modelPart."+QByteArray(parts[i]),i?skinLayers[layer[i]]:showCape),
                       PartToggle+layer[i]+1);
            done(oy+96);
            break;
        }
        case ControlPage: {
            label(mid,8,"options.controls");
            button(left,25,150,toggle("options.invertMouse",invert),Invert);
            button(right,25,150,trKey("options.sensitivity")+": "+QByteArray::number(qRound(sensitivity*200))+"%",Sensitivity);
            listArea={0,51,w,h-96};
            p.fillRect(listArea,QColor(0,0,0,135));
            int rows=listArea.height()/24;
            for(int i=controlOffset;i<int(controls.bound.size()) && i<controlOffset+rows;++i) {
                int y=53+(i-controlOffset)*24;
                text(left+4,y+6,trKey(Controls::keys[i].name),0xffffff);
                auto binding=Controls::label(controls.bound[i]);
                if(rebinding==i) binding="> "+binding+" <";
                button(mid+15,y,68,binding,Bind+i);
                button(mid+87,y,68,trKey("controls.reset"),ResetBind+i,controls.bound[i]!=Controls::keys[i].original);
            }
            button(left,h-28,150,trKey("controls.resetAll"),ResetKeys);
            button(right,h-28,150,trKey("gui.done"),Done);
            break;
        }
        case LanguagePage:
            label(mid,15,"options.language");
            button(mid-100,50,200,"English (US)",English);
            button(mid-100,74,200,"简体中文 (中国)",Chinese);
            button(mid-100,h-52,200,toggle("options.forceUnicodeFont",forceUnicode),Unicode);
            done();
            break;
        case PackPage:
            label(mid,15,"resourcePack.title");
            text(left+5,40,language.zh?"当前资源包":"Selected resource pack");
            button(left,56,310,pack.isEmpty()?trKey("resourcePack.default.name"):QFileInfo(pack).fileName().toUtf8(),0,false);
            button(left,h-52,150,language.zh?"选择 ZIP 或文件夹…":"Choose ZIP or folder…",ImportPack);
            button(right,h-52,150,language.zh?"恢复默认":"Restore default",ClearPack,!pack.isEmpty());
            done();
            break;
        case ChatSettings: {
            label(mid,20,"options.chat.title");
            const char *modes[]={"options.chat.visibility.full","options.chat.visibility.system","options.chat.visibility.hidden"};
            auto sliderLabel=[&](QByteArray key,int id,int minimum=0,int maximum=100) {
                return trKey(key)+": "+QByteArray::number(minimum+int(ratio(id)*(maximum-minimum)))+(maximum==100?"%":"px");
            };
            const int y=h/6,right=mid+5;
            button(left,y,150,trKey("options.chat.visibility")+": "+trKey(modes[chatMode]),ChatVisible);
            button(right,y,150,toggle("options.chat.color",chatColors),ChatColors);
            button(left,y+24,150,toggle("options.chat.links",chatLinks),ChatLinks);
            button(right,y+24,150,sliderLabel("options.chat.opacity",ChatOpacity),ChatOpacity);
            button(left,y+48,150,toggle("options.chat.links.prompt",chatPrompt),ChatPrompt);
            button(right,y+48,150,sliderLabel("options.chat.scale",ChatScale),ChatScale);
            button(left,y+72,150,sliderLabel("options.chat.height.focused",ChatFocused,20,180),ChatFocused);
            button(right,y+72,150,sliderLabel("options.chat.height.unfocused",ChatUnfocused,20,180),ChatUnfocused);
            button(left,y+96,150,sliderLabel("options.chat.width",ChatWidth,40,320),ChatWidth);
            done(y+120);
            break;
        }
        case WorldLoading: {
            const int progress=worldJob?worldJob->progress.load():-1;
            label(mid,h/2-20,"menu.loadingLevel");
            auto status=cancellingWorld?QByteArray(language.zh?"正在取消…":"Cancelling…"):
                trKey(progress>=0?"menu.generatingTerrain":"menu.loadingLevel");
            if(!cancellingWorld && progress>=0) status+=" "+QByteArray::number(progress)+"%";
            font.draw(p,mid,h/2+4,status,0xffffff,true);
            const int x=mid-50,y=h/2+16;
            p.fillRect(x,y,100,2,QColor(128,128,128));
            if(progress>=0 && !cancellingWorld) p.fillRect(x,y,progress,2,QColor(128,255,128));
            const int phase=int(worldLoadClock.elapsed()/52)%21;
            const int pos=(phase<11?phase:20-phase)*9;
            p.fillRect(x+pos,y,10,2,QColor(225,255,225));
            if(phase!=lastWorldLoadPaint && qEnvironmentVariableIsSet("QUARTZ_LOADING_TRACE"))
                qInfo()<<"World loading animation painted:"<<phase<<"progress:"<<progress;
            lastWorldLoadPaint=phase;
            break;
        }
        case Chat:case Play:break;
        }
        drawButtons(p);
        if(screen!=ShaderPage) paintShaderLoad(p,w,h,screen==Title?top-24:-1);
    }
    void slide(int x) {
        for(const auto &b:std::as_const(buttons)) if(b.id==dragging) {
            float value=std::clamp((x/float(scale)-b.rect.x()-4)/(b.rect.width()-8),0.f,1.f);
            switch(dragging) {
            case ChatOpacity:chatOpacity=value;prefs.setValue("chat/opacity",value);break;
            case ChatWidth:chatWidth=value;prefs.setValue("chat/width",value);break;
            case ChatScale:chatScale=value;prefs.setValue("chat/scale",value);break;
            case ChatFocused:chatFocused=value;prefs.setValue("chat/focused",value);break;
            case ChatUnfocused:chatUnfocused=value;prefs.setValue("chat/unfocused",value);break;
            case Sensitivity:sensitivity=value;prefs.setValue("sensitivity",value);break;
            case Fov:fov=qRound(30+80*value);prefs.setValue("fov",fov);break;
            case Distance:distance=qRound(2+14*value);prefs.setValue("distance",distance);break;
            case MaxFramerate:maxFramerate=10+10*qRound(25*value);prefs.setValue("maxFramerate",maxFramerate);break;
            case Master:sound.master=value;prefs.setValue("volume/master",value);break;
            case Blocks:sound.blocks=value;prefs.setValue("volume/blocks",value);break;
            case Players:sound.players=value;prefs.setValue("volume/players",value);break;
            case WeatherVolume:sound.weather=value;prefs.setValue("volume/weather",value);break;
            default:break;
            }
            overlay.update();
            return;
        }
    }
    void back() {
        switch(screen) {
        case WorldList:go(Title);break;
        case ServerList:go(Title);break;
        case DirectConnect:case ServerForm:case ServerDelete:case ServerError:go(ServerList);break;
        case ConnectingServer:endServer(ServerList);break;
        case Create:listWorlds();break;
        case More:go(Create);break;
        case Options:go(optionsFrom);break;
        case LanguagePage:go(languageFromTitle?Title:Options);break;
        case ShaderPage:go(Video);break;
        case Video:case SoundPage:case SkinLayers:case ControlPage:case PackPage:case ChatSettings:go(Options);break;
        case Pause:case InventoryPage:case ModePicker:case Chat:go(Play);break;
        case Play:go(Pause);break;
        case WorldLoading:
            if(worldJob) {cancellingWorld=true;worldJob->stop();}
            break;
        default:break;
        }
    }
    bool languageFromTitle=false;
    void worldAction(int id) {
        if(selectedWorld<0 || selectedWorld>=worlds.size()) return;
        auto entry=worlds[selectedWorld];
        if(id==OpenWorld) {openWorld(entry.path);return;}
        auto data=Saves::read(entry.path);
        if(data.isEmpty()) {listWorlds();return;}
        switch(id) {
        case Copy:showCreate(data);break;
        case Rename: {
            bool ok=false;
            auto name=QInputDialog::getText(this,"重命名世界","世界名称",QLineEdit::Normal,entry.name,&ok).trimmed().left(32);
            if(ok && !name.isEmpty()) {
                data.insert("name",name);
                if(Saves::write(entry.path,data)) listWorlds(); else saveError();
            }
            break;
        }
        case Delete:
            if(QMessageBox::question(this,"删除世界",QString("要永久删除「%1」吗？").arg(entry.name),
                                      QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes) {
                if(QFile::remove(entry.path)) {
                    saves.root.rmdir(QFileInfo(entry.path).dir().dirName());listWorlds();
                } else saveError();
            }
            break;
        default:break;
        }
    }
    void action(int id,int x) {
        if(slider(id)) {dragging=id;slide(x);return;}
        if(id>=ResetBind && id<ResetBind+int(controls.bound.size())) {
            int row=id-ResetBind;
            controls.set(row,Controls::keys[row].original,prefs);
            return;
        }
        if(id>=Bind && id<Bind+int(controls.bound.size())) {rebinding=id-Bind;return;}
        if(id>=PartToggle && id<PartToggle+7) {
            const int layer=id-PartToggle-1;
            if(layer<0) {
                showCape=!showCape;
                prefs.setValue("skin/cape",showCape);
                if(world) world->capeVisible(showCape);
            } else {
                skinLayers[layer]=!skinLayers[layer];
                prefs.setValue("skin/layer"+QString::number(layer),skinLayers[layer]);
                if(world && layer==Skin::RightArm) {
                    world->skin(skin,skinLayers[Skin::RightArm]);
                    renderer.reset();
                }
            }
            return;
        }
        if(id>=WorldRow && id<PartToggle) {selectedWorld=id-WorldRow;return;}
        if(id>=ServerRow) {
            const int entry=id-ServerRow;
            const auto at=mapFromGlobal(QCursor::pos())/scale-QPoint(logicalWidth()/2-108,
                36+(servers.displayIndex(entry)-servers.scroll)*36);
            servers.selected=entry;
            if(QRect(16,0,16,32).contains(at)) joinSelectedServer();
            else if(servers.editable() && QRect(0,0,16,32).contains(at)) {
                const int next=entry+(at.y()<16?-1:1);
                if(next>=0 && next<servers.saved.size()) {
                    servers.saved.swapItemsAt(entry,next);servers.selected=next;servers.store(prefs);
                    // Probe callbacks capture an entry's index.
                    servers.start();servers.move(0,serverRows());
                }
            }
            return;
        }
        switch(id) {
        case Single:listWorlds();break;
        case Multi:go(ServerList);break;
        case ConnectServer:beginServer();break;
        case JoinServer:joinSelectedServer();break;
        case OpenDirect:go(DirectConnect);break;
        case AddServer:openServerForm(false);break;
        case EditServer:openServerForm(true);break;
        case SaveServer:saveServerForm();break;
        case DeleteServer:if(servers.editable()) go(ServerDelete);break;
        case ConfirmServerDelete:
            if(servers.editable()) {servers.saved.removeAt(servers.selected);servers.selected=-1;servers.store(prefs);}
            go(ServerList);break;
        case RefreshServers:servers.start();break;
        case Quit:close();break;
        case TitleOptions:optionsFrom=screen;go(Options);break;
        case Resume:go(Play);break;
        case Leave:leave();break;
        case Respawn:
            if(network) {
                if(!respawnRequested) {respawnRequested=true;world->respawn();}
            } else {world->respawn();go(Play);}
            break;
        case Done:back();break;
        case NewWorld:showCreate();break;
        case OpenWorld:case Copy:case Delete:case Rename:worldAction(id);break;
        case MakeWorld:createWorld();break;
        case CancelCreate:listWorlds();break;
        case ChangeMode:
            newMode=(newMode+1)%3;
            if(!manualCommands) newCommands=newMode==2;
            break;
        case MoreOptions:go(More);break;
        case BackCreate:go(Create);break;
        case Commands:newCommands=!newCommands;manualCommands=true;break;
        case ChangeType:newType=static_cast<worldgen::Preset>((int(newType)+1)%4);break;
        case MapFeatures:newMapFeatures=!newMapFeatures;break;
        case Bobbing:bobbing=!bobbing;prefs.setValue("bobbing",bobbing);break;
        case VSync:prefs.setValue("vsync",!prefs.value("vsync",true).toBool());break;
        case GraphicsQuality:fancyGraphics=!fancyGraphics;prefs.setValue("fancyGraphics",fancyGraphics);break;
        case CloudSetting:cloudSetting=(cloudSetting+1)%3;prefs.setValue("clouds",cloudSetting);break;
        case ParticleSetting:
            particleSetting=(particleSetting+1)%3;
            prefs.setValue("particles",particleSetting);
            if(world) world->setParticleQuality(Particle::Quality(particleSetting));
            break;
        case CompactHeldItems:compactHeldItems=!compactHeldItems;prefs.setValue("compactHeldItems",compactHeldItems);break;
        case GuiScale:guiScale=(guiScale+1)%4;prefs.setValue("guiScale",guiScale);break;
        case Invert:invert=!invert;prefs.setValue("invert",invert);break;
        case FullScreen:fullscreen();break;
        case OpenSkin:go(SkinLayers);break;
        case OpenSecret:cycleShader();break;
        case OpenSound:go(SoundPage);break;
        case OpenVideo:go(Video);break;
        case OpenShaders:go(ShaderPage);break;
        case ShaderFolder:case ShaderZip:chooseShaders(id==ShaderZip);break;
        case ShaderToggle:toggleShaders();break;
        case ShaderClear:selectShaders({},true);break;
        case OpenControls:controlOffset=0;go(ControlPage);break;
        case OpenLanguage:languageFromTitle=screen==Title;go(LanguagePage);break;
        case OpenChatSettings:go(ChatSettings);break;
        case OpenPack:go(PackPage);break;
        case RealmNotices:prefs.setValue("realmsNotices",!prefs.value("realmsNotices",true).toBool());break;
        case Difficulty:world->difficulty=(world->difficulty+1)%4;saveWorld();break;
        case ImportPack: {
            QMessageBox choose(QMessageBox::Question,"资源包","选择资源包来源",QMessageBox::Cancel,this);
            auto zip=choose.addButton("ZIP",QMessageBox::ActionRole);
            auto dir=choose.addButton("文件夹",QMessageBox::ActionRole);
            choose.exec();
            QString path;
            if(choose.clickedButton()==zip) path=QFileDialog::getOpenFileName(this,"选择资源包",{},"ZIP (*.zip)");
            if(choose.clickedButton()==dir) path=QFileDialog::getExistingDirectory(this,"选择资源包文件夹");
            if(!path.isEmpty()) {loadPack(path);modeIcons={};}
            break;
        }
        case ClearPack:loadPack({});modeIcons={};break;
        case English:case Chinese:language.zh=id==Chinese;prefs.setValue("language",language.zh?"zh_CN":"en_US");break;
        case Unicode:forceUnicode=!forceUnicode;prefs.setValue("unicode",forceUnicode);break;
        case ChatVisible:chatMode=(chatMode+1)%3;prefs.setValue("chatMode",chatMode);sendClientSettings();break;
        case ChatColors:chatColors=!chatColors;prefs.setValue("chatColors",chatColors);sendClientSettings();break;
        case ChatLinks:chatLinks=!chatLinks;prefs.setValue("chat/links",chatLinks);break;
        case ChatPrompt:chatPrompt=!chatPrompt;prefs.setValue("chat/prompt",chatPrompt);break;
        case ResetKeys:
            for(int i=0;i<int(controls.bound.size());++i) controls.set(i,Controls::keys[i].original,prefs);
            break;
        default:break;
        }
    }
    void edit(Qt::MouseButton key,bool repeat=false) {
        if(world->edit(key,repeat)) {go(InventoryPage);return;}
        if(key==Qt::LeftButton) breakDelay=5;
        if(key==Qt::RightButton) placeDelay=4;
    }
    void gameplayPress(int key,Qt::KeyboardModifiers mods) {
        if(key<0) {
            auto button=Qt::MouseButton(-key);
            held.setFlag(button);edit(button);
        } else if(key==Qt::Key_E && world->mode!=3) {world->openInventory();go(InventoryPage);}
        else if(key==Qt::Key_T || key==Qt::Key_Slash) {
            if(chatMode==2) return;
            historyIndex=chatHistory.size();chatDraft.clear();
            go(Chat);
            if(key==Qt::Key_Slash) field.setText("/");
        } else if(key==Qt::Key_Q) world->drop(mods.testFlag(Qt::ControlModifier));
        else if(key==Qt::Key_F5) perspective=(perspective+1)%3;
        else if(key==Qt::Key_F8) {smooth=!smooth;smoothDelta={};notification(smooth?"Cinematic camera: On":"Cinematic camera: Off");}
        else {
            if(key==Qt::Key_Space) world->jumpPressed();
            if(key>=Qt::Key_1 && key<=Qt::Key_9) world->select(key-Qt::Key_1);
            if(key) world->keys.insert(key);
        }
    }
    void gameplayRelease(int key) {
        if(key<0) {
            auto button=Qt::MouseButton(-key);
            held.setFlag(button,false);
            if(button==Qt::RightButton) world->releaseUse();
            if(button==Qt::LeftButton) world->cancelDig();
        } else if(key) world->keys.remove(key);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(rebinding>=0) {
            controls.set(rebinding,-int(e->button()),prefs);
            rebinding=-1;overlay.update();return;
        }
        if(inGame()) {
            gameplayPress(controls.action(-int(e->button())),e->modifiers());
            return;
        }
        if(screen==InventoryPage) {
            world->inventoryPress(e->pos()/scale-inventoryOrigin(),e->button(),e->modifiers().testFlag(Qt::ShiftModifier));
            overlay.update();return;
        }
        if(screen==ModePicker && e->button()==Qt::LeftButton) {
            const QPoint p=e->pos()/scale;
            int x=p.x()-(logicalWidth()/2-52),y=p.y()-(logicalHeight()/2-8);
            if(x>=0 && x<108 && y>=0 && y<22) pendingMode=x/27;
            overlay.update();return;
        }
        if(e->button()!=Qt::LeftButton) return;
        if(screen==Chat && chatMode!=2) {
            // The window receives focus on a history click; chat must still
            // send on Enter and accept text and IME input immediately after it.
            field.setFocus(Qt::MouseFocusReason);
            const auto style=messages.clicked(font,e->pos()/scale,logicalHeight(),chatZoom());
            if(e->modifiers().testFlag(Qt::ShiftModifier)) {
                if(!style.insertion.isEmpty()) field.insert(style.insertion);
            } else if(style.action=="suggest_command") {completions.clear();waitingCompletion=false;field.setText(style.value);}
            else if(style.action=="run_command") {go(Play);receiveChat(style.value.left(100));}
            else if(style.action=="open_url" && chatLinks) {
                const QUrl url(style.value);
                if((url.scheme()=="https" || url.scheme()=="http") && url.isValid() && !url.host().isEmpty()) {
                    if(!chatPrompt || QMessageBox::question(this,QString::fromUtf8(trKey("chat.link.confirm")),
                         url.toString(),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
                        QDesktopServices::openUrl(url);
                }
            }
            return;
        }
        for(const auto &b:std::as_const(buttons)) if(b.rect.contains(e->pos()/scale) && b.enabled &&
            (b.id<ServerRow || listArea.contains(e->pos()/scale))) {
            int id=b.id;
            sound.play("gui.button.press",.25f);
            action(id,e->pos().x());
            overlay.update();update();return;
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if(screen==InventoryPage) {
            world->inventoryDouble(e->pos()/scale-inventoryOrigin(),e->button(),e->modifiers().testFlag(Qt::ShiftModifier));
            overlay.update();return;
        }
        if(screen==ServerList && e->button()==Qt::LeftButton && listArea.contains(e->pos()/scale)) {
            for(const auto &b:std::as_const(buttons)) if(b.id>=ServerRow && b.rect.contains(e->pos()/scale)) {
                servers.selected=b.id-ServerRow;joinSelectedServer();return;
            }
        }
        if(screen==WorldList && e->button()==Qt::LeftButton) {
            for(const auto &b:std::as_const(buttons)) if(b.id>=WorldRow && b.id<PartToggle && b.rect.contains(e->pos()/scale)) {
                selectedWorld=b.id-WorldRow;worldAction(OpenWorld);return;
            }
        }
        mousePressEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if(screen==InventoryPage) {world->inventoryRelease(e->button());overlay.update();return;}
        if(world) gameplayRelease(controls.action(-int(e->button())));
        dragging=0;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(screen==InventoryPage) {world->inventoryMove(e->pos()/scale-inventoryOrigin(),e->buttons());overlay.update();return;}
        if(dragging) {slide(e->pos().x());return;}
        if(inGame() || screen==ModePicker) pointer.move(this,e->position());
        else if(screen==Chat || screen==ServerList) overlay.update();
    }
    void wheelEvent(QWheelEvent *e) override {
        if(screen==Chat) {
            if(e->angleDelta().y()) {
                messages.move((e->angleDelta().y()>0?1:-1)*(e->modifiers().testFlag(Qt::ShiftModifier)?1:7));
                overlay.update();
            }
            e->accept();return;
        }
        if(screen==InventoryPage && world) {
            world->inventoryWheel(e->pixelDelta().y(),e->angleDelta().y(),scale);
            overlay.update();
            e->accept();
            return;
        }
        if(!e->angleDelta().y()) return;
        const int delta=e->angleDelta().y()>0?-1:1;
        if(inGame()) world->scroll(delta);
        else if(screen==ServerList && listArea.contains(e->position().toPoint()/scale))
            servers.scroll=std::clamp(servers.scroll+delta,0,std::max(0,servers.size()+1-serverRows()));
        else if(screen==WorldList && listArea.contains(e->position().toPoint()/scale))
            listOffset=std::clamp(listOffset+delta,0,std::max(0,int(worlds.size())-listArea.height()/36));
        else if(screen==ControlPage)
            controlOffset=std::clamp(controlOffset+delta,0,std::max(0,int(controls.bound.size())-listArea.height()/24));
        overlay.update();
    }
    void focusOutEvent(QFocusEvent*) override {
        if(screen==InventoryPage) world->cancelInventoryPointer();
        dragging=0;
        f3Down=false;debugCrashAt=0;
        if(screen==ModePicker) {go(Pause);return;}
        if(inGame()) {
            if(pauseOnBlur) go(Pause);
            else {held={};world->keys.clear();world->cancelDig();world->stopUse();down.clear();}
        }
    }
    bool focusNextPrevChild(bool next) override {
        if(screen==Chat) {tabComplete();return true;}
        if(world && screen==Play) return false;
        return QRhiWidget::focusNextPrevChild(next);
    }
    bool globalKey(int action) {
        switch(action) {
        case Qt::Key_F11:fullscreen();return true;
        case Qt::Key_F2:screenshot();return true;
        case Qt::Key_F6:
            if(world) notification("Twitch broadcasting is unavailable");
            else QMessageBox::information(this,"直播设置","旧版 Twitch 直播服务不可用。");
            return true;
        case Qt::Key_F7:return true; // 1.8.9 only pauses a live stream.
        default:return false;
        }
    }
    bool debugKey(int key,Qt::KeyboardModifiers mods) {
        if(!f3Down) return false;
        switch(key) {
        case Qt::Key_F4:
            if(world->hardcore || !world->commands) {
                notification("允许作弊后可切换游戏模式");
            } else if(screen!=ModePicker) {
                pendingMode=lastMode;
                go(ModePicker);
            } else pendingMode=(pendingMode+1)%4;
            break;
        case Qt::Key_A:renderer.reset();notification("[Debug]: Reloaded chunks");break;
        case Qt::Key_B:hitboxes=!hitboxes;notification(hitboxes?"[Debug]: Hitboxes shown":"[Debug]: Hitboxes hidden");break;
        case Qt::Key_D:messages.clear();break;
        case Qt::Key_F:
            distance=std::clamp(distance+(mods.testFlag(Qt::ShiftModifier)?-1:1),2,16);
            prefs.setValue("distance",distance);
            notification("[Debug]: Render distance "+QByteArray::number(distance));break;
        case Qt::Key_H:
            advanced=!advanced;prefs.setValue("advancedTooltips",advanced);
            notification(advanced?"[Debug]: Advanced tooltips shown":"[Debug]: Advanced tooltips hidden");break;
        case Qt::Key_P:
            pauseOnBlur=!pauseOnBlur;prefs.setValue("pauseOnBlur",pauseOnBlur);
            notification(pauseOnBlur?"[Debug]: Pause on lost focus: On":"[Debug]: Pause on lost focus: Off");break;
        case Qt::Key_S:case Qt::Key_T: {
            loadPack(pack,true);
            Sound refreshed(jar);
            refreshed.master=sound.master;refreshed.blocks=sound.blocks;refreshed.players=sound.players;refreshed.weather=sound.weather;
            sound=std::move(refreshed);modeIcons={};
            break;
        }
        case Qt::Key_C:debugCrashAt=elapsed.elapsed()+6000;break;
        default:return false;
        }
        f3Combo=true;
        return true;
    }
    void keyPressEvent(QKeyEvent *e) override {
        if(e->isAutoRepeat()) return;
        const int physical=e->key(),key=controls.action(physical);
        if(rebinding>=0) {
            controls.set(rebinding,physical==Qt::Key_Escape?0:physical,prefs);
            rebinding=-1;overlay.update();return;
        }
        if(screen==ServerList) {
            if(physical==Qt::Key_F5) {servers.start();return;}
            if(physical==Qt::Key_Up || physical==Qt::Key_Down) {servers.move(physical==Qt::Key_Up?-1:1,serverRows());return;}
            if(physical==Qt::Key_Return || physical==Qt::Key_Enter) {joinSelectedServer();return;}
        }
        if(globalKey(key)) return;
        if(physical==Qt::Key_Escape) {back();return;}
        if(screen==WorldList && (physical==Qt::Key_Return || physical==Qt::Key_Enter)) {worldAction(OpenWorld);return;}
        if(screen==InventoryPage) {
            if(key==Qt::Key_E) go(Play);
            else world->inventoryKey(mapFromGlobal(QCursor::pos())/scale-inventoryOrigin(),key,
                                     e->modifiers().testFlag(Qt::ControlModifier));
            overlay.update();return;
        }
        if(!inGame() && screen!=ModePicker) return;
        if(physical==Qt::Key_F3) {f3Down=true;f3Combo=false;return;}
        if(debugKey(physical,e->modifiers())) return;
        if(screen==ModePicker) return;
        if(physical==Qt::Key_F1) {hideHud=!hideHud;return;}
        if(physical==Qt::Key_F4) {toggleShaders();return;}
        if(profiler && debug && physical>=Qt::Key_0 && physical<=Qt::Key_2) graphPage=physical-Qt::Key_0;
        down.insert(physical,key);
        gameplayPress(key,e->modifiers());
    }
    void keyReleaseEvent(QKeyEvent *e) override {
        if(e->isAutoRepeat()) return;
        if(e->key()==Qt::Key_C || e->key()==Qt::Key_F3) debugCrashAt=0;
        if(e->key()==Qt::Key_F3 && f3Down) {
            f3Down=false;
            if(screen==ModePicker) {switchMode(pendingMode);go(Play);}
            else if(inGame() && !f3Combo) {
                debug=!debug;
                profiler=debug && e->modifiers().testFlag(Qt::ShiftModifier);
                frameGraph=debug && e->modifiers().testFlag(Qt::AltModifier);
                graphPage=0;
            }
        }
        if(world) gameplayRelease(down.take(e->key()));
    }
    bool eventFilter(QObject *watched,QEvent *event) override {
        if((watched==&field || watched==&hostField) &&
           (event->type()==QEvent::KeyPress || event->type()==QEvent::ShortcutOverride)) {
            auto e=static_cast<QKeyEvent*>(event);
            if(event->type()==QEvent::ShortcutOverride) {
                if((screen==Chat || screen==ServerForm) && e->key()==Qt::Key_Tab) {e->accept();return true;}
                return false;
            }
            if(screen==ServerForm && e->key()==Qt::Key_Tab) {
                (watched==&field?hostField:field).setFocus();
                return true;
            }
            if(screen==Chat) {
                if(e->key()==Qt::Key_Tab) {tabComplete();return true;}
                if(e->key()==Qt::Key_PageUp || e->key()==Qt::Key_PageDown) {
                    messages.move((e->key()==Qt::Key_PageUp?1:-1)*messages.page());return true;
                }
                waitingCompletion=false;completions.clear();
            }
            if(!e->isAutoRepeat() && globalKey(controls.action(e->key()))) return true;
            if(e->key()==Qt::Key_Escape) {back();return true;}
            if(e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter) {
                if(screen==Chat) {
                    auto line=field.text();go(Play);receiveChat(line);
                } else if(screen==DirectConnect) {
                    if(Multiplayer::Address::parse(serverInput)) beginServer();
                } else if(screen==ServerForm) saveServerForm();
                else createWorld();
                return true;
            }
            if(screen==Chat && (e->key()==Qt::Key_Up || e->key()==Qt::Key_Down)) {
                if(historyIndex==chatHistory.size()) chatDraft=field.text();
                historyIndex=std::clamp(historyIndex+(e->key()==Qt::Key_Up?-1:1),0,int(chatHistory.size()));
                field.setText(historyIndex==chatHistory.size()?chatDraft:chatHistory.value(historyIndex));
                return true;
            }
        }
        return QRhiWidget::eventFilter(watched,event);
    }
};

int main(int argc,char **argv) {
    QSurfaceFormat format;
    format.setVersion(3,3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setSwapInterval(QSettings("Quartz","Game").value("vsync",true).toBool()?1:0);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc,argv);
    app.setOrganizationName("Quartz");
    app.setApplicationName("Game");
    try {
        QCommandLineParser options;
        options.addHelpOption();
        options.addOption({"vulkan","Use Vulkan."});
        options.addOption({"opengl","Use OpenGL (default)."});
        options.addOption({"resource-pack","Load a 1.8.9 resource pack.","path"});
        options.addOption({"shader-pack","Load an OptiFine shader pack folder or ZIP.","path"});
        options.addOption({"server","Directly join a Java 1.8.9 server.","host[:port]"});
        options.addOption({"offline-name","Local name for an offline test server.","name"});
        options.addPositionalArgument("jar","Path to the 1.8.9 client JAR.","[jar]");
        options.process(app);
        const auto path=options.positionalArguments().value(0,Resources::defaultJar());
        QSettings settings("Quartz","Game");
        const bool explicitPack=options.isSet("resource-pack"),useVulkan=options.isSet("vulkan");
        const auto pack=explicitPack?options.value("resource-pack"):settings.value("pack").toString();
        const auto shaderPath=options.value("shader-pack");
        const auto server=options.value("server"),offlineName=options.value("offline-name");
        StartupScreen startup(settings.value("language","zh_CN").toString()=="zh_CN");
        startup.show();
        struct Boot {QString pack;Resources assets;Sound sound;};
        LoadingJob<std::optional<Boot>> startupJob([&,pack](std::stop_token stop,std::atomic_int &) mutable
                                                  -> std::optional<Boot> {
            QString selected=pack;
            auto assets=[&] {
                try {return Resources(path,selected);}
                catch(const std::exception &ex) {
                    if(explicitPack || selected.isEmpty()) throw;
                    qWarning()<<"Resource pack could not be loaded:"<<ex.what();
                    selected.clear();
                    return Resources(path);
                }
            }();
            if(stop.stop_requested()) return {};
            auto logo=assets.originalTexture("gui/title/mojang");
            QMetaObject::invokeMethod(&startup,[&startup,logo=std::move(logo)]() mutable {startup.setLogo(std::move(logo));},
                                      Qt::QueuedConnection);
            return Boot{std::move(selected),std::move(assets),Sound(path)};
        });
        std::unique_ptr<Game> game;
        QTimer startupTimer;
        QObject::connect(&startupTimer,&QTimer::timeout,&startup,[&] {
            if(!startup.isVisible()) return;
            startup.update();
            if(!startupJob.ready() || !startup.minimumDisplayTimeElapsed()) return;
            startupTimer.stop();
            try {
                auto boot=startupJob.take();
                if(!boot) return;
                game=std::make_unique<Game>(path,useVulkan,std::move(boot->pack),std::move(boot->assets),std::move(boot->sound));
                game->setGeometry(startup.geometry());
                game->show();
                startup.hide();
                QTimer::singleShot(0,game.get(),[&game,shaderPath,server,offlineName]{
                    game->restoreShaderPack(shaderPath);
                    if(!server.isEmpty()) game->connectFromCommandLine(server,offlineName);
                });
            } catch(const std::exception &ex) {
                qCritical("%s",ex.what());
                QMessageBox::critical(&startup,"Quartz",QString::fromUtf8(ex.what()));
                app.exit(1);
            }
        });
        startupTimer.start(33);
        return app.exec();
    } catch(const std::exception &ex) {
        qCritical("%s",ex.what());return 1;
    }
}
