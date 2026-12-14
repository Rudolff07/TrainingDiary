#include "digitfilter.h"
#include <QApplication>
#include <QClipboard>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QKeySequence>

bool DigitFilter::isDigits(const QString &value) {
    for (QChar ch : value)
        if (ch < QLatin1Char('0') || ch > QLatin1Char('9')) return false;
    return true;
}

bool DigitFilter::reject(const QString &reason) {
    emit blocked(reason);
    return true;
}

bool DigitFilter::eventFilter(QObject *watched, QEvent *event) {
    switch (event->type()) {
    case QEvent::KeyPress: {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->matches(QKeySequence::Paste)) {
            if (!isDigits(QApplication::clipboard()->text()))
                return reject(tr("Недопустимый текст из буфера"));
            break;
        }
        if (key->matches(QKeySequence::Copy) || key->matches(QKeySequence::Cut)
            || key->matches(QKeySequence::SelectAll) || key->matches(QKeySequence::Undo)
            || key->matches(QKeySequence::Redo)) break;
        switch (key->key()) {
        case Qt::Key_Backspace: case Qt::Key_Delete: case Qt::Key_Left: case Qt::Key_Right:
        case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Home: case Qt::Key_End:
        case Qt::Key_Tab: case Qt::Key_Backtab: case Qt::Key_Enter: case Qt::Key_Return:
        case Qt::Key_Escape: break;
        default:
            if (!isDigits(key->text())) return reject(tr("Символ «%1»").arg(key->text()));
        }
        break;
    }
    case QEvent::InputMethod: {
        const auto *input = static_cast<QInputMethodEvent *>(event);
        if (!isDigits(input->commitString())) return reject(tr("Ввод через IME"));
        break;
    }
    case QEvent::ContextMenu: return reject(tr("Контекстное меню"));
    case QEvent::DragEnter: case QEvent::DragMove: case QEvent::Drop:
        return reject(tr("Перетаскивание"));
    case QEvent::MouseButtonPress:
        emit clicked();
        break;
    default: break;
    }
    return QObject::eventFilter(watched, event);
}
