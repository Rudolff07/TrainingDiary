#include "diary.h"

void Diary::add(const QString &name, int minutes)
{
    if (name.trimmed().isEmpty() || minutes <= 0) {
        emit errorOccurred("Укажите название и целое число минут больше нуля.");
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
