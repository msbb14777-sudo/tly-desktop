/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/tly_plugins.h"

#include "core/application.h"
#include "core/tly_css.h"
#include "core/tly_mods.h"
#include "core/tly_paths.h"
#include "ui/toast/toast.h"

#include "rpl/rpl.h"

#include <QApplication>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QUrl>

#include <cstring>

namespace tly::plugins {
namespace {

const auto kDisabledKey = "tly.plug.disabled";

std::vector<std::unique_ptr<Plugin>> gPlugins;
QByteArray gWorkDirUtf8;
thread_local std::string gCurrentPlugin;
thread_local std::string gSettingResult;
thread_local Plugin *gLoading = nullptr;
TlyHostApi gHost = {};
rpl::lifetime gSubscriptions;
bool gInitialized = false;

auto &ChangedStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

template <typename Function>
[[nodiscard]] Function Resolve(QLibrary *lib, const char *name) {
	auto result = Function(nullptr);
	auto raw = lib->resolve(name);
	static_assert(sizeof(result) == sizeof(raw), "unexpected pointer size");
	std::memcpy(&result, &raw, sizeof(result));
	return result;
}

[[nodiscard]] QStringList ReadDisabled() {
	const auto raw = Core::App().settings().readPref<QByteArray>(
		kDisabledKey,
		QByteArray());
	return QString::fromUtf8(raw).split('\n', Qt::SkipEmptyParts);
}

void WriteDisabled(const QStringList &list) {
	Core::App().settings().writePref<QByteArray>(
		kDisabledKey,
		list.join('\n').toUtf8());
	Core::App().saveSettingsDelayed();
}

[[nodiscard]] QString CurrentPluginId() {
	return QString::fromStdString(gCurrentPlugin);
}

[[nodiscard]] std::string SettingKey(const char *key) {
	return "tly.plug." + gCurrentPlugin + "." + std::string(key ? key : "");
}

void HostLog(const char *message) {
	qDebug() << "tly plugin:" << (message ? message : "");
}

void HostNotify(const char *text) {
	if (!text || !*text || !qApp) {
		return;
	}
	const auto str = QString::fromUtf8(text);
	QMetaObject::invokeMethod(qApp, [str] {
		Ui::Toast::Show(str);
	}, Qt::QueuedConnection);
}

int HostGetMod(const char *id) {
	if (!id || !*id) {
		return -1;
	}
	const auto mod = tly::mods::Find(id);
	if (!mod) {
		return -1;
	}
	return tly::mods::Enabled(mod->id) ? 1 : 0;
}

void HostSetMod(const char *id, int enabled) {
	if (!id || !*id || !tly::mods::Find(id)) {
		return;
	}
	tly::mods::SetEnabledByKey(id, enabled != 0);
	tly::mods::Save(Core::App().settings());
	Core::App().saveSettingsDelayed();
}

void HostSetCss(const char *pluginId, const char *css) {
	const auto id = (pluginId && *pluginId)
		? QString::fromUtf8(pluginId)
		: CurrentPluginId();
	tly::css::SetPluginCss(id, QString::fromUtf8(css ? css : ""));
}

const char *HostGetSetting(const char *key) {
	gSettingResult = Core::App().settings().readPref<QByteArray>(
		SettingKey(key),
		QByteArray()).toStdString();
	return gSettingResult.c_str();
}

void HostSetSetting(const char *key, const char *value) {
	Core::App().settings().writePref<QByteArray>(
		SettingKey(key),
		QByteArray(value ? value : ""));
	Core::App().saveSettingsDelayed();
}

void HostOnEvent(
		const char *event,
		TlyEventCallback callback,
		void *user) {
	if (!event || !*event || !callback) {
		return;
	}
	const auto id = CurrentPluginId();
	if (gLoading && gLoading->id == id) {
		gLoading->callbacks.push_back({ event, callback, user });
		return;
	}
	for (auto &plugin : gPlugins) {
		if (plugin->loaded() && plugin->id == id) {
			plugin->callbacks.push_back({ event, callback, user });
			return;
		}
	}
}

void HostOpenUrl(const char *url) {
	if (url && *url) {
		QDesktopServices::openUrl(QUrl(QString::fromUtf8(url)));
	}
}

void UnloadOne(Plugin &plugin) {
	if (plugin.deinit) {
		gCurrentPlugin = plugin.id.toStdString();
		plugin.deinit();
		gCurrentPlugin.clear();
	}
	plugin.callbacks.clear();
	plugin.deinit = nullptr;
	plugin.init = nullptr;
	plugin.info = nullptr;
	plugin.abi = nullptr;
	if (plugin.lib) {
		plugin.lib->unload();
		delete plugin.lib;
		plugin.lib = nullptr;
	}
	tly::css::RemovePluginCss(plugin.id);
	plugin.state = State::Disabled;
}

[[nodiscard]] bool LoadOne(Plugin &plugin) {
	auto lib = new QLibrary(QDir::toNativeSeparators(Folder() + plugin.fileName));
	lib->setLoadHints(QLibrary::ResolveAllSymbolsHint);
	if (!lib->load()) {
		plugin.state = State::Failed;
		plugin.error = lib->errorString();
		delete lib;
		return false;
	}
	const auto fail = [&](const QString &reason) {
		lib->unload();
		delete lib;
		plugin.state = State::Failed;
		plugin.error = reason;
		return false;
	};
	const auto abi = Resolve<int (*)()>(lib, "tly_plugin_abi_version");
	if (!abi) {
		return fail(u"tly_plugin_abi_version is missing"_q);
	}
	if (abi() != TLY_PLUGIN_ABI_VERSION) {
		return fail(u"Unsupported ABI version "_q + QString::number(abi()));
	}
	const auto info = Resolve<int (*)(TlyPluginInfo*)>(lib, "tly_plugin_info");
	const auto init = Resolve<int (*)(const TlyHostApi*)>(lib, "tly_plugin_init");
	const auto deinit = Resolve<void (*)()>(lib, "tly_plugin_deinit");
	if (!info || !init) {
		return fail(u"tly_plugin_info / tly_plugin_init is missing"_q);
	}
	auto data = TlyPluginInfo();
	if (!info(&data)) {
		return fail(u"tly_plugin_info() failed"_q);
	}
	plugin.id = QString::fromUtf8(data.id ? data.id : "");
	if (plugin.id.isEmpty()) {
		plugin.id = QFileInfo(plugin.fileName).completeBaseName();
	}
	plugin.name = QString::fromUtf8(data.name ? data.name : "");
	if (plugin.name.isEmpty()) {
		plugin.name = plugin.fileName;
	}
	plugin.author = QString::fromUtf8(data.author ? data.author : "");
	plugin.description = QString::fromUtf8(data.description ? data.description : "");
	plugin.version = QString::fromUtf8(data.version ? data.version : "");

	gCurrentPlugin = plugin.id.toStdString();
	gLoading = &plugin;
	const auto ok = init(&gHost);
	gLoading = nullptr;
	gCurrentPlugin.clear();
	if (!ok) {
		if (deinit) {
			gCurrentPlugin = plugin.id.toStdString();
			deinit();
			gCurrentPlugin.clear();
		}
		return fail(u"tly_plugin_init() returned 0"_q);
	}
	plugin.lib = lib;
	plugin.abi = abi;
	plugin.info = info;
	plugin.init = init;
	plugin.deinit = deinit;
	plugin.state = State::Loaded;
	plugin.error.clear();
	return true;
}

void Scan() {
	gPlugins.clear();
	const auto dir = QDir(Folder());
	const auto disabled = ReadDisabled();
	const auto files = dir.entryList(
		QStringList{ u"*.dll"_q },
		QDir::Files | QDir::Readable,
		QDir::Name);
	for (const auto &fileName : files) {
		auto plugin = std::make_unique<Plugin>();
		plugin->fileName = fileName;
		plugin->name = fileName;
		plugin->state = State::Disabled;
		if (!disabled.contains(fileName, Qt::CaseInsensitive)) {
			LoadOne(*plugin);
		}
		gPlugins.push_back(std::move(plugin));
	}
}

[[nodiscard]] Plugin *FindPlugin(const QString &fileName) {
	for (auto &plugin : gPlugins) {
		if (plugin->fileName == fileName) {
			return plugin.get();
		}
	}
	return nullptr;
}

} // namespace

QString Folder() {
	return tly::paths::Plugins();
}

const std::vector<std::unique_ptr<Plugin>> &List() {
	return gPlugins;
}

void Init() {
	if (gInitialized) {
		return;
	}
	gInitialized = true;
	tly::paths::EnsureDirs();
	gWorkDirUtf8 = tly::paths::Root().toUtf8();
	gHost = TlyHostApi();
	gHost.abi_version = TLY_PLUGIN_ABI_VERSION;
	gHost.log = &HostLog;
	gHost.notify = &HostNotify;
	gHost.get_mod = &HostGetMod;
	gHost.set_mod = &HostSetMod;
	gHost.set_css = &HostSetCss;
	gHost.get_setting = &HostGetSetting;
	gHost.set_setting = &HostSetSetting;
	gHost.on_event = &HostOnEvent;
	gHost.open_url = &HostOpenUrl;
	gHost.working_dir = gWorkDirUtf8.constData();

	Scan();

	tly::mods::Changed() | rpl::on_next([] {
		for (const auto &mod : tly::mods::All()) {
			FireEvent(
				u"mod_changed"_q,
				QString::fromUtf8(mod.key)
					+ (tly::mods::Enabled(mod.id) ? u"=1"_q : u"=0"_q));
		}
	}, gSubscriptions);
	tly::css::Changed() | rpl::on_next([] {
		FireEvent(u"theme_changed"_q);
	}, gSubscriptions);

	FireEvent(u"app_start"_q);
}

void Reload() {
	for (auto &plugin : gPlugins) {
		if (plugin->loaded()) {
			UnloadOne(*plugin);
		}
	}
	Scan();
	ChangedStream().fire({});
	FireEvent(u"plugins_reloaded"_q);
}

bool SetEnabled(const QString &fileName, bool enabled) {
	const auto plugin = FindPlugin(fileName);
	if (!plugin) {
		return false;
	}
	auto result = true;
	if (enabled) {
		if (!plugin->loaded()) {
			auto disabled = ReadDisabled();
			disabled.removeAll(fileName);
			WriteDisabled(disabled);
			result = LoadOne(*plugin);
		}
	} else {
		if (plugin->loaded()) {
			UnloadOne(*plugin);
		}
		auto disabled = ReadDisabled();
		if (!disabled.contains(fileName, Qt::CaseInsensitive)) {
			disabled.push_back(fileName);
			WriteDisabled(disabled);
		}
		plugin->state = State::Disabled;
		plugin->error.clear();
	}
	ChangedStream().fire({});
	return result;
}

void FireEvent(const QString &event, const QString &data) {
	const auto eventUtf8 = event.toUtf8();
	const auto dataUtf8 = data.toUtf8();
	for (auto &plugin : gPlugins) {
		if (!plugin->loaded() || plugin->callbacks.empty()) {
			continue;
		}
		const auto id = plugin->id.toStdString();
		const auto callbacks = plugin->callbacks;
		gCurrentPlugin = id;
		for (const auto &callback : callbacks) {
			if (callback.event == eventUtf8.toStdString()) {
				callback.fn(eventUtf8.constData(), dataUtf8.constData(), callback.user);
			}
		}
		gCurrentPlugin.clear();
	}
}

void OpenFolder() {
	QDesktopServices::openUrl(QUrl::fromLocalFile(Folder()));
}

rpl::producer<> Changed() {
	return ChangedStream().events();
}

} // namespace tly::plugins
