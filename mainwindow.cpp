#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "./BoardStationApp.h"
#include "./Interface/Telemetry/TelemetryDataView.h"
#include "./Interface/Uplink/UplinkEditorView.h"
#include "./Interface/Tools/UplinkEditorDelegates.h"
#include "./Interface/Session/SessionWorkspace.h"
#include "./Interface/Charts/ChartsPanel.h"
#include "./Interface/Player/PlaybackView.h"
#include "./ViewModel/SessionsListModel.h"
#include "./ViewModel/DebugViewModel.h"
#include "./ViewModel/RecordedSession.h"

#include <QDebug>
#include <QTimer>
#include <QCheckBox>
#include <QStyledItemDelegate>
#include <QHeaderView>
#include <QTextEdit>
#include <QMessageBox>
#include <QIcon>
#include <QToolButton>
#include <QMenu>
#include <QMenuBar>
#include <QActionGroup>
#include <QSignalBlocker>
#include <QDockWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QStyle>
#include <QBoxLayout>
#include <QCloseEvent>
#include <QEvent>
#include <QResizeEvent>
#include <QItemSelectionModel>

MainWindow::MainWindow(QWidget *parent)
	: QMainWindow(parent)
	, ui(new Ui::MainWindow)
	, m_app(nullptr)
{
	ui->setupUi(this);

	ui->buttonSaveRecord->setIcon(QIcon(QStringLiteral(":/Resources/icons8-save-session-16.png")));
	ui->buttonSaveRecord->setIconSize(QSize(16, 16));
	ui->buttonSaveRecord->setFixedSize(20, 20);

	ui->buttonDeleteRecord->setIcon(QIcon(QStringLiteral(":/Resources/icons8-remove-session-16.png")));
	ui->buttonDeleteRecord->setIconSize(QSize(16, 16));
	ui->buttonDeleteRecord->setFixedSize(20, 20);

	ui->buttonSendToBoard->setIcon(QIcon(QStringLiteral(":/Resources/icons8-send-to-board-16.png")));
	ui->buttonSendToBoard->setIconSize(QSize(16, 16));
	ui->buttonSendToBoard->setFixedSize(20, 20);

	connect(ui->buttonSaveRecord, &QToolButton::clicked, this, &MainWindow::saveRecord);
	connect(ui->buttonDeleteRecord, &QToolButton::clicked, this, &MainWindow::deleteRecord);
	connect(ui->buttonSendToBoard, &QToolButton::clicked, this, &MainWindow::sendMessageToBoard);
	connect(ui->checkboxSendDataImmediately, &QCheckBox::stateChanged, this, &MainWindow::onCheckBoxSetDataImmediately);

	ui->actionHideAllPanels->setVisible(false);
	ui->buttonSaveRecord->hide();
	ui->buttonDeleteRecord->hide();

	setupConsoleDock();
	setupSideDock();

	m_persistLayoutTimer = new QTimer(this);
	m_persistLayoutTimer->setSingleShot(true);
	m_persistLayoutTimer->setInterval(400);
	connect(m_persistLayoutTimer, &QTimer::timeout, this, &MainWindow::persistLayoutNow);

	ui->sideDockWidget->installEventFilter(this);
}

MainWindow::~MainWindow()
{
	delete ui;
}

