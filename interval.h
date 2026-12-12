#pragma once
#include <QComboBox>
#include <QElapsedTimer>
#include <QTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

class Interval : public QWidget
{
public:
    QComboBox *mode = new QComboBox;
    QLabel *clock = new QLabel;
    QPushButton *start = new QPushButton("Старт");
    QPushButton *reset = new QPushButton("Сброс");
    QTimer timer;
    QElapsedTimer elapsed;
    QMetaObject::Connection tick;
    qint64 saved = 0;
    int rest = 60;

    explicit Interval(QWidget *parent) : QWidget(parent)
    {
        auto line = new QHBoxLayout(this);
        line->setContentsMargins(0,0,0,0);
        mode->addItems({"Тренировка", "Отдых · 60 с"});
        clock->setStyleSheet("font-size:21px;font-weight:bold;color:#086252");
        line->addWidget(mode);
        line->addStretch();
        line->addWidget(clock);
        line->addWidget(start);
        line->addWidget(reset);
        timer.setInterval(100);
        connect(mode,&QComboBox::currentIndexChanged,this,[this] { configure(); });
        connect(reset,&QPushButton::clicked,this,[this] { configure(); });
        connect(start,&QPushButton::clicked,this,[this] {
            if (timer.isActive()) {
                saved += elapsed.elapsed();
                timer.stop();
                start->setText("Продолжить");
                display();
            } else {
                elapsed.start();
                timer.start();
                start->setText("Пауза");
            }
        });
        configure();
    }

    void configure()
    {
        timer.stop();
        saved = 0;
        start->setEnabled(true);
        start->setText("Старт");
        // При смене режима заменяем обработчик, а не накапливаем связи.
        disconnect(tick);
        if (mode->currentIndex() == 0)
            tick = connect(&timer,&QTimer::timeout,this,[this] { showTime(seconds()); });
        else
            tick = connect(&timer,&QTimer::timeout,this,[this] { countdown(); });
        display();
    }

private:
    // Таймер обновляет экран, а интервал измеряют монотонные часы.
    qint64 seconds() const
    {
        return (saved + (timer.isActive() ? elapsed.elapsed() : 0)) / 1000;
    }
    void display()
    {
        if (mode->currentIndex() == 0) showTime(seconds());
        else countdown();
    }
    void countdown()
    {
        const auto remaining = rest - seconds();
        if (remaining > 0) {
            showTime(remaining);
            return;
        }
        timer.stop();
        start->setEnabled(false);
        clock->setText("Отдых завершён");
        QTimer::singleShot(1500,this,[this] {
            if (!start->isEnabled()) configure();
        });
    }
    void showTime(qint64 s)
    {
        clock->setText(QString("%1:%2").arg(s/60,2,10,QChar('0')).arg(s%60,2,10,QChar('0')));
    }
};
