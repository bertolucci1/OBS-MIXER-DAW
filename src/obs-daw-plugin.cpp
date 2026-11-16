#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QMainWindow>
#include <QDockWidget>
#include <QPixmap>
#include <QDir>
#include <QTimer>

#include "daw-main-workspace.hpp"
#include "marshall-code-editor.hpp"
#include "daw-template-manager.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-daw-workspace", "en-US")

MODULE_EXPORT const char *obs_module_name(void)
{
    return "OBS Live DAW UI Overhaul (Midas MR18 & CODE 50 Edition)";
}

MODULE_EXPORT const char *obs_module_description(void)
{
    return "Modern Studio DAW Production Console with 18+ Channel Strips, Inline VST/FX Inserts, and Live Controls";
}

static DAWMainWorkspace *s_dawWorkspace = nullptr;
static MarshallCodeEditor *s_marshallEditor = nullptr;

static void generateDocumentationScreenshots()
{
    QString screenshotDir = "F:/nuevo obs/docs/screenshots";
    QDir().mkpath(screenshotDir);

    // 1. Full Studio DAW Console
    if (s_dawWorkspace) {
        s_dawWorkspace->setDisplayMode(DAWDisplayMode::Full);
        s_dawWorkspace->resize(1200, 640);
        if (s_dawWorkspace->layout()) s_dawWorkspace->layout()->activate();
        QPixmap fullPix(1200, 640);
        fullPix.fill(QColor(14, 16, 19));
        s_dawWorkspace->render(&fullPix);
        fullPix.save(screenshotDir + "/03_daw_full_studio_console.png", "PNG");

        // 2. Compact Horizontal DAW Tray
        s_dawWorkspace->setDisplayMode(DAWDisplayMode::Compact);
        s_dawWorkspace->resize(1000, 190);
        if (s_dawWorkspace->layout()) s_dawWorkspace->layout()->activate();
        QPixmap compactPix(1000, 190);
        compactPix.fill(QColor(15, 17, 21));
        s_dawWorkspace->render(&compactPix);
        compactPix.save(screenshotDir + "/04_daw_compact_dock_tray.png", "PNG");
    }

    // 3. Marshall CODE 50 Gateway (Full View)
    if (s_marshallEditor) {
        s_marshallEditor->setViewMode(MarshallViewMode::Full);
        s_marshallEditor->resize(920, 680);
        if (s_marshallEditor->layout()) s_marshallEditor->layout()->activate();
        QPixmap gatewayPix(920, 680);
        gatewayPix.fill(QColor(15, 14, 13));
        s_marshallEditor->render(&gatewayPix);
        gatewayPix.save(screenshotDir + "/05_marshall_code_full_gateway.png", "PNG");

        // 4. Marshall CODE 50 Compact Strip
        s_marshallEditor->setViewMode(MarshallViewMode::Compact);
        s_marshallEditor->resize(920, 170);
        if (s_marshallEditor->layout()) s_marshallEditor->layout()->activate();
        QPixmap mCompactPix(920, 170);
        mCompactPix.fill(QColor(15, 14, 13));
        s_marshallEditor->render(&mCompactPix);
        mCompactPix.save(screenshotDir + "/06_marshall_code_compact_dock.png", "PNG");
    }

    // 5. MIDAS MR18 Template Manager Dialog
    if (s_dawWorkspace) {
        DAWTemplateDialog dlg(s_dawWorkspace, s_dawWorkspace);
        dlg.resize(750, 520);
        if (dlg.layout()) dlg.layout()->activate();
        QPixmap dlgPix(750, 520);
        dlgPix.fill(QColor(15, 17, 21));
        dlg.render(&dlgPix);
        dlgPix.save(screenshotDir + "/07_midas_template_manager.png", "PNG");
    }

    blog(LOG_INFO, "[obs-daw-workspace] Generated high-res documentation screenshots in %s", screenshotDir.toUtf8().constData());
}

static void onOpenDAWConsoleMenu(void *)
{
    if (s_dawWorkspace) {
        QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
        QDockWidget *dock = qobject_cast<QDockWidget *>(s_dawWorkspace->parentWidget());
        if (!dock && mainWindow) {
            dock = mainWindow->findChild<QDockWidget *>("obs_daw_mixer_dock");
        }
        if (dock) {
            dock->setFloating(true);
            dock->resize(1100, 680);
            dock->setVisible(true);
            dock->show();
            dock->raise();
            dock->activateWindow();
        }
        s_dawWorkspace->setDisplayMode(DAWDisplayMode::Full);
        s_dawWorkspace->setVisible(true);
        s_dawWorkspace->raise();
    }
}

static void onOpenMarshallCodeMenu(void *)
{
    MarshallCodeEditor::openGlobalEditor();
}

static void onPluginFrontendEvent(enum obs_frontend_event event, void *)
{
    if (event == OBS_FRONTEND_EVENT_FINISHED_LOADING) {
        DAWTemplateManager::cleanupLegacyTemplateScenes();
        if (!QFile::exists("F:/nuevo obs/docs/screenshots/05_marshall_code_full_gateway.png")) {
            QTimer::singleShot(1200, generateDocumentationScreenshots);
        }
    }
}

bool obs_module_load(void)
{
    QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (!mainWindow) {
        return false;
    }

    s_dawWorkspace = new DAWMainWorkspace();
    s_marshallEditor = new MarshallCodeEditor();

    // Register both as official OBS dockable views
    obs_frontend_add_dock_by_id("obs_daw_mixer_dock", "🎛️ DAW Production Console", s_dawWorkspace);
    obs_frontend_add_dock_by_id("obs_marshall_code_dock", "🎸 Marshall CODE 50", s_marshallEditor);

    // Register entries in Tools menu for quick access
    obs_frontend_add_tools_menu_item("🎛️ DAW Production Console (F10)", onOpenDAWConsoleMenu, nullptr);
    obs_frontend_add_tools_menu_item("🎸 Marshall CODE 50 Gateway", onOpenMarshallCodeMenu, nullptr);

    obs_frontend_add_event_callback(onPluginFrontendEvent, nullptr);

    blog(LOG_INFO, "[obs-daw-workspace] Live DAW Console & Marshall CODE 50 modules loaded successfully.");

    return true;
}

void obs_module_unload(void)
{
    obs_frontend_remove_event_callback(onPluginFrontendEvent, nullptr);
    obs_frontend_remove_dock("obs_daw_mixer_dock");
    obs_frontend_remove_dock("obs_marshall_code_dock");
    s_dawWorkspace = nullptr;
    s_marshallEditor = nullptr;
}
