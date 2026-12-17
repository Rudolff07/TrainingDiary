#include "diarysupport.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <QtLogging>
#include <cstdio>

namespace DiarySupport {
namespace {
struct LogEntry { const char *level; const char *description; };

LogEntry describe(Event event)
{
    switch (event) {
    case Event::Started: return {"INFO", "TrainingDiary started"};
    case Event::InvalidName: return {"WARN", "Workout rejected: empty name"};
    case Event::InvalidDuration: return {"WARN", "Workout rejected: duration out of range"};
    case Event::WorkoutAdded: return {"INFO", "Workout added"};
    case Event::ExportSaved: return {"INFO", "JSON export completed"};
    case Event::ExportFailed: return {"ERROR", "JSON export failed"};
    case Event::WindowsTrayEnabled: return {"INFO", "Windows system tray enabled"};
    case Event::WindowsTrayUnavailable: return {"WARN", "Windows tray unavailable; using window"};
    case Event::LinuxTrayFallback: return {"INFO", "Linux fallback: using window without tray"};
    case Event::OtherTrayFallback: return {"INFO", "Platform fallback: using window without tray"};
    }
    return {"WARN", "Unknown application event"};
}
} // namespace

QString logPath()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return folder.isEmpty() ? QString() : QDir(folder).filePath(QStringLiteral("log.txt"));
}

namespace {
bool append(const QByteArray &level,const QByteArray &message)
{
    static QMutex mutex;
    const QMutexLocker lock(&mutex);
    const auto pathname=logPath();
    if(pathname.isEmpty() || !QDir().mkpath(QFileInfo(pathname).absolutePath()))return false;
    QFile file(pathname);
    if(!file.open(QIODevice::WriteOnly|QIODevice::Append))return false;
    const QByteArray line=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs).toUtf8()
        + " [" + level + "] " + message + '\n';
    return file.write(line)==line.size() && file.flush();
}
void qtHandler(QtMsgType type,const QMessageLogContext &,const QString &message){
    const char *level="DEBUG";
    switch(type){
        case QtInfoMsg:level="INFO";break;
        case QtWarningMsg:level="WARN";break;
        case QtCriticalMsg:level="ERROR";break;
        case QtFatalMsg:level="FATAL";break;
        case QtDebugMsg:break;
    }
    auto data=message.toUtf8();
    data.replace("\r","\\r");data.replace("\n","\\n");
    append(level,data);
    std::fprintf(stderr,"[%s] %s\n",level,data.constData());
}
}
void installQtLogger(){qInstallMessageHandler(qtHandler);}
bool log(Event event) {
    const auto entry=describe(event);
    return append(entry.level,entry.description);
}
Validation validateWorkout(const QString &name, int minutes)
{
    if (name.trimmed().isEmpty())
        return Validation::EmptyName;
    if (minutes < 1 || minutes > 1440)
        return Validation::InvalidDuration;
    return Validation::Ok;
}

QString validationMessage(Validation result)
{
    switch (result) {
    case Validation::Ok: return {};
    case Validation::EmptyName: return QStringLiteral("Введите название тренировки.");
    case Validation::InvalidDuration: return QStringLiteral("Укажите длительность от 1 до 1440 минут.");
    }
    return {};
}
} // namespace DiarySupport
