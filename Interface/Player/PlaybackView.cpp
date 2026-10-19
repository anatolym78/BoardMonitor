#include "PlaybackView.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QToolButton>
#include <QSlider>
#include <QLabel>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTime>
#include "../../ViewModel/DataPlayer.h"

PlaybackView::PlaybackView(QWidget *parent)
	: QWidget(parent)
{
	m_playPauseButton = new QToolButton(this);
	m_playPauseButton->setIcon(QIcon(QStringLiteral(":/Resources/icons8-pause-24.png")));
	m_playPauseButton->setIconSize(QSize(24, 24));
	m_playPauseButton->setFixedSize(28, 28);
	m_playPauseButton->setToolTip(tr("Pause"));
	m_playPauseButton->setAutoRaise(true);
	m_playPauseButton->setCheckable(true);
	m_playPauseButton->setFocusPolicy(Qt::NoFocus);

	m_stopButton = new QToolButton(this);
	m_stopButton->setIcon(QIcon(QStringLiteral(":/Resources/icons8-stop-24.png")));
	m_stopButton->setIconSize(QSize(24, 24));
	m_stopButton->setFixedSize(28, 28);
	m_stopButton->setToolTip(tr("Stop"));
	m_stopButton->setAutoRaise(true);
	m_stopButton->setFocusPolicy(Qt::NoFocus);

	m_positionSlider = new QSlider(Qt::Horizontal, this);
	m_positionSlider->setMinimum(0);
	m_positionSlider->setMaximum(100);
	m_positionSlider->setSingleStep(1);
	m_positionSlider->setPageStep(1);
	// Исходный слайдер скрыт — шкала времени через MVP PlayerView
	m_positionSlider->hide();

	m_infoLabel = new QLabel(this);
	auto font = QFont();
	font.setPointSize(11);
	m_infoLabel->setFont(font);
	m_infoLabel->setText("00:00 / 00:00");
	m_infoLabel->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

	m_realTimeButton = new QToolButton(this);
	m_realTimeButton->setIcon(QIcon(QStringLiteral(":/Resources/icons8-real-time-24.png")));
	m_realTimeButton->setIconSize(QSize(24, 24));
	m_realTimeButton->setFixedSize(28, 28);
	m_realTimeButton->setCheckable(true);
	m_realTimeButton->setAutoRaise(true);
	m_realTimeButton->setFocusPolicy(Qt::NoFocus);

	m_discreteButton = new QToolButton(this);
	m_discreteButton->setIcon(QIcon(QStringLiteral(":/Resources/icons8-player_discrete-24.png")));
	m_discreteButton->setIconSize(QSize(24, 24));
	m_discreteButton->setFixedSize(28, 28);
	m_discreteButton->setCheckable(true);
	m_discreteButton->setAutoRaise(true);
	m_discreteButton->setFocusPolicy(Qt::NoFocus);

	m_mainLayout = new QHBoxLayout(this);
	m_mainLayout->setContentsMargins(5, 5, 5, 5);
	m_mainLayout->setSpacing(7);
	m_mainLayout->setAlignment(Qt::AlignVCenter);
	m_mainLayout->addWidget(m_playPauseButton, 0, Qt::AlignVCenter);
	m_mainLayout->addWidget(m_stopButton, 0, Qt::AlignVCenter);
	m_mainLayout->addWidget(m_positionSlider, 0, Qt::AlignVCenter);
	m_mainLayout->addWidget(m_infoLabel, 0, Qt::AlignVCenter);
	m_mainLayout->addWidget(m_realTimeButton, 0, Qt::AlignVCenter);
	m_mainLayout->addWidget(m_discreteButton, 0, Qt::AlignVCenter);

	connect(m_playPauseButton, &QToolButton::toggled, this, &PlaybackView::onPlayButtonToggled);
	connect(m_stopButton, &QToolButton::clicked, this, [this]()
	{
		if (m_player) m_player->stop();
	});
	connect(m_realTimeButton, &QToolButton::toggled, this, &PlaybackView::onRealTimeButtonToggled);
	connect(m_discreteButton, &QToolButton::toggled, this, &PlaybackView::onDiscreteButtonToggled);

	updateModeButtons();
}

void PlaybackView::setTimelineStrip(QWidget* strip)
{
	if (!strip || !m_mainLayout)
	{
		return;
	}

	if (m_timelineStrip == strip)
	{
		return;
	}

	if (m_timelineStrip)
	{
		m_mainLayout->removeWidget(m_timelineStrip);
	}

	m_timelineStrip = strip;
	m_positionSlider->hide();

	const int infoIndex = m_mainLayout->indexOf(m_infoLabel);
	m_mainLayout->insertWidget(infoIndex >= 0 ? infoIndex : m_mainLayout->count(),
		m_timelineStrip, /*stretch*/ 1, Qt::AlignVCenter);
	m_timelineStrip->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_timelineStrip->show();
}

