#pragma once
#include <QObject>

class DigitFilter final : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    static bool isDigits(const QString &value);
signals:
    void blocked(const QString &reason);
    void clicked();
protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
private:
    bool reject(const QString &reason);
};