void MainWindow::setApp(BoardStationApp *pApp)
{
	if (!pApp) return;

	m_app = pApp;
	setupPluginsMenu();
	setupViewPanelSettings();

	auto sessions = pApp->sessionsModel();

	// Лямбда: подключает сигнал dataLoadCompleted конкретной RecordedSession к явному
	// обновлению соответствующего workspace. Нужно вызывать для каждой новой сессии.
	// Постоянное соединение: срабатывает при каждой новой async-загрузке этой сессии.
	auto connectDataLoad = [this, sessions](Session* session)
	{
		auto* rs = qobject_cast<RecordedSession*>(session);
		if (!rs) return;
		connect(rs, &RecordedSession::dataLoadCompleted, this, [this, sessions, rs]()
		{
			// Ищем текущий индекс этой сессии (после сортировки он мог сдвинуться)
			for (int j = 0; j < sessions->sessionCount(); ++j)
			{
				if (sessions->session(j) == rs)
				{
					auto* ws = sessionsStackView()->getSessionFrame(j);
					if (ws)
					{
						ws->parametersTree()->applyDefaultExpansion();
						ws->playerView()->refreshFromPlayer();
					}
					break;
				}
			}
		});
	};

	// Подключаем добавление/удаление сессий для стека workspace (плоский индекс)
	connect(sessions, &SessionsListModel::sessionInsertedAt,
		this, [this, connectDataLoad](int flatIndex, Session* session)
		{
			auto sessionFrame = new SessionWorkspace(session, this);
			applyPlayerSettingsToWorkspace(sessionFrame);
			wireSessionWorkspaceLayout(sessionFrame);
			sessionsStackView()->insertWidget(flatIndex, sessionFrame);
			connectDataLoad(session);
			sessionsListView()->revealFlatSessionIndex(flatIndex);
		});

	connect(sessions, &SessionsListModel::sessionRemovedAt,
		this, [this](int flatIndex)
		{
			QWidget* widget = sessionsStackView()->widget(flatIndex);
			if (widget)
			{
				sessionsStackView()->removeWidget(widget);
				widget->deleteLater();
			}
		});

	connect(sessions, &SessionsListModel::sessionAboutToBeRemoved,
		this, [this](int flatIndex)
		{
			if (!app() || !app()->sessionsModel())
			{
				return;
			}

			if (app()->sessionsModel()->sessionCount() <= 1)
			{
				sessionsListView()->clearSessionSelection();
				return;
			}

			const int newFlatIndex = flatIndex > 0 ? flatIndex - 1 : 0;
			sessionsListView()->selectFlatSessionIndex(newFlatIndex);
		});
		
	// Полное пересоздание стека только при refreshSessions (modelReset)
	connect(sessions, &QAbstractItemModel::modelReset,
		this, [this, sessions, connectDataLoad]()
		{
			// Очищаем все существующие виджеты
			while (sessionsStackView()->count() > 0)
			{
				QWidget* widget = sessionsStackView()->widget(0);
				sessionsStackView()->removeWidget(widget);
				widget->deleteLater();
			}
				
			// Создаем виджеты заново для всех сессий
			for (auto i = 0; i < sessions->sessionCount(); i++)
			{
				auto session = sessions->session(i);
				auto sessionFrame = new SessionWorkspace(session, this);
				applyPlayerSettingsToWorkspace(sessionFrame);
				wireSessionWorkspaceLayout(sessionFrame);
				sessionsStackView()->addWidget(sessionFrame);
				connectDataLoad(session);
			}
			qDebug() << "MainWindow: Recreated all SessionWorkspace widgets after model reset";
		});
		
	// Создаем начальные виджеты для всех сессий
	for (auto i = 0; i < sessions->sessionCount(); i++)
	{
		auto session = sessions->session(i);
		auto sessionFrame = new SessionWorkspace(session, this);
		applyPlayerSettingsToWorkspace(sessionFrame);
		wireSessionWorkspaceLayout(sessionFrame);
		sessionsStackView()->addWidget(sessionFrame);
		connectDataLoad(session);
	}
		
	sessionsListView()->setModel(pApp->sessionsModel());
	sessionsListView()->createSelectionModel();
	connect(sessionsListView(), &SessionListView::sessionSelected, this,
		[this](int index) 
		{
			sessionsStackView()->setCurrentIndex(index);
			app()->sessionsModel()->selectSession(index);
			updateSessionToolbarButtons();

			auto sessionWorkspace = sessionsStackView()->getSessionFrame(index);
			if (!sessionWorkspace)
			{
				return;
			}

			sessionWorkspace->playerView()->refreshFromPlayer();

			if (sessionWorkspace->parametersTree())
			{
				QTimer::singleShot(0, sessionWorkspace->parametersTree(),
					&TelemetryDataView::applyDefaultExpansion);
			}
		});

	if (auto* sel = sessionsListView()->selectionModel())
	{
		connect(sel, &QItemSelectionModel::selectionChanged, this,
			[this](const QItemSelection&, const QItemSelection&)
			{
				updateSessionToolbarButtons();
			});
	}
	updateSessionToolbarButtons();
		
	//sessionsListView()->selectFirstItem();
	auto rows = pApp->sessionsModel()->sessionCount();

	// Устанавливаем модель для uplink параметров
	if (pApp->getUplinkParametersModel())
	{
		ui->uplinkParametersView->setModel(pApp->getUplinkParametersModel());
		ui->uplinkParametersView->expandToDepth(1);
		
		// Настраиваем делегат для отправки данных
		auto delegate = ui->uplinkParametersView->getDelegate();
		if (delegate)
		{
			delegate->setDriverAdapter(pApp->getDriverAdapter());
			delegate->setParametersModel(pApp->getUplinkParametersModel());
		}
		
		// Настраиваем UplinkEditorView для отправки данных
		ui->uplinkParametersView->setDriverAdapter(pApp->getDriverAdapter());
		ui->uplinkParametersView->setParametersModel(pApp->getUplinkParametersModel());
		ui->uplinkParametersView->setSendDataImmediately(ui->checkboxSendDataImmediately->isChecked());
	}
		
	// Устанавливаем модель для консоли
	if (pApp->getDebugViewModel())
	{
		ui->consoleTableView->setModel(pApp->getDebugViewModel());
	}

	// Выделяем первый элемент списка (живую сессию) после полной инициализации UI
	QTimer::singleShot(0, this, &MainWindow::expandLiveDataTelemetry);
}

BoardStationApp* MainWindow::app() const
{
	return m_app;
}

void MainWindow::saveRecord()
{
	app()->saveLiveData();
}

void MainWindow::deleteRecord()
{
	if (!app()) return;

	QModelIndex index = sessionsListView()->currentIndex();
	if (!index.isValid()) return;

	const int flatIndex = index.data(SessionsListModel::FlatSessionIndexRole).toInt();
	if (flatIndex < 0)
	{
		return;
	}

	auto session = app()->sessionsModel()->getSession(flatIndex);
	if (session == app()->liveSession())
	{
		QMessageBox::warning(this, tr("Warning"), tr("Cannot delete live session"));
		return;
	}

	auto reply = QMessageBox::question(this, tr("Delete Session"),
		tr("Are you sure you want to delete this session?"),
		QMessageBox::Yes | QMessageBox::No);

	if (reply == QMessageBox::Yes)
	{
		app()->removeRecordFromDatabase(flatIndex);
	}
}

void MainWindow::sendMessageToBoard()
{
	//expandLiveDataTelemetry();

	//return;

	app()->sendParametersToBoard();
}

void MainWindow::expandLiveDataTelemetry()
{
	sessionsListView()->selectFirstItem();
}

