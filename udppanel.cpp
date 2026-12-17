#include "udppanel.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
constexpr int HostRole = Qt::UserRole + 1;
constexpr int PortRole = Qt::UserRole + 2;
}

UdpPanel::UdpPanel(QWidget *parent)
    : QWidget(parent),
      neighbors(new QComboBox(this)), host(new QLineEdit(QStringLiteral("127.0.0.1"), this)),
      remotePort(new QSpinBox(this)), message(new QLineEdit(this)),
      history(new QPlainTextEdit(this)), boundPort(new QLabel(tr("Локальный порт: не открыт"), this)),
      sendButton(new QPushButton(tr("Отправить"), this))
{
    auto *layout = new QVBoxLayout(this);
    auto *help = new QLabel(tr("UDP-обмен в локальной сети. Журнал тренировок не меняется. "
                              "Нажмите «Открыть порт и найти», затем выберите узел "
                              "или введите его IPv4 и порт вручную."), this);
    help->setWordWrap(true);
    layout->addWidget(help);
    auto *discoverButton = new QPushButton(tr("Открыть порт и найти"), this);
    auto *top = new QHBoxLayout;
    top->addWidget(discoverButton);
    top->addWidget(boundPort);
    top->addStretch();
    layout->addLayout(top);
    neighbors->addItem(tr("Ввести адрес вручную"));
    remotePort->setRange(1, 65535);
    remotePort->setValue(45454);
    auto *form = new QFormLayout;
    form->addRow(tr("Найденные узлы"), neighbors);
    form->addRow(tr("IPv4 получателя"), host);
    form->addRow(tr("Порт получателя"), remotePort);
    layout->addLayout(form);

    message->setPlaceholderText(tr("Короткое сообщение"));
    sendButton->setEnabled(false);
    auto *compose = new QHBoxLayout;
    compose->addWidget(message, 1);
    compose->addWidget(sendButton);
    layout->addLayout(compose);
    history->setReadOnly(true);
    history->setMaximumBlockCount(300);
    layout->addWidget(history, 1);

    connect(discoverButton, &QPushButton::clicked, this, &UdpPanel::discover);
    connect(sendButton, &QPushButton::clicked, this, &UdpPanel::send);
    connect(message, &QLineEdit::returnPressed, this, [this] {
        if (sendButton->isEnabled()) send();
    });
    connect(neighbors, &QComboBox::activated, this, [this](int index) {
        if (index <= 0) return;
        host->setText(neighbors->itemData(index, HostRole).toString());
        remotePort->setValue(neighbors->itemData(index, PortRole).toInt());
    });
    connect(&peer, &Peer::neighbor, this, [this](const QString &id, const QString &name,
                                                 const QHostAddress &address, quint16 port) {
        // Keep only a finite number of discovered endpoints in this UI.
        int index = neighbors->findData(id);
        if (index < 0) {
            if (neighbors->count() >= 129) return;
            neighbors->addItem(QString(), id);
            index = neighbors->count() - 1;
        }
        neighbors->setItemText(index, QStringLiteral("%1 (%2:%3)")
                               .arg(name.simplified(), address.toString()).arg(port));
        neighbors->setItemData(index, address.toString(), HostRole);
        neighbors->setItemData(index, port, PortRole);
    });
    connect(&peer, &Peer::left, this, [this](const QString &id) {
        const int index = neighbors->findData(id);
        if (index > 0) {
            if (neighbors->currentIndex() == index) neighbors->setCurrentIndex(0);
            neighbors->removeItem(index);
        }
    });
    connect(&peer, &Peer::incoming, this, [this](const QString &sender, const QString &text,
                                                 const QHostAddress &address, quint16 port) {
        history->appendPlainText(tr("Получено от %1 (%2:%3): %4")
                                 .arg(sender.simplified(), address.toString()).arg(port)
                                 .arg(text.simplified()));
    });
    connect(&peer, &Peer::feedback, this, &UdpPanel::showFeedback);
}

void UdpPanel::discover()
{
    if (peer.port() != 0) {
        peer.announce();
        return;
    }
    QString error;
    if (!peer.open(0, QStringLiteral("TrainingDiary"), error)) {
        history->appendPlainText(tr("Не удалось открыть локальный UDP-порт или порт "
                                    "поиска 45453: %1").arg(error));
        return;
    }
    boundPort->setText(tr("Локальный порт: %1").arg(peer.port()));
    sendButton->setEnabled(true);
}

void UdpPanel::send()
{
    const QHostAddress address(host->text().trimmed());
    if (address.protocol() != QAbstractSocket::IPv4Protocol || address == QHostAddress::AnyIPv4
            || address == QHostAddress::Broadcast || address.isMulticast()) {
        history->appendPlainText(tr("Укажите IPv4-адрес одного получателя."));
        return;
    }
    QString error;
    const auto port = static_cast<quint16>(remotePort->value());
    const QString text = message->text().trimmed();
    if (!peer.send(address, port, text, true, error)) {
        history->appendPlainText(tr("Ошибка отправки на %1:%2: %3").arg(address.toString())
                                 .arg(port).arg(error));
        return;
    }
    message->clear();
}

void UdpPanel::showFeedback(const QString &feedback)
{
    if (feedback.startsWith(QStringLiteral("[SEND] "))) {
        history->appendPlainText(tr("Отправлено на %1:%2 (ожидается подтверждение): %3")
                                 .arg(host->text().trimmed()).arg(remotePort->value())
                                 .arg(feedback.mid(7).simplified()));
    } else {
        history->appendPlainText(feedback);
    }
}
