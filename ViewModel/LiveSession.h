#ifndef LIVESESSION_H
#define LIVESESSION_H

#include "Session.h"
#include "./../Model/Parameters/Tree/ParameterTreeHistoryItem.h"

#include <QList>

class LiveBoardStorageHub;
class ParameterTreeStorage;

/**
 * @brief Класс для представления живой сессии (поток данных от драйвера)
 */
class LiveSession : public Session
{
	Q_OBJECT

public:
	explicit LiveSession(QObject *parent = nullptr);
	~LiveSession() = default;

	// Реализация виртуальных методов
	int getId() const override { return -1; } // У живой сессии нет ID в БД
	QString getName() const override { return tr("Live Data"); }
	QDateTime getCreatedAt() const override { return m_startTime; }
	QString getDescription() const override { return "Поток данных в реальном времени"; }
	int getMessageCount() const override { return m_messageCount; }
	int getParameterCount() const override { return m_parameterCount; }
	SessionType getType() const override { return Session::LiveSession; }
	bool isRecording() const override { return m_isRecording; }

	// Реализация методов для работы с хранилищем
	void clearStorage() override;

	/** Роутинг пакета в storage нужного boardId. */
	void ingestSnapshot(ParameterTreeStorage* snapshot);

	LiveBoardStorageHub* boardStorageHub() const { return m_boardHub; }
	void setActiveBoardId(qint32 boardId);
	qint32 activeBoardId() const;
	QList<qint32> knownBoardIds() const;

	// Методы для управления живой сессией
	void startSession();
	void stopSession();
	void setRecording(bool recording);
	void incrementMessageCount();
	void incrementParameterCount();
	void resetCounters();

	// Получение времени начала сессии
	QDateTime getStartTime() const { return m_startTime; }

	void open() override;

signals:
	void sessionStarted();
	void sessionStopped();
	void recordingStateChanged(bool recording);
	void storageCleared();
	void boardAppeared(qint32 boardId);
	void activeBoardChanged(qint32 boardId);

private:
	void bindActiveStorage();
	void connectStorageSignals(ParameterTreeStorage* storage);

	LiveBoardStorageHub* m_boardHub = nullptr;
	QMetaObject::Connection m_valueAddedConnection;
	QDateTime m_startTime;
	int m_messageCount;
	int m_parameterCount;
	bool m_isRecording;

};

#endif // LIVESESSION_H
