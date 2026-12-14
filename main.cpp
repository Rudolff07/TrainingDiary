#include "peer.h"
#include <QDialog>
#include <QDialogButtonBox>
#include "diarysql.h"
#include "projectio.h"
#include <QMessageBox>
#include "parser.h"
#include <QThread>
#include <QFileDialog>
#include "spinner.h"
#include <QTimer>
#include "digitfilter.h"
#include "chart.h"
#include "plan.h"
#include <QTabWidget>
#include "interval.h"
#include "diary.h"
#include <QFormLayout>
#include <QResizeEvent>
#include <QDebug>
#include <QApplication>
#include <QBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QListWidget>
#include <QFrame>

int runConsole(int argc, char **argv);

static QLabel *title(const QString &text)
{
    auto label = new QLabel(text);
    label->setStyleSheet("font-size:18px; font-weight:bold; color:#173451");
    return label;
}

class Window : public QWidget
{
public:
    Diary diary;
    Peer trainingPeer;
    DiaryStore store;
    QThread textThread;
    Parser *textParser = new Parser;
    QPushButton *compact = new QPushButton("Компактный режим");
    QFormLayout *fields = new QFormLayout;
    QTabWidget *tabs = new QTabWidget;
    Plan *plan = new Plan(tabs);
    Chart *chart = new Chart(tabs);
    Interval *interval = new Interval(this);
    QVBoxLayout *root = new QVBoxLayout(this);
    QVBoxLayout *left = new QVBoxLayout;
    QVBoxLayout *right = new QVBoxLayout;
    QLineEdit *name = new QLineEdit;
    QSpinBox *minutes = new QSpinBox;
    QListWidget *log = new QListWidget;
    QLabel *status = new QLabel("Добавьте первую тренировку");
    QPushButton *add = new QPushButton("Записать");
    QPushButton *undo = new QPushButton("Отменить запись");
    QPushButton *moveCard = new QPushButton("Перенести итог");
    QPushButton *toggle = new QPushButton("Убрать панель");
    QPointer<QFrame> panel;
    QPointer<QLabel> summary;
    QString total = "Тренировок: 0   ·   0 мин";

    ~Window() override {
        textParser->requestCancel();
        textThread.requestInterruption();
        textThread.quit();
        textThread.wait();
    }

