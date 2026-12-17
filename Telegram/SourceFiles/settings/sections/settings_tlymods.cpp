/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "settings/sections/settings_tlymods.h"

#include "base/call_delayed.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/tly_css.h"
#include "core/tly_mods.h"
#include "core/tly_paths.h"
#include "core/tly_plugins.h"
#include "lang/lang_keys.h"
#include "rpl/rpl.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "settings/sections/settings_main.h"
#include "ui/ph.h"
#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/text/text_entity.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include <QDesktopServices>
#include <QFileDialog>
#include <QUrl>

#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

namespace Settings {
namespace {

using namespace Builder;

constexpr auto kQuickCssMinLines = 5;
constexpr auto kQuickCssMaxLines = 14;
constexpr auto kEditorLineHeight = 22;

[[nodiscard]] QString DualText(const char *ar, const char *en) {
	return QString::fromUtf8(ar) + u" — "_q + QString::fromUtf8(en);
}

[[nodiscard]] QString ModTitle(const tly::mods::Mod &mod) {
	return DualText(mod.titleAr, mod.titleEn);
}

[[nodiscard]] QString ModDescription(const tly::mods::Mod &mod) {
	return DualText(mod.descAr, mod.descEn);
}

void SaveMods() {
	tly::mods::Save(Core::App().settings());
	Core::App().saveSettingsDelayed();
}

void BuildMods(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"tly/mods"_q,
		.title = rpl::single(u"المودات — Mods"_q),
		.keywords = { u"mods"_q, u"mod"_q, u"مودات"_q, u"تعديلات"_q },
	});
	builder.addDividerText(rpl::single(
		u"شغّل أو أطفئ أي ميزة بضغطة، وتتطبق فورًا بدون تسجيل خروج. "
		"Toggle any tweak instantly, no restart needed."_q));

	for (const auto &mod : tly::mods::All()) {
		const auto id = mod.id;
		const auto key = QString::fromUtf8(mod.key);
		const auto button = builder.addButton({
			.id = u"tly/mod/"_q + key,
			.title = rpl::single(ModTitle(mod)),
			.st = &st::settingsButtonNoIcon,
			.toggled = tly::mods::EnabledValue(id),
			.keywords = { key, u"mod"_q, u"تعديل"_q, u"مود"_q },
		});
		if (button) {
			button->toggledChanges()
				| rpl::filter([=](bool value) {
					return (value != tly::mods::Enabled(id));
				})
				| rpl::on_next([=](bool value) {
					tly::mods::SetEnabled(id, value);
					SaveMods();
				}, button->lifetime());
		}
		builder.addDividerText(rpl::single(ModDescription(mod)));
	}
}

[[nodiscard]] QString PluginStatusText(const tly::plugins::Plugin &plugin) {
	switch (plugin.state) {
	case tly::plugins::State::Loaded:
		return u"شغالة — on"_q;
	case tly::plugins::State::Failed:
		return u"فشلت — failed: "_q + plugin.error;
	case tly::plugins::State::Disabled:
		return u"مطفية — off"_q;
	}
	return QString();
}

[[nodiscard]] QString PluginTitle(const tly::plugins::Plugin &plugin) {
	auto result = plugin.name.isEmpty()
		? plugin.fileName
		: plugin.name;
	if (!plugin.version.isEmpty()) {
		result += u"  v"_q + plugin.version;
	}
	if (!plugin.author.isEmpty()) {
		result += u"  ·  "_q + plugin.author;
	}
	return result + u"  ·  "_q + PluginStatusText(plugin);
}

[[nodiscard]] const tly::plugins::Plugin *FindPlugin(const QString &fileName) {
	for (const auto &plugin : tly::plugins::List()) {
		if (plugin->fileName == fileName) {
			return plugin.get();
		}
	}
	return nullptr;
}

void RebuildPluginRows(not_null<Ui::VerticalLayout*> box) {
	box->clear();
	const auto &list = tly::plugins::List();
	if (list.empty()) {
		box->add(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(
					u"ما فيه إضافات بعد. حط ملفات .dll داخل مجلد tly_plugins "
					"بجانب tly.exe وبتنكتشف تلقائيًا.\n"
					"No plugins yet. Drop plugin .dll files into the "
					"tly_plugins folder next to tly.exe."_q),
				st::boxLabel),
			st::settingsButtonNoIcon.padding);
		return;
	}
	for (const auto &plugin : list) {
		const auto fileName = plugin->fileName;
		const auto button = box->add(
			object_ptr<Ui::SettingsButton>(
				box,
				rpl::single(PluginTitle(*plugin)),
				st::settingsButtonNoIcon));
		button->toggleOn(rpl::single(plugin->loaded()));
		button->toggledChanges()
			| rpl::filter([=](bool value) {
				const auto plugin = FindPlugin(fileName);
				return plugin && (value != plugin->loaded());
			})
			| rpl::on_next([=](bool value) {
				base::call_delayed(crl::time(10), box, [=] {
					const auto ok = tly::plugins::SetEnabled(fileName, value);
					if (!ok && value) {
						Ui::Toast::Show(
							u"فشل تحميل الإضافة — Plugin failed to load"_q);
					}
				});
			}, button->lifetime());
	}
}

