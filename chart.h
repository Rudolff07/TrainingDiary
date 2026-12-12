#pragma once
#include <QWidget>
#include <QPainter>
#include <QMouseEvent>
#include <QVector>

// Диаграмма последних шести занятий. Координаты зависят от размера окна.
class Chart : public QWidget {
public:
    using QWidget::QWidget;
    void resetRows()
    {
        rows.clear();
        selected = -1;
        update();
    }
    void addRow(const QString &name, int minutes)
    {
        rows.append({name,minutes});
        if (rows.size()>6) rows.removeFirst();
        update();
    }
    int selection() const { return selected; }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),Qt::white);
        p.setPen(QColor("#143149"));
        p.drawText(20,30,"Продолжительность последних занятий, мин");
        if (rows.isEmpty()) {
            p.drawText(rect(),Qt::AlignCenter,"Добавьте тренировку в журнал");
            return;
        }
        int peak=1;
        for (const auto &row:rows) peak=qMax(peak,row.minutes);
        for (int i=0;i<rows.size();++i) {
            const QRect slot=rowRect(i);
            const int y=slot.center().y();
            int left=width()/3;
            int length=(width()-left-104)*rows[i].minutes/peak;
            const auto ink=QColor(i==selected ? "#c45519" : "#09786d");
            p.setPen(QColor("#143149"));
            p.drawText(QRect(20,y-15,left-32,30),Qt::AlignVCenter,
                       fontMetrics().elidedText(rows[i].name,Qt::ElideRight,left-36));
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            p.drawRoundedRect(QRect(left,y-8,qMax(2,length),16),5,5);
            p.setPen(ink);
            p.drawText(left+length+10,y+5,QString::number(rows[i].minutes));
        }
        if (selected>=0) {
            const auto &r=rows[selected];
            p.setPen(QColor("#9c4113"));
            const QString text=QString("%1 • %2 мин").arg(r.name).arg(r.minutes);
            p.drawText(20,height()-16,fontMetrics().elidedText(text,Qt::ElideRight,width()-40));
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button()!=Qt::LeftButton) return;
        selected=-1;
        for (int i=0;i<rows.size();++i)
            if (rowRect(i).contains(e->position().toPoint())) selected=i;
        update();
    }
private:
    struct Row { QString name; int minutes; };
    QVector<Row> rows;
    int selected=-1;
    QRect rowRect(int i) const
    {
        int step=(height()-88)/qMax(1,int(rows.size()));
        return QRect(0,44+i*step,width(),step);
    }
};
