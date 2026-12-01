#include "LiveBoardStorageHub.h"

#include "Model/Parameters/Tree/ParameterTreeHistoryItem.h"
#include "Model/Parameters/Tree/ParameterTreeStorage.h"

#include <algorithm>

namespace
{
const QString kBoardIdFullName = QStringLiteral("meta.boardId");
}

LiveBoardStorageHub::LiveBoardStorageHub(ParameterTreeStorage* initialStorage, QObject* parent)
	: QObject(parent)
	, m_unassignedStorage(initialStorage)
{
}

qint32 LiveBoardStorageHub::boardIdFromSnapshot(ParameterTreeStorage* snapshot)
{
	if (!snapshot)
	{
		return kDefaultBoardId;
	}

	ParameterTreeHistoryItem* item = snapshot->findHistoryItemByFullName(kBoardIdFullName);
	if (!item)
	{
		return kDefaultBoardId;
	}

	const QVariant value = item->lastValue();
	if (!value.isValid())
	{
		return kDefaultBoardId;
	}

	bool ok = false;
	const qint32 id = value.toInt(&ok);
	return ok ? id : kDefaultBoardId;
}

ParameterTreeStorage* LiveBoardStorageHub::ensureStorage(qint32 boardId)
{
	if (auto it = m_storages.find(boardId); it != m_storages.end())
	{
		return it.value();
	}

	ParameterTreeStorage* storage = nullptr;
	if (m_unassignedStorage)
	{
		storage = m_unassignedStorage;
		m_unassignedStorage = nullptr;
	}
	else
	{
		storage = new ParameterTreeStorage(this);
	}

	m_storages.insert(boardId, storage);
	emit boardAppeared(boardId);

	if (!m_hasActiveBoard)
	{
		m_hasActiveBoard = true;
		m_activeBoardId = boardId;
		emit activeBoardChanged(boardId);
	}

	return storage;
}

ParameterTreeStorage* LiveBoardStorageHub::storage(qint32 boardId)
{
	return ensureStorage(boardId);
}

ParameterTreeStorage* LiveBoardStorageHub::activeStorage() const
{
	if (!m_hasActiveBoard)
	{
		return m_unassignedStorage;
	}
	return m_storages.value(m_activeBoardId, nullptr);
}

bool LiveBoardStorageHub::hasBoard(qint32 boardId) const
{
	return m_storages.contains(boardId);
}

QList<qint32> LiveBoardStorageHub::boardIds() const
{
	QList<qint32> ids = m_storages.keys();
	std::sort(ids.begin(), ids.end());
	return ids;
}

void LiveBoardStorageHub::setActiveBoardId(qint32 boardId)
{
	ensureStorage(boardId);
	if (m_hasActiveBoard && m_activeBoardId == boardId)
	{
		return;
	}
	m_hasActiveBoard = true;
	m_activeBoardId = boardId;
	emit activeBoardChanged(boardId);
}

void LiveBoardStorageHub::ingestSnapshot(ParameterTreeStorage* snapshot)
{
	if (!snapshot)
	{
		return;
	}

	const qint32 boardId = boardIdFromSnapshot(snapshot);
	ParameterTreeStorage* target = ensureStorage(boardId);
	if (!target)
	{
		return;
	}

	target->appendSnapshot(snapshot);
}

void LiveBoardStorageHub::clearAll()
{
	for (ParameterTreeStorage* storage : m_storages)
	{
		if (storage)
		{
			storage->clear();
		}
	}
	if (m_unassignedStorage)
	{
		m_unassignedStorage->clear();
	}
}
