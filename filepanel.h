#pragma once
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeView>
#include <QVBoxLayout>
#include <QWidget>

class TrainingFiles final : public QWidget {
    QFileSystemModel *model = new QFileSystemModel(this);
    QTreeView *tree = new QTreeView(this);
    QLabel *info = new QLabel(this);
    QString root;

    void fail(const QString &details) {
        QMessageBox::warning(this, tr("Операция с файлом"), details);
    }
    static bool inside(const QString &p, const QString &base) {
        if (base.isEmpty() || p.isEmpty()) return false;
        if (p == base) return true;
        const QString relative = QDir(base).relativeFilePath(p);
        return !QDir::isAbsolutePath(relative) && relative != QStringLiteral("..")
            && !relative.startsWith(QStringLiteral("../"));
    }
    static bool protectedPath(const QString &path, bool protectAncestors = true) {
        for (auto location : {QStandardPaths::AppDataLocation, QStandardPaths::AppLocalDataLocation,
                              QStandardPaths::AppConfigLocation, QStandardPaths::CacheLocation}) {
            const QString raw = QStandardPaths::writableLocation(location);
            if (raw.isEmpty()) continue;
            const QString actual = QFileInfo(raw).canonicalFilePath();
            const QString storage = actual.isEmpty() ? QDir::cleanPath(raw) : actual;
            if (inside(path, storage) || (protectAncestors && inside(storage, path))) return true;
        }
        return false;
    }
    void showMeta(const QModelIndex &index) {
        const QFileInfo f = index.isValid() ? model->fileInfo(index) : QFileInfo();
        if (!f.exists() && !f.isSymLink()) { info->setText(root); return; }
        const auto size = f.isDir() ? tr("каталог") : tr("%1 Б").arg(f.size());
        info->setText(tr("%1\n%2 · изменён: %3 · права (Qt): %4")
            .arg(f.absoluteFilePath()).arg(size).arg(f.lastModified().toString(Qt::ISODate))
            .arg(int(f.permissions()), 0, 16));
    }
    void actions(const QPoint &point) {
        const QModelIndex index = tree->indexAt(point);
        if (!index.isValid() || root.isEmpty()) return;
        tree->setCurrentIndex(index);
        const QString source = model->filePath(index);
        QMenu menu(this);
        auto *copy = menu.addAction(tr("Копировать…"));
        auto *rename = menu.addAction(tr("Переименовать…"));
        auto *remove = menu.addAction(tr("Переместить в корзину…"));
        const QFileInfo initial(source);
        const bool editable = initial.exists() && !initial.isSymLink()
            && !protectedPath(initial.canonicalFilePath());
        copy->setEnabled(editable && initial.isFile());
        rename->setEnabled(editable);
        remove->setEnabled(editable);
        const auto *selected = menu.exec(tree->viewport()->mapToGlobal(point));
        if (!selected) return;

        auto sourceSafe = [&] {
            const QFileInfo f(source);
            const QString canonical = f.canonicalFilePath();
            return f.exists() && !f.isSymLink() && inside(canonical, root)
                && canonical != root && !protectedPath(canonical);
        };
        if (!sourceSafe()) {
            fail(tr("Объект не найден, защищён, является ссылкой или находится вне открытой папки.")); return;
        }
        const QFileInfo f(source);
        if (selected == copy) {
            const QString dest = QFileDialog::getSaveFileName(this, tr("Копировать в файл"),
                f.absolutePath(), QString(), nullptr, QFileDialog::DontConfirmOverwrite);
            if (dest.isEmpty()) return;
            const QFileInfo target(dest);
            const QString parent = QFileInfo(target.absolutePath()).canonicalFilePath();
            const QString full = QDir(parent).filePath(target.fileName());
            if (!sourceSafe() || !inside(parent, root) || protectedPath(full) || target.exists() || target.isSymLink()) {
                fail(tr("Выбери новое имя файла внутри открытой папки, вне хранилища приложения.")); return;
            }
            QFile src(source);
            if (!src.copy(dest)) fail(src.errorString());
        } else if (selected == rename) {
            bool ok = false;
            const auto name = QInputDialog::getText(this, tr("Переименовать"), tr("Новое имя:"),
                QLineEdit::Normal, f.fileName(), &ok).trimmed();
            if (!ok || name == f.fileName()) return;
            if (name.isEmpty() || name == QStringLiteral(".") || name == QStringLiteral("..")
                || name.contains('/') || name.contains(QChar(92))) {
                fail(tr("Укажи одно имя без разделителей пути.")); return;
            }
            QDir parent(f.absolutePath());
            const QFileInfo target(parent.filePath(name));
            const QString full = QDir(QFileInfo(parent.absolutePath()).canonicalFilePath()).filePath(name);
            if (!sourceSafe() || protectedPath(full) || target.exists() || target.isSymLink()
                || !parent.rename(f.fileName(), name))
                fail(tr("Имя занято или переименование недоступно."));
        } else if (selected == remove) {
            if (QMessageBox::question(this, tr("Переместить в корзину"),
                tr("Переместить в корзину %1?").arg(f.fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
            if (!sourceSafe()) { fail(tr("Объект больше недоступен.")); return; }
            QFile item(source);
            if (!item.moveToTrash()) fail(tr("Не удалось переместить в корзину: %1").arg(item.errorString()));
        }
    }
public:
    explicit TrainingFiles(QWidget *parent = nullptr) : QWidget(parent) {
        auto *layout = new QVBoxLayout(this);
        auto *open = new QPushButton(tr("Открыть папку…"), this);
        layout->addWidget(open);
        layout->addWidget(tree, 1);
        layout->addWidget(info);
        info->setWordWrap(true);
        info->setTextFormat(Qt::PlainText);
        info->setText(tr("Выбери папку с файлами тренировок."));
        model->setReadOnly(true);
        tree->setModel(model);
        tree->setEnabled(false);
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(open, &QPushButton::clicked, this, [this] {
            const auto dir = QFileDialog::getExistingDirectory(this, tr("Папка с файлами тренировок"),
                root.isEmpty() ? QDir::homePath() : root);
            if (dir.isEmpty()) return;
            const auto chosen = QFileInfo(dir).canonicalFilePath();
            if (chosen.isEmpty() || protectedPath(chosen, false)) {
                fail(tr("Папка недоступна или используется как хранилище приложения.")); return;
            }
            const auto index = model->setRootPath(chosen);
            if (!index.isValid()) { fail(tr("Не удалось открыть папку.")); return; }
            root = chosen;
            tree->setRootIndex(index);
            tree->setEnabled(true);
            showMeta({});
        });
        connect(tree->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex &index, const QModelIndex &) { showMeta(index); });
        connect(tree, &QTreeView::customContextMenuRequested, this, [this](const QPoint &point) { actions(point); });
    }
};
