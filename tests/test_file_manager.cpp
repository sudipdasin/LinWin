// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_manager_widget.h"
#include "file_search.h"

#include <QApplication>
#include <QDir>
#include <QCheckBox>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <iostream>

namespace {
bool expect(bool condition, const char *message)
{
    if (condition) return true;
    std::cerr << message << '\n';
    return false;
}
}

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("LinWin tests"));
    QCoreApplication::setApplicationName(QStringLiteral("file manager"));
    QTemporaryDir settingsDirectory;
    if (!settingsDirectory.isValid()) {
        std::cerr << "Could not create isolated settings directory\n";
        return 1;
    }
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
    QSettings settings;

    FileManagerWidget widget;
    auto *places = widget.findChild<QListWidget *>(QStringLiteral("filePlaces"));
    auto *pinButton = widget.findChild<QPushButton *>(QStringLiteral("pinCurrentFolderButton"));
    auto *search = widget.findChild<QLineEdit *>(QStringLiteral("fileSearch"));
    auto *model = widget.findChild<QFileSystemModel *>(QStringLiteral("fileSystemModel"));
    auto *homeSearch = widget.findChild<QCheckBox *>(QStringLiteral("searchHome"));
    bool passed = true;
    passed &= expect(places != nullptr && pinButton != nullptr,
                     "File Manager must expose the Quick access sidebar and pin button");
    passed &= expect(search != nullptr && model != nullptr,
                     "File Manager must expose the current-folder search and filesystem model");
    passed &= expect(homeSearch != nullptr,
                     "File Manager must expose a clearly scoped Home search option");
    if (!passed) return 1;

    const QString home = QFileInfo(QDir::homePath()).canonicalFilePath();
    bool hasHome = false;
    bool hasComputer = false;
    for (int i = 0; i < places->count(); ++i) {
        const QListWidgetItem *item = places->item(i);
        const QString path = item->data(Qt::UserRole).toString();
        hasHome = hasHome || path == home;
        hasComputer = hasComputer || path == QStringLiteral("/");
    }
    passed &= expect(hasHome, "Quick access must include the current user's Home folder");
    passed &= expect(hasComputer, "Devices must include a Computer root location");

    pinButton->click();
    settings.sync();
    const QStringList pinned = settings.value(QStringLiteral("files/pinnedFolders")).toStringList();
    passed &= expect(pinned.size() == 1, "Pin button must persist one current folder");
    bool foundPinnedHome = false;
    for (int i = 0; i < places->count(); ++i) {
        const QListWidgetItem *item = places->item(i);
        foundPinnedHome = foundPinnedHome
            || (item->data(Qt::UserRole + 1).toBool() && item->data(Qt::UserRole).toString() == home);
    }
    passed &= expect(foundPinnedHome, "A pinned standard folder must remain marked removable in Quick access");
    pinButton->click();
    settings.sync();
    passed &= expect(settings.value(QStringLiteral("files/pinnedFolders")).toStringList().isEmpty(),
                     "Pin button must remove a previously pinned folder");

    const QString folder = model->rootPath();
    search->setText(QStringLiteral("quarterly report"));
    passed &= expect(model->nameFilters() == QStringList{QStringLiteral("*quarterly report*")},
                     "Search should filter visible names in the current folder");
    passed &= expect(model->rootPath() == folder, "Search should not change the active folder");
    search->clear();
    passed &= expect(model->nameFilters().isEmpty(), "Clearing search should restore all folder names");

    QTemporaryDir searchRoot;
    passed &= expect(searchRoot.isValid(), "Recursive search fixture must be writable");
    const QString nested = QDir(searchRoot.path()).filePath(QStringLiteral("Documents/Reports"));
    passed &= expect(QDir().mkpath(nested), "Recursive search fixture folders must be created");
    const QString reportPath = QDir(nested).filePath(QStringLiteral("Annual Budget.txt"));
    QFile report(reportPath);
    passed &= expect(report.open(QIODevice::WriteOnly), "Recursive search fixture file must be created");
    report.write("fixture");
    report.close();
    QFile hidden(QDir(searchRoot.path()).filePath(QStringLiteral(".private-budget.txt")));
    passed &= expect(hidden.open(QIODevice::WriteOnly), "Hidden fixture file must be created");
    hidden.write("fixture");
    hidden.close();

    const FileSearchResult nestedMatch = searchFilesRecursively(searchRoot.path(), "budget");
    passed &= expect(nestedMatch.paths.contains(reportPath),
                     "Home search must find case-insensitive matches in nested visible folders");
    passed &= expect(!nestedMatch.paths.contains(hidden.fileName()),
                     "Home search must not include hidden paths by default");

    const FileSearchResult entryLimited = searchFilesRecursively(searchRoot.path(), "budget", nullptr, 1);
    passed &= expect(entryLimited.limitReached && entryLimited.entriesScanned <= 1,
                     "Recursive search must stop at its scanned-entry safety limit");
    const FileSearchResult depthLimited = searchFilesRecursively(searchRoot.path(), "budget", nullptr, 20000, 500, 0);
    passed &= expect(depthLimited.limitReached && depthLimited.paths.isEmpty(),
                     "Recursive search must report when its depth limit excludes nested folders");
    std::atomic_bool cancelSearch{true};
    const FileSearchResult cancelled = searchFilesRecursively(searchRoot.path(), "budget", &cancelSearch);
    passed &= expect(cancelled.cancelled && cancelled.entriesScanned == 0,
                     "Recursive search must honor cancellation before scanning starts");
    settings.clear();
    return passed ? 0 : 1;
}
