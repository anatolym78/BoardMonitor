#ifndef SESSIONFRAME_H
#define SESSIONFRAME_H

#include <QFrame>
#include <QPointer>
#include <QModelIndex>

#include "../../ViewModel/Session.h"

class TelemetryDataView;
class ChartsPanel;
class TrajectoryMapView;
class PlaybackView;
class PlayerTemplate;
class LiveSession;
class QToolButton;
class QComboBox;
class QTimer;
class QSplitter;
class QShowEvent;

/**
 * @brief Основное рабочее пространство для одной сессии.
 *
 * Агрегирует в себе все инструменты для работы с конкретной сессией:
 * - Дерево телеметрии (TelemetryDataView)
 * - Панель графиков и траектории (QTabWidget)
 * - Управление воспроизведением (PlaybackView)
 * - MVP-шкала плеера (PlayerTemplate) под стандартным плеером
 */
class SessionWorkspace : public QFrame
{
    Q_OBJECT
public:
    explicit SessionWorkspace(Session* session, QWidget *parent = nullptr);

    void attachModels(Session* session);

    TelemetryDataView* parametersTree() const { return m_parametersTree; }
    PlaybackView* playerView() const { return m_playerView; }
    ChartsPanel* chartsPanel() const { return m_chartsPanel; }
    TrajectoryMapView* trajectoryMap() const { return m_trajectoryMap; }

    int parametersPanelWidth() const;
    void setParametersPanelWidth(int width);

signals:
    void parametersPanelWidthChanged(int width);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private slots:
    void onShowChartButtonClicked();
    void onHideChartButtonClicked();
    void onHideAllChartsButtonClicked();
    void onParameterDoubleClicked(const QModelIndex& index);
    void syncPlayerTimeline();
    void onBoardComboActivated(int index);
    void onLiveBoardAppeared(qint32 boardId);
    void onLiveActiveBoardChanged(qint32 boardId);

private:
    void setChartsInteractionPaused(bool paused);
    void pauseChartsUntilLayoutSettles();
    void applyParametersPanelWidth(int leftWidth);
    void setupLiveBoardSwitcher(LiveSession* live);
    void addBoardComboItem(qint32 boardId);
    int boardComboIndexForId(qint32 boardId) const;
    void refreshViewsForActiveBoard();

    QPointer<Session> m_session;
    TelemetryDataView* m_parametersTree;
    ChartsPanel* m_chartsPanel;
    TrajectoryMapView* m_trajectoryMap = nullptr;
    PlaybackView* m_playerView;
    PlayerTemplate* m_playerTemplate = nullptr;
    QSplitter* m_mainSplitter = nullptr;
    QComboBox* m_boardCombo = nullptr;
    QToolButton* m_showChartButton;
    QToolButton* m_hideChartButton;
    QTimer* m_layoutSettleTimer = nullptr;
    bool m_chartsInteractionPaused = false;
    bool m_applyingSplitterSizes = false;
    int m_pendingParametersWidth = 0;
    /** Курсор MVP-шкалы, замороженный на паузе live (playhead при этом может идти дальше). */
    double m_frozenPlayerCursorSeconds = 0.0;
    bool m_playerCursorFrozen = false;
};

#endif // SESSIONFRAME_H
