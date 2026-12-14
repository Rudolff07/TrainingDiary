#pragma once
#include <QSqlDatabase>
#include <QStringList>
class DiaryStore {
public:
    DiaryStore();
    ~DiaryStore();
    bool open(QString &error, bool inMemory=false);
    bool write(const QStringList &rows,QString &error);
    bool read(QStringList &rows,QString &error);
private:
    QSqlDatabase db;
};
