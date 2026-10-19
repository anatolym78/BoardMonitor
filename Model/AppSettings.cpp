#include "AppSettings.h"

#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace
{
int clampPanelWidth(int width, int fallback)
{
	if (width < 160)
	{
		return fallback;
	}
	return width;
}
}

QString AppSettings::settingsFilePath()
{
	return QApplication::applicationDirPath() + QStringLiteral("/settings.json");
}

QString AppSettings::playerScrubModeToString(PlayerScrubMode mode)
{
	switch (mode)
	{
	case PlayerScrubMode::Continuous:
		return QStringLiteral("continuous");
	case PlayerScrubMode::DiscreteSecond:
	default:
		return QStringLiteral("discrete");
	}
}

AppSettings::PlayerScrubMode AppSettings::playerScrubModeFromString(const QString& value)
{
	if (value.compare(QStringLiteral("continuous"), Qt::CaseInsensitive) == 0)
	{
		return PlayerScrubMode::Continuous;
	}

	return PlayerScrubMode::DiscreteSecond;
}

QString AppSettings::playerTimeDisplayModeToString(PlayerTimeDisplayMode mode)
{
	switch (mode)
	{
	case PlayerTimeDisplayMode::Real:
		return QStringLiteral("real");
	case PlayerTimeDisplayMode::Local:
	default:
		return QStringLiteral("local");
	}
}

AppSettings::PlayerTimeDisplayMode AppSettings::playerTimeDisplayModeFromString(const QString& value)
{
	if (value.compare(QStringLiteral("real"), Qt::CaseInsensitive) == 0)
	{
		return PlayerTimeDisplayMode::Real;
	}

	return PlayerTimeDisplayMode::Local;
}

bool AppSettings::load()
{
	const QString path = settingsFilePath();
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
	{
		qWarning() << "AppSettings: failed to open" << path;
		return false;
	}

	const QByteArray data = file.readAll();
	file.close();

	QJsonParseError error;
	const QJsonDocument doc = QJsonDocument::fromJson(data, &error);
	if (error.error != QJsonParseError::NoError)
	{
		qWarning() << "AppSettings: JSON parse error:" << error.errorString();
		return false;
	}

	if (!doc.isObject())
	{
		qWarning() << "AppSettings: root must be a JSON object";
		return false;
	}

	const QJsonObject root = doc.object();
	m_plugins.clear();

	const QJsonArray pluginsArray = root.value(QStringLiteral("plugins")).toArray();
	for (const QJsonValue& value : pluginsArray)
	{
		const QString name = value.toString().trimmed();
		if (!name.isEmpty() && !m_plugins.contains(name))
		{
			m_plugins.append(name);
		}
	}

	m_currentPlugin = root.value(QStringLiteral("currentPlugin")).toString().trimmed();
	if (m_currentPlugin.isEmpty() && !m_plugins.isEmpty())
	{
		m_currentPlugin = m_plugins.first();
	}

	if (!m_currentPlugin.isEmpty() && !m_plugins.contains(m_currentPlugin))
	{
		qWarning() << "AppSettings: currentPlugin" << m_currentPlugin
		            << "is not listed in plugins; keeping it as selected";
		m_plugins.prepend(m_currentPlugin);
	}

	const QJsonObject player = root.value(QStringLiteral("player")).toObject();
	m_playerScrubMode = playerScrubModeFromString(
		player.value(QStringLiteral("scrubMode")).toString());
	m_playerTimeDisplayMode = playerTimeDisplayModeFromString(
		player.value(QStringLiteral("timeDisplay")).toString());

	const QJsonObject charts = root.value(QStringLiteral("charts")).toObject();
	m_chartsShowTimeCursor = charts.value(QStringLiteral("showTimeCursor")).toBool(true);
	m_chartsValueAxisExpandOnly = charts.value(QStringLiteral("valueAxisExpandOnly")).toBool(true);

	const QJsonObject ui = root.value(QStringLiteral("ui")).toObject();
	m_uiConsoleVisible = ui.value(QStringLiteral("consoleVisible")).toBool(true);
	m_uiSidePanelVisible = ui.value(QStringLiteral("sidePanelVisible")).toBool(true);
	m_uiHideAllPanels = ui.value(QStringLiteral("hideAllPanels")).toBool(false);
	m_uiWindowMaximized = ui.value(QStringLiteral("windowMaximized")).toBool(true);
	m_uiWindowGeometry = QByteArray::fromBase64(
		ui.value(QStringLiteral("windowGeometry")).toString().toLatin1());
	m_uiSidePanelWidthNormal = clampPanelWidth(
		ui.value(QStringLiteral("sidePanelWidthNormal")).toInt(360), 360);
	m_uiSidePanelWidthMaximized = clampPanelWidth(
		ui.value(QStringLiteral("sidePanelWidthMaximized")).toInt(360), 360);
	m_uiParametersPanelWidthNormal = clampPanelWidth(
		ui.value(QStringLiteral("parametersPanelWidthNormal")).toInt(280), 280);
	m_uiParametersPanelWidthMaximized = clampPanelWidth(
		ui.value(QStringLiteral("parametersPanelWidthMaximized")).toInt(280), 280);

	qInfo() << "AppSettings: loaded" << m_plugins.size() << "plugins, current =" << m_currentPlugin
	        << ", player.scrubMode =" << playerScrubModeToString(m_playerScrubMode)
	        << ", player.timeDisplay =" << playerTimeDisplayModeToString(m_playerTimeDisplayMode)
	        << ", charts.showTimeCursor =" << m_chartsShowTimeCursor
	        << ", charts.valueAxisExpandOnly =" << m_chartsValueAxisExpandOnly
	        << ", ui.hideAllPanels =" << m_uiHideAllPanels
	        << ", ui.windowMaximized =" << m_uiWindowMaximized;
	return !m_plugins.isEmpty() && !m_currentPlugin.isEmpty();
}