SessionStackView *MainWindow::sessionsStackView() const
{
	return ui->sessionsStackView;
}

SessionListView* MainWindow::sessionsListView() const
{
	return ui->listView;
}

void MainWindow::onCheckBoxSetDataImmediately(int state)
{
	ui->uplinkParametersView->setSendDataImmediately(state > 0);
}

void MainWindow::setupConsoleDock()
{
	auto* dock = ui->consoleDockWidget;
	dock->setAllowedAreas(Qt::BottomDockWidgetArea);
	addDockWidget(Qt::BottomDockWidgetArea, dock);

	auto* titleBar = new QWidget(dock);
	auto* layout = new QHBoxLayout(titleBar);
	layout->setContentsMargins(6, 2, 2, 2);
	layout->setSpacing(2);

	auto* titleLabel = new QLabel(dock->windowTitle(), titleBar);
	layout->addWidget(titleLabel, 1);

	m_consoleCollapseButton = new QToolButton(titleBar);
	m_consoleCollapseButton->setAutoRaise(true);
	m_consoleCollapseButton->setArrowType(Qt::DownArrow);
	m_consoleCollapseButton->setToolTip(tr("Collapse"));
	layout->addWidget(m_consoleCollapseButton);

	auto* closeButton = new QToolButton(titleBar);
	closeButton->setAutoRaise(true);
	closeButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
	closeButton->setToolTip(tr("Close"));
	layout->addWidget(closeButton);

	dock->setTitleBarWidget(titleBar);

	connect(m_consoleCollapseButton, &QToolButton::clicked, this, &MainWindow::toggleConsoleCollapsed);
	connect(closeButton, &QToolButton::clicked, dock, &QWidget::close);

	ui->action->setCheckable(true);
	ui->action->setChecked(dock->isVisible());
	// triggered (не toggled): иначе visibilityChanged→setChecked даёт цикл и ломает показ
	connect(ui->action, &QAction::triggered, this, [this](bool checked)
	{
		if (m_updatingUiPanels)
		{
			return;
		}
		ui->consoleDockWidget->setVisible(checked);
		if (!m_app)
		{
			return;
		}
		m_app->settings().setUiHideAllPanels(false);
		m_app->settings().setUiConsoleVisible(checked);
		saveUiPanelSettings();
	});
	connect(dock, &QDockWidget::visibilityChanged, this, [this](bool visible)
	{
		// При закрытии/сворачивании окна Qt шлёт visibilityChanged(false) —
		// это не выбор пользователя, настройки не трогаем.
		if (!shouldPersistDockVisibility())
		{
			return;
		}
		{
			const QSignalBlocker blocker(ui->action);
			ui->action->setChecked(visible);
		}
		if (visible && m_consoleCollapsed)
		{
			// После показа из меню снова прижимаем свёрнутую панель к низу
			QTimer::singleShot(0, this, [this]()
			{
				if (!m_consoleCollapsed)
				{
					return;
				}
				const int titleH = consoleCollapsedHeight();
				resizeDocks({ui->consoleDockWidget}, {titleH}, Qt::Vertical);
			});
		}
		if (m_app->settings().uiHideAllPanels())
		{
			m_app->settings().setUiHideAllPanels(false);
		}
		m_app->settings().setUiConsoleVisible(visible);
		saveUiPanelSettings();
	});
}

int MainWindow::consoleCollapsedHeight() const
{
	auto* dock = ui->consoleDockWidget;
	if (auto* title = dock->titleBarWidget())
	{
		return qMax(title->sizeHint().height(), 22);
	}
	return dock->style()->pixelMetric(QStyle::PM_TitleBarHeight) + 4;
}

void MainWindow::toggleConsoleCollapsed()
{
	auto* dock = ui->consoleDockWidget;
	auto* content = dock->widget();
	if (!content)
	{
		return;
	}

	if (!m_consoleCollapsed)
	{
		m_consoleExpandedHeight = qMax(dock->height(), 120);
		content->setVisible(false);

		const int titleH = consoleCollapsedHeight();
		dock->setMinimumHeight(titleH);
		dock->setMaximumHeight(titleH);
		resizeDocks({dock}, {titleH}, Qt::Vertical);

		m_consoleCollapsed = true;
		if (m_consoleCollapseButton)
		{
			m_consoleCollapseButton->setArrowType(Qt::UpArrow);
			m_consoleCollapseButton->setToolTip(tr("Expand"));
		}
	}
	else
	{
		dock->setMinimumHeight(0);
		dock->setMaximumHeight(QWIDGETSIZE_MAX);
		content->setVisible(true);

		const int h = m_consoleExpandedHeight > 0 ? m_consoleExpandedHeight : 150;
		resizeDocks({dock}, {h}, Qt::Vertical);

		m_consoleCollapsed = false;
		if (m_consoleCollapseButton)
		{
			m_consoleCollapseButton->setArrowType(Qt::DownArrow);
			m_consoleCollapseButton->setToolTip(tr("Collapse"));
		}
	}
}

