#include "SessionWorkspace.h"
#include "../Telemetry/TelemetryDataView.h"
#include "../Charts/ChartsPanel.h"
#include "../Maps/TrajectoryMapView.h"
#include "../Player/PlaybackView.h"
#include "../../Mvc/PlayerTemplate.h"
#include "../../Mvc/PlayerDocument.h"
#include "../../Mvc/PlayerView.h"
#include "../../ViewModel/DataPlayer.h"
#include "../../ViewModel/LiveSession.h"
#include "../../ViewModel/DriverDataPlayer.h"
#include "../../Model/Parameters/Tree/ParameterTreeStorage.h"

#include <QSplitter>
#include <QVBoxLayout>
#include <QTabWidget>
#include <QItemSelectionModel>
#include <QToolButton>
#include <QComboBox>
#include <QHBoxLayout>
#include <QTimer>
#include <QResizeEvent>
#include <QShowEvent>
#include <QIcon>
#include <QSizePolicy>
#include <QSignalBlocker>

SessionWorkspace::SessionWorkspace(Session* session, QWidget *parent) : QFrame(parent)
{
	m_session = session;

	m_showChartButton = new QToolButton(this);
	m_showChartButton->setIcon(QIcon(":/Resources/icons8-chart-32.png"));
	m_showChartButton->setIconSize(QSize(32, 32));
	m_showChartButton->setToolTip(tr("Show parameter"));
	m_showChartButton->setAutoRaise(true);
	connect(m_showChartButton, &QToolButton::clicked, this, &SessionWorkspace::onShowChartButtonClicked);
	m_showChartButton->hide();

	m_hideChartButton = new QToolButton(this);
	m_hideChartButton->setIcon(QIcon(":/Resources/icons8-hide-32.png"));
	m_hideChartButton->setIconSize(QSize(32, 32));
	m_hideChartButton->setToolTip(tr("Hide parameter"));
	m_hideChartButton->setAutoRaise(true);
	connect(m_hideChartButton, &QToolButton::clicked, this, &SessionWorkspace::onHideChartButtonClicked);
	m_hideChartButton->hide();

	QHBoxLayout* chartButtonsLayout = new QHBoxLayout();
	chartButtonsLayout->setContentsMargins(0, 0, 0, 0);
	chartButtonsLayout->setSpacing(2);
	chartButtonsLayout->addWidget(m_showChartButton, 0, Qt::AlignLeft);
	chartButtonsLayout->addWidget(m_hideChartButton, 0, Qt::AlignLeft);
	chartButtonsLayout->addStretch(1);

	m_boardCombo = new QComboBox(this);
	m_boardCombo->setIconSize(QSize(16, 16));
	m_boardCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_boardCombo->setVisible(false);
	connect(m_boardCombo, QOverload<int>::of(&QComboBox::activated),
		this, &SessionWorkspace::onBoardComboActivated);

	m_parametersTree = new TelemetryDataView(this);

	QVBoxLayout* parametersLayout = new QVBoxLayout();
	parametersLayout->setContentsMargins(0, 0, 0, 0);
	parametersLayout->setSpacing(5);
	parametersLayout->addWidget(m_boardCombo);
	parametersLayout->addLayout(chartButtonsLayout);
	parametersLayout->addWidget(m_parametersTree, 1);

	QWidget* parametersContainer = new QWidget(this);
	parametersContainer->setLayout(parametersLayout);
	parametersContainer->setMinimumWidth(260);
	parametersContainer->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

	m_chartsPanel = new ChartsPanel(this);
	connect(m_chartsPanel, &ChartsPanel::chartRemoveRequested, this, [this](int chartIndex)
	{
		if (m_session)
		{
			m_session->removeChart(chartIndex);
		}
	});
	connect(m_chartsPanel, &ChartsPanel::hideAllChartsRequested,
		this, &SessionWorkspace::onHideAllChartsButtonClicked);
	m_trajectoryMap = new TrajectoryMapView(this);
	m_playerView = new PlaybackView(this);

	m_playerTemplate = new PlayerTemplate(this);
	m_playerTemplate->create(m_playerView);
	if (auto* strip = m_playerTemplate->playerView())
	{
		m_playerView->setTimelineStrip(strip);
	}

	auto* sessionTabs = new QTabWidget(this);
	sessionTabs->addTab(m_chartsPanel, tr("Графики"));
	sessionTabs->addTab(m_trajectoryMap, tr("Траектория"));
	sessionTabs->setCurrentIndex(0);

	m_mainSplitter = new QSplitter(Qt::Horizontal, this);
	m_mainSplitter->addWidget(parametersContainer);
	m_mainSplitter->addWidget(sessionTabs);
	m_mainSplitter->setStretchFactor(0, 1);
	m_mainSplitter->setStretchFactor(1, 8);
	m_mainSplitter->setChildrenCollapsible(false);

	QVBoxLayout* mainLayout = new QVBoxLayout(this);
	mainLayout->setContentsMargins(0, 0, 0, 0);
	mainLayout->setSpacing(0);
	mainLayout->addWidget(m_mainSplitter, 1);
	mainLayout->addWidget(m_playerView);

	m_layoutSettleTimer = new QTimer(this);
	m_layoutSettleTimer->setSingleShot(true);
	m_layoutSettleTimer->setInterval(120);
	connect(m_layoutSettleTimer, &QTimer::timeout, this, [this]()
	{
		setChartsInteractionPaused(false);
	});

	connect(m_mainSplitter, &QSplitter::splitterMoved, this, [this]()
	{
		pauseChartsUntilLayoutSettles();
		if (!m_applyingSplitterSizes)
		{
			emit parametersPanelWidthChanged(parametersPanelWidth());
		}
	});

	attachModels(m_session);

	if (auto* live = qobject_cast<LiveSession*>(m_session.data()))
	{
		setupLiveBoardSwitcher(live);
	}

	m_parametersTree->setExpandsOnDoubleClick(false);
	connect(m_parametersTree, &QTreeView::doubleClicked,
		this, &SessionWorkspace::onParameterDoubleClicked);
	connect(m_parametersTree, &TelemetryDataView::itemHovered, m_chartsPanel, &ChartsPanel::onParameterItemHovered);
}

