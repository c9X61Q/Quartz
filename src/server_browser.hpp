#pragma once
#include "multiplayer.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUdpSocket>

class ServerBrowser {
public:
    struct Entry {
        QString name,address;
        std::optional<Multiplayer::Status> status;
        bool pending=false,fetched=false;
    };
    QList<Entry> saved,lan;
    int selected=-1,scroll=0;
    bool listening=false;
private:
    std::unique_ptr<QObject> probes;
    std::unique_ptr<QUdpSocket> listener;
    int fetching=0;
public:
    void load(QSettings &prefs) {
        auto list=QJsonDocument::fromJson(prefs.value("servers").toByteArray()).array();
        for(const auto &value:list) {
            if(saved.size()>=128) break;
            auto obj=value.toObject();
            auto address=obj.value("address").toString().left(128);
            if(Multiplayer::Address::parse(address))
                saved.append({obj.value("name").toString().left(64),address,{},false,false});
        }
    }
    void store(QSettings &prefs) const {
        QJsonArray list;
        for(const auto &e:saved) list.append(QJsonObject{{"name",e.name},{"address",e.address}});
        prefs.setValue("servers",QJsonDocument(list).toJson(QJsonDocument::Compact));
    }
    int size() const {return saved.size()+lan.size();}
    int displayIndex(int index) const {return index+(index>=saved.size());}
    int entryIndex(int line) const {return line==saved.size()?-1:line-(line>saved.size());}
    const Entry *row(int n) const {
        if(n<0 || n>=size()) return nullptr;
        return n<saved.size()?&saved[n]:&lan[n-saved.size()];
    }
    bool editable() const {return selected>=0 && selected<saved.size();}
    void move(int by,int shown) {
        if(!size()) return;
        selected=std::clamp(selected+by,0,size()-1);
        const int line=displayIndex(selected);
        scroll=std::clamp(scroll,std::max(0,line-shown+1),line);
    }
    void pump() {
        if(!probes) return;
        for(int i=0;i<saved.size() && fetching<5;++i) {
            auto &e=saved[i];
            if(e.fetched || e.pending) continue;
            auto address=Multiplayer::Address::parse(e.address);
            if(!address) {e.fetched=true;continue;}
            e.pending=true;++fetching;
            Multiplayer::queryStatus(*probes,*address,[this,i](auto state) {
                if(!probes || i>=saved.size()) return;
                auto &entry=saved[i];entry.pending=false;entry.fetched=true;entry.status=std::move(state);
                if(entry.status && qEnvironmentVariableIsSet("QUARTZ_SERVER_LIST_TRACE"))
                    qInfo()<<"Server status:"<<entry.address<<entry.status->protocol<<entry.status->online<<entry.status->maximum;
                --fetching;
                QTimer::singleShot(0,probes.get(),[this]{pump();});
            });
        }
    }
    void start() {
        stop();
        probes=std::make_unique<QObject>();
        for(auto &e:saved) {e.pending=e.fetched=false;e.status.reset();}
        pump();
        lan.clear();
        if(selected>=saved.size()) selected=-1;
        listener=std::make_unique<QUdpSocket>();
        listening=listener->bind(QHostAddress::AnyIPv4,4445,QUdpSocket::ShareAddress|QUdpSocket::ReuseAddressHint) &&
                  listener->joinMulticastGroup(QHostAddress("224.0.2.60"));
        if(!listening) {listener.reset();return;}
        QObject::connect(listener.get(),&QUdpSocket::readyRead,listener.get(),[this] {
            static const QRegularExpression advertise(R"qt(^\[MOTD\](.{0,256})\[/MOTD\]\[AD\]([0-9]{1,5})\[/AD\]$)qt",
                                                      QRegularExpression::DotMatchesEverythingOption);
            while(listener->hasPendingDatagrams()) {
                const auto packet=listener->receiveDatagram(1024);
                auto m=advertise.match(QString::fromUtf8(packet.data()));
                if(!m.hasMatch()) continue;
                auto port=m.captured(2).toInt();
                if(port<1 || port>65535) continue;
                auto address=packet.senderAddress().toString()+":"+QString::number(port);
                if(lan.size()<64 && std::none_of(lan.begin(),lan.end(),[&](const Entry &e){return e.address==address;}))
                    lan.append({m.captured(1),address,{},false,true});
            }
        });
    }
    void stop() {
        // Disconnect callbacks before destroying sockets that may still be connecting.
        if(probes) for(QObject *child:probes->children()) QObject::disconnect(child,nullptr,child,nullptr);
        probes.reset();fetching=0;
        listener.reset();listening=false;
    }
    ~ServerBrowser() {stop();}
};
