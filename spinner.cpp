#include "spinner.h"
#include <QPainter>
#include <QPropertyAnimation>

Spinner::Spinner(QWidget *p) : QWidget(p), turn(new QPropertyAnimation(this,"angle",this)) {
    setFixedSize(72,72);
    turn->setStartValue(0.0); turn->setEndValue(360.0); turn->setDuration(950);
    turn->setLoopCount(-1); turn->setEasingCurve(QEasingCurve::Linear);
}
void Spinner::start() { if (turn->state()!=QAbstractAnimation::Running) turn->start(); }
void Spinner::stop() { turn->stop(); }
void Spinner::paintEvent(QPaintEvent *) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    p.translate(width()/2.0,height()/2.0); p.rotate(phase); p.setPen(Qt::NoPen);
    for (int i=0;i<12;++i) {
        QColor dot=ink; dot.setAlphaF((i+2)/13.0); p.setBrush(dot);
        p.drawEllipse(QPointF(0,-25),3.7,3.7); p.rotate(30);
    }
}
