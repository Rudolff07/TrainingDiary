#include "parser.h"
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QThread>
#include <QDebug>
#include <algorithm>
QStringList Parser::snapshot() const {
    QHash<QString,qint64> copy;
    { QMutexLocker hold(&lock); copy=counts; }
    QList<QPair<QString,qint64>> list;
    for (auto i=copy.cbegin(); i!=copy.cend(); ++i) list.append({i.key(),i.value()});
    std::sort(list.begin(),list.end(),[](const auto &a,const auto &b) {
        return a.second!=b.second?a.second>b.second:a.first<b.first;
    });
    QStringList result;
    for (qsizetype i=0;i<qMin<qsizetype>(10,list.size());++i)
        result << QString("%1 — %2").arg(list[i].first).arg(list[i].second);
    return result;
}
void Parser::run(const QString &path) {
    { QMutexLocker hold(&lock); counts.clear(); }
    QFileInfo info(path); QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly)) {
        emit finished(0,false,info.isFile()?file.errorString():tr("Путь не указывает на файл")); return;
    }
    const QRegularExpression words(QStringLiteral(R"([\p{L}\p{M}\p{N}]+)"));
    QHash<QString,qint64> batch;
    qint64 total=0, lines=0; int last=-1;
    auto flush=[&] {
        QMutexLocker hold(&lock);
        for (auto i=batch.cbegin();i!=batch.cend();++i) counts[i.key()]+=i.value();
        batch.clear();
    };
    emit progress(0);
    while (!cancel.load() && !QThread::currentThread()->isInterruptionRequested() && !file.atEnd()) {
        const auto bytes=file.readLine();
        if (bytes.isEmpty() && file.error()!=QFileDevice::NoError) break;
        auto found=words.globalMatch(QString::fromUtf8(bytes).toCaseFolded());
        while (found.hasNext() && !cancel.load() && !QThread::currentThread()->isInterruptionRequested()) { ++batch[found.next().captured()]; ++total; }
        if (++lines%256==0) flush();
        const int percent=int(qMin<qint64>(99,file.pos()*100/qMax<qint64>(1,info.size())));
        if (percent!=last) { last=percent; emit progress(percent); }
    }
    flush();
    const bool stopped=cancel.load() || QThread::currentThread()->isInterruptionRequested();
    const auto error=file.error()==QFileDevice::NoError?QString():file.errorString();
    if (!stopped && error.isEmpty()) emit progress(100);
    emit finished(total,stopped,error);
}
