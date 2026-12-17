/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

/*
 * tly plugin SDK (ABI version 1).
 *
 * A plugin is a regular DLL that exports the four functions below.
 * The host calls tly_plugin_abi_version() first, then tly_plugin_info(),
 * then tly_plugin_init() and finally tly_plugin_deinit() when the plugin
 * is unloaded. All functions use the default (cdecl) calling convention.
 *
 * Everything is plain C, strings are UTF-8 and are never freed by the host.
 * The host only calls the plugin from the main (UI) thread.
 */
#ifndef TLY_PLUGIN_SDK_H
#define TLY_PLUGIN_SDK_H

#define TLY_PLUGIN_ABI_VERSION 1

#if defined(_WIN32)
#  define TLY_PLUGIN_EXPORT __declspec(dllexport)
#else
#  define TLY_PLUGIN_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*TlyLogFn)(const char *message);
typedef void (*TlyNotifyFn)(const char *text);
/* Returns -1 for an unknown mod, 0 for off and 1 for on. */
typedef int (*TlyGetModFn)(const char *modId);
typedef void (*TlySetModFn)(const char *modId, int enabled);
/* Adds CSS for this plugin, an empty string removes it. */
typedef void (*TlySetCssFn)(const char *pluginId, const char *css);
/* Returns "" for a missing value, valid until the next host call. */
typedef const char *(*TlyGetSettingFn)(const char *key);
typedef void (*TlySetSettingFn)(const char *key, const char *value);
typedef void (*TlyOpenUrlFn)(const char *url);

typedef void (*TlyEventCallback)(
	const char *event,
	const char *data,
	void *userData);
typedef void (*TlyOnEventFn)(
	const char *event,
	TlyEventCallback callback,
	void *userData);

typedef struct TlyHostApi {
	int abi_version;
	TlyLogFn log;
	TlyNotifyFn notify;
	TlyGetModFn get_mod;
	TlySetModFn set_mod;
	TlySetCssFn set_css;
	TlyGetSettingFn get_setting;
	TlySetSettingFn set_setting;
	TlyOnEventFn on_event;
	TlyOpenUrlFn open_url;
	/* UTF-8, absolute, ends with a slash. */
	const char *working_dir;
} TlyHostApi;

typedef struct TlyPluginInfo {
	int abi_version;
	/* Unique id, for example "com.example.hello". */
	const char *id;
	const char *name;
	const char *author;
	const char *description;
	const char *version;
} TlyPluginInfo;

/*
 * Events sent by the host to plugins that subscribed with on_event():
 *
 * "app_start"       - the host has loaded the plugins.
 * "plugins_reloaded"- the plugins folder was re-scanned.
 * "mod_changed"     - data is "mod_id=0" or "mod_id=1".
 * "theme_changed"   - themes or QuickCSS were changed.
 * "settings_open"   - the tly Mods settings page was opened.
 * "settings_close"  - the tly Mods settings page was closed.
 */

/* Exported by the plugin: */
int tly_plugin_abi_version(void);
/* Fill the structure (static strings) and return 1 on success. */
int tly_plugin_info(TlyPluginInfo *info);
/* Return 1 on success, the host keeps the pointer until deinit. */
int tly_plugin_init(const TlyHostApi *host);
/* Called right before the DLL is unloaded. */
void tly_plugin_deinit(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* TLY_PLUGIN_SDK_H */
