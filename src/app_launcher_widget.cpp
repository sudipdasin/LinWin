// SPDX-License-Identifier: GPL-3.0-or-later
#include <gio/gio.h>

#include "app_launcher_widget.h"

#include <QAbstractItemView>
#include <QCollator>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QSize>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>

namespace {
const QString kPinnedAppsSetting = QStringLiteral("launcher/pinnedApplications");

QString appName(GAppInfo *appInfo)
{
    const gchar *name = g_app_info_get_display_name(appInfo);
    if (name == nullptr || *name == '\0') {
        name = g_app_info_get_name(appInfo);
    }
    return name != nullptr ? QString::fromUtf8(name) : QObject::tr("Unnamed application");
}

QString appDescription(GAppInfo *appInfo)
{
    const gchar *description = g_app_info_get_description(appInfo);
    return description != nullptr ? QString::fromUtf8(description) : QString();
}

QIcon appIcon(GAppInfo *appInfo)
{
    GIcon *icon = g_app_info_get_icon(appInfo);
    if (icon != nullptr && G_IS_THEMED_ICON(icon)) {
        const gchar *const *names = g_themed_icon_get_names(G_THEMED_ICON(icon));
        for (int index = 0; names != nullptr && names[index] != nullptr; ++index) {
            const QIcon candidate = QIcon::fromTheme(QString::fromUtf8(names[index]));
            if (!candidate.isNull()) {
                return candidate;
            }
        }
    }
    if (icon != nullptr && G_IS_FILE_ICON(icon)) {
        GFile *file = g_file_icon_get_file(G_FILE_ICON(icon));
        gchar *path = file != nullptr ? g_file_get_path(file) : nullptr;
        if (path != nullptr) {
            const QIcon fileIcon(QString::fromUtf8(path));
            g_free(path);
            if (!fileIcon.isNull()) {
                return fileIcon;
            }
        }
    }
    return QIcon::fromTheme(QStringLiteral("application-x-executable"));
}
}

AppLauncherWidget::AppLauncherWidget(QWidget *parent)
    : AppLauncherWidget(QHash<QString, GAppInfo *>{}, parent)
{
}

