#include "weather.h"
#include <QComboBox>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrlQuery>
namespace {
QJsonObject validated(const QJsonObject &o) {
    for(const auto *k: {"temperature_2m","relative_humidity_2m","wind_speed_10m","precipitation"})
        if(!o.value(k).isDouble()) return {};
    return o;
}
struct City {const char *name; double lat,lon;};
constexpr City cities[]={{"Ставрополь",45.043,41.969},{"Москва",55.7558,37.6176},{"Санкт-Петербург",59.9386,30.3143}};
}
WeatherClient::WeatherClient(QObject *p,QUrl url):QObject(p),network(new QNetworkAccessManager(this)),endpoint(std::move(url)){}
void WeatherClient::fetch(double lat,double lon){
    if(busy)return;
    auto url=endpoint; QUrlQuery args(url);
    args.addQueryItem("latitude",QString::number(lat,'f',4));
    args.addQueryItem("longitude",QString::number(lon,'f',4));
    args.addQueryItem("current","temperature_2m,relative_humidity_2m,wind_speed_10m,precipitation");
    url.setQuery(args);
    const auto key=QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(),QCryptographicHash::Sha256).toHex());
    const auto dir=QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("weather");
    const auto path=QDir(dir).filePath(key+".json");
    QFile cache(path);
    if(cache.open(QIODevice::ReadOnly)&&cache.size()<65536){
        const auto wrapper=QJsonDocument::fromJson(cache.readAll()).object();
        const auto stamp=wrapper.value("fetched").toInteger();
        const auto age=QDateTime::currentSecsSinceEpoch()-stamp;
        const auto record=validated(wrapper.value("weather").toObject());
        if(stamp>0 && age>=0 && age<3600 && !record.isEmpty()){
            emit dataReceived(record,true);return;
        }
    }
    busy=true;
    QNetworkRequest request(url);
    request.setTransferTimeout(8000);
    auto *reply=network->get(request);
    connect(reply,&QNetworkReply::finished,this,[this,reply,dir,path]{
        busy=false;
        reply->deleteLater();
        if(reply->error()!=QNetworkReply::NoError){
            emit errorOccurred(tr("Погода недоступна: %1. Свежего кэша нет.").arg(reply->errorString()));
            return;
        }
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QJsonParseError err;
        const auto json=QJsonDocument::fromJson(reply->readAll(),&err);
        const auto record=validated(json.object().value("current").toObject());
        if(status!=200 || err.error || record.isEmpty()){
            emit errorOccurred(tr("API вернул неверный JSON или неполные данные (HTTP %1).").arg(status));return;
        }
        if(QDir().mkpath(dir)){
            QSaveFile out(path);
            if(out.open(QIODevice::WriteOnly)){
                const auto data=QJsonDocument(QJsonObject{{"fetched",QDateTime::currentSecsSinceEpoch()},
                    {"weather",record}}).toJson(QJsonDocument::Compact);
                if(out.write(data)==data.size())out.commit();
            }
        }
        emit dataReceived(record,false);
    });
}
WeatherWidget::WeatherWidget(QWidget *parent):QWidget(parent){
    auto *layout=new QFormLayout(this);
    auto *city=new QComboBox(this);
    for(const auto &c:cities)city->addItem(QString::fromUtf8(c.name));
    auto *load=new QPushButton("Получить погоду",this);
    auto *label=new QLabel("Выбери город для тренировки на открытом воздухе.",this);
    label->setWordWrap(true);label->setTextFormat(Qt::PlainText);
    auto *client=new WeatherClient(this);
    layout->addRow("Город",city);layout->addRow(load);layout->addRow(label);
    connect(city,&QComboBox::currentIndexChanged,label,[label]{label->setText("Нажми «Получить погоду».");});
    connect(load,&QPushButton::clicked,this,[=]{
        city->setEnabled(false); load->setEnabled(false);label->setText("Загрузка…");
        const auto &c=cities[city->currentIndex()];client->fetch(c.lat,c.lon);
    });
    connect(client,&WeatherClient::errorOccurred,this,[=](const QString &message){
        label->setText(message);load->setEnabled(true);city->setEnabled(true);
    });
    connect(client,&WeatherClient::dataReceived,this,[=](const QJsonObject &o,bool cached){
        label->setText(QString("Температура: %1 °C\nВлажность: %2%\nВетер: %3 км/ч\nОсадки: %4 мм\nИсточник: %5")
            .arg(o.value("temperature_2m").toDouble()).arg(o.value("relative_humidity_2m").toDouble())
            .arg(o.value("wind_speed_10m").toDouble()).arg(o.value("precipitation").toDouble())
            .arg(cached?"из кэша (до 1 часа)":"Open-Meteo / HTTP"));
        load->setEnabled(true);city->setEnabled(true);
    });
}
