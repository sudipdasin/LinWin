// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QWidget>
#include <QStringList>

#include <atomic>
#include <memory>

class QFileSystemModel;
class QCheckBox;
class QListWidget;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QTreeView;

class FileManagerWidget final : public QWidget {
    Q_OBJECT
public:
    explicit FileManagerWidget(QWidget *parent = nullptr);
    ~FileManagerWidget() override;

private:
    QStringList selectedPaths() const;
    void navigateTo(const QString &path, bool remember = true);
    void navigateBack();
    void updateSearchMode();
    void startHomeSearch();
    void cancelHomeSearch();
    void showHomeSearchResults(const QString &query, const QStringList &paths,
                               qsizetype entriesScanned, bool limitReached);
    void updateSelectionStatus();
    void createFolder();
    void renameSelected();
    void copySelected(bool cut);
    void pasteClipboard();
    void moveToTrash();
    void createShortcut();
    void populatePlaces();
    void togglePinnedFolder();
    void showPlacesContextMenu(const QPoint &position);
    void showContextMenu(const QPoint &position);

    QFileSystemModel *model_ = nullptr;
    QListWidget *places_ = nullptr;
    QListWidget *searchResults_ = nullptr;
    QStackedWidget *fileContent_ = nullptr;
    QTreeView *view_ = nullptr;
    QLineEdit *location_ = nullptr;
    QLineEdit *search_ = nullptr;
    QCheckBox *searchHome_ = nullptr;
    QLabel *status_ = nullptr;
    QPushButton *backButton_ = nullptr;
    QPushButton *pinFolderButton_ = nullptr;
    QTimer *searchDebounce_ = nullptr;
    std::shared_ptr<std::atomic_bool> searchCancelled_;
    quint64 searchGeneration_ = 0;
    QString currentPath_;
    QStringList visitedPaths_;
    qsizetype visitedPathIndex_ = -1;
};
