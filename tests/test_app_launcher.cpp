// SPDX-License-Identifier: GPL-3.0-or-later
#include <gio/gio.h>

#include "app_launcher_widget.h"

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <iostream>

namespace {
bool expect(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

GAppInfo *makeApplication(const char *name)
{
    GError *error = nullptr;
    GAppInfo *application = g_app_info_create_from_commandline(
        "/bin/true", name, G_APP_INFO_CREATE_NONE, &error);
    if (error != nullptr) {
        std::cerr << "Could not create fake desktop application: " << error->message << '\n';
        g_error_free(error);
    }
    return application;
}
}

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("LinWinTests"));
    QCoreApplication::setApplicationName(QStringLiteral("StartMenu"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QTemporaryDir settingsDirectory;
    if (!settingsDirectory.isValid()) {
        std::cerr << "FAIL: could not create isolated settings directory\n";
        return 1;
    }
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
    {
        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("launcher/pinnedApplications"),
                          QStringList{QStringLiteral("org.test.alpha")});
        settings.sync();
    }

    GAppInfo *alpha = makeApplication("Alpha");
    GAppInfo *beta = makeApplication("Beta");
    if (alpha == nullptr || beta == nullptr) {
        if (alpha != nullptr) g_object_unref(alpha);
        if (beta != nullptr) g_object_unref(beta);
        return 1;
    }

    QHash<QString, GAppInfo *> registeredApps{
        {QStringLiteral("org.test.alpha"), alpha},
        {QStringLiteral("org.test.beta"), beta},
    };
    AppLauncherWidget launcher(registeredApps);
    g_object_unref(alpha);
    g_object_unref(beta);

    auto *pinnedHeading = launcher.findChild<QLabel *>(QStringLiteral("pinnedAppsHeading"));
    auto *allAppsHeading = launcher.findChild<QLabel *>(QStringLiteral("allAppsHeading"));
    auto *pinned = launcher.findChild<QListWidget *>(QStringLiteral("pinnedApplications"));
    auto *allApps = launcher.findChild<QListWidget *>(QStringLiteral("applicationList"));
    auto *search = launcher.findChild<QLineEdit *>(QStringLiteral("applicationSearch"));
    auto *pinButton = launcher.findChild<QPushButton *>(QStringLiteral("pinApplicationButton"));

    bool passed = true;
    passed &= expect(pinnedHeading != nullptr && allAppsHeading != nullptr,
                     "Start must identify its Pinned and All apps sections");
    passed &= expect(pinned != nullptr && allApps != nullptr && search != nullptr,
                     "Start must expose separate pinned and searchable app lists");
    passed &= expect(pinned != nullptr && pinned->count() == 1
                         && pinned->item(0)->text() == QStringLiteral("Alpha"),
                     "Pinned section must show only the persisted pinned app");
    passed &= expect(allApps != nullptr && allApps->count() == 2
                         && allApps->item(0)->text() == QStringLiteral("Alpha")
                         && allApps->item(1)->text() == QStringLiteral("Beta"),
                     "All apps section must include every app in alphabetical order");

    if (search != nullptr && pinned != nullptr && allApps != nullptr) {
        search->setText(QStringLiteral("beta"));
        passed &= expect(pinned->isHidden(),
                         "Searching must replace the pinned section with a focused result list");
        passed &= expect(allAppsHeading != nullptr
                             && allAppsHeading->text() == QStringLiteral("Search results"),
                         "Search heading must describe the visible result list");
        passed &= expect(allApps->item(0)->isHidden() && !allApps->item(1)->isHidden(),
                         "Search must filter All apps by displayed app name");
        search->clear();
        passed &= expect(!pinned->isHidden() && allAppsHeading != nullptr
                             && allAppsHeading->text() == QStringLiteral("All apps"),
                         "Clearing search must restore both distinct sections");
    }

    if (pinButton != nullptr && allApps != nullptr && pinned != nullptr) {
        allApps->setCurrentRow(1);
        pinButton->click();
        passed &= expect(pinned->count() == 2
                             && pinned->item(0)->text() == QStringLiteral("Beta"),
                         "Pinning from All apps must add the selected item to the front of Pinned");
        passed &= expect(pinButton->text() == QStringLiteral("Unpin"),
                         "Selection should remain active and expose the unpin action after pinning");
        pinButton->click();
        passed &= expect(pinned->count() == 1
                             && pinned->item(0)->text() == QStringLiteral("Alpha"),
                         "Unpinning must remove only the selected app from Pinned");
    } else {
        passed &= expect(false, "Pin action must be available for selection tests");
    }

    return passed ? 0 : 1;
}