void MainWindow::setupSideDock()
{
	auto* dock = ui->sideDockWidget;
	dock->setAllowedAreas(Qt::RightDockWidgetArea);
	addDockWidget(Qt::RightDockWidgetArea, dock);
	dock->setMinimumWidth(220);
	// Ширину применит applyPanelWidthsForCurrentState после showWithSavedState

	rebuildSideDockTitleBar();

	ui->actionSidePanel->setCheckable(true);
	ui->actionSidePanel->setChecked(dock->isVisible());
	connect(ui->actionSidePanel, &QAction::triggered, this, [this](bool checked)
	{
		if (m_updatingUiPanels)
		{
			return;
		}
		ui->sideDockWidget->setVisible(checked);
		if (!m_app)
		{
			return;
		}
		m_app->settings().setUiHideAllPanels(false);
		m_app->settings().setUiSidePanelVisible(checked);
		saveUiPanelSettings();
	});
	connect(dock, &QDockWidget::visibilityChanged, this, [this](bool visible)
	{
		if (!shouldPersistDockVisibility())
		{
			return;
		}
		{
			const QSignalBlocker blocker(ui->actionSidePanel);
			ui->actionSidePanel->setChecked(visible);
		}
		if (visible && m_sideCollapsed)
		{
			QTimer::singleShot(0, this, [this]()
			{
				if (!m_sideCollapsed)
				{
					return;
				}
				const int titleW = sideCollapsedWidth();
				resizeDocks({ui->sideDockWidget}, {titleW}, Qt::Horizontal);
			});
		}
		if (m_app->settings().uiHideAllPanels())
		{
			m_app->settings().setUiHideAllPanels(false);
		}
		m_app->settings().setUiSidePanelVisible(visible);
		saveUiPanelSettings();
	});
}

void MainWindow::rebuildSideDockTitleBar()
{
	auto* dock = ui->sideDockWidget;
	QWidget* oldTitle = dock->titleBarWidget();

	auto* titleBar = new QWidget(dock);
	QBoxLayout* layout = nullptr;
	if (m_sideCollapsed)
	{
		layout = new QVBoxLayout(titleBar);
		layout->setContentsMargins(2, 6, 2, 2);
	}
	else
	{
		layout = new QHBoxLayout(titleBar);
		layout->setContentsMargins(6, 2, 2, 2);
	}
	layout->setSpacing(2);

	if (!m_sideCollapsed)
	{
		auto* titleLabel = new QLabel(dock->windowTitle(), titleBar);
		layout->addWidget(titleLabel, 1);
	}

	m_sideCollapseButton = new QToolButton(titleBar);
	m_sideCollapseButton->setAutoRaise(true);
	if (m_sideCollapsed)
	{
		m_sideCollapseButton->setArrowType(Qt::LeftArrow);
		m_sideCollapseButton->setToolTip(tr("Expand"));
	}
	else
	{
		m_sideCollapseButton->setArrowType(Qt::RightArrow);
		m_sideCollapseButton->setToolTip(tr("Collapse"));
	}
	layout->addWidget(m_sideCollapseButton);

	auto* closeButton = new QToolButton(titleBar);
	closeButton->setAutoRaise(true);
	closeButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
	closeButton->setToolTip(tr("Close"));
	layout->addWidget(closeButton);

	if (m_sideCollapsed)
	{
		layout->addStretch(1);
	}

	dock->setTitleBarWidget(titleBar);
	delete oldTitle;

	QDockWidget::DockWidgetFeatures features = QDockWidget::DockWidgetMovable;
	if (m_sideCollapsed)
	{
		features |= QDockWidget::DockWidgetVerticalTitleBar;
	}
	dock->setFeatures(features);

	connect(m_sideCollapseButton, &QToolButton::clicked, this, &MainWindow::toggleSideCollapsed);
	connect(closeButton, &QToolButton::clicked, dock, &QWidget::close);
}

int MainWindow::sideCollapsedWidth() const
{
	auto* dock = ui->sideDockWidget;
	if (auto* title = dock->titleBarWidget())
	{
		return qMax(title->sizeHint().width(), 24);
	}
	return 24;
}

void MainWindow::toggleSideCollapsed()
{
	auto* dock = ui->sideDockWidget;
	auto* content = dock->widget();
	if (!content)
	{
		return;
	}

	if (!m_sideCollapsed)
	{
		m_sideExpandedWidth = qMax(dock->width(), 220);
		content->setVisible(false);
		m_sideCollapsed = true;
		rebuildSideDockTitleBar();

		const int titleW = sideCollapsedWidth();
		dock->setMinimumWidth(titleW);
		dock->setMaximumWidth(titleW);
		resizeDocks({dock}, {titleW}, Qt::Horizontal);
	}
	else
	{
		dock->setMinimumWidth(220);
		dock->setMaximumWidth(QWIDGETSIZE_MAX);
		content->setVisible(true);
		m_sideCollapsed = false;
		rebuildSideDockTitleBar();

		const int w = m_sideExpandedWidth > 0 ? m_sideExpandedWidth : 360;
		resizeDocks({dock}, {w}, Qt::Horizontal);
	}
}

void MainWindow::setupViewPanelSettings()
{
	if (!m_app)
	{
		return;
	}

	ui->actionHideAllPanels->setVisible(false);
	connect(ui->actionHideAllPanels, &QAction::toggled,
		this, &MainWindow::onHideAllPanelsToggled);

	applyUiPanelSettings();
}

void MainWindow::updateSessionToolbarButtons()
{
	auto* view = sessionsListView();
	if (!view || !view->selectionModel())
	{
		ui->buttonSaveRecord->hide();
		ui->buttonDeleteRecord->hide();
		return;
	}

	const QModelIndexList selected = view->selectionModel()->selectedIndexes();
	if (selected.isEmpty())
	{
		ui->buttonSaveRecord->hide();
		ui->buttonDeleteRecord->hide();
		return;
	}

	const QModelIndex index = selected.first();
	if (index.data(SessionsListModel::IsDayFolderRole).toBool())
	{
		ui->buttonSaveRecord->hide();
		ui->buttonDeleteRecord->hide();
		return;
	}

	const bool isLive = index.data(SessionsListModel::IsLiveSessionRole).toBool();
	// Live («Данные борта»): сохранить можно, удалить нельзя
	ui->buttonSaveRecord->setVisible(isLive);
	ui->buttonDeleteRecord->setVisible(!isLive);
}

