// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QList>
#include <QPair>
#include <QStringList>
#include <QWidget>

typedef struct _GAppInfo GAppInfo;

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;

class AppLauncherWidget final : public QWidget {
    Q_OBJECT
public:
    explicit AppLauncherWidget(QWidget *parent = nullptr);
    AppLauncherWidget(const QHash<QString, GAppInfo *> &registeredApplications,
                      QWidget *parent = nullptr);
    ~AppLauncherWidget() override;
    void focusSearch();

private slots:
    void filterApplications(const QString &query);
    void launchSelectedApplication();
    void togglePinnedApplication();
    void updatePinButton();

private:
    void loadApplications();
    void refreshList();
    void savePinnedApplications() const;
    QListWidgetItem *selectedApplicationItem() const;
    void selectApplication(const QString &id);
    void appendApplicationItem(QListWidget *list, const QString &id, bool pinned);

    QLineEdit *searchField_ = nullptr;
    QLabel *pinnedHeading_ = nullptr;
    QLabel *allAppsHeading_ = nullptr;
    QListWidget *pinnedList_ = nullptr;
    QListWidget *applicationList_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QPushButton *pinButton_ = nullptr;
    QHash<QString, GAppInfo *> applications_;
    QStringList pinnedApplicationIds_;
};