bool AppSettings::save() const
{
	QJsonObject root;
	QJsonArray pluginsArray;
	for (const QString& plugin : m_plugins)
	{
		pluginsArray.append(plugin);
	}
	root.insert(QStringLiteral("plugins"), pluginsArray);
	root.insert(QStringLiteral("currentPlugin"), m_currentPlugin);

	QJsonObject player;
	player.insert(QStringLiteral("scrubMode"), playerScrubModeToString(m_playerScrubMode));
	player.insert(QStringLiteral("timeDisplay"), playerTimeDisplayModeToString(m_playerTimeDisplayMode));
	root.insert(QStringLiteral("player"), player);

	QJsonObject charts;
	charts.insert(QStringLiteral("showTimeCursor"), m_chartsShowTimeCursor);
	charts.insert(QStringLiteral("valueAxisExpandOnly"), m_chartsValueAxisExpandOnly);
	root.insert(QStringLiteral("charts"), charts);

	QJsonObject ui;
	ui.insert(QStringLiteral("consoleVisible"), m_uiConsoleVisible);
	ui.insert(QStringLiteral("sidePanelVisible"), m_uiSidePanelVisible);
	ui.insert(QStringLiteral("hideAllPanels"), m_uiHideAllPanels);
	ui.insert(QStringLiteral("windowMaximized"), m_uiWindowMaximized);
	ui.insert(QStringLiteral("windowGeometry"), QString::fromLatin1(m_uiWindowGeometry.toBase64()));
	ui.insert(QStringLiteral("sidePanelWidthNormal"), m_uiSidePanelWidthNormal);
	ui.insert(QStringLiteral("sidePanelWidthMaximized"), m_uiSidePanelWidthMaximized);
	ui.insert(QStringLiteral("parametersPanelWidthNormal"), m_uiParametersPanelWidthNormal);
	ui.insert(QStringLiteral("parametersPanelWidthMaximized"), m_uiParametersPanelWidthMaximized);
	root.insert(QStringLiteral("ui"), ui);

	const QString path = settingsFilePath();
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		qWarning() << "AppSettings: failed to write" << path;
		return false;
	}

	file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
	file.close();
	qInfo() << "AppSettings: saved currentPlugin =" << m_currentPlugin
	        << ", player.scrubMode =" << playerScrubModeToString(m_playerScrubMode)
	        << ", player.timeDisplay =" << playerTimeDisplayModeToString(m_playerTimeDisplayMode)
	        << ", charts.showTimeCursor =" << m_chartsShowTimeCursor
	        << ", charts.valueAxisExpandOnly =" << m_chartsValueAxisExpandOnly
	        << ", ui.hideAllPanels =" << m_uiHideAllPanels;
	return true;
}

void AppSettings::setCurrentPlugin(const QString& pluginName)
{
	m_currentPlugin = pluginName;
}

void AppSettings::setPlayerScrubMode(PlayerScrubMode mode)
{
	m_playerScrubMode = mode;
}

void AppSettings::setPlayerTimeDisplayMode(PlayerTimeDisplayMode mode)
{
	m_playerTimeDisplayMode = mode;
}

void AppSettings::setChartsShowTimeCursor(bool enabled)
{
	m_chartsShowTimeCursor = enabled;
}

void AppSettings::setChartsValueAxisExpandOnly(bool enabled)
{
	m_chartsValueAxisExpandOnly = enabled;
}

void AppSettings::setUiConsoleVisible(bool visible)
{
	m_uiConsoleVisible = visible;
}

void AppSettings::setUiSidePanelVisible(bool visible)
{
	m_uiSidePanelVisible = visible;
}

void AppSettings::setUiHideAllPanels(bool hideAll)
{
	m_uiHideAllPanels = hideAll;
}

void AppSettings::setUiWindowMaximized(bool maximized)
{
	m_uiWindowMaximized = maximized;
}

void AppSettings::setUiWindowGeometry(const QByteArray& geometry)
{
	m_uiWindowGeometry = geometry;
}

void AppSettings::setUiSidePanelWidthNormal(int width)
{
	m_uiSidePanelWidthNormal = clampPanelWidth(width, m_uiSidePanelWidthNormal);
}

void AppSettings::setUiSidePanelWidthMaximized(int width)
{
	m_uiSidePanelWidthMaximized = clampPanelWidth(width, m_uiSidePanelWidthMaximized);
}

void AppSettings::setUiParametersPanelWidthNormal(int width)
{
	m_uiParametersPanelWidthNormal = clampPanelWidth(width, m_uiParametersPanelWidthNormal);
}

void AppSettings::setUiParametersPanelWidthMaximized(int width)
{
	m_uiParametersPanelWidthMaximized = clampPanelWidth(width, m_uiParametersPanelWidthMaximized);
}

bool AppSettings::hasPlugin(const QString& pluginName) const
{
	return m_plugins.contains(pluginName);
}
