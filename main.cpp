#include "traininganimations.h"
#include "filepanel.h"
#include "sqlpanel.h"
#include "udppanel.h"
#include "weather.h"
#include "archiveio.h"
#include "diaryplatform.h"
#include "diarysupport.h"
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMouseEvent>
#include <QProgressBar>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QStandardPaths>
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
    SqlPanel *sqlPanel = nullptr;
    bool stored = false, replay = false;
    QStringList lastSaved;
    QSettings settings;
    TrainingAnimations::SlideNotification *toast = nullptr;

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
        delete sqlPanel; // Model must release its connection before DiaryStore closes it.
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
        toast=new TrainingAnimations::SlideNotification(this);
        auto *analyze = new QPushButton("Анализ TXT",this);
        header->addWidget(analyze);
        auto *saveProject = new QPushButton("Экспорт",this);
        auto *openProject = new QPushButton("Импорт",this);
        auto *details = new QPushButton("О проекте",this);
        header->addWidget(saveProject); header->addWidget(openProject); header->addWidget(details);
        auto *about=new TrainingAnimations::FadeDialog(this);
        about->setWindowTitle("О TrainingDiary");
        auto *aboutLayout=new QVBoxLayout(about);
        auto *aboutText=new QLabel("TrainingDiary — дневник тренировок на Qt 6.\nЖурнал хранится в SQLite; JSON и XML — переносимые копии.",about);
        aboutText->setWordWrap(true);aboutLayout->addWidget(aboutText);
        auto *aboutButtons=new QDialogButtonBox(QDialogButtonBox::Close,about);
        aboutLayout->addWidget(aboutButtons);
        connect(aboutButtons,&QDialogButtonBox::rejected,about,&QDialog::reject);
        connect(details,&QPushButton::clicked,about,&TrainingAnimations::FadeDialog::openFaded);
        connect(saveProject,&QPushButton::clicked,this,[this] {
            auto path=QFileDialog::getSaveFileName(this,"Сохранить дневник",
                QDir(dataDir()).filePath("training.json"),"JSON (*.json);;XML (*.xml)");
            if(path.isEmpty())return;
            const auto format=path.endsWith(".xml",Qt::CaseInsensitive)?ArchiveIO::Format::Xml:ArchiveIO::Format::Json;
            QString error;
            if(ArchiveIO::save(path,format,archiveRows(),&error)){
                status->setText("Дневник экспортирован");
                toast->showMessage("Данные сохранены");
                qInfo()<<"Export completed";
            } else {
                qWarning()<<"Export failed";
                QMessageBox::warning(this,"Ошибка сохранения",error);
            }
        });
        connect(openProject,&QPushButton::clicked,this,[this] {
            const auto path=QFileDialog::getOpenFileName(this,"Открыть архив",dataDir(),"Архив (*.json *.xml)");
            if(path.isEmpty())return;
            ArchiveIO::Rows rows;
            QStringList incoming;
            QString error;
            const bool xml=path.endsWith(".xml",Qt::CaseInsensitive);
            if(ArchiveIO::load(path,xml?ArchiveIO::Format::Xml:ArchiveIO::Format::Json,&rows,&error)){
                for(const auto &row:rows)
                    incoming<<QString::fromUtf8(QJsonDocument(QJsonArray{row.name,row.minutes}).toJson(QJsonDocument::Compact));
            } else if(xml || !ProjectIO::load(path,incoming,ProjectIO::Json,error)){
                qWarning()<<"Invalid archive";
                QMessageBox::warning(this,"Ошибка импорта",error);return;
            }
            Diary validation;
            if(!validation.importRows(incoming)){
                QMessageBox::warning(this,"Ошибка импорта","Некорректные записи");return;
            }
            if(QMessageBox::question(this,"Импорт",QString("Заменить текущий журнал? В архиве: %1 записей.").arg(incoming.size()),
               QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            if(!stored || !store.write(incoming,error)){
                qWarning()<<"Import transaction rolled back";
                QMessageBox::warning(this,"Ошибка импорта",error.isEmpty()?QString("SQLite недоступна"):error);return;
            }
            lastSaved=incoming;
            reloadDiary();
            status->setText("Журнал загружен из архива");
            toast->showMessage("Архив импортирован");
            qInfo()<<"Archive imported";
        });
        if(!smoke)DiaryPlatform::setup(this,saveProject);
        auto *progress=new QProgressBar(this);
        progress->setRange(0,100); progress->setVisible(false);
        auto *cancelAnalysis=new QPushButton("Отменить анализ",this);
        cancelAnalysis->hide();
        connect(cancelAnalysis,&QPushButton::clicked,this,[this]{textParser->requestCancel();});
        textParser->moveToThread(&textThread);
        connect(&textThread,&QThread::finished,textParser,&QObject::deleteLater);
        connect(analyze,&QPushButton::clicked,this,[this,analyze,progress,cancelAnalysis] {
            auto path = QFileDialog::getOpenFileName(this,"Текстовый журнал",QString(),"Текст (*.txt);;Все файлы (*)");
            if (path.isEmpty()) return;
            analyze->setEnabled(false);
            progress->setValue(0);progress->show();cancelAnalysis->show();
            textParser->arm();
            QMetaObject::invokeMethod(textParser,[parser=textParser,path]{parser->run(path);},Qt::QueuedConnection);
        });
        connect(textParser,&Parser::progress,this,[this,progress](int percent) {
            progress->setValue(percent);
            status->setText(QString("Анализ внешнего журнала: %1%").arg(percent));
        },Qt::QueuedConnection);
        connect(textParser,&Parser::finished,this,[this,analyze,progress,cancelAnalysis](qint64 count,bool stopped,const QString &error) {
            analyze->setEnabled(true);
            cancelAnalysis->hide();
            if(!error.isEmpty() || stopped)progress->hide();
            if(!error.isEmpty()) qWarning()<<"Analysis failed";
            status->setText(!error.isEmpty()?error:stopped?QString("Анализ отменён"):
                QString("Слов в файле: %1. %2").arg(count).arg(textParser->snapshot().value(0)));
        },Qt::QueuedConnection);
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
        root->addWidget(progress);
        root->addWidget(cancelAnalysis);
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
        name->setMaxLength(120);
        name->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral(R"([^\p{Cc}]{1,120})")),name));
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
            if(i==1) status->setText("Выберите упражнение для переноса в журнал.");
            else status->setText(i==0?total:QString());
        });
        root->addWidget(status);
        makePanel();
        connect(add,&QPushButton::clicked,this,[this] {
            if (name->text().trimmed().isEmpty()) {
                qWarning()<<"Empty workout name";
                status->setText("Введите название тренировки");
                return;
            }
            diary.add(name->text(), minutes->value());
            if(stored && diary.exportRows()==lastSaved) {
                toast->showMessage("Тренировка сохранена");
                qInfo()<<"Workout added";
                name->clear();
            }
        });
        connect(name,&QLineEdit::returnPressed,add,&QPushButton::click);
        connect(undo,&QPushButton::clicked,this,[this]{
            const auto count=diary.exportRows().size();
            diary.undo();
            if(count>diary.exportRows().size())qInfo()<<"Last workout removed";
        });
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
            status->setText(total);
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
        const bool firstStart=!smoke && !QFileInfo::exists(QDir(dataDir()).filePath("diary.sqlite"));

        stored=store.open(loadError,smoke) && store.read(restored,loadError) && diary.importRows(restored);
        if(stored){
            if(firstStart){
                const auto snapshot=QDir(dataDir()).filePath("diary-snapshot.json");
                if(QFileInfo::exists(snapshot)){
                    ArchiveIO::Rows archive; QString error;
                    if(ArchiveIO::load(snapshot,ArchiveIO::Format::Json,&archive,&error)){
                        QStringList backup;
                        for(const auto &row:archive)
                            backup<<QString::fromUtf8(QJsonDocument(QJsonArray{row.name,row.minutes}).toJson(QJsonDocument::Compact));
                        if(store.write(backup,error)) { restored=backup; diary.importRows(restored); }
                        else qWarning()<<"JSON recovery transaction failed";
                    } else qWarning()<<"JSON snapshot invalid";
                }
            }
            lastSaved=restored;
            sqlPanel=new SqlPanel(store,[this]{
                QString error;
                QStringList committed;
                if(store.read(committed,error)){
                    lastSaved=committed;
                    reloadDiary();
                    qInfo()<<"SQLite table updated";
                }else{ qCritical()<<"SQLite read failed"; status->setText(error); }
            },tabs);
            tabs->addTab(sqlPanel,"Таблица SQLite");
            connect(&diary,&Diary::changed,this,[this,smoke] {
                if(replay)return;
                QString error;
                const auto pending=diary.exportRows();
                if(!store.write(pending,error)){
                    qWarning()<<"SQLite transaction rolled back";
                    reloadDiary();
                    status->setText("Изменения не сохранены: "+error);
                    return;
                }
                lastSaved=pending;
                sqlPanel->reload();
                status->setText("Журнал сохранён в SQLite");
                if(!smoke)writeSnapshot();

            });
            status->setText("Журнал готов. Данные хранятся в SQLite.");
        }else{
            qCritical()<<"SQLite unavailable";
            add->setEnabled(false); undo->setEnabled(false);
            status->setText("SQLite недоступна: "+loadError);
        }
        tabs->addTab(new TrainingFiles(tabs),"Файлы");
        tabs->addTab(new UdpPanel(tabs),"UDP-обмен");
        tabs->addTab(new WeatherWidget(tabs),"Погода");
        if(!smoke){
            const auto geometry=settings.value("window/geometry").toByteArray();
            if(!geometry.isEmpty())restoreGeometry(geometry);
            compact->setChecked(settings.value("window/compact",false).toBool());
        }

    }

