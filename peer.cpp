#include "peer.h"
#include <QNetworkProxy>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QTimer>

Peer::Peer(QObject *parent):QObject(parent){
    chat.setProxy(QNetworkProxy::NoProxy);
    discovery.setProxy(QNetworkProxy::NoProxy);
    connect(&chat,&QUdpSocket::readyRead,this,[this]{read(chat);});
    connect(&discovery,&QUdpSocket::readyRead,this,[this]{read(discovery);});
}
Peer::~Peer(){if(chat.state()==QAbstractSocket::BoundState&&discovery.state()==QAbstractSocket::BoundState)broadcast(packet("bye"));}
bool Peer::open(quint16 p,const QString &n,QString &error,bool join){
    pending.clear();seen.clear();
    chat.close();discovery.close();name=n.trimmed().left(40);
    if(name.isEmpty()||!chat.bind(QHostAddress::AnyIPv4,p,QUdpSocket::DontShareAddress)){
        error=name.isEmpty()?QString("Укажите имя"):chat.errorString();return false;
    }
    if(join&&!discovery.bind(QHostAddress::AnyIPv4,discoveryPort,
        QUdpSocket::ShareAddress|QUdpSocket::ReuseAddressHint)){
        error=discovery.errorString();chat.close();return false;
    }
    emit feedback(QString("[BIND] порт %1").arg(port()));
    if(join)announce();
    return true;
}
QByteArray Peer::packet(const QString &kind,const QString &id,const QString &text,bool ack)const{
    const QJsonObject data{{"v",1},{"kind",kind},{"peer",identity},{"name",name},
        {"port",port()},{"id",id},{"text",text},{"ack",ack}};
    return QJsonDocument(data).toJson(QJsonDocument::Compact);
}
void Peer::broadcast(const QByteArray &data){
    QSet<QHostAddress> targets{QHostAddress::Broadcast};
    for(const auto &iface:QNetworkInterface::allInterfaces()){
        if(!iface.flags().testFlag(QNetworkInterface::IsUp))continue;
        for(const auto &entry:iface.addressEntries())if(!entry.broadcast().isNull())targets.insert(entry.broadcast());
    }
    for(const auto &host:targets)chat.writeDatagram(data,host,discoveryPort);
}
void Peer::announce(){
    if(chat.state()==QAbstractSocket::BoundState){broadcast(packet("hello"));emit feedback("[DISCOVERY] объявление отправлено");}
}
void Peer::announceTo(const QHostAddress &host,quint16 p){
    if(chat.state()==QAbstractSocket::BoundState) chat.writeDatagram(packet("hello"),host,p);
}
bool Peer::send(const QHostAddress &host,quint16 p,const QString &text,bool ack,QString &error){
    if(chat.state()!=QAbstractSocket::BoundState||host.protocol()!=QAbstractSocket::IPv4Protocol||p==0||text.trimmed().isEmpty()){
        error="Нужны активный сокет, IPv4, порт и непустое сообщение";return false;
    }
    const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto bytes=packet("message",id,text,ack);
    if(bytes.size()>limit){error="Датаграмма больше 1200 байт; уменьшите текст, чтобы избежать фрагментации";return false;}
    if(chat.writeDatagram(bytes,host,p)!=bytes.size()){error=chat.errorString();return false;}
    if(ack){
        pending.insert(id,{host,p});
        QTimer::singleShot(3000,this,[this,id]{if(pending.remove(id))emit feedback("[TIMEOUT] Подтверждение не получено");});
    }
    emit feedback("[SEND] "+text);
    return true;
}
void Peer::read(QUdpSocket &socket){
    while(socket.hasPendingDatagrams()){
        auto d=socket.receiveDatagram(limit+1);
        if(!d.isValid()||d.data().size()>limit)continue;
        auto obj=QJsonDocument::fromJson(d.data()).object();
        auto from=obj.value("peer").toString();
        if(obj.value("v").toInt()!=1||from.isEmpty()||from==identity)continue;
        const auto host=d.senderAddress();const auto p=d.senderPort();
        if(p<1||p>65535||host.protocol()!=QAbstractSocket::IPv4Protocol)continue;
        const auto kind=obj.value("kind").toString(), sender=obj.value("name").toString().left(40), id=obj.value("id").toString();
        if(kind=="bye"){emit left(from);continue;}
        if(kind=="hello"||kind=="welcome"){
            emit neighbor(from,sender,host,quint16(p));
            if(kind=="hello")chat.writeDatagram(packet("welcome"),host,quint16(p));
            continue;
        }
        if(id.isEmpty()||id.size()>64)continue;
        if(kind=="ack"){
            const auto key=pending.find(id);
            if(key!=pending.end()&&key->first==host&&key->second==p){
                pending.erase(key);emit feedback("[ACK] Доставка подтверждена");
            }
        }else if(kind=="message"){
            auto text=obj.value("text").toString();
            if(text.isEmpty())continue;
            const auto seenId=from+":"+id;
            if(!seen.contains(seenId)){
                if(seen.size()>=256)seen.clear();
                seen.insert(seenId);
                emit incoming(sender,text,host,quint16(p));
            }
            if(obj.value("ack").toBool())chat.writeDatagram(packet("ack",id),host,quint16(p));
        }
    }
}
