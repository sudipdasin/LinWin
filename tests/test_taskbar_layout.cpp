// SPDX-License-Identifier: GPL-3.0-or-later
#include "main_window.h"
#include "desktop_surface.h"
#include "settings_hub_widget.h"
#include "snap_controller.h"
#include "workspace_state.h"

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStackedWidget>
#include <QDebug>
#include <cstdio>
#include <QLabel>
#include <QFrame>
#include <QListWidget>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QLineEdit>
#include <QComboBox>
#include <QDir>
#include <QPixmap>
#include <QDialog>
#include <QMessageBox>
#include <QAbstractButton>
#include <QToolButton>
#include <QShortcut>
#include <QTimer>
#include <QProgressBar>
#include "shell_icons.h"
#include <QCheckBox>
#include <QCalendarWidget>
#include <QTableView>
#include <QHeaderView>
#include <QImage>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QFile>
#include <QStandardPaths>
#include "weather_widget.h"
#include "pinned_tile_delegate.h"
#include "desktop_view.h"
#include "appearance_library_page.h"
#include "desktop_status_widget.h"

namespace {
bool require(bool condition, const char *message)
{
    if (condition) return true;
    qCritical() << message;
    return false;
}
}

int main(int argc, char **argv)
{
    const auto workspaces = parseWorkspaceList(
        QStringLiteral("0 * DG: 1920x1080  VP: 0,0  WA: 0,0 1920x1040  N/A Main\n"
                       "1 - DG: 1920x1080  VP: 0,0  WA: 0,0 1920x1040  N/A Research\n"
                       "malformed desktop row\n"));
    if (!require(workspaces.size() == 2 && workspaces.at(0).index == 0
                     && workspaces.at(0).name == QStringLiteral("Main") && workspaces.at(0).current
                     && workspaces.at(1).index == 1
                     && workspaces.at(1).name == QStringLiteral("Research")
                     && !workspaces.at(1).current,
                 "Workspace parsing should preserve names, indexes, and the active desktop.")) return 1;
    const auto unnamedWorkspace = parseWorkspaceList(
        QStringLiteral("2 - DG: 1920x1080  VP: 0,0  WA: 0,0 1920x1040\n"));
    if (!require(unnamedWorkspace.size() == 1
                     && unnamedWorkspace.first().name == QStringLiteral("Desktop 3"),
                 "Unnamed workspaces should receive a friendly numbered label.")) return 1;

    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("LinWinTests"));
    QCoreApplication::setApplicationName(QStringLiteral("ResponsiveTaskbar"));
    QSettings settings;
    settings.clear();
    settings.setValue(QStringLiteral("appearance/theme"), QStringLiteral("neon"));
    settings.setValue(QStringLiteral("appearance/independentWindows"), false);
    settings.setValue(QStringLiteral("components/start-menu"), true);
    settings.setValue(QStringLiteral("components/files"), true);
    settings.setValue(QStringLiteral("components/task-manager"), true);
    settings.setValue(QStringLiteral("components/clipboard"), true);

    // Isolated, harmless installed-app registry entries for real launch/filter tests.
    QTemporaryDir appRegistry;
    if(!require(appRegistry.isValid(),"App fixture registry must exist."))return 1;
    qputenv("XDG_DATA_HOME",appRegistry.path().toLocal8Bit());
    if(!QDir(appRegistry.path()).mkpath("applications"))return 1;
    for(const QString &suffix:{QStringLiteral("alpha"),QStringLiteral("beta")}){
        QFile desktop(appRegistry.filePath("applications/linwin-regression-"+suffix+".desktop"));
        if(!desktop.open(QIODevice::WriteOnly))return 1;
        const QByteArray body="[Desktop Entry]\nType=Application\nName=LinWin Regression "+suffix.toUtf8()+"\nComment=Harmless fixture\nExec=/bin/true\nCategories=Utility;\n";
        if(desktop.write(body)!=body.size())return 1;
    }
    settings.setValue("launcher/pinnedApplications",QStringList{"linwin-regression-alpha.desktop"});
    std::fprintf(stderr, "TRACE taskbar: entering primary overlay constructor\n"); std::fflush(stderr);
    MainWindow window(true, false);
    std::fprintf(stderr, "TRACE taskbar: primary overlay constructed\n"); std::fflush(stderr);
    window.show();
    window.resize(1180, 760);
    app.processEvents();

    auto *more = window.findChild<QPushButton *>(QStringLiteral("taskbarOverflowButton"));
    auto *workspaceButton = window.findChild<QPushButton *>(QStringLiteral("workspaceButton"));
    auto *desktopButton = window.findChild<QPushButton *>(QStringLiteral("desktopButton"));
    QPushButton *clipboard = nullptr;
    QPushButton *settingsButton = nullptr;
    for (auto *button : window.findChildren<QPushButton *>()) {
        if (button->objectName()!=QStringLiteral("navigationButton")) continue;
        if (button->text() == QStringLiteral("Clipboard")) clipboard = button;
        if (button->text() == QStringLiteral("Settings")) settingsButton = button;
    }
    auto *returnDesktop = window.findChild<QPushButton *>(QStringLiteral("returnDesktopButton"));
    auto *closeLinWin = window.findChild<QPushButton *>(QStringLiteral("closeLinWinButton"));
    auto *switcher = window.findChild<QScrollArea *>(QStringLiteral("windowSwitcher"));
    auto *systemStatus = window.findChild<QLabel *>(QStringLiteral("panelStatus"));
    auto *taskbar = window.findChild<QFrame *>(QStringLiteral("taskbar"));
    auto *clock = window.findChild<QLabel *>(QStringLiteral("panelClock"));
    auto *pages = window.findChild<QStackedWidget *>(QStringLiteral("shellPages"));

    auto *desktopCanvas = window.findChild<QWidget *>(QStringLiteral("windowsDesktop"));
    auto *surface = static_cast<DesktopSurface *>(desktopCanvas);
    if (!require(surface != nullptr, "Desktop visual surface should exist.")) return 1;
    surface->setEffectsEnabled(false);
    surface->setGpuPreferred(false);
    if (!require(!surface->effectsEnabled() && !surface->gpuPreferred(), "Desktop effects and OpenGL should be independently disableable.")) return 1;
    if (!require(more && workspaceButton && desktopButton && clipboard && settingsButton && returnDesktop && closeLinWin
                     && switcher && systemStatus && pages && desktopCanvas
                     && taskbar && clock,
                 "Expected taskbar controls were not created.")) return 1;
    if (!require(window.windowFlags().testFlag(Qt::FramelessWindowHint),
                 "The desktop overlay should hide the native window frame.")) return 1;
    if (!require(more->isHidden() && workspaceButton->isVisible() && desktopButton->isVisible()
                     && clipboard->isVisible() && settingsButton->isVisible()
                     && returnDesktop->isVisible() && closeLinWin->isVisible()
                     && switcher->isVisible() && systemStatus->isVisible(),
                 "Wide taskbar should show its full navigation and window details.")) return 1;

    auto *desktopIcons = window.findChild<QListWidget *>(QStringLiteral("desktopIcons"));
    if (!require(desktopIcons && desktopIcons->count() >= 4 && desktopIcons->item(0)->text()==QStringLiteral("This PC")
                     && desktopIcons->item(1)->text()==QStringLiteral("Home") && desktopIcons->item(2)->text()==QStringLiteral("Trash")
                     && desktopIcons->item(3)->text()==QStringLiteral("Network")
                     && desktopIcons->viewMode() == QListView::IconMode
                     && desktopIcons->selectionMode() == QAbstractItemView::ExtendedSelection,
                 "Desktop should present selectable workspace icons.")) return 1;
    for(int i=0;i<4;++i)if(!require(!desktopIcons->item(i)->icon().pixmap(44,44).isNull(),"Native place icon artwork must exist."))return 1;
    QStyleOptionViewItem tileOption;
    const auto size=desktopIcons->itemDelegate()->sizeHint(tileOption,desktopIcons->model()->index(0,0));
    if(!require(size.width()>=110&&size.height()>=108,"Desktop delegates must allocate the full grid cell, not the default text-sized rectangle."))return 1;
    QMenu viewMenu;LinWinDesktopView::menu(viewMenu,desktopIcons,[]{});
    auto *view=viewMenu.actions().first()->menu();
    if(!require(view&&view->actions().size()>=5,"Desktop View menu must expose icon sizes and visibility."))return 1;
    view->actions().first()->trigger();app.processEvents();
    if(!require(desktopIcons->iconSize()==QSize(64,64)&&settings.value("desktop/iconSize").toInt()==64,"Large icons must resize the actual list and persist."))return 1;
    view->actions().last()->trigger();app.processEvents();
    if(!require(desktopIcons->item(0)->isHidden()&&desktopIcons->isVisible(),"Hide icons must preserve the desktop context surface."))return 1;
    view->actions().last()->trigger();view->actions().at(1)->trigger();app.processEvents();
    if(!require(!desktopIcons->item(0)->isHidden()&&desktopIcons->iconSize()==QSize(44,44),"Desktop View must restore visible medium icons."))return 1;
    desktopIcons->setCurrentRow(0);
    if (!require(pages->currentIndex() == 0, "Selecting an icon must not open it.")) return 1;
    desktopIcons->itemDoubleClicked(desktopIcons->item(0));
    if (!require(pages->currentIndex() == 1, "Double-clicking Files must open Files.")) return 1;
    desktopButton->click();
    if (!require(pages->currentIndex() == 0, "Desktop button must return to the workspace.")) return 1;

    auto *start = window.findChild<QPushButton *>(QStringLiteral("startButton"));
    auto *menu = window.findChild<QWidget *>(QStringLiteral("startMenuPanel"));
    auto *search = window.findChild<QLineEdit *>(QStringLiteral("applicationSearch"));
    if (!require(start && menu && search, "Start controls must exist.")) return 1;
    start->click();
    if (!require(start->isChecked() && menu->isVisible(), "Start must open the menu.")) return 1;
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(search, &escape);
    if (!require(!start->isChecked() && menu->isHidden(), "Escape in search must dismiss Start.")) return 1;
    start->click();
    QMouseEvent outside(QEvent::MouseButtonPress, QPointF(1, 1), QPointF(1, 1),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(desktopCanvas, &outside);
    if (!require(!start->isChecked() && menu->isHidden(), "A desktop click must dismiss Start.")) return 1;

    start->click();
    auto *recent=window.findChild<QListWidget *>(QStringLiteral("recentDocuments"));
    auto *toggle=window.findChild<QCheckBox *>(QStringLiteral("linwinRecentToggle"));
    auto *quickFiles=window.findChild<QPushButton *>(QStringLiteral("linwinStartTool_1"));
    if (!require(recent && toggle && quickFiles && recent->isVisible(), "Start must expose recent documents and quick navigation.")) return 1;
    toggle->setChecked(false);
    if (!require(recent->isHidden() && !settings.value(QStringLiteral("launcher/showRecent")).toBool(), "Recent privacy toggle must persist and hide the list.")) return 1;
    bool hiddenHeading=false;for(auto *label:menu->findChildren<QLabel *>())if(label->text()=="Recent documents"&&label->isHidden())hiddenHeading=true;
    if(!require(hiddenHeading,"Disabled recent documents must hide the section heading too."))return 1;
    toggle->setChecked(true);
    quickFiles->click();
    if (!require(pages->currentIndex()==1 && menu->isHidden(), "Start Files action must open Files and dismiss Start.")) return 1;
    desktopButton->click();
    // Verify the original icon family and accessible native metric cards.
    for (auto glyph : {LinWinVisual::Glyph::Files,LinWinVisual::Glyph::Tasks,LinWinVisual::Glyph::Settings,LinWinVisual::Glyph::Clipboard,LinWinVisual::Glyph::Desktop,LinWinVisual::Glyph::Search,LinWinVisual::Glyph::Snap,LinWinVisual::Glyph::More}) {
        const auto icon=LinWinVisual::shellIcon(glyph);
        if (!require(!icon.isNull() && icon.availableSizes().size()==4 && !icon.pixmap(48,48).isNull(),
                     "Every shell glyph must supply four native raster sizes.")) return 1;
    }
    for (int index=0;index<3;++index) {
        auto *bar=window.findChild<QProgressBar *>(QStringLiteral("linwinMetricBar_%1").arg(index));
        if (!require(bar && bar->minimum()==0 && bar->maximum()==100 && !bar->accessibleName().isEmpty(),
                     "Live metric bars must be bounded and accessible.")) return 1;
    }
    // Check actual desktop pixels, not merely the preference store.
    auto *hub=window.findChild<SettingsHubWidget *>();
    if(!require(hub,"Integrated Settings hub must exist."))return 1;
    settings.setValue("background/mode","solid");settings.setValue("background/color","#563812");
    surface->reloadBackground();app.processEvents();
    auto custom=surface->grab().toImage();
    if(!require(surface->backgroundMode()=="solid" && custom.pixelColor(custom.width()/2,custom.height()/2)==QColor("#563812"),
                "Desktop must paint a user-selected solid background without a forced logo."))return 1;
    surface->setTheme("minimal");app.processEvents();
    if(!require(surface->backgroundMode()=="solid"&&surface->grab().toImage().pixelColor(custom.width()/2,custom.height()/2)==QColor("#563812"),
                "Theme switching must preserve user background."))return 1;
    settings.setValue("background/mode","theme");surface->reloadBackground();surface->setTheme("neon");
    // Test live theme switching, including widget and rendering policy.
    // Capture the real visual effects with the deterministic CPU fallback in offscreen tests.
    surface->setEffectsEnabled(true);
    surface->setGpuPreferred(false);
    auto *themes = window.findChild<QComboBox *>(QStringLiteral("linwinThemeSelector"));
    auto *widgets = window.findChild<QWidget *>(QStringLiteral("neonWidgets"));
    if (!require(themes && themes->count() == 7 && widgets && widgets->isVisible(),
                 "Neon must show widgets on a sufficiently large desktop.")) return 1;
    const QString evidence = qEnvironmentVariable("LINWIN_VISUAL_EVIDENCE_DIR");
    if (!evidence.isEmpty() && !QDir().mkpath(evidence)) return 1;
    auto *paletteShortcut=window.findChild<QShortcut *>(QStringLiteral("linwinCommandPaletteShortcut"));
    if(!require(paletteShortcut,"Command palette shortcut must exist.")) return 1;
    bool paletteOk=false;
    QTimer::singleShot(0,&window,[&]{
        auto *palette=window.findChild<QDialog *>(QStringLiteral("linwinCommandPalette"));
        auto *search=palette?palette->findChild<QLineEdit *>(QStringLiteral("linwinCommandSearch")):nullptr;
        auto *results=palette?palette->findChild<QListWidget *>(QStringLiteral("linwinCommandResults")):nullptr;
        if(search && results) {
            search->setText(QStringLiteral("impossible-unmatched-query"));
            paletteOk=results->count()==0;
            QMetaObject::invokeMethod(search,"returnPressed",Qt::DirectConnection);
            search->setText(QStringLiteral("theme minimal"));
            paletteOk=paletteOk && results->count()==1 && results->currentItem()!=nullptr;
            if(paletteOk && !evidence.isEmpty()) paletteOk=palette->grab().save(QDir(evidence).filePath(QStringLiteral("native-command-palette.png")));
            if(paletteOk) QMetaObject::invokeMethod(search,"returnPressed",Qt::DirectConnection);
            else palette->reject();
        } else if(palette) palette->reject(); else QApplication::closeAllWindows();
    });
    QMetaObject::invokeMethod(paletteShortcut,"activated",Qt::DirectConnection);
    if(!require(paletteOk && themes->currentData().toString()==QStringLiteral("minimal"),"Palette must filter and execute the selected theme.")) return 1;
    themes->setCurrentIndex(themes->findData(QStringLiteral("neon")));
    auto *quickShortcut=window.findChild<QShortcut *>(QStringLiteral("linwinQuickControlsShortcut"));
    if (!require(quickShortcut,"Quick controls shortcut must exist.")) return 1;
    bool quickOk=false;
    QTimer::singleShot(0,&window,[&]{
        auto *panel=window.findChild<QDialog *>(QStringLiteral("linwinQuickControls"));
        auto *choice=panel?panel->findChild<QComboBox *>(QStringLiteral("linwinQuickTheme")):nullptr;
        auto *effects=panel?panel->findChild<QCheckBox *>(QStringLiteral("linwinQuickEffects")):nullptr;
        auto *previews=panel?panel->findChild<QCheckBox *>(QStringLiteral("linwinQuickPreviews")):nullptr;
        if(choice && effects && previews) {
            choice->setCurrentIndex(choice->findData(QStringLiteral("minimal")));
            quickOk=!effects->isEnabled() && themes->currentData().toString()==QStringLiteral("minimal") && !surface->effectsEnabled();
            choice->setCurrentIndex(choice->findData(QStringLiteral("neon")));
            previews->setChecked(false);
            quickOk=quickOk && !settings.value(QStringLiteral("appearance/taskViewPreviews")).toBool();
            previews->setChecked(true);
            if(quickOk && !evidence.isEmpty()) quickOk=panel->grab().save(QDir(evidence).filePath(QStringLiteral("native-quick-controls.png")));
        }
        if(panel) panel->reject(); else QApplication::closeAllWindows();
    });
    QMetaObject::invokeMethod(quickShortcut,"activated",Qt::DirectConnection);
    std::fprintf(stderr, "TRACE taskbar: quick controls complete\n"); std::fflush(stderr);
    if(!require(quickOk,"Quick controls must synchronize live themes and privacy preferences.")) return 1;
    for (int i=0; i<themes->count(); ++i) {
        themes->setCurrentIndex(i);
        app.processEvents();
        const QString id=themes->currentData().toString();
        if (!require(settings.value(QStringLiteral("appearance/theme")).toString() == id,
                     "Theme selection must be persisted.")) return 1;
        if (!require(widgets->isVisible() == (id == QStringLiteral("neon")),
                     "Only Neon enables the desktop widgets by default.")) return 1;
        if (id == QStringLiteral("minimal") &&
            !require(!surface->effectsEnabled() && !surface->gpuPreferred() &&
                     surface->property("renderBackend").toString() == QStringLiteral("QPainter solid"),
                     "Minimal must bypass the wallpaper rendering pipeline.")) return 1;
        start->click();
        app.processEvents();
        if (!require(menu->isVisible() && window.findChild<QListWidget *>(QStringLiteral("pinnedApps")),
                     "Every theme must retain the functioning Start menu and pinned list.")) return 1;
        if (!evidence.isEmpty() &&
            !window.grab().save(QDir(evidence).filePath(id + QStringLiteral("-start.png")))) return 1;
        start->click();
        app.processEvents();
        if (!evidence.isEmpty() &&
            !window.grab().save(QDir(evidence).filePath(id + QStringLiteral("-desktop.png")))) return 1;
    }
    themes->setCurrentIndex(themes->findData(QStringLiteral("neon")));
    window.resize(1920,1080);
    app.processEvents();
    {QEventLoop settle;QTimer::singleShot(350,&settle,&QEventLoop::quit);settle.exec();}
    auto *taskViewButton=window.findChild<QPushButton *>("linwinTaskbarTaskView");
    if(!require(taskViewButton&&taskViewButton->isVisible()&&!taskViewButton->icon().isNull(),"Wide taskbar must expose a dedicated Task View control."))return 1;
    auto *visualPanel=window.findChild<QFrame *>("taskbar");
    auto *visualClock=window.findChild<QWidget *>("panelClock");
    auto *visualSearch=window.findChild<QPushButton *>("linwinTaskbarSearch");
    auto *area=window.findChild<QWidget *>("desktopArea");
    if(!require(visualPanel&&visualClock&&visualSearch&&area,"Visual settings need actual shell controls."))return 1;
    settings.setValue("visual/smallTaskbar",true);settings.setValue("visual/taskbarClock",false);
    settings.setValue("visual/taskbarSearch",false);settings.setValue("visual/startFullscreen",true);
    settings.setValue("visual/shellMode","light");settings.setValue("visual/accent","#ae326e");
    hub->visualChanged();app.processEvents();
    if(!require(visualPanel->height()==44&&visualClock->isHidden()&&visualSearch->isHidden()
        &&window.styleSheet().contains("#ae326e")&&window.styleSheet().contains("#edf2f8"),
        "Saved visual controls must update the actual taskbar and shell stylesheet."))return 1;
    start->click();app.processEvents();
    if(!require(menu->geometry()==area->rect(),"Full-screen Start must occupy the actual desktop area."))return 1;
    start->click();settings.remove("visual");hub->visualChanged();app.processEvents();
    if(!require(visualPanel->height()==58&&visualClock->isVisible()&&visualSearch->isVisible(),"Restoring visual defaults must recover the original taskbar."))return 1;
    QString selectedFont;
    for(const auto &family:QFontDatabase::families())if(LinWinFont::safeFamily(family)&&family!="Sans Serif"){selectedFont=family;break;}
    if(!require(!selectedFont.isEmpty(),"A real installed font must be available."))return 1;
    settings.setValue("visual/fontFamily",selectedFont);hub->visualChanged();app.processEvents();
    if(!require(window.styleSheet().contains(LinWinFont::declaration(selectedFont)),"Font preference must update the real interface stylesheet."))return 1;
    settings.setValue("visual/fontFamily","invalid';color:red;");
    hub->visualChanged();app.processEvents();
    if(!require(!window.styleSheet().contains("invalid';color:red;")&&window.styleSheet().contains("font-family: 'Sans Serif';"),"Invalid font preference must safely fall back."))return 1;
    settings.remove("visual/fontFamily");
    settings.setValue("visual/shellMode","contrast");hub->visualChanged();app.processEvents();
    if(!require(window.styleSheet().contains("#ffff00")&&window.styleSheet().contains("#000000"),"High contrast must apply a real shell palette."))return 1;
    settings.remove("visual/shellMode");
    auto *placeIcons=window.findChild<QListWidget *>("desktopIcons");
    if(!require(placeIcons&&placeIcons->count()>=4,"Desktop places must be present."))return 1;
    settings.setValue("desktop/place/computer",false);hub->visualChanged();app.processEvents();
    if(!require(placeIcons->item(0)->isHidden()&&!placeIcons->item(1)->isHidden(),"Individual desktop icon visibility must not hide other places."))return 1;
    settings.remove("desktop/place/computer");hub->visualChanged();app.processEvents();
    if(!require(!placeIcons->item(0)->isHidden(),"Restoring a place must show it again."))return 1;
    settings.setValue("visual/taskbarPosition","top");hub->visualChanged();app.processEvents();
    if(!require(visualPanel->geometry().top()==0&&area->geometry().top()>=visualPanel->height(),"Top taskbar must move the real panel and reserve desktop space."))return 1;
    start->click();app.processEvents();
    if(!require(menu->geometry().top()==6,"Start must anchor below the top taskbar."))return 1;
    start->click();settings.remove("visual/taskbarPosition");hub->visualChanged();app.processEvents();
    if(!require(area->geometry().top()==0&&visualPanel->geometry().top()>=area->height(),"Bottom placement must restore the desktop and taskbar geometry."))return 1;
    themes->setCurrentIndex(themes->findData("aero"));app.processEvents();
    settings.setValue("visual/widgets","show");settings.setValue("visual/compactAllThemes",true);
    hub->visualChanged();app.processEvents();
    if(!require(widgets->isVisible()&&visualPanel->height()==58,"Widgets and compact taskbar must be available independently of theme."))return 1;
    settings.setValue("visual/widgets","hide");hub->visualChanged();app.processEvents();
    if(!require(widgets->isHidden(),"Widget visibility preference must hide actual widgets."))return 1;
    settings.remove("visual");themes->setCurrentIndex(themes->findData("neon"));hub->visualChanged();app.processEvents();
    std::fprintf(stderr, "TRACE taskbar: visual settings complete\n"); std::fflush(stderr);
    auto *statusFrame=window.findChild<QFrame *>(QStringLiteral("linwinStatusArea"));
    auto *statusArea=static_cast<DesktopStatus *>(statusFrame);
    auto *network=statusFrame?statusFrame->findChild<QPushButton *>(QStringLiteral("linwinStatusNetwork")):nullptr;
    auto *audio=statusFrame?statusFrame->findChild<QPushButton *>(QStringLiteral("linwinStatusAudio")):nullptr;
    if(!require(statusArea && statusArea->isVisible() && statusArea->pollingActive() && network && audio
                && !network->icon().isNull() && !network->toolTip().isEmpty() && !audio->accessibleName().isEmpty(),
                "Wide Neon taskbar must expose actual local status and audio controls."))return 1;
    const auto widgetActions=window.findChildren<QPushButton *>(QStringLiteral("linwinWidgetAction"));
    if(!require(widgetActions.size()==3,"Reference desktop must expose three working widget toolbar controls."))return 1;
    for(auto *button:widgetActions)if(!require(button->isVisible()&&!button->icon().isNull()&&!button->accessibleName().isEmpty(),"Widget controls must be visible, branded and accessible."))return 1;
    auto *calendar=window.findChild<QCalendarWidget *>(QStringLiteral("linwinDesktopCalendar"));
    auto *calendarTable=calendar?calendar->findChild<QTableView *>():nullptr;
    auto *taskbarSearch=window.findChild<QPushButton *>(QStringLiteral("linwinTaskbarSearch"));
    if(!require(window.size()==QSize(1920,1080) && calendar && calendarTable && taskbarSearch && taskbarSearch->isVisible(),
                "1920x1080 reference test must expose full desktop widgets and taskbar search."))return 1;
    auto *weather=static_cast<WeatherWidget *>(window.findChild<QFrame *>(QStringLiteral("widgetWeather")));
    if(!require(weather && weather->isVisible() && !weather->pollingActive(),
                "Weather card must be visible but make no scheduled requests before opt-in."))return 1;
    if(!require(!surface->glassSample(QRect(0,0,400,400)).isNull(),
                "Neon glass must sample the actual cached wallpaper."))return 1;
    if(!require(calendarTable->horizontalHeader()->length()<=calendarTable->viewport()->width()+1,
                "All calendar columns must fit inside the visible viewport."))return 1;
    QString physicalEvidence;
    if(!evidence.isEmpty()) {
        physicalEvidence=QDir(evidence).filePath(QStringLiteral("../resolution-checks"));
        if(!QDir().mkpath(physicalEvidence) || !window.grab().save(QDir(physicalEvidence).filePath(QStringLiteral("neon-1920x1080-desktop.png")))) return 1;
    }
    taskbarSearch->click();app.processEvents();
    auto *views=window.findChild<QStackedWidget *>(QStringLiteral("linwinStartViews"));
    auto *allApps=window.findChild<QPushButton *>(QStringLiteral("linwinAllApps"));
    auto *pinned=window.findChild<QPushButton *>(QStringLiteral("linwinPinnedView"));
    if(!require(menu->isVisible() && menu->testAttribute(Qt::WA_StyledBackground) && views && views->currentIndex()==0 && allApps && pinned
                && menu->findChild<QFrame *>(QStringLiteral("linwinStartFooter")) && menu->findChild<QPushButton *>(QStringLiteral("linwinStartPower"))
                && start->text().isEmpty() && !start->accessibleName().isEmpty(),
                "Start must paint its own background and open the pinned view."))return 1;
    auto *grid=menu->findChild<QListWidget *>(QStringLiteral("pinnedApps"));
    if(!require(menu->width()>=650 && menu->width()<=680 && grid && grid->gridSize().width()>=72
                && grid->viewport()->width()/grid->gridSize().width()==4,
                "1920-wide reference Start must preserve its proportional width and four-column grid."))return 1;
    if(!require(returnDesktop->text().isEmpty()&&!returnDesktop->accessibleName().isEmpty()&&closeLinWin->width()<=34,"Wide taskbar secondary actions must be compact and accessible."))return 1;
    if(!require(grid->iconSize()==QSize(44,44) && grid->gridSize().height()==106 && pinned->isChecked() && !allApps->isChecked(),
                "Pinned tiles must use large icons and active navigation state."))return 1;
    // Even a theme providing only a tiny 16px bitmap must occupy the intended slot.
    if(!require(LinWinVisual::fittedIconRect(QRect(0,0,44,44),QSize(16,16))==QRect(0,0,44,44),
                "Small source icons must fill their native tile without changing aspect ratio."))return 1;
    if(!require(grid->property("linwinSingleClickLaunch").toBool()&&menu->findChild<QPushButton *>("linwinSuggestedPins"),"Pinned tiles need single-click launch and discoverable installed-app suggestions."))return 1;
    if(grid->count()){
        const auto rect=grid->visualItemRect(grid->item(0));
        if(!require(rect.height()>=grid->gridSize().height()-6&&rect.width()>=grid->gridSize().width()-6,"Actual pinned tile rectangle must fill the grid cell."))return 1;
    }
    const auto image=menu->grab().toImage();
    const QColor pixel=image.pixelColor(8,image.height()/2);
    const QColor expected(QStringLiteral("#09233e"));
    if(!require(pixel.alpha()==255 && qAbs(pixel.red()-expected.red())<=12 && qAbs(pixel.green()-expected.green())<=12 && qAbs(pixel.blue()-expected.blue())<=12,
                "Start panel must have an opaque theme-colored interior, not exposed wallpaper."))return 1;
    if(!physicalEvidence.isEmpty() && !window.grab().save(QDir(physicalEvidence).filePath(QStringLiteral("neon-1920x1080-start.png"))))return 1;
    menu->findChild<QPushButton *>("linwinSuggestedPins")->click();app.processEvents();
    if(!require(views->currentIndex()==1 && allApps->isChecked() && !pinned->isChecked(),"All apps must switch to the installed application list."))return 1;
    pinned->click();app.processEvents();
    if(!require(views->currentIndex()==0,"Pinned must restore the grid."))return 1;
    search->setText(QStringLiteral("Regression LinWin"));app.processEvents();
    auto *allList=menu->findChild<QListWidget *>(QStringLiteral("applicationList"));
    if(!require(views->currentIndex()==1 && allList,"Search must show filtered all-app results."))return 1;
    int shown=0;for(int i=0;i<allList->count();++i)if(!allList->item(i)->isHidden())++shown;
    if(!require(shown==2,"Multiword search must find two registered fixtures independent of word order."))return 1;
    allList->setCurrentRow(-1);
    QKeyEvent down(QEvent::KeyPress,Qt::Key_Down,Qt::NoModifier);
    QApplication::sendEvent(search,&down);
    if(!require(allList->currentItem()&&!allList->currentItem()->isHidden(),"Down in search must select a visible app."))return 1;
    QKeyEvent enter(QEvent::KeyPress,Qt::Key_Return,Qt::NoModifier);
    QApplication::sendEvent(search,&enter);app.processEvents();
    if(!require(menu->isHidden()&&!start->isChecked(),"Launching a harmless installed application must dismiss Start."))return 1;
    search->clear();
    start->click();app.processEvents();
    search->setText("LinWin Regression alpha");app.processEvents();
    auto *pinAction=menu->findChild<QPushButton *>("linwinPinAction");
    if(!require(pinAction&&allList->currentItem()&&!allList->currentItem()->isHidden(),"Fixture must be selectable for pinning."))return 1;
    const auto fixtureId=allList->currentItem()->data(Qt::UserRole).toString();
    if(!settings.value("launcher/pinnedApplications").toStringList().contains(fixtureId))pinAction->click();
    search->setText("LinWin Regression beta");app.processEvents();
    if(!require(allList->currentItem()&&!allList->currentItem()->isHidden(),"Second fixture must be selected."))return 1;
    const auto secondId=allList->currentItem()->data(Qt::UserRole).toString();
    if(!settings.value("launcher/pinnedApplications").toStringList().contains(secondId))pinAction->click();
    pinned->click();app.processEvents();
    auto *moveLater=grid->findChild<QAction *>("linwinPinLater");auto *moveEarlier=grid->findChild<QAction *>("linwinPinEarlier");
    QListWidgetItem *secondPin=nullptr;for(int i=0;i<grid->count();++i)if(grid->item(i)->data(Qt::UserRole).toString()==secondId)secondPin=grid->item(i);
    if(!require(moveLater&&moveEarlier&&secondPin,"Pinned reordering actions and second fixture must exist."))return 1;
    grid->setCurrentItem(secondPin);
    const auto initialPins=settings.value("launcher/pinnedApplications").toStringList();
    moveLater->trigger();app.processEvents();
    const auto movedPins=settings.value("launcher/pinnedApplications").toStringList();
    if(!require(initialPins!=movedPins&&movedPins.indexOf(secondId)>initialPins.indexOf(secondId),"Moving a pin later must change the saved order."))return 1;
    moveEarlier->trigger();app.processEvents();
    if(!require(settings.value("launcher/pinnedApplications").toStringList()==initialPins,"Moving a pin earlier must restore the saved order."))return 1;
    QListWidgetItem *fixturePin=nullptr;for(int i=0;i<grid->count();++i)if(grid->item(i)->data(Qt::UserRole).toString()==fixtureId)fixturePin=grid->item(i);
    if(!require(fixturePin&&!fixturePin->isHidden(),"Pinning must put the actual registered app on the grid."))return 1;
    grid->itemClicked(fixturePin);app.processEvents();
    if(!require(menu->isHidden()&&!start->isChecked(),"Single click on a registered pinned app must launch it and dismiss Start."))return 1;
    std::fprintf(stderr, "TRACE taskbar: start menu interactions complete\n"); std::fflush(stderr);
    window.resize(1672,941);app.processEvents();
    {QEventLoop settle;QTimer::singleShot(350,&settle,&QEventLoop::quit);settle.exec();}
    if(!require(window.size()==QSize(1672,941),"Approved reference resolution must be preserved."))return 1;
    if(!physicalEvidence.isEmpty() && !window.grab().save(QDir(physicalEvidence).filePath(QStringLiteral("neon-1672x941-desktop.png"))))return 1;
    start->click();app.processEvents();
    if(!require(menu->width()>=560 && menu->width()<=600 && grid->viewport()->width()/qMax(1,grid->gridSize().width())==4,
                "Approved-size Start must retain reference proportions and four-column pinned layout."))return 1;
    if(!physicalEvidence.isEmpty() && !window.grab().save(QDir(physicalEvidence).filePath(QStringLiteral("neon-1672x941-start.png"))))return 1;
    start->click();
    window.resize(480, 600);
    app.processEvents();
    if(!require(statusArea->isHidden() && !statusArea->pollingActive(),"Compact taskbar must suspend hidden status polling."))return 1;
    if (!require(more->isVisible() && workspaceButton->isHidden() && desktopButton->isHidden()
                     && clipboard->isHidden() && settingsButton->isHidden()
                     && returnDesktop->isHidden() && closeLinWin->isVisible()
                     && switcher->isHidden() && systemStatus->isHidden(),
                 "Narrow taskbar should move secondary controls into its overflow menu.")) return 1;
    for (auto *widget : {static_cast<QWidget *>(more), static_cast<QWidget *>(clock)}) {
        if (!require(widget->geometry().left() >= 0 && widget->geometry().right() < taskbar->width(),
                     "Visible compact taskbar controls must remain inside the panel.")) return 1;
    }

    const auto actions = more->menu()->actions();
    if (!require(actions.size() == 6 && actions.at(0)->isVisible() && actions.at(1)->isVisible()
                     && actions.at(2)->text() == QStringLiteral("Desktop")
                     && actions.at(3)->text() == QStringLiteral("Switch to Linux desktop")
                     && actions.at(4)->text() == QStringLiteral("Close LinWin")
                     && actions.at(5)->text() == QStringLiteral("Virtual desktops…"),
                 "Narrow taskbar overflow should expose core actions and a virtual desktop entry.")) return 1;
    actions.at(0)->trigger();
    app.processEvents();
    if (!require(pages->currentIndex() == 3, "Overflow Clipboard action should open Clipboard.")) return 1;
    actions.at(1)->trigger();
    app.processEvents();
    if (!require(pages->currentIndex() == 4, "Overflow Settings action should open Settings.")) return 1;

    actions.at(3)->trigger();
    app.processEvents();
    if (!require(window.isMinimized(), "Switch to Linux desktop should minimize LinWin without closing it.")) return 1;
    window.show();
    app.processEvents();
    auto *desktopExit=window.findChild<QAction *>("linwinDesktopClose");
    if(!require(desktopExit&&desktopExit->text()=="Close LinWin","Desktop context must expose Close LinWin."))return 1;
    QTimer::singleShot(0,&window,[]{if(auto *box=qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))if(auto *button=box->button(QMessageBox::No))button->click();});
    desktopExit->trigger();app.processEvents();
    if(!require(window.isVisible(),"Canceling desktop exit must keep LinWin open."))return 1;
    QTimer::singleShot(0,&window,[]{if(auto *box=qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))if(auto *button=box->button(QMessageBox::Yes))button->click();});
    actions.at(4)->trigger();
    app.processEvents();
    if (!require(window.isHidden(), "Confirmed Close LinWin should exit the overlay window.")) return 1;
    std::fprintf(stderr, "TRACE taskbar: overlay close checks complete\n"); std::fflush(stderr);

    MainWindow regularWindow(false, false);
    if (!require(!regularWindow.windowFlags().testFlag(Qt::FramelessWindowHint),
                 "The development window option should retain normal window decorations.")) return 1;

    settings.setValue(QStringLiteral("appearance/independentWindows"), true);
    MainWindow floating(true, false);
    std::fprintf(stderr, "TRACE taskbar: floating window constructed\n"); std::fflush(stderr);
    floating.resize(1180,760);
    floating.show();
    app.processEvents();
    auto *icons = floating.findChild<QListWidget *>(QStringLiteral("desktopIcons"));
    auto *files = floating.findChild<QDialog *>(QStringLiteral("linwinToolWindow_1"));
    auto *tasks = floating.findChild<QDialog *>(QStringLiteral("linwinToolWindow_2"));
    auto *floatingPages = floating.findChild<QStackedWidget *>(QStringLiteral("shellPages"));
    if (!require(icons && files && tasks && floatingPages && !files->isVisible() && !tasks->isVisible(),
                 "Independent native tools must begin closed.")) return 1;
    icons->itemDoubleClicked(icons->item(0));
    QPushButton *taskbarTasks=nullptr;
    for(auto *button:floating.findChildren<QPushButton *>())
        if(button->objectName()==QStringLiteral("navigationButton") && button->text()==QStringLiteral("Tasks"))taskbarTasks=button;
    if(!require(taskbarTasks,"Task Manager must remain accessible from taskbar."))return 1;
    taskbarTasks->click();
    app.processEvents();
    if (!require(files->isVisible() && tasks->isVisible() && files->isWindow() && tasks->isWindow()
                 && floatingPages->currentIndex()==0, "Two tools must coexist over the desktop.")) return 1;
    auto *overviewShortcut=floating.findChild<QShortcut *>(QStringLiteral("linwinOverviewShortcut"));
    if (!require(overviewShortcut,"Task View keyboard control must exist.")) return 1;
    bool overviewOk=false;
    QTimer::singleShot(0,&floating,[&]{
        auto *overview=floating.findChild<QDialog *>(QStringLiteral("linwinWindowOverview"));
        auto *cards=overview?overview->findChild<QListWidget *>(QStringLiteral("linwinWindowCards")):nullptr;
        overviewOk=cards && cards->count()==2 && cards->item(0)->data(Qt::UserRole).toString()==QStringLiteral("tool:1")
            && cards->item(1)->data(Qt::UserRole).toString()==QStringLiteral("tool:2");
        if (overviewOk && !evidence.isEmpty()) overviewOk=overview->grab().save(QDir(evidence).filePath(QStringLiteral("native-task-view.png")));
        if(overview) overview->reject();
        else QApplication::closeAllWindows();
    });
    QMetaObject::invokeMethod(overviewShortcut,"activated",Qt::DirectConnection);
    if (!require(overviewOk,"Task View must list the two real open native tools.")) return 1;
    auto *snap=files->findChild<QToolButton *>(QStringLiteral("linwinSnapMenu"));
    if (!require(snap && snap->menu() && snap->menu()->actions().size()==9,
                 "Each native tool must expose seven snap zones and restore.")) return 1;
    if (!evidence.isEmpty()) {
        if (!files->grab().save(QDir(evidence).filePath(QStringLiteral("native-file-explorer.png")))
            || !tasks->grab().save(QDir(evidence).filePath(QStringLiteral("native-task-manager.png")))) return 1;
    }
    QPushButton *fileTaskbar=nullptr;
    for(auto *button:floating.findChildren<QPushButton *>())
        if(button->text()==QStringLiteral("Files") && button->objectName()==QStringLiteral("navigationButton")) fileTaskbar=button;
    auto *minAction=fileTaskbar?fileTaskbar->findChild<QAction *>(QStringLiteral("linwinToolMinimize")):nullptr;
    auto *openAction=fileTaskbar?fileTaskbar->findChild<QAction *>(QStringLiteral("linwinToolOpen")):nullptr;
    if (!require(minAction && openAction && minAction->isEnabled(),"Open tools must expose native taskbar actions.")) return 1;
    minAction->trigger();
    app.processEvents();
    if(!require(files->isMinimized(),"Taskbar minimize must minimize the native tool.")) return 1;
    openAction->trigger();
    app.processEvents();
    if(!require(files->isVisible() && !files->isMinimized(),"Taskbar restore must reopen the native tool.")) return 1;
    files->close();
    app.processEvents();
    if (!require(!files->isVisible() && tasks->isVisible(), "Closing a tool must not close the other.")) return 1;
    icons->itemDoubleClicked(icons->item(0));
    app.processEvents();
    if (!require(files->isVisible(), "A closed tool must be reopenable.")) return 1;
    floating.findChild<QPushButton *>(QStringLiteral("desktopButton"))->click();
    if (!require(!files->isVisible() && !tasks->isVisible(), "Show desktop must hide native tools.")) return 1;
    const QRect filesPosition=files->geometry(),tasksPosition=tasks->geometry();
    floating.findChild<QPushButton *>(QStringLiteral("desktopButton"))->click();
    app.processEvents();
    if (!require(files->isVisible() && tasks->isVisible() && files->geometry()==filesPosition && tasks->geometry()==tasksPosition,
                 "Restore workspace must recover both windows without recentering.")) return 1;
    auto *floatingQuick=floating.findChild<QShortcut *>(QStringLiteral("linwinQuickControlsShortcut"));
    if(!require(floatingQuick,"Floating quick controls must exist.")) return 1;
    bool savedOk=false;
    QTimer::singleShot(0,&floating,[&]{
        auto *panel=floating.findChild<QDialog *>(QStringLiteral("linwinQuickControls"));
        auto *save=panel?panel->findChild<QPushButton *>(QStringLiteral("linwinQuickSaveWorkspace")):nullptr;
        if(save) {
            save->click();
            savedOk=settings.contains(QStringLiteral("workspace/profiles/v1/1"));
        }
        if(panel) panel->reject(); else QApplication::closeAllWindows();
    });
    QMetaObject::invokeMethod(floatingQuick,"activated",Qt::DirectConnection);
    if(!require(savedOk,"Quick controls must save a persistent workspace.")) return 1;
    files->close();tasks->close();app.processEvents();
    QTimer::singleShot(0,&floating,[&]{
        auto *panel=floating.findChild<QDialog *>(QStringLiteral("linwinQuickControls"));
        auto *restore=panel?panel->findChild<QPushButton *>(QStringLiteral("linwinQuickRestoreWorkspace")):nullptr;
        if(restore) restore->click();
        else if(panel) panel->reject();
        else QApplication::closeAllWindows();
    });
    QMetaObject::invokeMethod(floatingQuick,"activated",Qt::DirectConnection);
    if(!require(files->isVisible() && tasks->isVisible(),"Saved profile must restore both native tools.")) return 1;
    const QRect finalFilesGeometry=files->geometry();
    floating.close();
    app.processEvents();
    if(!require(settings.value(QStringLiteral("workspace/toolGeometry/v1/1")).toRect()==finalFilesGeometry,
                 "Closing LinWin must preserve the last valid tool geometry.")) return 1;
    MainWindow reopenedShell(true,false);
    reopenedShell.resize(1180,760);reopenedShell.show();app.processEvents();
    auto *reopenedIcons=reopenedShell.findChild<QListWidget *>(QStringLiteral("desktopIcons"));
    auto *reopenedFiles=reopenedShell.findChild<QDialog *>(QStringLiteral("linwinToolWindow_1"));
    if(!require(reopenedIcons && reopenedFiles && !reopenedFiles->isVisible(),"Recall must not auto-launch tools.")) return 1;
    reopenedIcons->itemDoubleClicked(reopenedIcons->item(0));app.processEvents();
    if(!require(reopenedFiles->isVisible() && reopenedFiles->size()==finalFilesGeometry.size(),
                 "Reopened shell must recover the saved tool size.")) return 1;
    reopenedShell.close();
    std::fprintf(stderr, "TRACE taskbar: reopened shell close complete\n"); std::fflush(stderr);
    // Exercise the real controller on a small native dialog independently of
    // the content minimum sizes of the full File Explorer and Task Manager.
    QDialog probe;
    probe.resize(240,180);
    probe.move(50,50);
    auto *controller=new SnapController(&probe,nullptr);
    auto *layout=new QVBoxLayout(&probe);
    layout->addWidget(controller->createButton());
    probe.show();
    app.processEvents();
    const QRect original=probe.geometry();
    if (!require(controller->snap(LinWinSnap::Zone::Left), "Live left snap must succeed.")) return 1;
    app.processEvents();
    if (!require(probe.width()>original.width() && probe.height()>original.height(),
                 "Live snap must resize the native dialog.")) return 1;
    controller->restore();
    app.processEvents();
    if (!require(probe.size()==original.size(), "Restore must recover the previous native window size.")) return 1;
    probe.close();
    std::fprintf(stderr, "TRACE taskbar: probe close complete; returning from test\n"); std::fflush(stderr);
    return 0;
}
