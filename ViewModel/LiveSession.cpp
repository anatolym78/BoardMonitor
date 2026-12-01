#include "LiveSession.h"
#include "./../Model/Parameters/Tree/ParameterTreeStorage.h"
#include "./../Model/Telemetry/LiveBoardStorageHub.h"
#include "DriverDataPlayer.h"

#include <QDebug>
#include <QDateTime>

LiveSession::LiveSession(QObject *parent)
	: Session(parent)
	, m_startTime(QDateTime::currentDateTime())
	, m_messageCount(0)
	, m_parameterCount(0)
	, m_isRecording(false)
{
	m_boardHub = new LiveBoardStorageHub(m_treeStorage, this);

	m_player = new DriverDataPlayer(this);
	m_player->setStorage(m_treeStorage);

	m_parametersModel->attachExternalStorage(m_treeStorage);
	m_parametersModel->setPlayer(m_player);

	connectStorageSignals(m_treeStorage);

	connect(m_boardHub, &LiveBoardStorageHub::boardAppeared,
		this, &LiveSession::boardAppeared);
	connect(m_boardHub, &LiveBoardStorageHub::activeBoardChanged,
		this, [this](qint32 boardId)
		{
			bindActiveStorage();
			emit activeBoardChanged(boardId);
		});
}

void LiveSession::connectStorageSignals(ParameterTreeStorage* storage)
{
	if (m_valueAddedConnection)
	{
		disconnect(m_valueAddedConnection);
	}
	if (!storage)
	{
		return;
	}

	m_valueAddedConnection = connect(storage, &ParameterTreeStorage::valueAdded, this,
		[this](ParameterTreeHistoryItem*)
		{
			if (m_startTime.isNull())
			{
				m_startTime = QDateTime::currentDateTime();
			}
			incrementParameterCount();
		});
}

void LiveSession::bindActiveStorage()
{
	if (!m_boardHub)
	{
		return;
	}

	ParameterTreeStorage* active = m_boardHub->activeStorage();
	if (!active || active == m_treeStorage)
	{
		return;
	}

	m_treeStorage = active;
	connectStorageSignals(active);
	m_parametersModel->attachExternalStorage(active);
	m_chartsModel->setParameterTree(active);
	if (m_player)
	{
		m_player->setStorage(active);
	}
}

void LiveSession::ingestSnapshot(ParameterTreeStorage* snapshot)
{
	if (!m_boardHub || !snapshot)
	{
		return;
	}

	m_boardHub->ingestSnapshot(snapshot);
	incrementMessageCount();
}

void LiveSession::setActiveBoardId(qint32 boardId)
{
	if (m_boardHub)
	{
		m_boardHub->setActiveBoardId(boardId);
	}
}

qint32 LiveSession::activeBoardId() const
{
	return m_boardHub ? m_boardHub->activeBoardId() : LiveBoardStorageHub::kDefaultBoardId;
}

QList<qint32> LiveSession::knownBoardIds() const
{
	return m_boardHub ? m_boardHub->boardIds() : QList<qint32>();
}

void LiveSession::open()
{
	Session::open();
}

void LiveSession::startSession()
{
	if (m_startTime.isNull())
	{
		m_startTime = QDateTime::currentDateTime();
		emit sessionStarted();
		qDebug() << "LiveSession: Session started at" << m_startTime.toString();
	}
}

void LiveSession::stopSession()
{
	if (!m_startTime.isNull())
	{
		qDebug() << "LiveSession: Session stopped at" << QDateTime::currentDateTime().toString();
		emit sessionStopped();
	}
}

void LiveSession::setRecording(bool recording)
{
	if (m_isRecording != recording)
	{
		m_isRecording = recording;
		emit recordingStateChanged(recording);
		emit sessionChanged();
		qDebug() << "LiveSession: Recording state changed to" << recording;
	}
}

void LiveSession::incrementMessageCount()
{
	m_messageCount++;
	emit messageCountChanged(m_messageCount);
	emit sessionChanged();
}

void LiveSession::incrementParameterCount()
{
	m_parameterCount++;
	emit parameterCountChanged(m_parameterCount);
	emit sessionChanged();
}

void LiveSession::resetCounters()
{
	m_messageCount = 0;
	m_parameterCount = 0;
	emit messageCountChanged(m_messageCount);
	emit parameterCountChanged(m_parameterCount);
	emit sessionChanged();
	qDebug() << "LiveSession: Counters reset";
}

void LiveSession::clearStorage()
{
	if (m_boardHub)
	{
		m_boardHub->clearAll();
	}
	else if (m_treeStorage)
	{
		m_treeStorage->clear();
	}
	resetCounters();
	emit storageCleared();
}