void BuildPlugins(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"tly/plugins"_q,
		.title = rpl::single(u"الإضافات — Plugins"_q),
		.keywords = { u"plugins"_q, u"plugin"_q, u"addons"_q, u"إضافات"_q },
	});
	builder.addDividerText(rpl::single(
		u"الإضافات ملفات .dll تحطها في مجلد tly_plugins وتشتغل مباشرة. "
		"ثبّت فقط إضافات تثق فيها. Only install plugins you trust."_q));

	builder.addButton({
		.id = u"tly/plugins/folder"_q,
		.title = rpl::single(u"فتح مجلد الإضافات — Open plugins folder"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [] { tly::plugins::OpenFolder(); },
		.keywords = { u"folder"_q, u"مجلد"_q, u"plugins"_q },
	});
	builder.addButton({
		.id = u"tly/plugins/reload"_q,
		.title = rpl::single(u"إعادة تحميل الإضافات — Reload plugins"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [] {
			tly::plugins::Reload();
			Ui::Toast::Show(u"تم إعادة تحميل الإضافات — Plugins reloaded"_q);
		},
		.keywords = { u"reload"_q, u"rescan"_q, u"إعادة"_q },
	});

	builder.add([=](const WidgetContext &ctx) {
		const auto box = ctx.container->add(
			object_ptr<Ui::VerticalLayout>(ctx.container));
		RebuildPluginRows(box);
		tly::plugins::Changed()
			| rpl::on_next([=] { RebuildPluginRows(box); }, box->lifetime());
		return SectionBuilder::WidgetToAdd{};
	}, [] {
		return SearchEntry{
			.id = u"tly/plugins/list"_q,
			.title = u"قائمة الإضافات — Plugins list"_q,
			.keywords = { u"plugins"_q, u"إضافات"_q },
		};
	});
}

void RebuildThemeRows(not_null<Ui::VerticalLayout*> box) {
	box->clear();
	const auto themes = tly::css::Themes();
	if (themes.isEmpty()) {
		box->add(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(
					u"ما فيه ملفات ثيم بعد، ضع ملفات .css في مجلد tly_themes "
					"بجانب tly.exe.\n"
					"No theme files yet. Put .css files into the "
					"tly_themes folder."_q),
				st::boxLabel),
			st::settingsButtonNoIcon.padding);
		return;
	}
	for (const auto &fileName : themes) {
		const auto button = box->add(
			object_ptr<Ui::SettingsButton>(
				box,
				rpl::single(fileName),
				st::settingsButtonNoIcon));
		button->toggleOn(rpl::single(tly::css::ThemeEnabled(fileName)));
		button->toggledChanges()
			| rpl::filter([=](bool value) {
				return (value != tly::css::ThemeEnabled(fileName));
			})
			| rpl::on_next([=](bool value) {
				base::call_delayed(crl::time(10), box, [=] {
					tly::css::SetThemeEnabled(fileName, value);
				});
			}, button->lifetime());
	}
}

