#pragma once

#include <QCloseEvent>
#include <QDialog>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QVariantAnimation>

namespace TrainingAnimations {

class FadeDialog : public QDialog {
public:
    explicit FadeDialog(QWidget *parent = nullptr)
        : QDialog(parent), fade_(this, "windowOpacity")
    {
        setWindowModality(Qt::NonModal);
        fade_.setDuration(180);
        fade_.setEasingCurve(QEasingCurve::InOutQuad);
        connect(&fade_, &QPropertyAnimation::finished, this, [this] {
            if (!closing_)
                return;
            closing_ = false;
            QDialog::done(result_);
        });
    }

    void openFaded()
    {
        fade_.stop();
        closing_ = false;
        if (!isVisible())
            setWindowOpacity(0.0);
        show();
        raise();
        activateWindow();
        animateTo(1.0);
    }

    void done(int result) override
    {
        if (closing_)
            return;
        if (!isVisible()) {
            QDialog::done(result);
            return;
        }
        closing_ = true;
        result_ = result;
        animateTo(0.0);
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        event->ignore();
        done(QDialog::Rejected);
    }

private:
    void animateTo(qreal opacity)
    {
        fade_.stop();
        fade_.setStartValue(windowOpacity());
        fade_.setEndValue(opacity);
        fade_.start();
    }

    QPropertyAnimation fade_;
    bool closing_ = false;
    int result_ = QDialog::Rejected;
};

class SlideNotification : public QLabel {
public:
    explicit SlideNotification(QWidget *parent)
        : QLabel(parent), opacity_(new QGraphicsOpacityEffect(this))
    {
        setObjectName(QStringLiteral("trainingDiaryNotification"));
        setTextFormat(Qt::PlainText);
        setWordWrap(true);
        setContentsMargins(12, 8, 12, 8);
        setStyleSheet(QStringLiteral(
            "QLabel#trainingDiaryNotification {"
            "background: #18374a; color: white; border-radius: 7px; }"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGraphicsEffect(opacity_);
        opacity_->setOpacity(0.0);
        parent->installEventFilter(this);
        connect(&timeline_, &QSequentialAnimationGroup::finished,
                this, &QLabel::hide);
        hide();
    }

    void showMessage(const QString &message, int holdMs = 1400)
    {
        timeline_.stop();
        timeline_.clear();
        setText(message);
        slideProgress_ = 0.0;
        opacity_->setOpacity(0.0);
        place();
        show();
        raise();
        timeline_.addAnimation(phase(0.0, 1.0));
        timeline_.addPause(qMax(0, holdMs));
        timeline_.addAnimation(phase(1.0, 0.0));
        timeline_.start();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize
            && isVisible())
            place();
        return QLabel::eventFilter(watched, event);
    }

private:
    void place()
    {
        constexpr int margin = 12;
        const int right = parentWidget()->width();
        const int maxWidth = qMax(1, qMin(420, right - 2 * margin));
        const int w = qMin(maxWidth, sizeHint().width());
        const int h = qMax(sizeHint().height(), heightForWidth(w));
        const int x = right - qRound((w + margin) * slideProgress_);
        setGeometry(x, margin, w, h);
    }

    QParallelAnimationGroup *phase(qreal from, qreal to)
    {
        auto *group = new QParallelAnimationGroup;

        auto *slide = new QVariantAnimation(group);
        slide->setStartValue(from);
        slide->setEndValue(to);
        slide->setDuration(230);
        slide->setEasingCurve(QEasingCurve::InOutCubic);
        connect(slide, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value) {
                    slideProgress_ = value.toReal();
                    place();
                });
        group->addAnimation(slide);

        auto *fade = new QPropertyAnimation(opacity_, "opacity", group);
        fade->setStartValue(from);
        fade->setEndValue(to);
        fade->setDuration(230);
        group->addAnimation(fade);

        return group;
    }

    QGraphicsOpacityEffect *opacity_;
    QSequentialAnimationGroup timeline_;
    qreal slideProgress_ = 0.0;
};

} // namespace TrainingAnimations
