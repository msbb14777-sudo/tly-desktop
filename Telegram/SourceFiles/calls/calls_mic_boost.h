/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "core/core_settings.h"

#include <string_view>

namespace tly::micboost {

// Implemented inside lib_webrtc (webrtc_openal_adm.cpp), where the
// recorded samples are amplified before they are passed to the encoder.
void SetEnabled(bool enabled);
void SetGainDb(int db);
[[nodiscard]] bool Enabled();
[[nodiscard]] int GainDb();

inline constexpr auto kEnabledKey = std::string_view("tly.mic.boost.enabled");
inline constexpr auto kGainKey = std::string_view("tly.mic.boost.gain");
inline constexpr auto kDefaultEnabled = true;
inline constexpr auto kDefaultGainDb = 30;
inline constexpr auto kMinGainDb = 0;
inline constexpr auto kMaxGainDb = 30;

inline void ApplyFromSettings(Core::Settings &settings) {
	SetEnabled(settings.readPref<bool>(kEnabledKey, kDefaultEnabled));
	SetGainDb(settings.readPref<int>(kGainKey, kDefaultGainDb));
}

inline void SaveToSettings(
		Core::Settings &settings,
		bool enabled,
		int db) {
	settings.writePref<bool>(kEnabledKey, enabled);
	settings.writePref<int>(kGainKey, db);
	SetEnabled(enabled);
	SetGainDb(db);
}

} // namespace tly::micboost
