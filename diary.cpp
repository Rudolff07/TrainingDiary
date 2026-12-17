#include "diary.h"

void Diary::add(const QString &name, int minutes)
{
    if (name.trimmed().isEmpty() || name.trimmed().size()>120 || minutes < 1 || minutes > 1440) {
        emit errorOccurred("Укажите название и целое число минут от 1 до 1440.");
        return;
    }
    entries.append(Workout{name.trimmed(), minutes});
    total += minutes;
    emit changed(entries.size(), total);
}

void Diary::list()
{
    for (const Workout &w : entries) {
        const QString row = w.name + " — " + QString::number(w.minutes) + " мин";
        emit workoutListed(w.name,w.minutes);
        emit rowReady(row);
        emit message(row);
    }
    emit message(QString("Всего: %1 мин").arg(total));
}

void Diary::undo()
{
    if (entries.isEmpty()) {
        emit errorOccurred("Дневник пуст.");
        return;
    }
    // Удаляем только последнюю успешно добавленную тренировку.
    total -= entries.takeLast().minutes;
    emit changed(entries.size(), total);
}

#include <QJsonArray>
#include <QJsonDocument>

QStringList Diary::exportRows() const
{
    QStringList data;
    for (const auto &w : entries)
        data << QString::fromUtf8(QJsonDocument(QJsonArray{w.name,w.minutes}).toJson(QJsonDocument::Compact));
    return data;
}

bool Diary::importRows(const QStringList &data)
{
    QVector<Workout> pending;
    qint64 sum = 0;
    for (const auto &line : data) {
        const auto row = QJsonDocument::fromJson(line.toUtf8()).array();
        if (row.size()!=2 || !row[0].isString() || row[0].toString().trimmed().isEmpty() || row[0].toString().trimmed().size()>120
            || row[1].toInt()<1 || row[1].toInt()>1440) return false;
        pending.append(Workout{row[0].toString(),row[1].toInt()});
        sum+=row[1].toInt();
    }
    entries=std::move(pending); total=sum;
    emit changed(entries.size(),total);
    return true;
}