    explicit Window(bool smoke=false)
    {
        setWindowTitle("Дневник тренировок");
        resize(820, 520);
        setStyleSheet(R"(
            QWidget {font: 15px "DejaVu Sans"; background:#eff4fa;color:#193348;}
            QLineEdit,QSpinBox,QListWidget,QListView {background:white;border:1px solid #c5d4df;border-radius:6px;padding:8px;}
            QAbstractItemView::item {padding:7px;}
            QAbstractItemView::item:selected {background:#d1ede9;color:#12383a;}
            QPushButton {border:none;background:#dce7f1;border-radius:6px;padding:10px;}
            QPushButton:hover {background:#c9dbe9;}
            QPushButton:disabled {color:#738491;}
            QPushButton#primary {background:#087567;color:white;}
        )");
        root->setContentsMargins(22,18,22,18);
        root->setSpacing(13);
        auto heading = title("Дневник тренировок");
        heading->setStyleSheet("font-size:26px;font-weight:bold");
        auto header = new QHBoxLayout;
        header->addWidget(heading);
        header->addStretch();
        compact->setCheckable(true);
        compact->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        header->addWidget(compact);
        auto *feedback = new Spinner(this);
        feedback->setFixedSize(72,72);
        feedback->hide();
        header->addWidget(feedback);
        auto *analyze = new QPushButton("Анализ TXT",this);
        header->addWidget(analyze);
        auto *saveProject = new QPushButton("Экспорт JSON",this);
        auto *openProject = new QPushButton("Импорт JSON",this);
        header->addWidget(saveProject); header->addWidget(openProject);
        connect(saveProject,&QPushButton::clicked,this,[this] {
            auto path=QFileDialog::getSaveFileName(this,"Сохранить дневник","training.json","JSON (*.json)");
            if(path.isEmpty())return;
            QString error;
            if(ProjectIO::save(path,diary.exportRows(),ProjectIO::Json,error))
                status->setText("Дневник сохранён в JSON");
            else QMessageBox::warning(this,"Ошибка сохранения",error);
        });
        connect(openProject,&QPushButton::clicked,this,[this] {
            const auto path=QFileDialog::getOpenFileName(this,"Открыть дневник",QString(),"JSON (*.json)");
            if(path.isEmpty())return;
            if(QMessageBox::question(this,"Импорт","Заменить текущий журнал данными из JSON?",
                   QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
            QString error; QStringList rows;
            if(!ProjectIO::load(path,rows,ProjectIO::Json,error)||!diary.importRows(rows))
                QMessageBox::warning(this,"Ошибка импорта",error.isEmpty()?QString("Некорректные записи"):error);
            else status->setText("Журнал загружен из JSON");
        });
        textParser->moveToThread(&textThread);
        connect(&textThread,&QThread::finished,textParser,&QObject::deleteLater);
        connect(analyze,&QPushButton::clicked,this,[this,analyze] {
            auto path = QFileDialog::getOpenFileName(this,"Текстовый журнал",QString(),"Текст (*.txt);;Все файлы (*)");
            if (path.isEmpty()) return;
            analyze->setEnabled(false);
            textParser->arm();
            QMetaObject::invokeMethod(textParser,[parser=textParser,path]{parser->run(path);},Qt::QueuedConnection);
        });
        connect(textParser,&Parser::progress,this,[this](int percent) {
            status->setText(QString("Анализ внешнего журнала: %1%").arg(percent));
        });
        connect(textParser,&Parser::finished,this,[this,analyze](qint64 count,bool stopped,const QString &error) {
            analyze->setEnabled(true);
            status->setText(!error.isEmpty()?error:stopped?QString("Анализ отменён"):
                QString("Слов в файле: %1. %2").arg(count).arg(textParser->snapshot().value(0)));
        });
        textThread.start();
        auto *feedbackTimer = new QTimer(feedback);
        feedbackTimer->setSingleShot(true);
        connect(&diary, &Diary::changed, feedback, [feedback,feedbackTimer] {
            feedback->show();
            feedback->start();
            feedbackTimer->start(850);
        });
        connect(feedbackTimer, &QTimer::timeout, feedback, [feedback] {
            feedback->stop();
            feedback->hide();
        });
        root->addLayout(header);
        root->addWidget(interval);
        auto columns = new QHBoxLayout;
        columns->setSpacing(22);
        columns->addLayout(left, 4);
        columns->addLayout(right, 5);
        auto journal = new QWidget;
        journal->setLayout(columns);
        tabs->addTab(journal,"Журнал");
        tabs->addTab(plan,"План тренировки");
        chart->setMinimumSize(420,285);
        tabs->addTab(chart,"Диаграмма");
        connect(&diary,&Diary::workoutListed,chart,&Chart::addRow);
        root->addWidget(tabs,1);
        connect(plan->use,&QPushButton::clicked,this,[this] {
            name->setText(plan->view->currentIndex().data().toString());
            tabs->setCurrentIndex(0);
            minutes->setFocus();
            status->setText("Укажите минуты и нажмите «Записать»");
        });
        left->addWidget(title("Новая запись"));
        name->setPlaceholderText("Название тренировки");
        minutes->setRange(1,1440);
        minutes->setSuffix(" мин");
        minutes->setValue(30);
        auto *numberFilter = new DigitFilter(minutes);
        if (auto *minuteEditor = minutes->findChild<QLineEdit *>())
            minuteEditor->installEventFilter(numberFilter);
        connect(numberFilter, &DigitFilter::blocked, status, [this](const QString &reason) {
            status->setText("Поле времени: " + reason);
        });
        add->setObjectName("primary");
        fields->setContentsMargins(0,0,0,0);
        fields->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
        fields->setRowWrapPolicy(QFormLayout::WrapLongRows);
        name->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        minutes->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
        log->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        fields->addRow("Занятие",name);
        fields->addRow("Время",minutes);
        left->addLayout(fields);
        connect(compact,&QPushButton::toggled,this,[this,columns](bool small) {
            int m = small ? 8 : 22;
            root->setContentsMargins(m,m,m,m);
            root->setSpacing(small ? 4 : 13);
            fields->setSpacing(small ? 4 : 10);
            columns->setSpacing(m);
            compact->setText(small ? "Обычный режим" : "Компактный режим");
            qDebug() << "[MARGIN]" << m;
        });
        left->addWidget(add);
        left->addWidget(undo);
        left->addStretch();
        right->addWidget(title("Журнал сеанса"));
        right->addWidget(log,1);
        auto actions = new QHBoxLayout;
        actions->addWidget(moveCard);
        actions->addWidget(toggle);
        auto *shareWorkout = new QPushButton("Поделиться записью (UDP)",this);
        actions->addWidget(shareWorkout);
        connect(&trainingPeer,&Peer::feedback,status,&QLabel::setText);
        connect(shareWorkout,&QPushButton::clicked,this,[this] {
            auto *selected=log->currentItem();
            if(!selected){status->setText("Сначала выберите запись в журнале");return;}
            const QString row=selected->text();
            QDialog dialog(this);
            dialog.setWindowTitle("Поделиться только выбранной записью");
            QFormLayout form(&dialog);
            QLabel preview(row); preview.setTextFormat(Qt::PlainText); preview.setWordWrap(true);
            QLineEdit host("127.0.0.1");
            QSpinBox port;port.setRange(1,65535);port.setValue(45454);
            form.addRow("Запись",&preview);form.addRow("IPv4",&host);form.addRow("UDP-порт",&port);
            QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
            form.addRow(&buttons);
            connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
            connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            if(dialog.exec()!=QDialog::Accepted)return;
            QString error;
            if((trainingPeer.port()==0 && !trainingPeer.open(0,"TrainingDiary",error,false))||
                 !trainingPeer.send(QHostAddress(host.text().trimmed()),port.value(),row,true,error))
                status->setText("UDP: "+error);
        });
        auto controls = new QWidget;
        controls->setLayout(actions);
        root->addWidget(controls);
        connect(tabs,&QTabWidget::currentChanged,this,[this,controls](int i) {
            controls->setVisible(i==0);
            if (i==2) { status->setText("Нажмите на строку, чтобы выделить тренировку"); return; }
            status->setText(i ? "План хранится до выхода. Выберите упражнение для переноса в журнал." : total);
        });
        root->addWidget(status);
        makePanel();
        connect(add,&QPushButton::clicked,this,[this] {
            if (name->text().trimmed().isEmpty()) {
                status->setText("Введите название тренировки");
                return;
            }
            diary.add(name->text(), minutes->value());
            name->clear();
        });
        connect(name,&QLineEdit::returnPressed,add,&QPushButton::click);
        connect(undo,&QPushButton::clicked,&diary,&Diary::undo);
        connect(&diary,&Diary::errorOccurred,status,&QLabel::setText);
        connect(&diary,&Diary::rowReady,this,[this](const QString &row) {
            log->addItem(row);
        });
        connect(&diary,&Diary::changed,this,[this](int count, qint64 duration) {
            log->clear();
            chart->resetRows();
            diary.list();
            total = QString("Тренировок: %1   ·   %2 мин").arg(count).arg(duration);
            if (summary) summary->setText(total);
            status->setText("Журнал обновлён. Данные хранятся до выхода.");
        });

        // Перенос меняет владельца. После setParent виджет нужно показать.
        connect(moveCard,&QPushButton::clicked,this,[this] {
            if (!summary || !panel) return;
            bool outside = summary->parentWidget() == panel;
            summary->setParent(outside ? tabs->widget(0) : panel.data());
            if (outside) right->addWidget(summary);
            else panel->layout()->addWidget(summary);
            summary->show();
            status->setText(outside ? "Итог перенесён в журнал" : "Итог возвращён на панель");
        });
        connect(toggle,&QPushButton::clicked,this,[this] {
            if (!panel) {
                makePanel();
                status->setText("Панель восстановлена");
                return;
            }
            delete panel.data();
            // При удалении родителя QPointer обнулится только у его детей.
            status->setText(summary ? "Панель удалена. Итог остался в журнале."
                                    : "Панель и её дочерний виджет удалены.");
            toggle->setText("Вернуть панель");
            moveCard->setEnabled(false);
        });
        QStringList restored; QString loadError;
        if (store.open(loadError,smoke) && store.read(restored,loadError) && diary.importRows(restored)) {
            connect(&diary,&Diary::changed,this,[this] {
                QString error;
                if(!store.write(diary.exportRows(),error)) status->setText("SQLite: "+error);
                else status->setText("Журнал сохранён в SQLite");
            });
            status->setText("Журнал готов. Данные хранятся в SQLite.");
        } else status->setText("SQLite недоступна: "+(loadError.isEmpty()?QString("Некорректные данные"):loadError));
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        qDebug() << "[RESIZE]" << size() << name->size() << minutes->size();
    }

private:
    void makePanel()
    {
        panel = new QFrame(this);
        auto layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0,0,0,0);
        layout->addWidget(title("Сводка"));
        if (!summary) {
            summary = new QLabel(total,panel);
            summary->setStyleSheet("background:#ccefe6;color:#10584a;font-weight:bold;padding:14px;border-radius:7px");
        }
        layout->addWidget(summary);
        summary->show();
        left->insertWidget(left->count()-1,panel);
        toggle->setText("Убрать панель");
        moveCard->setEnabled(true);
    }
};

int main(int argc, char **argv)
{
    if (argc > 1 && QString::fromLocal8Bit(argv[1]) == "--console")
        return runConsole(argc,argv);
    QApplication app(argc,argv);
    app.setOrganizationName("QtCourse");
    app.setApplicationName("TrainingDiary");
    const bool smoke=app.arguments().contains("--smoke");
    Window window(smoke);
    window.show();
    if (smoke) {
        window.diary.add("Тестовая тренировка",42);
        app.processEvents();
        const auto result=window.diary.exportRows();
        const auto path=app.arguments().value(app.arguments().indexOf("--smoke")+1);
        const bool ok=result.size()==1 && result.front().contains("42") &&
            (path.isEmpty() || window.grab().save(path));
        qInfo() << (ok?"TrainingDiary smoke PASS":"TrainingDiary smoke FAIL");
        return ok?0:1;
    }
    return app.exec();
}
