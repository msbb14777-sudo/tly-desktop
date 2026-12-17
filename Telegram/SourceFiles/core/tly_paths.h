/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QString>

namespace tly::paths {

// Working directory, with a trailing slash.
[[nodiscard]] QString Root();
// <working dir>/tly_themes/ with a trailing slash.
[[nodiscard]] QString Themes();
// <working dir>/tly_plugins/ with a trailing slash.
[[nodiscard]] QString Plugins();
void EnsureDirs();

} // namespace tly::paths
