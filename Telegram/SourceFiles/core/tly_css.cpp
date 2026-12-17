/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/tly_css.h"

#include "core/application.h"
#include "core/tly_paths.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QMap>
#include <QTimer>

namespace tly::css {
namespace {

const auto kThemesKey = "tly.css.themes";
const auto kQuickKey = "tly.css.quick";

QStringList gEnabledThemes;
QString gQuickCss;
QMap<QString, QString> gPluginCss;
QFileSystemWatcher *gWatcher = nullptr;
QTimer *gApplyTimer = nullptr;

auto &ChangedStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

auto &ThemesStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] QString ReadFile(const QString &path) {
	auto file = QFile(path);
	if (!file.open(QIODevice::ReadOnly)) {
		return QString();
	}
	return QString::fromUtf8(file.readAll());
}

[[nodiscard]] QStringList ListThemes() {
	const auto dir = QDir(Folder());
	return dir.entryList(
		QStringList{ u"*.css"_q },
		QDir::Files | QDir::Readable,
		QDir::Name);
}

void WriteState() {
	auto &settings = Core::App().settings();
	settings.writePref<QByteArray>(
		kThemesKey,
		gEnabledThemes.join('\n').toUtf8());
	settings.writePref<QByteArray>(kQuickKey, gQuickCss.toUtf8());
	Core::App().saveSettingsDelayed();
}

void Apply() {
	auto css = QString();
	const auto dir = Folder();
	for (const auto &name : gEnabledThemes) {
		const auto content = ReadFile(dir + name);
		if (!content.isEmpty()) {
			css += content + u"\n"_q;
		}
	}
	for (const auto &content : gPluginCss) {
		if (!content.isEmpty()) {
			css += content + u"\n"_q;
		}
	}
	if (!gQuickCss.isEmpty()) {
		css += gQuickCss;
	}
	if (auto app = qApp) {
		app->setStyleSheet(css);
	}
}

void WatchFiles() {
	if (!gWatcher) {
		return;
	}
	const auto dir = Folder();
	auto wanted = QStringList{ dir };
	for (const auto &name : gEnabledThemes) {
		wanted.push_back(dir + name);
	}
	const auto current = gWatcher->paths();
	for (const auto &path : current) {
		if (!wanted.contains(path)) {
			gWatcher->removePath(path);
		}
	}
	for (const auto &path : wanted) {
		if (!gWatcher->paths().contains(path)) {
			gWatcher->addPath(path);
		}
	}
}

void ReloadNow() {
	Apply();
	WatchFiles();
	ChangedStream().fire({});
}

void ScheduleReload(int delay = 300) {
	if (!gApplyTimer) {
		gApplyTimer = new QTimer();
		gApplyTimer->setSingleShot(true);
		QObject::connect(gApplyTimer, &QTimer::timeout, [] {
			ReloadNow();
		});
	}
	gApplyTimer->start(delay);
}

} // namespace

QString Folder() {
	return tly::paths::Themes();
}

void Init() {
	tly::paths::EnsureDirs();
	auto &settings = Core::App().settings();
	gEnabledThemes = QString::fromUtf8(
		settings.readPref<QByteArray>(kThemesKey, QByteArray())
	).split('\n', Qt::SkipEmptyParts);
	gQuickCss = QString::fromUtf8(
		settings.readPref<QByteArray>(kQuickKey, QByteArray()));

	gWatcher = new QFileSystemWatcher();
	QObject::connect(
		gWatcher,
		&QFileSystemWatcher::directoryChanged,
		[](const QString &) {
			ScheduleReload();
			ThemesStream().fire({});
		});
	QObject::connect(
		gWatcher,
		&QFileSystemWatcher::fileChanged,
		[](const QString &) { ScheduleReload(); });

	ReloadNow();
}

QString QuickCss() {
	return gQuickCss;
}

void SetQuickCss(const QString &css) {
	if (gQuickCss == css) {
		return;
	}
	gQuickCss = css;
	WriteState();
	ScheduleReload();
}

QStringList Themes() {
	return ListThemes();
}

bool ThemeEnabled(const QString &fileName) {
	return gEnabledThemes.contains(fileName);
}

void SetThemeEnabled(const QString &fileName, bool enabled) {
	if (ThemeEnabled(fileName) == enabled) {
		return;
	}
	if (enabled) {
		gEnabledThemes.push_back(fileName);
	} else {
		gEnabledThemes.removeAll(fileName);
	}
	WriteState();
	Apply();
	WatchFiles();
	ChangedStream().fire({});
	ThemesStream().fire({});
}

QString ImportThemeFile(const QString &path) {
	const auto info = QFileInfo(path);
	auto name = info.fileName();
	if (name.isEmpty()) {
		return QString();
	}
	if (!name.endsWith(u".css"_q, Qt::CaseInsensitive)) {
		name += u".css"_q;
	}
	const auto dir = Folder();
	auto target = dir + name;
	for (auto i = 2; QFileInfo::exists(target); ++i) {
		target = dir + info.completeBaseName()
			+ u" ("_q + QString::number(i) + u").css"_q;
	}
	if (!QFile::copy(path, target)) {
		return QString();
	}
	name = QFileInfo(target).fileName();
	SetThemeEnabled(name, true);
	ReloadNow();
	return name;
}

void Reload() {
	ReloadNow();
}

void SetPluginCss(const QString &pluginId, const QString &css) {
	if (css.isEmpty()) {
		RemovePluginCss(pluginId);
		return;
	}
	gPluginCss.insert(pluginId, css);
	ScheduleReload(50);
}

void RemovePluginCss(const QString &pluginId) {
	if (gPluginCss.remove(pluginId)) {
		ScheduleReload(50);
	}
}

rpl::producer<> Changed() {
	return ChangedStream().events();
}

rpl::producer<> ThemesChanged() {
	return ThemesStream().events();
}

} // namespace tly::css
