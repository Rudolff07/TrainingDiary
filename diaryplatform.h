#ifndef DIARYPLATFORM_H
#define DIARYPLATFORM_H

class QWidget;
class QAbstractButton;

namespace DiaryPlatform {
// Install once per window. Export is triggered by Qt's standard Save key.
// On Windows a supported tray icon can raise the window; no hiding on close.
void setup(QWidget *window, QAbstractButton *saveButton);
}
#endif
