#pragma once
#include <QStringList>
class ProjectIO {
public:
    enum Format { Json, Text, Binary };
    static bool save(const QString &path,const QStringList &items,Format format,QString &error);
    static bool load(const QString &path,QStringList &items,Format format,QString &error);
};
