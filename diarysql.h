#pragma once
#include <QSqlDatabase>
#include <QStringList>
class QSqlTableModel;
class DiaryStore {
public:
    DiaryStore();
    ~DiaryStore();
    bool open(QString &error, bool inMemory=false);
    bool write(const QStringList &rows, QString &error);
    bool read(QStringList &rows, QString &error);
    QSqlDatabase database() const { return db; }
    bool saveModel(QSqlTableModel &model, QString &error);
private:
    QSqlDatabase db;
};
