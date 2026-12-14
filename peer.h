#pragma once
#include <QHostAddress>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QUdpSocket>
#include <QUuid>
class Peer final : public QObject {
    Q_OBJECT
public:
    explicit Peer(QObject *parent=nullptr);
    ~Peer() override;
    bool open(quint16 port,const QString &name,QString &error,bool listenDiscovery=true);
    void announce();
    void announceTo(const QHostAddress &host,quint16 port);
    bool send(const QHostAddress &host,quint16 port,const QString &text,bool ack,QString &error);
    quint16 port() const { return chat.localPort(); }
signals:
    void incoming(const QString &name,const QString &text,const QHostAddress &host,quint16 port);
    void neighbor(const QString &id,const QString &name,const QHostAddress &host,quint16 port);
    void left(const QString &id);
    void feedback(const QString &message);
private:
    void read(QUdpSocket &socket);
    QByteArray packet(const QString &kind,const QString &id={},const QString &text={},bool ack=false) const;
    void broadcast(const QByteArray &data);
    QUdpSocket chat,discovery;
    const QString identity=QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString name;
    QHash<QString,QPair<QHostAddress,quint16>> pending;
    QSet<QString> seen;
    static constexpr int limit=1200;
    static constexpr quint16 discoveryPort=45453;
};