void SessionWorkspace::setupLiveBoardSwitcher(LiveSession* live)
{
	if (!live || !m_boardCombo)
	{
		return;
	}

	m_boardCombo->clear();

	for (const qint32 boardId : live->knownBoardIds())
	{
		addBoardComboItem(boardId);
	}

	const int activeIndex = boardComboIndexForId(live->activeBoardId());
	if (activeIndex >= 0)
	{
		m_boardCombo->setCurrentIndex(activeIndex);
	}
	m_boardCombo->setVisible(m_boardCombo->count() > 0);

	connect(live, &LiveSession::boardAppeared,
		this, &SessionWorkspace::onLiveBoardAppeared);
	connect(live, &LiveSession::activeBoardChanged,
		this, &SessionWorkspace::onLiveActiveBoardChanged);
}

void SessionWorkspace::addBoardComboItem(qint32 boardId)
{
	if (!m_boardCombo || boardComboIndexForId(boardId) >= 0)
	{
		return;
	}

	const QIcon icon(QStringLiteral(":/Resources/icons8-data-source-16.png"));
	const QString text = QStringLiteral("board_%1").arg(boardId);

	int insertAt = m_boardCombo->count();
	for (int i = 0; i < m_boardCombo->count(); ++i)
	{
		if (boardId < m_boardCombo->itemData(i).toInt())
		{
			insertAt = i;
			break;
		}
	}

	m_boardCombo->insertItem(insertAt, icon, text, QVariant::fromValue(boardId));
}

int SessionWorkspace::boardComboIndexForId(qint32 boardId) const
{
	if (!m_boardCombo)
	{
		return -1;
	}
	for (int i = 0; i < m_boardCombo->count(); ++i)
	{
		if (m_boardCombo->itemData(i).toInt() == boardId)
		{
			return i;
		}
	}
	return -1;
}

