#pragma once

#include <QWidget>
#include "peer.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class UdpPanel final : public QWidget {
public:
    explicit UdpPanel(QWidget *parent = nullptr);

private:
    void discover();
    void send();
    void showFeedback(const QString &message);

    Peer peer;
    QComboBox *neighbors;
    QLineEdit *host;
    QSpinBox *remotePort;
    QLineEdit *message;
    QPlainTextEdit *history;
    QLabel *boundPort;
    QPushButton *sendButton;
};