void BuildThemes(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"tly/themes"_q,
		.title = rpl::single(u"الثيمات — Themes"_q),
		.keywords = { u"themes"_q, u"css"_q, u"ثيمات"_q },
	});

	builder.addButton({
		.id = u"tly/themes/folder"_q,
		.title = rpl::single(u"فتح مجلد الثيمات — Open themes folder"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [] {
			QDesktopServices::openUrl(
				QUrl::fromLocalFile(tly::css::Folder()));
		},
		.keywords = { u"folder"_q, u"themes"_q, u"مجلد"_q },
	});
	builder.addButton({
		.id = u"tly/themes/import"_q,
		.title = rpl::single(u"استيراد ملف CSS — Import CSS file"_q),
		.st = &st::settingsButtonNoIcon,
		.onClick = [] {
			const auto path = QFileDialog::getOpenFileName(
				nullptr,
				u"Choose a CSS theme"_q,
				QString(),
				u"CSS files (*.css);;All files (*)"_q);
			if (path.isEmpty()) {
				return;
			}
			const auto name = tly::css::ImportThemeFile(path);
			if (name.isEmpty()) {
				Ui::Toast::Show(u"فشل الاستيراد — Import failed"_q);
			} else {
				Ui::Toast::Show(u"تم إضافة الثيم — Theme added"_q);
			}
		},
		.keywords = { u"import"_q, u"css"_q, u"استيراد"_q },
	});

	builder.add([=](const WidgetContext &ctx) {
		const auto box = ctx.container->add(
			object_ptr<Ui::VerticalLayout>(ctx.container));
		RebuildThemeRows(box);
		tly::css::ThemesChanged()
			| rpl::on_next([=] { RebuildThemeRows(box); }, box->lifetime());
		return SectionBuilder::WidgetToAdd{};
	}, [] {
		return SearchEntry{
			.id = u"tly/themes/list"_q,
			.title = u"قائمة الثيمات — Themes list"_q,
			.keywords = { u"themes"_q, u"css"_q, u"ثيمات"_q },
		};
	});

	builder.addSkip();
	builder.addSubsectionTitle({
		.id = u"tly/quickcss"_q,
		.title = rpl::single(u"QuickCSS — كود CSS مباشر"_q),
		.keywords = { u"quickcss"_q, u"css"_q },
	});
	builder.addDividerText(rpl::single(
		u"اكتب CSS هنا ويتطبق فورًا على التطبيق. "
		"Live CSS, applied as you type."_q));

	builder.add([](const WidgetContext &ctx) {
		const auto container = ctx.container.get();
		auto field = object_ptr<Ui::InputField>(
			container,
			st::defaultInputField,
			Ui::InputField::Mode::MultiLine,
			rpl::single(QString()),
			TextWithTags{ tly::css::QuickCss(), {} });
		const auto raw = field.data();
		raw->setMinHeight(kEditorLineHeight * kQuickCssMinLines);
		raw->setMaxHeight(kEditorLineHeight * kQuickCssMaxLines);
		raw->changes()
			| rpl::on_next([=] {
				tly::css::SetQuickCss(raw->getTextWithTags().text);
			}, raw->lifetime());
		container->add(
			std::move(field),
			st::settingsButtonNoIcon.padding);
		return SectionBuilder::WidgetToAdd{};
	}, [] {
		return SearchEntry{
			.id = u"tly/quickcss/editor"_q,
			.title = u"QuickCSS — كود CSS مباشر"_q,
			.keywords = { u"quickcss"_q, u"css"_q },
		};
	});
}

void BuildTlyMods(SectionBuilder &builder) {
	builder.addDividerText(rpl::single(
		u"كل الميزات هنا تقدر تشغلها وتطفئها بضغطة، مثل Vencord للديسكورد. "
		"Every tweak here can be toggled, just like Vencord."_q));
	BuildMods(builder);
	BuildPlugins(builder);
	BuildThemes(builder);
}

class TlyMods : public Section<TlyMods> {
public:
	TlyMods(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

TlyMods::TlyMods(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
	tly::plugins::FireEvent(u"settings_open"_q);
}

rpl::producer<QString> TlyMods::title() {
	return rpl::single(u"tly Mods — تعديلات tly"_q);
}

void TlyMods::setupContent() {
	const auto container = Ui::CreateChild<Ui::VerticalLayout>(this);

	const SectionBuildMethod buildMethod = [](
			not_null<Ui::VerticalLayout*> container,
			not_null<Window::SessionController*> controller,
			Fn<void(Type)> showOther,
			rpl::producer<> showFinished) {
		auto builder = SectionBuilder(WidgetContext{
			.container = container,
			.controller = controller,
			.showOther = std::move(showOther),
			.isPaused = Window::PausedIn(
				controller,
				Window::GifPauseReason::Layer),
		});
		BuildTlyMods(builder);
		(void)showFinished;
	};

	build(container, buildMethod);

	Ui::ResizeFitChild(this, container);
}

const ph::phrase kTitle(u"tly Mods — تعديلات tly"_q);

const auto kMeta = BuildHelper({
	.id = TlyMods::Id(),
	.parentId = MainId(),
	.title = &kTitle,
	.icon = &st::menuIconPalette,
}, [](SectionBuilder &builder) {
	BuildTlyMods(builder);
});

} // namespace

Type TlyModsId() {
	return TlyMods::Id();
}

} // namespace Settings