void SessionWorkspace::onLiveBoardAppeared(qint32 boardId)
{
	addBoardComboItem(boardId);
	if (!m_boardCombo)
	{
		return;
	}
	m_boardCombo->setVisible(true);
	if (m_boardCombo->count() == 1)
	{
		m_boardCombo->setCurrentIndex(0);
	}
}

void SessionWorkspace::onLiveActiveBoardChanged(qint32 boardId)
{
	addBoardComboItem(boardId);
	const int index = boardComboIndexForId(boardId);
	if (index >= 0 && m_boardCombo)
	{
		const QSignalBlocker blocker(m_boardCombo);
		m_boardCombo->setCurrentIndex(index);
	}
	refreshViewsForActiveBoard();
}

void SessionWorkspace::onBoardComboActivated(int index)
{
	auto* live = qobject_cast<LiveSession*>(m_session.data());
	if (!live || !m_boardCombo || index < 0)
	{
		return;
	}

	const qint32 boardId = m_boardCombo->itemData(index).toInt();
	if (boardId == live->activeBoardId())
	{
		return;
	}

	live->setActiveBoardId(boardId);
}

void SessionWorkspace::refreshViewsForActiveBoard()
{
	if (!m_session)
	{
		return;
	}

	if (m_trajectoryMap)
	{
		m_trajectoryMap->setStorage(m_session->storage());
	}

	if (m_chartsPanel)
	{
		m_chartsPanel->setModel(m_session->chartsModel());
		m_chartsPanel->setPlayer(m_session->player());
		// Старые точки другого борта иначе остаются: live только дописывает
		m_chartsPanel->reloadVisibleSeriesFromStorage();
	}
}

void SessionWorkspace::attachModels(Session* session)
{
	auto model = session->parametersModel();
	m_parametersTree->setModel(model);

	auto selectionModel = session->parametersSelectionModel();
	if (selectionModel)
	{
		m_parametersTree->setSelectionModel(selectionModel);
	}

	m_chartsPanel->setModel(session->chartsModel());

	if (m_trajectoryMap)
	{
		m_trajectoryMap->setStorage(session->storage());
	}

	if (session->player())
	{
		m_playerView->setPlayer(session->player());
		m_chartsPanel->setPlayer(session->player());

		connect(session->player(), &DataPlayer::elapsedTimeChanged,
			this, &SessionWorkspace::syncPlayerTimeline);
		connect(session->player(), &DataPlayer::sessionDurationChanged,
			this, &SessionWorkspace::syncPlayerTimeline);
		connect(session->player(), &DataPlayer::currentPositionChanged,
			this, &SessionWorkspace::syncPlayerTimeline);
		connect(session->player(), &DataPlayer::isPlayingChanged,
			this, &SessionWorkspace::syncPlayerTimeline);

		if (auto* livePlayer = qobject_cast<DriverDataPlayer*>(session->player()))
		{
			// Playhead на паузе — без latestTimestamp() из valueAdded (раньше давало deadlock)
			connect(livePlayer, &DriverDataPlayer::dataHeadChanged,
				this, &SessionWorkspace::syncPlayerTimeline);
		}

		if (auto* doc = m_playerTemplate->playerDocument())
		{
			connect(doc, &PlayerDocument::cursorSeeked, this, [this](double seconds)
			{
				m_frozenPlayerCursorSeconds = seconds;
				m_playerCursorFrozen = true;
				if (m_session && m_session->player())
				{
					m_session->player()->setElapsedTime(seconds);
				}
			});
		}

		m_playerCursorFrozen = false;
		syncPlayerTimeline();
	}
}

