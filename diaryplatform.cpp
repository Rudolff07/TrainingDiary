#include "diaryplatform.h"
#include "diarysupport.h"

#include <QAbstractButton>
#include <QKeySequence>
#include <QShortcut>
#include <QWidget>

#ifdef Q_OS_WIN
#include <QStyle>
#include <QSystemTrayIcon>
#endif

namespace DiaryPlatform {
void setup(QWidget *window, QAbstractButton *saveButton)
{
    if (!window || !saveButton)
        return;
    auto *saveShortcut = new QShortcut(QKeySequence(QKeySequence::Save), window);
    QObject::connect(saveShortcut, &QShortcut::activated, saveButton, &QAbstractButton::click);

#ifdef Q_OS_WIN
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        DiarySupport::log(DiarySupport::Event::WindowsTrayUnavailable);
        return;
    }
    auto *tray = new QSystemTrayIcon(window);
    QIcon icon = window->windowIcon();
    if (icon.isNull())
        icon = window->style()->standardIcon(QStyle::SP_ComputerIcon);
    tray->setIcon(icon);
    tray->setToolTip(QStringLiteral("TrainingDiary"));
    QObject::connect(tray, &QSystemTrayIcon::activated, window,
        [window](QSystemTrayIcon::ActivationReason reason) {
            if (reason != QSystemTrayIcon::Trigger && reason != QSystemTrayIcon::DoubleClick)
                return;
            window->showNormal();
            window->raise();
            window->activateWindow();
        });
    tray->show();
    DiarySupport::log(DiarySupport::Event::WindowsTrayEnabled);
#elif defined(Q_OS_LINUX)
    DiarySupport::log(DiarySupport::Event::LinuxTrayFallback);
#else
    DiarySupport::log(DiarySupport::Event::OtherTrayFallback);
#endif
}
} // namespace DiaryPlatform
