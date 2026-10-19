#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

class AppSettings
{
public:
	enum class PlayerScrubMode
	{
		DiscreteSecond, // шаг слайдера = 1 с
		Continuous      // шаг слайдера = 1 мс (по сути «по пикселю»)
	};

	enum class PlayerTimeDisplayMode
	{
		Local, // время от начала сессии
		Real   // настенные часы момента записи
	};

	static QString settingsFilePath();

	bool load();
	bool save() const;

	QStringList plugins() const { return m_plugins; }
	QString currentPlugin() const { return m_currentPlugin; }
	void setCurrentPlugin(const QString& pluginName);

	bool hasPlugin(const QString& pluginName) const;

	PlayerScrubMode playerScrubMode() const { return m_playerScrubMode; }
	void setPlayerScrubMode(PlayerScrubMode mode);

	PlayerTimeDisplayMode playerTimeDisplayMode() const { return m_playerTimeDisplayMode; }
	void setPlayerTimeDisplayMode(PlayerTimeDisplayMode mode);

	/** Показывать вертикальный курсор времени на графиках. */
	bool chartsShowTimeCursor() const { return m_chartsShowTimeCursor; }
	void setChartsShowTimeCursor(bool enabled);

	/** Ось значений только расширяется под данные, не сжимается. */
	bool chartsValueAxisExpandOnly() const { return m_chartsValueAxisExpandOnly; }
	void setChartsValueAxisExpandOnly(bool enabled);

	bool uiConsoleVisible() const { return m_uiConsoleVisible; }
	void setUiConsoleVisible(bool visible);

	bool uiSidePanelVisible() const { return m_uiSidePanelVisible; }
	void setUiSidePanelVisible(bool visible);

	/** Скрыть консоль и правую панель вместе (меню Вид → Скрыть всё). */
	bool uiHideAllPanels() const { return m_uiHideAllPanels; }
	void setUiHideAllPanels(bool hideAll);

	bool uiWindowMaximized() const { return m_uiWindowMaximized; }
	void setUiWindowMaximized(bool maximized);

	QByteArray uiWindowGeometry() const { return m_uiWindowGeometry; }
	void setUiWindowGeometry(const QByteArray& geometry);

	int uiSidePanelWidthNormal() const { return m_uiSidePanelWidthNormal; }
	void setUiSidePanelWidthNormal(int width);

	int uiSidePanelWidthMaximized() const { return m_uiSidePanelWidthMaximized; }
	void setUiSidePanelWidthMaximized(int width);

	int uiParametersPanelWidthNormal() const { return m_uiParametersPanelWidthNormal; }
	void setUiParametersPanelWidthNormal(int width);

	int uiParametersPanelWidthMaximized() const { return m_uiParametersPanelWidthMaximized; }
	void setUiParametersPanelWidthMaximized(int width);

	static QString playerScrubModeToString(PlayerScrubMode mode);
	static PlayerScrubMode playerScrubModeFromString(const QString& value);

	static QString playerTimeDisplayModeToString(PlayerTimeDisplayMode mode);
	static PlayerTimeDisplayMode playerTimeDisplayModeFromString(const QString& value);

private:
	QStringList m_plugins;
	QString m_currentPlugin;
	PlayerScrubMode m_playerScrubMode = PlayerScrubMode::DiscreteSecond;
	PlayerTimeDisplayMode m_playerTimeDisplayMode = PlayerTimeDisplayMode::Local;
	bool m_chartsShowTimeCursor = true;
	bool m_chartsValueAxisExpandOnly = true;
	bool m_uiConsoleVisible = true;
	bool m_uiSidePanelVisible = true;
	bool m_uiHideAllPanels = false;
	bool m_uiWindowMaximized = true;
	QByteArray m_uiWindowGeometry;
	int m_uiSidePanelWidthNormal = 360;
	int m_uiSidePanelWidthMaximized = 360;
	int m_uiParametersPanelWidthNormal = 280;
	int m_uiParametersPanelWidthMaximized = 280;
};
