#include "projectio.h"
#include <QDataStream>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

bool ProjectIO::save(const QString &path,const QStringList &items,Format format,QString &error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {error=file.errorString();return false;}
    if (format==Json) {
        const auto data=QJsonDocument(QJsonObject{{"version",1},{"items",QJsonArray::fromStringList(items)}}).toJson();
        if (file.write(data)!=data.size()) {error=file.errorString();return false;}
    } else if (format==Text) {
        QTextStream out(&file); out<<"FMD\t1\n";
        // Encode each path as a JSON string inside a TSV row so tabs/newlines round-trip.
        for (const auto &item:items)
            out<<"PATH\t"<<QString::fromUtf8(QJsonDocument(QJsonArray{item}).toJson(QJsonDocument::Compact))<<'\n';
        out.flush(); if(out.status()!=QTextStream::Ok){error=file.errorString();return false;}
    } else {
        QDataStream out(&file); out.setVersion(QDataStream::Qt_6_0);
        out << quint32(0x464d4431) << quint16(1) << items;
        if(out.status()!=QDataStream::Ok){error=file.errorString();return false;}
    }
    const bool success=file.commit(); if(!success) error=file.errorString(); return success;
}
bool ProjectIO::load(const QString &path,QStringList &items,Format format,QString &error) {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    if(file.size()>4*1024*1024){error="Файл проекта слишком большой";return false;}
    QStringList parsed;
    if(format==Json) {
        QJsonParseError parse;
        auto obj=QJsonDocument::fromJson(file.readAll(),&parse).object();
        if(parse.error || obj.value("version").toInt()!=1 || !obj.value("items").isArray()){
            error="Неверный JSON или версия";return false;
        }
        for(const auto item:obj.value("items").toArray()) {
            if(!item.isString()){error="Ожидался текстовый путь";return false;} parsed<<item.toString();
        }
    } else if(format==Text) {
        QTextStream in(&file);
        if(in.readLine()!="FMD\t1"){error="Неверный заголовок TXT";return false;}
        while (!in.atEnd()) {
            const auto line=in.readLine();
            const auto a=QJsonDocument::fromJson(line.mid(5).toUtf8()).array();
            if(!line.startsWith("PATH\t") || a.size()!=1 || !a[0].isString()){
                error="Неверная строка TXT";return false;
            }
            parsed<<a[0].toString();
        }
    } else {
        QDataStream in(&file); in.setVersion(QDataStream::Qt_6_0);
        quint32 magic=0; quint16 version=0; in>>magic>>version;
        if(magic!=0x464d4431 || version!=1){error="Не совпадает сигнатура FMD или версия";return false;}
        // Read entries with a bounded count; do not trust the header of an imported file.
        quint32 size=0; in>>size;
        if(size>50000){error="Слишком много путей";return false;}
        for(quint32 i=0;i<size && in.status()==QDataStream::Ok;++i) {
            QString entry; in>>entry; parsed<<entry;
        }
        if(in.status()!=QDataStream::Ok || !file.atEnd()){error="Повреждённый бинарный файл";return false;}
    }
    items=parsed; return true;
}
