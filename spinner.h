#pragma once
#include <QColor>
#include <QWidget>
class QPropertyAnimation;
class Spinner final : public QWidget {
    Q_OBJECT
    Q_PROPERTY(qreal angle READ angle WRITE setAngle NOTIFY angleChanged)
    Q_PROPERTY(QColor spinColor READ spinColor WRITE setSpinColor)
public:
    explicit Spinner(QWidget *parent=nullptr);
    qreal angle() const { return phase; }
    QColor spinColor() const { return ink; }
    void setAngle(qreal value) { if(phase==value)return; phase=value; update(); emit angleChanged(phase); }
    void setSpinColor(const QColor &value) { ink=value; update(); }
    void start();
    void stop();
signals:
    void angleChanged(qreal angle);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    qreal phase=0;
    QColor ink=QColor("#1273aa");
    QPropertyAnimation *turn;
};
