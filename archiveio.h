#pragma once
#include <QString>
#include <QVector>
namespace ArchiveIO {
enum class Format { Json, Xml };
struct Row { QString name; int minutes; };
using Rows = QVector<Row>;
bool save(const QString &path, Format format, const Rows &rows, QString *error=nullptr);
bool load(const QString &path, Format format, Rows *out, QString *error=nullptr);
}
