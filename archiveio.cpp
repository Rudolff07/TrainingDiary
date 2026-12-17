#include "archiveio.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace ArchiveIO {
namespace {
constexpr int maxRows=50000;
constexpr qint64 maxBytes=4*1024*1024;

bool fail(QString *e,const QString &msg) { if(e) *e=msg; return false; }

bool valid(const Row &r)
{
    if(r.name.trimmed().isEmpty() || r.minutes<1 || r.minutes>1440) return false;
    for(qsizetype i=0;i<r.name.size();++i) {
        const auto c=r.name.at(i);
        const auto u=c.unicode();
        if(c.isHighSurrogate()) {
            if(++i==r.name.size() || !r.name.at(i).isLowSurrogate()) return false;
        } else if(c.isLowSurrogate() || u==0xfffe || u==0xffff ||
                  (u<32 && u!=9 && u!=10 && u!=13)) return false;
    }
    return true;
}

bool parseJson(const QByteArray &data,Rows &rows,QString *error)
{
    QJsonParseError err;
    const auto doc=QJsonDocument::fromJson(data,&err);
    if(err.error || !doc.isObject()) return fail(error,"Неверный JSON");
    const auto root=doc.object();
    const auto workouts=root.value("workouts");
    if(root.size()!=2 || root.value("version").toInt(-1)!=1 || !workouts.isArray())
        return fail(error,"Ожидался архив JSON версии 1");
    const auto items=workouts.toArray();
    if(items.size()>maxRows) return fail(error,"Слишком много записей");
    for(const auto &item:items) {
        const auto obj=item.toObject();
        const auto name=obj.value("name");
        const Row row{name.toString(),obj.value("minutes").toInt(-1)};
        if(obj.size()!=2 || !name.isString() || !valid(row))
            return fail(error,QString("Неверная запись №%1").arg(rows.size()+1));
        rows.append(row);
    }
    return true;
}

bool parseXml(const QByteArray &data,Rows &rows,QString *error)
{
    QXmlStreamReader xml(data);
    auto reject=[&]{return fail(error,QString("Неверный XML, строка %1").arg(xml.lineNumber()));};
    // 0: before root; 1: in root; 2: in workout; 3: after root.
    int state=0;
    while(!xml.atEnd()) {
        switch(xml.readNext()) {
        case QXmlStreamReader::StartDocument:
        case QXmlStreamReader::EndDocument: break;
        case QXmlStreamReader::Characters:
            if(!xml.isWhitespace() || xml.isCDATA()) return reject();
            break;
        case QXmlStreamReader::StartElement: {
            const auto tag=xml.qualifiedName().toString();
            const auto attrs=xml.attributes();
            if(!xml.namespaceUri().isEmpty() || !xml.namespaceDeclarations().isEmpty()) return reject();
            if(state==0 && tag=="training-diary" && attrs.size()==1 &&
               attrs.value(QStringLiteral("version"))==QStringLiteral("1")) {
                state=1;
            } else if(state==1 && tag=="workout" && attrs.size()==2) {
                const auto raw=attrs.value(QStringLiteral("minutes")).toString();
                bool ok=false;
                const int minutes=raw.toInt(&ok);
                const Row row{attrs.value(QStringLiteral("name")).toString(),minutes};
                if(!ok || raw!=QString::number(minutes) || !valid(row)) return reject();
                if(rows.size()>=maxRows) return fail(error,"Слишком много записей");
                rows.append(row);
                state=2;
            } else return reject();
            break;
        }
        case QXmlStreamReader::EndElement:
            if(state==2) state=1;
            else if(state==1) state=3;
            else return reject();
            break;
        default: return reject(); // Reject DTDs/entities/processing instructions.
        }
    }
    return !xml.hasError() && state==3 ? true : reject();
}
}

bool save(const QString &path,Format format,const Rows &rows,QString *error)
{
    if(error) error->clear();
    if(rows.size()>maxRows) return fail(error,"Слишком много записей");
    qint64 chars=0;
    for(qsizetype i=0;i<rows.size();++i) {
        if(!valid(rows[i])) return fail(error,QString("Неверная запись №%1").arg(i+1));
        if((chars+=rows[i].name.size())>maxBytes) return fail(error,"Архив слишком большой");
    }
    QByteArray data;
    if(format==Format::Json) {
        QJsonArray arr;
        for(const auto &r:rows) arr.append(QJsonObject{{"name",r.name},{"minutes",r.minutes}});
        data=QJsonDocument(QJsonObject{{"version",1},{"workouts",arr}}).toJson();
    } else {
        QXmlStreamWriter xml(&data);
        xml.setAutoFormatting(true);
        xml.writeStartDocument();
        xml.writeStartElement("training-diary");
        xml.writeAttribute("version","1");
        for(const auto &r:rows) {
            xml.writeEmptyElement("workout");
            xml.writeAttribute("name",r.name);
            xml.writeAttribute("minutes",QString::number(r.minutes));
        }
        xml.writeEndElement();
        xml.writeEndDocument();
        if(xml.hasError()) return fail(error,"Не удалось записать XML");
    }
    if(data.size()>maxBytes) return fail(error,"Архив слишком большой");
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit())
        return fail(error,file.errorString());
    return true;
}

bool load(const QString &path,Format format,Rows *out,QString *error)
{
    if(error) error->clear();
    if(!out) return fail(error,"Не задан результат импорта");
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) return fail(error,file.errorString());
    if(file.size()>maxBytes) return fail(error,"Файл архива слишком большой");
    const auto data=file.read(maxBytes+1);
    if(file.error()!=QFileDevice::NoError) return fail(error,file.errorString());
    if(data.size()>maxBytes) return fail(error,"Файл архива слишком большой");
    Rows tmp;
    if(!(format==Format::Json ? parseJson(data,tmp,error) : parseXml(data,tmp,error))) return false;
    out->swap(tmp);
    return true;
}
}
