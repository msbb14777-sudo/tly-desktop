/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "core/tly_plugin_sdk.h"
#include "rpl/rpl/event_stream.h"
#include "rpl/rpl/producer.h"

#include <memory>
#include <string>
#include <vector>

#include <QString>

class QLibrary;

namespace tly::plugins {

enum class State {
	Loaded,
	Disabled,
	Failed,
};

struct Callback {
	std::string event;
	TlyEventCallback fn = nullptr;
	void *user = nullptr;
};

struct Plugin {
	QString fileName;
	QString id;
	QString name;
	QString author;
	QString description;
	QString version;
	QString error;
	State state = State::Disabled;

	QLibrary *lib = nullptr;
	int (*abi)() = nullptr;
	int (*info)(TlyPluginInfo *) = nullptr;
	int (*init)(const TlyHostApi *) = nullptr;
	void (*deinit)() = nullptr;
	std::vector<Callback> callbacks;

	[[nodiscard]] bool loaded() const {
		return state == State::Loaded;
	}
};

// Loads all enabled plugins from the plugins folder.
void Init();

[[nodiscard]] const std::vector<std::unique_ptr<Plugin>> &List();

// Re-scans the folder: unloads everything and loads the enabled ones again.
void Reload();

// Enables or disables a plugin right now. Returns false when the plugin
// failed to load (the reason is stored in Plugin::error).
bool SetEnabled(const QString &fileName, bool enabled);

// Sends an event to every loaded plugin.
void FireEvent(const QString &event, const QString &data = QString());

[[nodiscard]] QString Folder();
void OpenFolder();
[[nodiscard]] rpl::producer<> Changed();

} // namespace tly::plugins