protected:
    void closeEvent(QCloseEvent *event) override {
        settings.setValue("window/geometry",saveGeometry());
        settings.setValue("window/compact",compact->isChecked());
        if(stored)writeSnapshot();
        QWidget::closeEvent(event);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);

    }

private:
    static QString dataDir(){ return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); }
    ArchiveIO::Rows archiveRows() const {
        ArchiveIO::Rows result;
        for(const auto &line:diary.exportRows()){
            const auto a=QJsonDocument::fromJson(line.toUtf8()).array();
            Q_ASSERT(a.size()==2);
            result.append(ArchiveIO::Row{a[0].toString(),a[1].toInt()});
        }
        return result;
    }
    void writeSnapshot() const {
        QString error;
        if(!ArchiveIO::save(QDir(dataDir()).filePath("diary-snapshot.json"),
                 ArchiveIO::Format::Json,archiveRows(),&error))qWarning()<<"JSON snapshot failed";
    }
    void reloadDiary(){
        replay=true;
        const bool ok=diary.importRows(lastSaved);
        Q_ASSERT(ok);
        if(!ok)qCritical()<<"Invalid stored snapshot";
        if(sqlPanel)sqlPanel->reload();
        replay=false;
    }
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
    if(app.arguments().contains("--verify-persistence")){
        const auto location=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if(!qEnvironmentVariableIsSet("TD_VERIFY_PROFILE") || location.isEmpty() ||
           !location.startsWith(qEnvironmentVariable("TD_VERIFY_PROFILE")+"/")) {
            qCritical()<<"Set TD_VERIFY_PROFILE and XDG_DATA_HOME to an isolated profile";return 2;
        }
        QString error;
        DiaryStore storage;
        QStringList rows;
        if(!storage.open(error) || !storage.read(rows,error)){qCritical().noquote()<<error;return 1;}
        if(app.arguments().contains("--write")){
            if(!rows.isEmpty())return 2;
            if(!storage.write({QStringLiteral("[\"Бег\",42]")},error))return 1;
            QSqlTableModel model(nullptr,storage.database());
            model.setTable("training_log"); model.setEditStrategy(QSqlTableModel::OnManualSubmit);
            if(!model.select() || !model.setData(model.index(0,2),45) || !storage.saveModel(model,error))return 1;
            if(storage.write({QStringLiteral("[\"invalid\",0]")},error))return 1;
        }else if(rows!=QStringList{QStringLiteral("[\"Бег\",45]")})return 1;
        qInfo()<<"SQLite persistence / transaction PASS";
        return 0;
    }
    if(!smoke) { DiarySupport::installQtLogger(); qInfo()<<"TrainingDiary started"; }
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