void MainWindow::showWithSavedState()
{
	if (!m_app)
	{
		showMaximized();
		return;
	}

	const auto& settings = m_app->settings();
	if (!settings.uiWindowGeometry().isEmpty())
	{
		restoreGeometry(settings.uiWindowGeometry());
	}

	if (settings.uiWindowMaximized())
	{
		showMaximized();
	}
	else
	{
		show();
	}

	QTimer::singleShot(0, this, [this]()
	{
		applyUiPanelSettings();
		applyPanelWidthsForCurrentState();
	});
}

void MainWindow::wireSessionWorkspaceLayout(SessionWorkspace* workspace)
{
	if (!workspace)
	{
		return;
	}

	workspace->setParametersPanelWidth(currentParametersPanelWidthSetting());

	if (auto* playerView = workspace->playerView())
	{
		connect(playerView, &PlaybackView::scrubModeChanged, this,
			[this](AppSettings::PlayerScrubMode mode)
			{
				if (!m_app)
				{
					return;
				}
				auto& settings = m_app->settings();
				if (settings.playerScrubMode() == mode)
				{
					return;
				}
				settings.setPlayerScrubMode(mode);
				if (!settings.save())
				{
					QMessageBox::warning(this, tr("Player"), tr("Failed to save settings.json."));
				}
				syncPlayerScrubMenuSelection(mode);
				applyPlayerSettingsToAllViews();
			});

		connect(playerView, &PlaybackView::timeDisplayModeChanged, this,
			[this](AppSettings::PlayerTimeDisplayMode mode)
			{
				if (!m_app)
				{
					return;
				}
				auto& settings = m_app->settings();
				if (settings.playerTimeDisplayMode() == mode)
				{
					return;
				}
				settings.setPlayerTimeDisplayMode(mode);
				if (!settings.save())
				{
					QMessageBox::warning(this, tr("Player"), tr("Failed to save settings.json."));
				}
				syncPlayerTimeDisplayMenuSelection(mode);
				applyPlayerSettingsToAllViews();
			});
	}

	connect(workspace, &SessionWorkspace::parametersPanelWidthChanged,
		this, [this](int width)
		{
			if (m_applyingPanelWidths || !m_app || width < 160)
			{
				return;
			}

			auto& settings = m_app->settings();
			if (isMaximized())
			{
				settings.setUiParametersPanelWidthMaximized(width);
			}
			else
			{
				settings.setUiParametersPanelWidthNormal(width);
			}

			// Синхронизировать остальные workspace
			m_applyingPanelWidths = true;
			for (int i = 0; i < sessionsStackView()->count(); ++i)
			{
				if (auto* ws = sessionsStackView()->getSessionFrame(i))
				{
					if (ws->parametersPanelWidth() != width)
					{
						ws->setParametersPanelWidth(width);
					}
				}
			}
			m_applyingPanelWidths = false;
			schedulePersistLayout();
		});
}

int MainWindow::currentParametersPanelWidthSetting() const
{
	if (!m_app)
	{
		return 280;
	}
	return isMaximized()
		? m_app->settings().uiParametersPanelWidthMaximized()
		: m_app->settings().uiParametersPanelWidthNormal();
}

int MainWindow::currentSidePanelWidthSetting() const
{
	if (!m_app)
	{
		return 360;
	}
	return isMaximized()
		? m_app->settings().uiSidePanelWidthMaximized()
		: m_app->settings().uiSidePanelWidthNormal();
}

void MainWindow::applyPanelWidthsForCurrentState()
{
	if (!m_app)
	{
		return;
	}

	m_applyingPanelWidths = true;

	const int sideWidth = currentSidePanelWidthSetting();
	m_sideExpandedWidth = sideWidth;
	if (ui->sideDockWidget->isVisible() && !m_sideCollapsed)
	{
		resizeDocks({ui->sideDockWidget}, {sideWidth}, Qt::Horizontal);
	}

	const int parametersWidth = currentParametersPanelWidthSetting();
	for (int i = 0; i < sessionsStackView()->count(); ++i)
	{
		if (auto* ws = sessionsStackView()->getSessionFrame(i))
		{
			ws->setParametersPanelWidth(parametersWidth);
		}
	}

	m_applyingPanelWidths = false;
}

void MainWindow::capturePanelWidthsForCurrentState()
{
	if (!m_app || m_applyingPanelWidths || m_updatingUiPanels)
	{
		return;
	}

	auto& settings = m_app->settings();
	const bool maximized = isMaximized();

	if (ui->sideDockWidget->isVisible() && !m_sideCollapsed)
	{
		const int sideWidth = ui->sideDockWidget->width();
		if (sideWidth >= 160)
		{
			m_sideExpandedWidth = sideWidth;
			if (maximized)
			{
				settings.setUiSidePanelWidthMaximized(sideWidth);
			}
			else
			{
				settings.setUiSidePanelWidthNormal(sideWidth);
			}
		}
	}

	if (auto* ws = sessionsStackView()->getSessionFrame(sessionsStackView()->currentIndex()))
	{
		const int parametersWidth = ws->parametersPanelWidth();
		if (parametersWidth >= 160)
		{
			if (maximized)
			{
				settings.setUiParametersPanelWidthMaximized(parametersWidth);
			}
			else
			{
				settings.setUiParametersPanelWidthNormal(parametersWidth);
			}
		}
	}
}

