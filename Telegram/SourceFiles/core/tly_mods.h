/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "rpl/rpl/event_stream.h"
#include "rpl/rpl/producer.h"
#include "rpl/rpl/variable.h"

#include <array>
#include <atomic>
#include <string_view>
#include <vector>

namespace Core {
class Settings;
} // namespace Core

namespace tly::mods {

enum class Id {
	HideSponsored,
	HideTyping,
	HideLastSeen,
	HidePhone,
	HideCallButton,
	NoAnimations,
	HideEmojiStatus,
	kCount,
};

inline constexpr int kCount = static_cast<int>(Id::kCount);

struct Mod {
	Id id;
	std::string_view key; // Settings key suffix and plugin-facing id.
	const char *titleEn;
	const char *titleAr;
	const char *descEn;
	const char *descAr;
	bool byDefault;
};

[[nodiscard]] const std::vector<Mod> &All();
[[nodiscard]] const Mod *Find(std::string_view key);

// Reads all mods from the settings and applies the startup effects.
void Load(Core::Settings &settings);

// Hot path, safe to call from any code path, no allocations.
[[nodiscard]] bool Enabled(Id id);
[[nodiscard]] bool Enabled(std::string_view key);

// Changes the state in memory and fires Changed(), does not save.
void SetEnabled(Id id, bool enabled);
void SetEnabledByKey(std::string_view key, bool enabled);
void Save(Core::Settings &settings);

[[nodiscard]] rpl::producer<> Changed();
[[nodiscard]] rpl::producer<bool> EnabledValue(Id id);

} // namespace tly::mods
