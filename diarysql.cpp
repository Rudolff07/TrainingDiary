#include "diarysql.h"
#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
DiaryStore::DiaryStore() : db(QSqlDatabase::addDatabase("QSQLITE","training-diary")) {}
DiaryStore::~DiaryStore() {
    db.close(); db=QSqlDatabase(); QSqlDatabase::removeDatabase("training-diary");
}
bool DiaryStore::open(QString &error, bool inMemory){
    const auto path=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(!inMemory && !QDir().mkpath(path)){error="Не удалось создать каталог дневника";return false;}
    db.setDatabaseName(inMemory ? QString(":memory:") : QDir(path).filePath("diary.sqlite"));
    if(!db.open()){error=db.lastError().text();return false;}
    QSqlQuery q(db);
    if(!q.exec("CREATE TABLE IF NOT EXISTS workouts (position INTEGER PRIMARY KEY, entry TEXT NOT NULL)")){
        error=q.lastError().text();return false;
    }
    return true;
}
bool DiaryStore::write(const QStringList &rows,QString &error){
    if(!db.transaction()){error=db.lastError().text();return false;}
    QSqlQuery q(db);
    auto fail=[&]{error=q.lastError().text()+" "+db.lastError().text();q.finish();db.rollback();return false;};
    if(!q.exec("DELETE FROM workouts")||!q.prepare("INSERT INTO workouts(position,entry) VALUES(?,?)")) return fail();
    for(qsizetype i=0;i<rows.size();++i){
        q.bindValue(0,i);q.bindValue(1,rows[i]);if(!q.exec()) return fail();
    }
    q.finish();if(!db.commit())return fail();return true;
}
bool DiaryStore::read(QStringList &rows,QString &error){
    QSqlQuery q(db);
    if(!q.exec("SELECT entry FROM workouts ORDER BY position")){error=q.lastError().text();return false;}
    QStringList result;while(q.next())result<<q.value(0).toString();rows=result;return true;
}
