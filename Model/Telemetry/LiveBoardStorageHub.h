#pragma once

#include <QHash>
#include <QList>
#include <QObject>

class ParameterTreeStorage;

/**
 * Реестр live-хранилищ по boardId.
 * Пакеты без meta.boardId считаются бортом 0.
 * GUI показывает только activeStorage(); остальные копятся в фоне.
 */
class LiveBoardStorageHub : public QObject
{
	Q_OBJECT

public:
	static constexpr qint32 kDefaultBoardId = 0;

	/**
	 * @param initialStorage уже созданное хранилище сессии (станет первым бортом).
	 */
	explicit LiveBoardStorageHub(ParameterTreeStorage* initialStorage, QObject* parent = nullptr);

	static qint32 boardIdFromSnapshot(ParameterTreeStorage* snapshot);

	ParameterTreeStorage* storage(qint32 boardId);
	ParameterTreeStorage* activeStorage() const;
	qint32 activeBoardId() const { return m_activeBoardId; }
	bool hasBoard(qint32 boardId) const;
	QList<qint32> boardIds() const;

	/** Переключить отображаемый борт (создаёт storage при необходимости). */
	void setActiveBoardId(qint32 boardId);

	/** Разобрать boardId, создать storage при необходимости, appendSnapshot. */
	void ingestSnapshot(ParameterTreeStorage* snapshot);

	void clearAll();

signals:
	void boardAppeared(qint32 boardId);
	void activeBoardChanged(qint32 boardId);

private:
	ParameterTreeStorage* ensureStorage(qint32 boardId);

	QHash<qint32, ParameterTreeStorage*> m_storages;
	ParameterTreeStorage* m_unassignedStorage = nullptr;
	qint32 m_activeBoardId = kDefaultBoardId;
	bool m_hasActiveBoard = false;
};