void PlaybackView::onPlayButtonToggled()
{
	if (m_playPauseButton->isChecked())
	{
		m_playPauseButton->setIcon(QIcon(QStringLiteral(":/Resources/icons8-pause-24.png")));
		m_playPauseButton->setToolTip(tr("Pause"));
	}
	else
	{
		m_playPauseButton->setIcon(QIcon(QStringLiteral(":/Resources/icons8-play-24.png")));
		m_playPauseButton->setToolTip(tr("Play"));
	}
}

void PlaybackView::setScrubMode(AppSettings::PlayerScrubMode mode)
{
	if (m_scrubMode == mode)
	{
		updateModeButtons();
		return;
	}

	m_scrubMode = mode;
	updateModeButtons();
	updateSliderRange();
}

void PlaybackView::setTimeDisplayMode(AppSettings::PlayerTimeDisplayMode mode)
{
	if (m_timeDisplayMode == mode)
	{
		updateModeButtons();
		return;
	}

	m_timeDisplayMode = mode;
	updateModeButtons();

	const double elapsed = m_player ? m_player->elapsedTime() : 0.0;
	const double duration = m_player ? m_player->sessionDuration() : 0.0;
	updateInfoLabel(elapsed, duration);
}

void PlaybackView::updateModeButtons()
{
	if (m_realTimeButton)
	{
		const QSignalBlocker blocker(m_realTimeButton);
		const bool real = (m_timeDisplayMode == AppSettings::PlayerTimeDisplayMode::Real);
		m_realTimeButton->setChecked(real);
		// Tooltip — режим, который включится по клику
		m_realTimeButton->setToolTip(real
			? tr("Включить локальное время")
			: tr("Включить реальное время"));
	}

	if (m_discreteButton)
	{
		const QSignalBlocker blocker(m_discreteButton);
		const bool discrete = (m_scrubMode == AppSettings::PlayerScrubMode::DiscreteSecond);
		m_discreteButton->setChecked(discrete);
		m_discreteButton->setToolTip(discrete
			? tr("Включить непрерывное время")
			: tr("Включить дискретное время (1 с)"));
	}
}

void PlaybackView::onRealTimeButtonToggled(bool checked)
{
	const auto mode = checked
		? AppSettings::PlayerTimeDisplayMode::Real
		: AppSettings::PlayerTimeDisplayMode::Local;
	if (m_timeDisplayMode == mode)
	{
		updateModeButtons();
		return;
	}
	m_timeDisplayMode = mode;
	updateModeButtons();

	const double elapsed = m_player ? m_player->elapsedTime() : 0.0;
	const double duration = m_player ? m_player->sessionDuration() : 0.0;
	updateInfoLabel(elapsed, duration);
	emit timeDisplayModeChanged(mode);
}

void PlaybackView::onDiscreteButtonToggled(bool checked)
{
	const auto mode = checked
		? AppSettings::PlayerScrubMode::DiscreteSecond
		: AppSettings::PlayerScrubMode::Continuous;
	if (m_scrubMode == mode)
	{
		updateModeButtons();
		return;
	}
	m_scrubMode = mode;
	updateModeButtons();
	updateSliderRange();
	emit scrubModeChanged(mode);
}

void PlaybackView::updateSliderRange()
{
	const double duration = m_player ? m_player->sessionDuration() : 0.0;
	const double elapsed = m_player ? m_player->elapsedTime() : 0.0;

	// Исходный QSlider не используется
	// if (m_scrubMode == AppSettings::PlayerScrubMode::Continuous)
	// {
	// 	m_positionSlider->setMaximum(qMax(0, secondsToSlider(duration)));
	// 	m_positionSlider->setSingleStep(1);
	// 	m_positionSlider->setPageStep(1000);
	// }
	// else
	// {
	// 	m_positionSlider->setMaximum(qMax(0, secondsToSlider(duration)));
	// 	m_positionSlider->setSingleStep(1);
	// 	m_positionSlider->setPageStep(1);
	// }
	//
	// if (!m_positionSlider->isSliderDown())
	// {
	// 	m_positionSlider->setValue(secondsToSlider(elapsed));
	// }

	updateInfoLabel(elapsed, duration);
}