AppLauncherWidget::AppLauncherWidget(const QHash<QString, GAppInfo *> &registeredApplications,
                                     QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 28);
    layout->setSpacing(14);

    auto *title = new QLabel(tr("Start"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    auto *description = new QLabel(
        tr("Find and open applications installed on this computer. Pin the ones you use most."), this);
    description->setObjectName(QStringLiteral("intro"));
    description->setWordWrap(true);

    searchField_ = new QLineEdit(this);
    searchField_->setObjectName(QStringLiteral("applicationSearch"));
    searchField_->setPlaceholderText(tr("Search apps by name or description"));
    searchField_->setClearButtonEnabled(true);

    pinnedHeading_ = new QLabel(tr("Pinned"), this);
    pinnedHeading_->setObjectName(QStringLiteral("pinnedAppsHeading"));
    pinnedList_ = new QListWidget(this);
    pinnedList_->setObjectName(QStringLiteral("pinnedApplications"));
    pinnedList_->setSelectionMode(QAbstractItemView::SingleSelection);
    pinnedList_->setUniformItemSizes(true);
    pinnedList_->setViewMode(QListView::IconMode);
    pinnedList_->setFlow(QListView::LeftToRight);
    pinnedList_->setWrapping(true);
    pinnedList_->setResizeMode(QListView::Adjust);
    pinnedList_->setMovement(QListView::Static);
    pinnedList_->setGridSize(QSize(100, 82));
    pinnedList_->setIconSize(QSize(36, 36));
    pinnedList_->setWordWrap(true);
    pinnedList_->setSpacing(2);
    pinnedList_->setMaximumHeight(172);

    allAppsHeading_ = new QLabel(tr("All apps"), this);
    allAppsHeading_->setObjectName(QStringLiteral("allAppsHeading"));

    applicationList_ = new QListWidget(this);
    applicationList_->setObjectName(QStringLiteral("applicationList"));
    applicationList_->setSelectionMode(QAbstractItemView::SingleSelection);
    applicationList_->setUniformItemSizes(true);
    applicationList_->setViewMode(QListView::IconMode);
    applicationList_->setFlow(QListView::LeftToRight);
    applicationList_->setWrapping(true);
    applicationList_->setResizeMode(QListView::Adjust);
    applicationList_->setMovement(QListView::Static);
    applicationList_->setGridSize(QSize(108, 88));
    applicationList_->setIconSize(QSize(40, 40));
    applicationList_->setWordWrap(true);
    applicationList_->setSpacing(4);

    auto *actions = new QHBoxLayout;
    auto *openButton = new QPushButton(tr("Open"), this);
    pinButton_ = new QPushButton(tr("Pin"), this);
    openButton->setObjectName(QStringLiteral("primaryAction"));
    pinButton_->setObjectName(QStringLiteral("pinApplicationButton"));
    actions->addWidget(openButton);
    actions->addWidget(pinButton_);
    actions->addStretch();

    statusLabel_ = new QLabel(this);
    statusLabel_->setObjectName(QStringLiteral("launcherStatus"));
    statusLabel_->setWordWrap(true);

    layout->addWidget(title);
    layout->addWidget(description);
    layout->addWidget(searchField_);
    layout->addWidget(pinnedHeading_);
    layout->addWidget(pinnedList_);
    layout->addWidget(allAppsHeading_);
    layout->addWidget(applicationList_, 1);
    layout->addLayout(actions);
    layout->addWidget(statusLabel_);

    QSettings settings;
    pinnedApplicationIds_ = settings.value(kPinnedAppsSetting).toStringList();
    if (registeredApplications.isEmpty()) {
        loadApplications();
    } else {
        for (auto it = registeredApplications.cbegin(); it != registeredApplications.cend(); ++it) {
            if (!it.key().isEmpty() && it.value() != nullptr) {
                applications_.insert(it.key(), G_APP_INFO(g_object_ref(it.value())));
            }
        }
    }
    refreshList();

    connect(searchField_, &QLineEdit::textChanged,
            this, &AppLauncherWidget::filterApplications);
    connect(openButton, &QPushButton::clicked,
            this, &AppLauncherWidget::launchSelectedApplication);
    connect(pinButton_, &QPushButton::clicked,
            this, &AppLauncherWidget::togglePinnedApplication);
    connect(applicationList_, &QListWidget::itemActivated,
            this, [this](QListWidgetItem *) { launchSelectedApplication(); });
    connect(pinnedList_, &QListWidget::itemActivated,
            this, [this](QListWidgetItem *) { launchSelectedApplication(); });
    connect(applicationList_, &QListWidget::currentRowChanged,
            this, [this](int row) {
                if (row >= 0) {
                    pinnedList_->setCurrentRow(-1);
                }
                updatePinButton();
            });
    connect(pinnedList_, &QListWidget::currentRowChanged,
            this, [this](int row) {
                if (row >= 0) {
                    applicationList_->setCurrentRow(-1);
                }
                updatePinButton();
            });
    connect(searchField_, &QLineEdit::returnPressed,
            this, [this]() {
                if (selectedApplicationItem() == nullptr) {
                    for (int row = 0; row < applicationList_->count(); ++row) {
                        if (!applicationList_->item(row)->isHidden()) {
                            applicationList_->setCurrentRow(row);
                            break;
                        }
                    }
                }
                launchSelectedApplication();
            });

    updatePinButton();
}

AppLauncherWidget::~AppLauncherWidget()
{
    for (GAppInfo *appInfo : applications_) {
        g_object_unref(appInfo);
    }
}

void AppLauncherWidget::focusSearch()
{
    searchField_->clear();
    searchField_->setFocus(Qt::OtherFocusReason);
}

void AppLauncherWidget::loadApplications()
{
    GList *registeredApps = g_app_info_get_all();
    for (GList *node = registeredApps; node != nullptr; node = node->next) {
        auto *appInfo = G_APP_INFO(node->data);
        const gchar *id = g_app_info_get_id(appInfo);
        if (!g_app_info_should_show(appInfo) || id == nullptr || *id == '\0') {
            continue;
        }

        const QString appId = QString::fromUtf8(id);
        if (!applications_.contains(appId)) {
            applications_.insert(appId, G_APP_INFO(g_object_ref(appInfo)));
        }
    }
    g_list_free_full(registeredApps, g_object_unref);
}

void AppLauncherWidget::refreshList()
{
    applicationList_->clear();
    pinnedList_->clear();

    QStringList ids = applications_.keys();
    QCollator collator;
    std::sort(ids.begin(), ids.end(), [this, &collator](const QString &left, const QString &right) {
        return collator.compare(appName(applications_.value(left)), appName(applications_.value(right))) < 0;
    });

    for (const QString &id : ids) {
        appendApplicationItem(applicationList_, id, pinnedApplicationIds_.contains(id));
    }
    for (const QString &id : pinnedApplicationIds_) {
        if (applications_.contains(id)) {
            appendApplicationItem(pinnedList_, id, true);
        }
    }

    filterApplications(searchField_->text());
    updatePinButton();
    if (applications_.isEmpty()) {
        statusLabel_->setText(tr("No installed applications were found in the desktop application registry."));
    } else {
        statusLabel_->setText(tr("%1 applications found. Double-click an app or select it and choose Open.")
                                  .arg(static_cast<qlonglong>(applications_.size())));
    }
}

void AppLauncherWidget::filterApplications(const QString &query)
{
    const QString needle = query.trimmed();
    const bool searching = !needle.isEmpty();
    const bool hasPinnedApps = pinnedList_->count() > 0;
    pinnedHeading_->setVisible(!searching && hasPinnedApps);
    pinnedList_->setVisible(!searching && hasPinnedApps);
    allAppsHeading_->setText(searching ? tr("Search results") : tr("All apps"));

    int visibleCount = 0;
    for (int row = 0; row < applicationList_->count(); ++row) {
        auto *item = applicationList_->item(row);
        const QString searchable = item->text() + QLatin1Char(' ') + item->toolTip();
        const bool matches = needle.isEmpty() || searchable.contains(needle, Qt::CaseInsensitive);
        item->setHidden(!matches);
        if (matches) {
            ++visibleCount;
        }
    }

    if (applicationList_->currentItem() != nullptr && applicationList_->currentItem()->isHidden()) {
        applicationList_->setCurrentRow(-1);
    }
    if (searching && pinnedList_->currentItem() != nullptr) {
        pinnedList_->setCurrentRow(-1);
    }

    if (!needle.isEmpty() && visibleCount == 0) {
        statusLabel_->setText(tr("No apps match “%1”. Check the spelling or clear the search.").arg(needle));
    } else if (!applications_.isEmpty()) {
        statusLabel_->setText(tr("%1 apps shown. Use the arrow keys and Enter to open one.")
                                  .arg(static_cast<qlonglong>(visibleCount)));
    }
}

void AppLauncherWidget::launchSelectedApplication()
{
    QListWidgetItem *item = selectedApplicationItem();
    if (item == nullptr) {
        statusLabel_->setText(tr("Select an app to open."));
        return;
    }

    const QString appId = item->data(Qt::UserRole).toString();
    GAppInfo *appInfo = applications_.value(appId, nullptr);
    if (appInfo == nullptr) {
        statusLabel_->setText(tr("This app is no longer available. Refresh the application list after installing apps."));
        return;
    }

    GAppLaunchContext *launchContext = g_app_launch_context_new();
    GError *error = nullptr;
    const gboolean launched = g_app_info_launch(appInfo, nullptr, launchContext, &error);
    g_object_unref(launchContext);
    if (!launched) {
        const QString message = error != nullptr
            ? QString::fromUtf8(error->message)
            : tr("The desktop did not provide more information.");
        statusLabel_->setText(tr("Could not open %1: %2").arg(appName(appInfo), message));
        if (error != nullptr) {
            g_error_free(error);
        }
        return;
    }

    statusLabel_->setText(tr("Opening %1…").arg(appName(appInfo)));
}

void AppLauncherWidget::togglePinnedApplication()
{
    QListWidgetItem *item = selectedApplicationItem();
    if (item == nullptr) {
        statusLabel_->setText(tr("Select an app to pin or unpin."));
        return;
    }

    const QString id = item->data(Qt::UserRole).toString();
    const bool wasPinned = pinnedApplicationIds_.contains(id);
    if (wasPinned) {
        pinnedApplicationIds_.removeAll(id);
    } else {
        pinnedApplicationIds_.prepend(id);
    }
    savePinnedApplications();
    refreshList();
    statusLabel_->setText(wasPinned ? tr("Removed from Pinned apps.") : tr("Pinned app to Start."));
    selectApplication(id);
}

void AppLauncherWidget::updatePinButton()
{
    const QListWidgetItem *item = selectedApplicationItem();
    const bool pinned = item != nullptr && pinnedApplicationIds_.contains(item->data(Qt::UserRole).toString());
    pinButton_->setText(pinned ? tr("Unpin") : tr("Pin"));
    pinButton_->setEnabled(item != nullptr);
}

void AppLauncherWidget::savePinnedApplications() const
{
    QSettings settings;
    settings.setValue(kPinnedAppsSetting, pinnedApplicationIds_);
}

QListWidgetItem *AppLauncherWidget::selectedApplicationItem() const
{
    if (pinnedList_->currentItem() != nullptr) {
        return pinnedList_->currentItem();
    }
    return applicationList_->currentItem();
}

void AppLauncherWidget::selectApplication(const QString &id)
{
    for (int row = 0; row < pinnedList_->count(); ++row) {
        if (pinnedList_->item(row)->data(Qt::UserRole).toString() == id) {
            pinnedList_->setCurrentRow(row);
            return;
        }
    }
    for (int row = 0; row < applicationList_->count(); ++row) {
        if (applicationList_->item(row)->data(Qt::UserRole).toString() == id) {
            applicationList_->setCurrentRow(row);
            return;
        }
    }
}

void AppLauncherWidget::appendApplicationItem(QListWidget *list, const QString &id, bool pinned)
{
    GAppInfo *appInfo = applications_.value(id);
    auto *item = new QListWidgetItem(appIcon(appInfo), appName(appInfo), list);
    item->setData(Qt::UserRole, id);
    const QString description = appDescription(appInfo);
    const QString detail = description.isEmpty() ? appName(appInfo) : description;
    item->setToolTip(pinned ? tr("Pinned · %1").arg(detail) : detail);
    item->setData(Qt::UserRole + 1, pinned);
}
