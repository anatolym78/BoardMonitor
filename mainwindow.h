#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMdiSubWindow>
#include <QMap>
#include <QStackedWidget>
#include "Interface/Session/SessionStackView.h"
#include "Interface/Session/SessionListView.h"
#include "Model/AppSettings.h"

class BoardStationApp;
class ChartBuilder;
class QActionGroup;
class QMenu;
class QToolButton;
class QTimer;
class QCloseEvent;
class SessionWorkspace;
QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    // Методы для работы с приложением
    void setApp(BoardStationApp *app);
    BoardStationApp* app() const;

    /** Показать окно с геометрией/maximized и ширинами панелей из settings. */
    void showWithSavedState();
    
    void saveRecord();
    void deleteRecord();
    void sendMessageToBoard();

    void expandLiveDataTelemetry();

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    Ui::MainWindow *ui;
    BoardStationApp *m_app;

private:
    SessionStackView* sessionsStackView() const;
    SessionListView* sessionsListView() const;

private:
    void onCheckBoxSetDataImmediately(int state);
    void setupConsoleDock();
    void toggleConsoleCollapsed();
    int consoleCollapsedHeight() const;
    void setupSideDock();
    void rebuildSideDockTitleBar();
    void toggleSideCollapsed();
    int sideCollapsedWidth() const;
    void setupPluginsMenu();
    void setupPlayerSettingsMenu(QMenu* settingsMenu);
    void setupChartsSettingsMenu(QMenu* settingsMenu);
    void syncPluginsMenuSelection(const QString& pluginName);
    void syncPlayerScrubMenuSelection(AppSettings::PlayerScrubMode mode);
    void syncPlayerTimeDisplayMenuSelection(AppSettings::PlayerTimeDisplayMode mode);
    void applyPlayerSettingsToAllViews();
    void applyPlayerSettingsToWorkspace(SessionWorkspace* workspace);
    void applyChartsSettingsToAllViews();
    void applyChartsSettingsToWorkspace(SessionWorkspace* workspace);
    void setupViewPanelSettings();
    void applyUiPanelSettings();
    void saveUiPanelSettings();
    bool shouldPersistDockVisibility() const;
    void onHideAllPanelsToggled(bool checked);
    void updateSessionToolbarButtons();
    void wireSessionWorkspaceLayout(SessionWorkspace* workspace);
    void applyPanelWidthsForCurrentState();
    void capturePanelWidthsForCurrentState();
    void schedulePersistLayout();
    void persistLayoutNow();
    int currentParametersPanelWidthSetting() const;
    int currentSidePanelWidthSetting() const;

private:
    QActionGroup* m_pluginsActionGroup = nullptr;
    QActionGroup* m_playerScrubActionGroup = nullptr;
    QActionGroup* m_playerTimeDisplayActionGroup = nullptr;
    QAction* m_chartsShowTimeCursorAction = nullptr;
    QAction* m_chartsValueAxisExpandOnlyAction = nullptr;
    QToolButton* m_consoleCollapseButton = nullptr;
    bool m_consoleCollapsed = false;
    int m_consoleExpandedHeight = 150;
    QToolButton* m_sideCollapseButton = nullptr;
    bool m_sideCollapsed = false;
    int m_sideExpandedWidth = 360;
    bool m_updatingUiPanels = false;
    bool m_applyingPanelWidths = false;
    bool m_closing = false;
    QTimer* m_persistLayoutTimer = nullptr;
};

#endif // MAINWINDOW_H
