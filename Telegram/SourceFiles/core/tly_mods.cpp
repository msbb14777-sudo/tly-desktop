/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "core/tly_mods.h"

#include "core/core_settings.h"
#include "ui/power_saving.h"

#include "rpl/rpl.h"

namespace tly::mods {
namespace {

const auto kMods = std::vector<Mod>{
	{
		Id::HideSponsored,
		"hide_sponsored",
		"Hide sponsored messages",
		"إخفاء الرسائل الإعلانية",
		"Never show sponsored messages in channels.",
		"لا تظهر الرسائل الإعلانية في القنوات أبدًا.",
		true,
	},
	{
		Id::HideTyping,
		"hide_typing",
		"Hide typing indicator",
		"إخفاء (يكتب...)",
		"Hide 'typing...' in the chat list and chat header.",
		"إخفاء عبارة (يكتب...) من قائمة المحادثات ورأس المحادثة.",
		false,
	},
	{
		Id::HideLastSeen,
		"hide_last_seen",
		"Hide online / last seen",
		"إخفاء (متصل الآن) وآخر ظهور",
		"Hide online status and last seen time everywhere.",
		"إخفاء حالة الاتصال ووقت آخر ظهور في كل مكان.",
		false,
	},
	{
		Id::HidePhone,
		"hide_phone",
		"Hide phone number",
		"إخفاء رقم الهاتف",
		"Hide phone numbers in user profiles.",
		"إخفاء أرقام الهواتف من الملف الشخصي.",
		false,
	},
	{
		Id::HideCallButton,
		"hide_call_button",
		"Hide call button",
		"إخفاء زر الاتصال",
		"Hide the call button in the chat top bar.",
		"إخفاء زر الاتصال من شريط المحادثة العلوي.",
		false,
	},
	{
		Id::NoAnimations,
		"no_animations",
		"Disable animations",
		"تعطيل الحركات والمؤثرات",
		"Turns off UI animations, animated stickers and emoji.",
		"إيقاف حركات الواجهة والملصقات المتحركة والإيموجي المتحركة.",
		false,
	},
	{
		Id::HideEmojiStatus,
		"hide_emoji_status",
		"Hide animated emoji status",
		"إخفاء حالات الإيموجي المتحركة",
		"Show emoji statuses without animation.",
		"عرض حالات الإيموجي بشكل ثابت بدون حركة.",
		false,
	},
};

std::array<std::atomic<bool>, kCount> gEnabled = {};

[[nodiscard]] int IndexOf(std::string_view key) {
	const auto &all = kMods;
	for (auto i = 0; i != all.size(); ++i) {
		if (all[i].key == key) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

auto &ChangedStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

[[nodiscard]] std::string KeyOf(Id id) {
	const auto &key = kMods[static_cast<int>(id)].key;
	return "tly.mods." + std::string(key);
}

void ApplyPowerSaving() {
	PowerSaving::SetForceAll(Enabled(Id::NoAnimations));
	PowerSaving::SetExtra(
		PowerSaving::Flag::kEmojiStatus,
		Enabled(Id::HideEmojiStatus));
}

} // namespace

const std::vector<Mod> &All() {
	return kMods;
}

const Mod *Find(std::string_view key) {
	const auto index = IndexOf(key);
	return (index >= 0) ? &kMods[index] : nullptr;
}

void Load(Core::Settings &settings) {
	for (const auto &mod : kMods) {
		gEnabled[static_cast<int>(mod.id)] = settings.readPref<bool>(
			KeyOf(mod.id),
			mod.byDefault);
	}
	ApplyPowerSaving();
}

bool Enabled(Id id) {
	return gEnabled[static_cast<int>(id)].load(std::memory_order_relaxed);
}

bool Enabled(std::string_view key) {
	const auto index = IndexOf(key);
	return (index >= 0) && Enabled(kMods[index].id);
}

void SetEnabled(Id id, bool enabled) {
	if (Enabled(id) == enabled) {
		return;
	}
	gEnabled[static_cast<int>(id)] = enabled;
	if (id == Id::NoAnimations || id == Id::HideEmojiStatus) {
		ApplyPowerSaving();
	}
	ChangedStream().fire({});
}

void SetEnabledByKey(std::string_view key, bool enabled) {
	const auto index = IndexOf(key);
	if (index >= 0) {
		SetEnabled(kMods[index].id, enabled);
	}
}

void Save(Core::Settings &settings) {
	for (const auto &mod : kMods) {
		settings.writePref<bool>(KeyOf(mod.id), Enabled(mod.id));
	}
}

rpl::producer<> Changed() {
	return ChangedStream().events();
}

rpl::producer<bool> EnabledValue(Id id) {
	return rpl::single(Enabled(id))
		| rpl::then(Changed() | rpl::map([=] { return Enabled(id); }))
		| rpl::distinct_until_changed();
}

} // namespace tly::mods
