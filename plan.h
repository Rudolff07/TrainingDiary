#pragma once
#include <QListView>
#include <QStringListModel>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QLabel>

class ExerciseDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &) const override
    {
        return new QLineEdit(parent);
    }
    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        auto edit = static_cast<QLineEdit*>(editor);
        edit->setText(index.data(Qt::EditRole).toString());
        edit->selectAll();
    }
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override
    {
        const auto text = static_cast<QLineEdit*>(editor)->text().trimmed();
        if (!text.isEmpty()) model->setData(index,text,Qt::EditRole);
    }
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &opt,
                              const QModelIndex &) const override
    {
        editor->setGeometry(opt.rect.adjusted(24,0,0,0));
    }
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        return QStyledItemDelegate::sizeHint(opt,idx).expandedTo(QSize(0,44));
    }
    void paint(QPainter *p, const QStyleOptionViewItem &opt,
               const QModelIndex &idx) const override
    {
        p->save();
        auto row = opt;
        row.rect.adjust(24,0,0,0);
        QStyledItemDelegate::paint(p,row,idx);
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor("#087567"));
        p->drawEllipse(QPoint(opt.rect.left()+12,opt.rect.center().y()),5,5);
        p->restore();
    }
};

class Plan : public QWidget
{
public:
    QStringListModel *model = new QStringListModel(this);
    QListView *view = new QListView;
    QLineEdit *input = new QLineEdit;
    QPushButton *insert = new QPushButton("Добавить");
    QPushButton *remove = new QPushButton("Удалить");
    QPushButton *clear = new QPushButton("Очистить план");
    QPushButton *use = new QPushButton("В журнал");
    QLabel *counter = new QLabel;
    explicit Plan(QWidget *parent) : QWidget(parent)
    {
        auto layout = new QVBoxLayout(this);
        auto top = new QHBoxLayout;
        input->setPlaceholderText("Название упражнения");
        insert->setObjectName("primary");
        top->addWidget(input);
        top->addWidget(insert);
        layout->addLayout(top);
        view->setModel(model);
        view->setItemDelegate(new ExerciseDelegate(view));
        view->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
        layout->addWidget(view);
        layout->addWidget(counter);
        auto buttons = new QHBoxLayout;
        buttons->addWidget(use);
        buttons->addWidget(remove);
        buttons->addWidget(clear);
        layout->addLayout(buttons);
        auto refresh = [this] {
            bool selected = view->selectionModel()->hasSelection();
            remove->setEnabled(selected);
            use->setEnabled(selected);
            clear->setEnabled(model->rowCount()>0);
            counter->setText(QString("В плане: %1   ·   Двойной щелчок для правки").arg(model->rowCount()));
        };
        connect(view->selectionModel(),&QItemSelectionModel::selectionChanged,this,refresh);
        connect(model,&QAbstractItemModel::rowsRemoved,this,refresh);
        connect(insert,&QPushButton::clicked,this,[this,refresh] {
            const QString text = input->text().trimmed();
            if (text.isEmpty()) return;
            int row = model->rowCount();
            model->insertRow(row);
            auto idx = model->index(row,0);
            model->setData(idx,text,Qt::EditRole);
            view->setCurrentIndex(idx);
            input->clear();
            refresh();
        });
        connect(input,&QLineEdit::returnPressed,insert,&QPushButton::click);
        connect(remove,&QPushButton::clicked,this,[this] {
            const auto rows = view->selectionModel()->selectedRows();
            if (!rows.isEmpty()) model->removeRow(rows.first().row());
        });
        connect(clear,&QPushButton::clicked,this,[this] { model->removeRows(0,model->rowCount()); });
        refresh();
    }
};
