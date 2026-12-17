#include "diarysql.h"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QStandardPaths>
#include <QUuid>

DiaryStore::DiaryStore() : db(QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString())) {}
DiaryStore::~DiaryStore() {
    const auto connection=db.connectionName();
    db.close(); db=QSqlDatabase(); QSqlDatabase::removeDatabase(connection);
}
bool DiaryStore::open(QString &error, bool inMemory) {
    const auto path=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(!inMemory && (path.isEmpty() || !QDir().mkpath(path))) {
        error="Не удалось создать каталог дневника"; return false;
    }
    db.setDatabaseName(inMemory ? QString(":memory:") : QDir(path).filePath("diary.sqlite"));
    if(!db.open()){error=db.lastError().text();return false;}
    QSqlQuery q(db);
    if(!db.transaction()){error=db.lastError().text();return false;}
    auto fail=[&](QString why){error=why; q.finish(); db.rollback(); return false;};
    if(!q.exec("CREATE TABLE IF NOT EXISTS training_log (position INTEGER PRIMARY KEY, "
               "name TEXT NOT NULL CHECK(length(trim(name)) BETWEEN 1 AND 120), "
               "minutes INTEGER NOT NULL CHECK(typeof(minutes)='integer' AND minutes BETWEEN 1 AND 1440))"))
        return fail(q.lastError().text());
    if(!q.exec("PRAGMA user_version") || !q.next()) return fail(q.lastError().text());
    const auto version=q.value(0).toInt(); q.finish();
    if(version>1) return fail("Версия базы новее версии приложения.");
    if(version==0){
        if(db.tables().contains("workouts")){
            if(!q.exec("SELECT position,entry FROM workouts ORDER BY position")) return fail(q.lastError().text());
            QSqlQuery insert(db);
            if(!insert.prepare("INSERT INTO training_log(position,name,minutes) VALUES(?,?,?)"))
                return fail(insert.lastError().text());
            while(q.next()){
                const auto row=QJsonDocument::fromJson(q.value(1).toString().toUtf8()).array();
                if(row.size()!=2 || !row[0].isString() || row[1].toInt()<1 || row[1].toInt()>1440)
                    return fail("Старая база содержит некорректную запись; исходные данные сохранены.");
                insert.bindValue(0,q.value(0)); insert.bindValue(1,row[0].toString().trimmed());
                insert.bindValue(2,row[1].toInt());
                if(!insert.exec())return fail(insert.lastError().text());
            }
            q.finish(); // Keep the legacy table as a backup.
        }
        if(!q.exec("PRAGMA user_version = 1")) return fail(q.lastError().text());
    }
    if(!db.commit())return fail(db.lastError().text());
    return true;
}
bool DiaryStore::write(const QStringList &rows, QString &error) {
    if(!db.transaction()){error=db.lastError().text();return false;}
    QSqlQuery q(db);
    auto fail=[&](QString detail){error=detail; q.finish(); db.rollback(); return false;};
    if(!q.exec("DELETE FROM training_log") ||
       !q.prepare("INSERT INTO training_log(position,name,minutes) VALUES(?,?,?)"))
        return fail(q.lastError().text());
    for(qsizetype i=0;i<rows.size();++i){
        const auto row=QJsonDocument::fromJson(rows[i].toUtf8()).array();
        if(row.size()!=2 || !row[0].isString() || row[1].toInt()<1 || row[1].toInt()>1440)
            return fail("Некорректная запись.");
        q.bindValue(0,i);q.bindValue(1,row[0].toString().trimmed());q.bindValue(2,row[1].toInt());
        if(!q.exec()) return fail(q.lastError().text());
    }
    q.finish();if(!db.commit())return fail(db.lastError().text());return true;
}
bool DiaryStore::read(QStringList &rows,QString &error){
    QSqlQuery q(db);
    if(!q.exec("SELECT name,minutes FROM training_log ORDER BY position")){
        error=q.lastError().text();return false;
    }
    QStringList result;
    while(q.next()) result<<QString::fromUtf8(QJsonDocument(QJsonArray{q.value(0).toString(),
        q.value(1).toInt()}).toJson(QJsonDocument::Compact));
    rows=result;return true;
}
bool DiaryStore::saveModel(QSqlTableModel &model, QString &error){
    if(!db.transaction()){error=db.lastError().text();return false;}
    if(!model.submitAll() || !db.commit()){
        error=model.lastError().isValid()?model.lastError().text():db.lastError().text();
        db.rollback(); model.revertAll(); model.select(); return false;
    }
    model.select(); return true;
}
