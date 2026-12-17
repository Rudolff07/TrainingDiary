#ifndef DIARYSUPPORT_H
#define DIARYSUPPORT_H

#include <QString>

namespace DiarySupport {

enum class Validation { Ok, EmptyName, InvalidDuration };
enum class Event {
    Started, InvalidName, InvalidDuration, WorkoutAdded,
    ExportSaved, ExportFailed, WindowsTrayEnabled, WindowsTrayUnavailable,
    LinuxTrayFallback, OtherTrayFallback
};

// The enumeration limits the log to fixed messages; user-entered values
// and private paths cannot be supplied to log().
QString logPath();
void installQtLogger();
bool log(Event event);
Validation validateWorkout(const QString &name, int minutes);
QString validationMessage(Validation result);

} // namespace DiarySupport
#endif
