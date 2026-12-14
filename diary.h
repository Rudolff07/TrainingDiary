#pragma once
#include <QObject>
#include <QVector>
#include <QString>
#include <QPair>
#include <QStringList>

class Diary : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    QStringList exportRows() const;
    bool importRows(const QStringList &data);

public slots:
    void add(const QString &name, int minutes);
    void list();
    void undo();

signals:
    void workoutListed(const QString &name, int minutes);
    void rowReady(const QString &row);
    void message(const QString &text);
    void errorOccurred(const QString &text);
    void changed(int count, qint64 minutes);

private:
    struct Workout {
        QString name;
        int minutes;
    };
    QVector<Workout> entries;
    qint64 total = 0;
};