void MainWindow::schedulePersistLayout()
{
	if (m_persistLayoutTimer)
	{
		m_persistLayoutTimer->start();
	}
}

void MainWindow::persistLayoutNow()
{
	if (!m_app)
	{
		return;
	}

	capturePanelWidthsForCurrentState();

	auto& settings = m_app->settings();
	settings.setUiWindowMaximized(isMaximized());
	// Геометрию обычного окна сохраняем только в normal (иначе maximized даёт экран)
	if (!isMaximized())
	{
		settings.setUiWindowGeometry(saveGeometry());
	}

	if (!settings.save())
	{
		qWarning() << "MainWindow: failed to persist layout to settings.json";
	}
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
	if (watched == ui->sideDockWidget && event->type() == QEvent::Resize
		&& !m_applyingPanelWidths && !m_updatingUiPanels && !m_sideCollapsed)
	{
		schedulePersistLayout();
	}
	return QMainWindow::eventFilter(watched, event);
}

void MainWindow::changeEvent(QEvent* event)
{
	QMainWindow::changeEvent(event);
	if (event->type() != QEvent::WindowStateChange || !m_app)
	{
		return;
	}

	// Ширины для каждого режима уже сохранены при resize; здесь только
	// подставляем набор для нового состояния (normal / maximized).
	QTimer::singleShot(0, this, [this]()
	{
		applyPanelWidthsForCurrentState();
		if (!m_app)
		{
			return;
		}
		m_app->settings().setUiWindowMaximized(isMaximized());
		if (!isMaximized())
		{
			m_app->settings().setUiWindowGeometry(saveGeometry());
		}
		m_app->settings().save();
	});
}

void MainWindow::closeEvent(QCloseEvent* event)
{
	m_closing = true;
	persistLayoutNow();
	QMainWindow::closeEvent(event);
}

bool MainWindow::shouldPersistDockVisibility() const
{
	return m_app
		&& !m_updatingUiPanels
		&& !m_closing
		&& isVisible()
		&& !isMinimized();
}

void MainWindow::applyUiPanelSettings()
{
	if (!m_app)
	{
		return;
	}

	auto& settings = m_app->settings();
	// «Скрыть всё» скрыт: сбрасываем устаревший флаг, иначе панели
	// остаются залоченными логикой hide-all
	if (settings.uiHideAllPanels())
	{
		settings.setUiHideAllPanels(false);
	}

	const bool consoleVisible = settings.uiConsoleVisible();
	const bool sideVisible = settings.uiSidePanelVisible();

	m_updatingUiPanels = true;
	{
		const QSignalBlocker bHide(ui->actionHideAllPanels);
		const QSignalBlocker bConsole(ui->action);
		const QSignalBlocker bSide(ui->actionSidePanel);

		ui->actionHideAllPanels->setChecked(false);
		ui->consoleDockWidget->setVisible(consoleVisible);
		ui->sideDockWidget->setVisible(sideVisible);
		ui->action->setChecked(consoleVisible);
		ui->actionSidePanel->setChecked(sideVisible);
	}
	m_updatingUiPanels = false;
}

void MainWindow::saveUiPanelSettings()
{
	if (!m_app)
	{
		return;
	}

	if (!m_app->settings().save())
	{
		QMessageBox::warning(this, tr("Вид"), tr("Failed to save settings.json."));
	}
}

void MainWindow::onHideAllPanelsToggled(bool checked)
{
	if (m_updatingUiPanels || !m_app)
	{
		return;
	}

	auto& settings = m_app->settings();
	settings.setUiHideAllPanels(checked);

	m_updatingUiPanels = true;
	{
		const QSignalBlocker bConsole(ui->action);
		const QSignalBlocker bSide(ui->actionSidePanel);

		if (checked)
		{
			ui->consoleDockWidget->setVisible(false);
			ui->sideDockWidget->setVisible(false);
			ui->action->setChecked(false);
			ui->actionSidePanel->setChecked(false);
		}
		else
		{
			bool consoleVisible = settings.uiConsoleVisible();
			bool sideVisible = settings.uiSidePanelVisible();
			// Скрыты по отдельности: снятие «Скрыть всё» должно снова показать панели
			if (!consoleVisible && !sideVisible)
			{
				consoleVisible = true;
				sideVisible = true;
				settings.setUiConsoleVisible(true);
				settings.setUiSidePanelVisible(true);
			}
			ui->consoleDockWidget->setVisible(consoleVisible);
			ui->sideDockWidget->setVisible(sideVisible);
			ui->action->setChecked(consoleVisible);
			ui->actionSidePanel->setChecked(sideVisible);
		}
	}
	m_updatingUiPanels = false;

	saveUiPanelSettings();
}

