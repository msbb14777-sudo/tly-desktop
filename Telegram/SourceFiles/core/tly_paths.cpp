/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/tly_paths.h"

#include "settings.h"

#include <QDir>

namespace tly::paths {

QString Root() {
	auto result = cWorkingDir();
	if (result.isEmpty()) {
		result = QDir::currentPath();
	}
	if (!result.endsWith('/') && !result.endsWith('\\')) {
		result += '/';
	}
	return result;
}

QString Themes() {
	return Root() + u"tly_themes/"_q;
}

QString Plugins() {
	return Root() + u"tly_plugins/"_q;
}

void EnsureDirs() {
	QDir().mkpath(Themes());
	QDir().mkpath(Plugins());
}

} // namespace tly::paths
