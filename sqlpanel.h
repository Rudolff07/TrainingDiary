#pragma once
#include "diarysql.h"
#include <QAbstractItemView>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlTableModel>
#include <QTableView>
#include <QVBoxLayout>
#include <functional>
class SqlPanel : public QWidget {
    DiaryStore &store;
    QSqlTableModel *model;
    QTableView *table;
    std::function<void()> changed;
public:
    SqlPanel(DiaryStore &storage,std::function<void()> onChanged,QWidget *parent=nullptr)
        :QWidget(parent),store(storage),model(new QSqlTableModel(this,store.database())),
        table(new QTableView(this)),changed(std::move(onChanged)){
        auto *layout=new QVBoxLayout(this);
        auto *search=new QLineEdit(this);
        search->setPlaceholderText("Поиск по названию (с учётом регистра)");
        search->setMaxLength(120);
        model->setTable("training_log");
        model->setSort(0,Qt::AscendingOrder);
        model->setEditStrategy(QSqlTableModel::OnManualSubmit);
        model->setHeaderData(1,Qt::Horizontal,"Тренировка");
        model->setHeaderData(2,Qt::Horizontal,"Минуты");
        table->setModel(model); table->hideColumn(0);
        table->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        layout->addWidget(search);
        layout->addWidget(table,1);
        auto *buttons=new QHBoxLayout;
        auto *apply=new QPushButton("Сохранить правки",this);
        auto *drop=new QPushButton("Удалить выбранную",this);
        auto *reset=new QPushButton("Отменить правки",this);
        buttons->addWidget(apply);buttons->addWidget(drop);buttons->addWidget(reset);
        layout->addLayout(buttons);
        auto *hint=new QLabel("Двойной щелчок редактирует ячейку. Добавление — во вкладке «Журнал».",this);
        hint->setWordWrap(true);layout->addWidget(hint);
        connect(search,&QLineEdit::textChanged,this,[this](QString text){
            text.replace(QChar(39), "''");
            model->setFilter(text.isEmpty()?QString():QString("instr(name, '%1') > 0").arg(text));
        });
        connect(apply,&QPushButton::clicked,this,[this]{commit();});
        connect(drop,&QPushButton::clicked,this,[this]{
            const int row=table->currentIndex().row();
            if(row>=0 && QMessageBox::question(this,"Журнал","Удалить выбранную тренировку?",
                QMessageBox::Yes|QMessageBox::No)==QMessageBox::Yes){
                if(model->removeRow(row))commit();
            }
        });
        connect(reset,&QPushButton::clicked,model,&QSqlTableModel::revertAll);
        reload();
    }
    ~SqlPanel() override { delete table; delete model; }
    void reload(){model->select();}
private:
    void commit(){
        QString error;
        if(!store.saveModel(*model,error)) {
            QMessageBox::warning(this,"Ошибка SQLite",error);return;
        }
        changed();
    }
};