void MainWindow::setupPluginsMenu()
{
	if (!m_app)
	{
		return;
	}

	auto* bar = menuBar();

	// Плагин — в начало меню (иконку на top-level не ставим: на Windows
	// native menubar подменяет ею заголовок вместо «иконка + текст»).
	auto* pluginMenu = new QMenu(tr("Плагин"), this);
	if (!bar->actions().isEmpty())
	{
		bar->insertMenu(bar->actions().first(), pluginMenu);
	}
	else
	{
		bar->addMenu(pluginMenu);
	}

	m_pluginsActionGroup = new QActionGroup(this);
	m_pluginsActionGroup->setExclusive(true);

	auto* adapter = m_app->getDriverAdapter();
	if (!adapter)
	{
		auto* emptyAction = pluginMenu->addAction(tr("(no driver)"));
		emptyAction->setEnabled(false);
	}
	else
	{
		const QStringList plugins = adapter->availablePlugins();
		if (plugins.isEmpty())
		{
			auto* emptyAction = pluginMenu->addAction(tr("(no plugins in settings.json)"));
			emptyAction->setEnabled(false);
		}
		else
		{
			for (const QString& pluginName : plugins)
			{
				auto* action = pluginMenu->addAction(pluginName);
				action->setCheckable(true);
				action->setData(pluginName);
				action->setChecked(pluginName == adapter->currentPlugin());
				m_pluginsActionGroup->addAction(action);

				connect(action, &QAction::triggered, this, [this, pluginName](bool checked)
				{
					if (!checked || !m_app)
					{
						return;
					}

					auto* driverAdapter = m_app->getDriverAdapter();
					if (!driverAdapter)
					{
						return;
					}

					if (pluginName == driverAdapter->currentPlugin())
					{
						return;
					}

					if (!driverAdapter->switchPlugin(pluginName))
					{
						QMessageBox::warning(
							this,
							tr("Плагин"),
							tr("Failed to load plugin \"%1\".").arg(pluginName));
						syncPluginsMenuSelection(driverAdapter->currentPlugin());
					}
				});
			}
		}

		connect(adapter, &DriverAdapter::currentPluginChanged,
			this, &MainWindow::syncPluginsMenuSelection);
	}

	// Settings скрыт в меню; пункты Player/Charts остаются для синхронизации с кнопками плеера
	auto* settingsMenu = new QMenu(tr("Settings"), this);
	setupPlayerSettingsMenu(settingsMenu);
	setupChartsSettingsMenu(settingsMenu);

	// Вид — в конец
	if (ui->menu)
	{
		ui->menu->setIcon(QIcon());
		bar->removeAction(ui->menu->menuAction());
		bar->addMenu(ui->menu);
	}

	applyPlayerSettingsToAllViews();
	applyChartsSettingsToAllViews();
}

void MainWindow::syncPluginsMenuSelection(const QString& pluginName)
{
	if (!m_pluginsActionGroup)
	{
		return;
	}

	const QList<QAction*> actions = m_pluginsActionGroup->actions();
	for (QAction* action : actions)
	{
		action->setChecked(action->data().toString() == pluginName);
	}
}

void MainWindow::setupPlayerSettingsMenu(QMenu* settingsMenu)
{
	if (!settingsMenu || !m_app)
	{
		return;
	}

	auto& settings = m_app->settings();
	auto* playerMenu = settingsMenu->addMenu(tr("Player"));

	auto* scrubMenu = playerMenu->addMenu(tr("Scrub step"));
	m_playerScrubActionGroup = new QActionGroup(this);
	m_playerScrubActionGroup->setExclusive(true);

	auto addScrubAction = [this, scrubMenu, &settings](const QString& text, AppSettings::PlayerScrubMode mode)
	{
		auto* action = scrubMenu->addAction(text);
		action->setCheckable(true);
		action->setData(static_cast<int>(mode));
		action->setChecked(settings.playerScrubMode() == mode);
		m_playerScrubActionGroup->addAction(action);

		connect(action, &QAction::triggered, this, [this, mode](bool checked)
		{
			if (!checked || !m_app)
			{
				return;
			}

			auto& appSettings = m_app->settings();
			if (appSettings.playerScrubMode() == mode)
			{
				return;
			}

			appSettings.setPlayerScrubMode(mode);
			if (!appSettings.save())
			{
				QMessageBox::warning(this, tr("Player"), tr("Failed to save settings.json."));
			}

			applyPlayerSettingsToAllViews();
		});
	};

	addScrubAction(tr("Discrete (1 s)"), AppSettings::PlayerScrubMode::DiscreteSecond);
	addScrubAction(tr("Continuous"), AppSettings::PlayerScrubMode::Continuous);

	auto* timeMenu = playerMenu->addMenu(tr("Time display"));
	m_playerTimeDisplayActionGroup = new QActionGroup(this);
	m_playerTimeDisplayActionGroup->setExclusive(true);

	auto addTimeAction = [this, timeMenu, &settings](const QString& text, AppSettings::PlayerTimeDisplayMode mode)
	{
		auto* action = timeMenu->addAction(text);
		action->setCheckable(true);
		action->setData(static_cast<int>(mode));
		action->setChecked(settings.playerTimeDisplayMode() == mode);
		m_playerTimeDisplayActionGroup->addAction(action);

		connect(action, &QAction::triggered, this, [this, mode](bool checked)
		{
			if (!checked || !m_app)
			{
				return;
			}

			auto& appSettings = m_app->settings();
			if (appSettings.playerTimeDisplayMode() == mode)
			{
				return;
			}

			appSettings.setPlayerTimeDisplayMode(mode);
			if (!appSettings.save())
			{
				QMessageBox::warning(this, tr("Player"), tr("Failed to save settings.json."));
			}

			applyPlayerSettingsToAllViews();
		});
	};

	addTimeAction(tr("Local"), AppSettings::PlayerTimeDisplayMode::Local);
	addTimeAction(tr("Real"), AppSettings::PlayerTimeDisplayMode::Real);
}