void SessionWorkspace::syncPlayerTimeline()
{
	if (!m_session || !m_playerTemplate)
	{
		return;
	}

	auto* doc = m_playerTemplate->playerDocument();
	auto* player = m_session->player();
	if (!doc || !player)
	{
		return;
	}

	const double duration = player->sessionDuration();
	const double elapsed = player->elapsedTime();
	doc->setLiveMode(qobject_cast<DriverDataPlayer*>(player) != nullptr);
	doc->setPlaying(player->isPlaying());

	// Запись: данные есть на всём диапазоне — playhead в конце шкалы → вся полоса синяя
	if (player->isPlayable())
	{
		m_playerCursorFrozen = false;
		doc->setTimeline(duration, elapsed, duration);
		return;
	}

	if (player->isPlaying())
	{
		m_playerCursorFrozen = false;
		m_frozenPlayerCursorSeconds = elapsed;
		doc->setTimeline(duration, elapsed, elapsed);
		return;
	}

	// Пауза live: кружок заморожен/скрабится; playhead — голова данных
	double playhead = elapsed;
	if (auto* livePlayer = qobject_cast<DriverDataPlayer*>(player))
	{
		playhead = qMax(elapsed, livePlayer->dataHeadElapsed());
	}
	playhead = qBound(0.0, playhead, duration);

	if (!m_playerCursorFrozen)
	{
		m_frozenPlayerCursorSeconds = elapsed;
		m_playerCursorFrozen = true;
	}
	doc->setTimeline(duration, m_frozenPlayerCursorSeconds, playhead);
}

void SessionWorkspace::onShowChartButtonClicked()
{
	if (m_session)
	{
		m_session->showChartFromSelectedParameter();
	}
}

void SessionWorkspace::onHideChartButtonClicked()
{
	if (m_session)
	{
		m_session->hideChartFromSelectedParameter();
	}
}

void SessionWorkspace::onHideAllChartsButtonClicked()
{
	if (m_session)
	{
		m_session->hideAllCharts();
	}
}

void SessionWorkspace::onParameterDoubleClicked(const QModelIndex& index)
{
	if (m_session)
	{
		m_session->toggleChartAtIndex(index);
	}
}

void SessionWorkspace::resizeEvent(QResizeEvent* event)
{
	QFrame::resizeEvent(event);
	pauseChartsUntilLayoutSettles();
}

void SessionWorkspace::showEvent(QShowEvent* event)
{
	QFrame::showEvent(event);
	if (m_pendingParametersWidth > 0)
	{
		QTimer::singleShot(0, this, [this]()
		{
			applyParametersPanelWidth(m_pendingParametersWidth);
		});
	}
}

int SessionWorkspace::parametersPanelWidth() const
{
	if (!m_mainSplitter)
	{
		return 0;
	}
	const QList<int> sizes = m_mainSplitter->sizes();
	return sizes.isEmpty() ? 0 : sizes.first();
}

void SessionWorkspace::setParametersPanelWidth(int width)
{
	m_pendingParametersWidth = width;
	applyParametersPanelWidth(width);
}

void SessionWorkspace::applyParametersPanelWidth(int leftWidth)
{
	if (!m_mainSplitter)
	{
		return;
	}

	const int w = m_mainSplitter->width();
	if (w <= 0)
	{
		m_pendingParametersWidth = leftWidth;
		return;
	}

	int left = leftWidth > 0 ? leftWidth : qBound(260, w / 5, w / 3);
	left = qBound(200, left, qMax(200, w - 120));

	m_applyingSplitterSizes = true;
	m_mainSplitter->setSizes({ left, w - left });
	m_applyingSplitterSizes = false;
	m_pendingParametersWidth = left;
}

void SessionWorkspace::pauseChartsUntilLayoutSettles()
{
	if (!m_layoutSettleTimer)
	{
		return;
	}

	if (!m_chartsInteractionPaused)
	{
		setChartsInteractionPaused(true);
	}

	m_layoutSettleTimer->start();
}

void SessionWorkspace::setChartsInteractionPaused(bool paused)
{
	if (m_chartsInteractionPaused == paused)
	{
		return;
	}

	m_chartsInteractionPaused = paused;

	if (m_chartsPanel)
	{
		m_chartsPanel->setInteractionPaused(paused);
	}

	if (!m_session)
	{
		return;
	}

	if (m_session->getType() != Session::LiveSession)
	{
		return;
	}

	if (auto* driverPlayer = qobject_cast<DriverDataPlayer*>(m_session->player()))
	{
		driverPlayer->setRefreshPaused(paused);
	}
}
