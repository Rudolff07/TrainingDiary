#pragma once
#include <QWidget>
#include <QUrl>
#include <QJsonObject>
class QComboBox;
class QLabel;
class QPushButton;
class QNetworkAccessManager;
class WeatherClient final : public QObject {
    Q_OBJECT
public:
    explicit WeatherClient(QObject *parent=nullptr,QUrl endpoint=QUrl("https://api.open-meteo.com/v1/forecast"));
    void fetch(double latitude,double longitude);
signals:
    void dataReceived(const QJsonObject &weather, bool cached);
    void errorOccurred(const QString &message);
private:
    QNetworkAccessManager *network;
    QUrl endpoint;
    bool busy=false;
};
class WeatherWidget final : public QWidget {
public:
    explicit WeatherWidget(QWidget *parent=nullptr);
};