void MainWindow::setupChartsSettingsMenu(QMenu* settingsMenu)
{
	if (!settingsMenu || !m_app)
	{
		return;
	}

	auto& settings = m_app->settings();
	auto* chartsMenu = settingsMenu->addMenu(tr("Charts"));

	m_chartsShowTimeCursorAction = chartsMenu->addAction(tr("Show time cursor"));
	m_chartsShowTimeCursorAction->setCheckable(true);
	m_chartsShowTimeCursorAction->setChecked(settings.chartsShowTimeCursor());
	m_chartsShowTimeCursorAction->setToolTip(
		tr("Vertical time mark on charts (live and recorded)."));

	connect(m_chartsShowTimeCursorAction, &QAction::toggled, this, [this](bool checked)
	{
		if (!m_app)
		{
			return;
		}

		auto& appSettings = m_app->settings();
		if (appSettings.chartsShowTimeCursor() == checked)
		{
			return;
		}

		appSettings.setChartsShowTimeCursor(checked);
		if (!appSettings.save())
		{
			QMessageBox::warning(this, tr("Charts"), tr("Failed to save settings.json."));
		}

		applyChartsSettingsToAllViews();
	});

	m_chartsValueAxisExpandOnlyAction = chartsMenu->addAction(tr("Y-axis: expand only"));
	m_chartsValueAxisExpandOnlyAction->setCheckable(true);
	m_chartsValueAxisExpandOnlyAction->setChecked(settings.chartsValueAxisExpandOnly());
	m_chartsValueAxisExpandOnlyAction->setToolTip(
		tr("Value axis range can grow to fit data, but never shrink."));

	connect(m_chartsValueAxisExpandOnlyAction, &QAction::toggled, this, [this](bool checked)
	{
		if (!m_app)
		{
			return;
		}

		auto& appSettings = m_app->settings();
		if (appSettings.chartsValueAxisExpandOnly() == checked)
		{
			return;
		}

		appSettings.setChartsValueAxisExpandOnly(checked);
		if (!appSettings.save())
		{
			QMessageBox::warning(this, tr("Charts"), tr("Failed to save settings.json."));
		}

		applyChartsSettingsToAllViews();
	});
}

void MainWindow::syncPlayerScrubMenuSelection(AppSettings::PlayerScrubMode mode)
{
	if (!m_playerScrubActionGroup)
	{
		return;
	}

	const QList<QAction*> actions = m_playerScrubActionGroup->actions();
	for (QAction* action : actions)
	{
		action->setChecked(static_cast<AppSettings::PlayerScrubMode>(action->data().toInt()) == mode);
	}
}

void MainWindow::syncPlayerTimeDisplayMenuSelection(AppSettings::PlayerTimeDisplayMode mode)
{
	if (!m_playerTimeDisplayActionGroup)
	{
		return;
	}

	const QList<QAction*> actions = m_playerTimeDisplayActionGroup->actions();
	for (QAction* action : actions)
	{
		action->setChecked(static_cast<AppSettings::PlayerTimeDisplayMode>(action->data().toInt()) == mode);
	}
}

void MainWindow::applyPlayerSettingsToWorkspace(SessionWorkspace* workspace)
{
	if (!workspace || !m_app)
	{
		return;
	}

	auto* playerView = workspace->playerView();
	playerView->setScrubMode(m_app->settings().playerScrubMode());
	playerView->setTimeDisplayMode(m_app->settings().playerTimeDisplayMode());
	applyChartsSettingsToWorkspace(workspace);
}

void MainWindow::applyChartsSettingsToWorkspace(SessionWorkspace* workspace)
{
	if (!workspace || !m_app)
	{
		return;
	}

	auto* chartsPanel = workspace->chartsPanel();
	if (!chartsPanel)
	{
		return;
	}

	const auto& settings = m_app->settings();
	chartsPanel->setShowTimeCursor(settings.chartsShowTimeCursor());
	chartsPanel->setValueAxisExpandOnly(settings.chartsValueAxisExpandOnly());
}

void MainWindow::applyPlayerSettingsToAllViews()
{
	if (!m_app)
	{
		return;
	}

	const auto& settings = m_app->settings();
	syncPlayerScrubMenuSelection(settings.playerScrubMode());
	syncPlayerTimeDisplayMenuSelection(settings.playerTimeDisplayMode());

	auto* stack = sessionsStackView();
	if (!stack)
	{
		return;
	}

	for (int i = 0; i < stack->count(); ++i)
	{
		if (auto* workspace = stack->getSessionFrame(i))
		{
			applyPlayerSettingsToWorkspace(workspace);
		}
	}
}

void MainWindow::applyChartsSettingsToAllViews()
{
	if (!m_app)
	{
		return;
	}

	const auto& settings = m_app->settings();
	if (m_chartsShowTimeCursorAction)
	{
		m_chartsShowTimeCursorAction->setChecked(settings.chartsShowTimeCursor());
	}
	if (m_chartsValueAxisExpandOnlyAction)
	{
		m_chartsValueAxisExpandOnlyAction->setChecked(settings.chartsValueAxisExpandOnly());
	}

	auto* stack = sessionsStackView();
	if (!stack)
	{
		return;
	}

	for (int i = 0; i < stack->count(); ++i)
	{
		if (auto* workspace = stack->getSessionFrame(i))
		{
			applyChartsSettingsToWorkspace(workspace);
		}
	}
}
