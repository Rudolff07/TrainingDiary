#include "diary.h"
#include <QCoreApplication>
#include <QTextStream>
#include <QStringList>

int runConsole(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTextStream in(stdin), out(stdout);
    Diary diary;
    QObject::connect(&diary, &Diary::message, [&out](const QString &text) {
        out << text << Qt::endl;
    });
    QObject::connect(&diary, &Diary::errorOccurred, [&out](const QString &text) {
        out << "Ошибка: " << text << Qt::endl;
    });
    QObject::connect(&diary, &Diary::changed, [&out](int count, qint64 minutes) {
        out << "Тренировок: " << count << ", всего: " << minutes << " мин" << Qt::endl;
    });

    const QString help = "add <минуты> <название> | list | undo | help | quit";
    out << "Дневник тренировок (данные хранятся до выхода)\n" << help << Qt::endl;
    QString line;
    while (true) {
        out << "> " << Qt::flush;
        if (!in.readLineInto(&line))
            break;
        const QStringList words = line.simplified().split(' ');
        const QString cmd = words.first().toLower();
        if (cmd.isEmpty())
            continue;
        if (cmd == "add") {
            // При ошибке преобразования toInt возвращает 0, который отвергает add.
            diary.add(words.mid(2).join(' '), words.value(1).toInt());
        } else if (words.size() != 1) {
            out << "Ошибка: лишние аргументы." << Qt::endl;
        } else if (cmd == "list") {
            diary.list();
        } else if (cmd == "undo") {
            diary.undo();
        } else if (cmd == "help") {
            out << help << Qt::endl;
        } else if (cmd == "quit") {
            break;
        } else {
            out << "Неизвестная команда. Введите help." << Qt::endl;
        }
    }
    return 0;
}
