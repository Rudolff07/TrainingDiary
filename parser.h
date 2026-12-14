#pragma once
#include <QObject>
#include <QStringList>
#include <QHash>
#include <QMutex>
#include <atomic>

class Parser final : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    void arm() { cancel.store(false); }
    void requestCancel() { cancel.store(true); }
    QStringList snapshot() const;
public slots:
    void run(const QString &path);
signals:
    void progress(int percent);
    void finished(qint64 count, bool cancelled, const QString &error);
private:
    mutable QMutex lock;
    QHash<QString,qint64> counts;
    std::atomic_bool cancel{false};
};