int PlaybackView::secondsToSlider(double seconds) const
{
	if (m_scrubMode == AppSettings::PlayerScrubMode::Continuous)
	{
		return static_cast<int>(seconds * 1000.0 + (seconds >= 0.0 ? 0.5 : -0.5));
	}

	return static_cast<int>(seconds);
}

double PlaybackView::sliderToSeconds(int value) const
{
	if (m_scrubMode == AppSettings::PlayerScrubMode::Continuous)
	{
		return static_cast<double>(value) / 1000.0;
	}

	return static_cast<double>(value);
}

QString PlaybackView::formatDuration(double seconds) const
{
	return QTime(0, 0).addSecs(static_cast<int>(seconds)).toString("mm:ss");
}

QString PlaybackView::formatAbsoluteTime(const QDateTime& time) const
{
	if (!time.isValid())
	{
		return QStringLiteral("00:00:00");
	}

	return time.toString("hh:mm:ss");
}

QString PlaybackView::formatPosition(double elapsedSeconds) const
{
	const bool showFraction = (m_scrubMode == AppSettings::PlayerScrubMode::Continuous);

	if (m_timeDisplayMode == AppSettings::PlayerTimeDisplayMode::Real
		&& m_player
		&& m_player->sessionStartTime().isValid())
	{
		const QDateTime absolute = m_player->sessionStartTime().addMSecs(
			static_cast<qint64>(elapsedSeconds * 1000.0));

		return showFraction
			? absolute.toString("hh:mm:ss.zzz")
			: absolute.toString("hh:mm:ss");
	}

	if (showFraction)
	{
		return QTime(0, 0).addMSecs(static_cast<int>(elapsedSeconds * 1000.0)).toString("mm:ss.zzz");
	}

	return formatDuration(elapsedSeconds);
}

void PlaybackView::setPlayer(DataPlayer* player)
{
	if (m_player == player) return;
	m_player = player;
	if (!m_player) return;

	if (!m_player->isPlayable())
	{
		// Live: пауза нужна (заморозка курсора на MVP-шкале), стоп — нет
		m_playPauseButton->setVisible(true);
		m_stopButton->setVisible(false);
	}
	else
	{
		m_playPauseButton->setVisible(true);
		m_stopButton->setVisible(true);
	}

	updateSliderRange();
	m_playPauseButton->setChecked(m_player->isPlaying());
	onPlayButtonToggled();

	connect(m_playPauseButton, &QToolButton::toggled, this, [this](bool checked)
	{
		if (!m_player) return;
		if (checked) m_player->play();
		else m_player->pause();
	});

	connect(m_player, &DataPlayer::isPlayingChanged, this, [this]()
	{
		if (!m_player) return;
		const bool playing = m_player->isPlaying();
		if (m_playPauseButton->isChecked() != playing)
		{
			m_playPauseButton->setChecked(playing);
		}
		onPlayButtonToggled();
	});

	connect(m_player, &DataPlayer::sessionDurationChanged, this, [this]()
	{
		if (!m_player) return;
		updateSliderRange();
	});

	connect(m_player, &DataPlayer::sessionStartTimeChanged, this, [this]()
	{
		if (!m_player) return;
		updateInfoLabel(m_player->elapsedTime(), m_player->sessionDuration());
	});

	connect(m_player, &DataPlayer::sessionEndTimeChanged, this, [this]()
	{
		if (!m_player) return;
		updateInfoLabel(m_player->elapsedTime(), m_player->sessionDuration());
	});

	connect(m_player, &DataPlayer::elapsedTimeChanged, this, [this]()
	{
		if (!m_player) return;
		// Исходный QSlider не используется
		// if (!m_positionSlider->isSliderDown())
		// {
		// 	m_positionSlider->setValue(secondsToSlider(m_player->elapsedTime()));
		// }
		updateInfoLabel(m_player->elapsedTime(), m_player->sessionDuration());
	});
}

void PlaybackView::refreshFromPlayer()
{
	if (!m_player) return;
	updateSliderRange();
}

void PlaybackView::updateInfoLabel(double elapsedSeconds, double durationSeconds)
{
	if (m_timeDisplayMode == AppSettings::PlayerTimeDisplayMode::Real
		&& m_player
		&& m_player->sessionEndTime().isValid())
	{
		m_infoLabel->setText(QString("%1 / %2 (%3)")
			.arg(formatPosition(elapsedSeconds))
			.arg(formatAbsoluteTime(m_player->sessionEndTime()))
			.arg(formatDuration(durationSeconds)));
		return;
	}

	m_infoLabel->setText(QString("%1 / %2")
		.arg(formatPosition(elapsedSeconds))
		.arg(formatDuration(durationSeconds)));
}
