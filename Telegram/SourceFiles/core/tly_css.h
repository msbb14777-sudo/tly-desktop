/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "rpl/rpl/event_stream.h"
#include "rpl/rpl/producer.h"

#include <QString>
#include <QStringList>

namespace tly::css {

// Creates the folders, loads the saved state, applies the CSS
// and starts watching the themes folder for changes.
void Init();

[[nodiscard]] QString Folder();

// QuickCSS: live CSS text edited inside the app.
[[nodiscard]] QString QuickCss();
void SetQuickCss(const QString &css);

// Themes: *.css files in the themes folder.
[[nodiscard]] QStringList Themes();
[[nodiscard]] bool ThemeEnabled(const QString &fileName);
void SetThemeEnabled(const QString &fileName, bool enabled);

// Copies the file into the themes folder and enables it.
// Returns the new file name or an empty string on failure.
[[nodiscard]] QString ImportThemeFile(const QString &path);

// Re-reads all files from the disk and applies them.
void Reload();

// CSS added by a plugin, lives until the plugin is unloaded.
void SetPluginCss(const QString &pluginId, const QString &css);
void RemovePluginCss(const QString &pluginId);

// Fires when the themes list, their state or QuickCSS changed.
[[nodiscard]] rpl::producer<> Changed();

// Fires only when the list of theme files or their state changed.
[[nodiscard]] rpl::producer<> ThemesChanged();

} // namespace tly::css
