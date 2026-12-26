/*
 * Fernanda — A plain-text writing app for fiction, poetry, and long projects
 * Copyright (C) 2026 fairybow
 *
 * <https://fernanda.fairybow.com>
 * <https://github.com/fairybow/Fernanda>
 *
 * This program is free software, redistributable and/or modifiable under the
 * terms of the GNU GPL v3. It's distributed in the hope that it will be useful
 * but without any warranty (even the implied warranty of merchantability or
 * fitness for a particular purpose)
 *
 * See the LICENSE file or visit <https://www.gnu.org/licenses/>
 */

#pragma once

#include <QAbstractButton>
#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QDesktopServices>
#include <QEvent>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QUrl>
#include <QWidget>

#include <Coco/Debug.h>

#include "core/app/ThemeColors.h"
#include "core/app/Themes.h"
#include "core/vault/ThemeChoice.h"
#include "core/vault/Vault.h"
#include "core/vault/VaultConfig.h"
#include "ui/ThemePalettes.h"
#include "ui/settings/AccentColorPicker.h"
#include "ui/settings/FontFamilyBox.h"
#include "ui/settings/SettingRow.h"
#include "ui/settings/SettingsPage.h"
#include "ui/settings/ThemePicker.h"
#include "ui/widgets/DisplaySlider.h"
#include "ui/widgets/ToggleSwitch.h"

namespace Fernanda::Ui {

// The settings dialog's Appearance page, Obsidian's Appearance tab. The column,
// and how a page talks to its Vault, are SettingsPage's.
//
// - Color: whether the two themes are matched, a theme and an accent color for
//   the window, the same for the editor, and the folder of the user's own
//   themes. While the themes are matched, choosing one part's chooses the
//   other's (matchOtherTheme_). The accents take nothing from each other
// - Font: a family for text files, one each for Markdown and Fountain
//   (addOwnFont_), then Bold, Italic, and the size, which apply to them all
// - Interface: the tab header, the menu bar (not on macOS, where the system
//   owns it), and how PDFs are colored. A custom theme's colors can be used
//   with dark mode off, since a light theme's still show, so neither PDF switch
//   disables the other
class SettingsAppearancePage : public SettingsPage
{
    Q_OBJECT

public:
    // themes is App's, borrowed for its lists of custom themes and its folder
    SettingsAppearancePage(
        Vault* vault,
        Themes* themes,
        QWidget* parentSettingsDialog)
        : SettingsPage(vault, parentSettingsDialog)
        , themes_(themes)
    {
        setup_();
    }

    ~SettingsAppearancePage() override { TRACER; }

protected:
    // The system's accent may have changed. The event comes once the
    // application's palette is new, as in BaseWindow
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::ApplicationPaletteChange &&
            watched == qApp) {
            updateAccents_();
        }

        return SettingsPage::eventFilter(watched, event);
    }

private:
    Themes* themes_;
    ThemePicker* windowTheme_ = new ThemePicker(
        themes_,
        ThemePart::Window,
        vault()->config().windowTheme(),
        vault()->config().customWindowTheme(),
        content());
    ThemePicker* editorTheme_ = new ThemePicker(
        themes_,
        ThemePart::Editor,
        vault()->config().editorTheme(),
        vault()->config().customEditorTheme(),
        content());
    SettingRow* windowThemeRow_ = nullptr;
    SettingRow* editorThemeRow_ = nullptr;
    AccentColorPicker* windowAccent_ =
        new AccentColorPicker(vault()->config().windowAccent(), content());
    AccentColorPicker* editorAccent_ =
        new AccentColorPicker(vault()->config().editorAccent(), content());

    void setup_()
    {
        setupColorSection_();
        setupFontSection_();
        setupInterfaceSection_();
    }

    void setupColorSection_()
    {
        addHeading(tr("Color"));

        addSwitch(
            tr("Match themes"),
            tr("Choosing a theme for the window or editor chooses for both, if "
               "the other has one by that name."),
            vault()->config().matchThemes(),
            &VaultConfig::setMatchThemes);
        windowThemeRow_ = addTheme_(
            tr("Window theme"),
            ThemePart::Window,
            windowTheme_,
            &VaultConfig::setWindowTheme,
            &VaultConfig::setCustomWindowTheme);
        addAccent_(
            tr("Window accent"),
            tr("The color of buttons, switches, and pins. Follows the theme "
               "until you choose one."),
            windowAccent_,
            &VaultConfig::setWindowAccent);
        editorThemeRow_ = addTheme_(
            tr("Editor theme"),
            ThemePart::Editor,
            editorTheme_,
            &VaultConfig::setEditorTheme,
            &VaultConfig::setCustomEditorTheme);
        addAccent_(
            tr("Editor accent"),
            tr("The color of headings, links, and selected text. Follows the "
               "theme until you choose one."),
            editorAccent_,
            &VaultConfig::setEditorAccent);

        updateThemes_();
        connect(
            vault(),
            &Vault::configChanged,
            this,
            &SettingsAppearancePage::updateThemes_);

        updateAccents_();
        connect(
            vault(),
            &Vault::configChanged,
            this,
            &SettingsAppearancePage::updateAccents_);
        connect(
            themes_,
            &Themes::changed,
            this,
            &SettingsAppearancePage::updateAccents_);
        qApp->installEventFilter(this);

        // The folder is made here, so there's always one to show
        auto* show_folder = new QPushButton(tr("Show folder"), content());
        connect(show_folder, &QPushButton::clicked, this, [this] {
            themes_->ensureUserFolder();
            QDesktopServices::openUrl(
                QUrl::fromLocalFile(themes_->userFolder().toQString()));
        });
        addRow(
            tr("Themes folder"),
            tr("Your own custom themes, for every vault, in %1. Changes show "
               "as soon as a file is saved.")
                .arg(themes_->userFolder().prettyQString()),
            show_folder);
    }

    // A part's theme: its circles, with the chosen one's name under the row's
    // own (updateThemes_), so what a circle means is written out
    SettingRow* addTheme_(
        const QString& name,
        ThemePart part,
        ThemePicker* picker,
        bool (VaultConfig::*setter)(ThemeChoice),
        bool (VaultConfig::*customSetter)(const QString&))
    {
        connect(
            picker,
            &ThemePicker::themeChosen,
            this,
            [this, part, setter](ThemeChoice chosen) {
                vault()->setConfig(setter, chosen);
                matchOtherTheme_(part);
            });

        connect(
            picker,
            &ThemePicker::customThemeChosen,
            this,
            [this, part, customSetter](const QString& chosen) {
                vault()->setConfig(customSetter, chosen);
                matchOtherTheme_(part);
            });

        return addRow(name, QString{}, picker);
    }

    // While the themes are matched, give the other part the theme just chosen
    // for this one. A custom theme that doesn't color the other part leaves it
    // as it is, so a window-only theme can go around any editor theme
    void matchOtherTheme_(ThemePart part)
    {
        const auto& config = vault()->config();

        if (!config.matchThemes()) {
            return;
        }

        auto is_window = part == ThemePart::Window;
        auto theme = is_window ? config.windowTheme() : config.editorTheme();

        if (theme == ThemeChoice::Custom) {
            auto name = is_window ? config.customWindowTheme()
                                  : config.customEditorTheme();
            auto other = is_window ? ThemePart::Editor : ThemePart::Window;

            if (!themes_->colors(other, name)) {
                return;
            }

            // The name first, or choosing Custom would give the other part its
            // last custom theme for a moment
            vault()->setConfig(
                is_window ? &VaultConfig::setCustomEditorTheme
                          : &VaultConfig::setCustomWindowTheme,
                name);
        }

        vault()->setConfig(
            is_window ? &VaultConfig::setEditorTheme
                      : &VaultConfig::setWindowTheme,
            theme);
    }

    // Show each part's theme, which choosing the other's may have changed
    void updateThemes_()
    {
        const auto& config = vault()->config();

        windowTheme_->setTheme(
            config.windowTheme(),
            config.customWindowTheme());
        windowThemeRow_->setDescription(themeText_(config.windowTheme()));
        editorTheme_->setTheme(
            config.editorTheme(),
            config.customEditorTheme());
        editorThemeRow_->setDescription(themeText_(config.editorTheme()));
    }

    void addAccent_(
        const QString& name,
        const QString& description,
        AccentColorPicker* picker,
        bool (VaultConfig::*setter)(const QString&))
    {
        connect(
            picker,
            &AccentColorPicker::colorChosen,
            this,
            [this, setter](const QString& color) {
                vault()->setConfig(setter, color);
            });

        addRow(name, description, picker);
    }

    // Show each part's accent, which changes with its theme, its theme's file,
    // and the system
    void updateAccents_()
    {
        const auto& config = vault()->config();

        windowAccent_->setColorInUse(
            ThemePalettes::accent(
                config.windowTheme(),
                themes_->colors(ThemePart::Window, config.customWindowTheme()),
                QColor(config.windowAccent())));
        editorAccent_->setColorInUse(
            ThemePalettes::accent(
                config.editorTheme(),
                themes_->colors(ThemePart::Editor, config.customEditorTheme()),
                QColor(config.editorAccent())));
    }

    [[nodiscard]] static QString themeText_(ThemeChoice theme)
    {
        switch (theme) {
        case ThemeChoice::System:
            return tr("System");
        case ThemeChoice::Light:
            return tr("Light");
        case ThemeChoice::Dark:
            return tr("Dark");
        case ThemeChoice::Custom:
            return tr("Custom");
        }

        return {};
    }

    void setupFontSection_()
    {
        const auto& config = vault()->config();

        addHeading(tr("Font"));

        // Read through family(), the item's data: a missing family's label
        // carries "(not installed)", and its data is the bare name
        auto* family = new FontFamilyBox(config.textFontFamily(), content());
        connect(family, &QComboBox::currentIndexChanged, this, [this, family] {
            vault()->setConfig(
                &VaultConfig::setTextFontFamily,
                family->family());
        });
        addRow(
            tr("Text font"),
            tr("The font used for text in the editor."),
            family);

        addOwnFont_(
            tr("Use the text font for Markdown"),
            tr("Show Markdown files in the text font rather than a font of "
               "their own."),
            config.markdownUsesTextFont(),
            &VaultConfig::setMarkdownUsesTextFont,
            tr("Markdown font"),
            tr("The font used for Markdown files in the editor."),
            config.markdownFontFamily(),
            &VaultConfig::setMarkdownFontFamily);

        addOwnFont_(
            tr("Use the text font for Fountain"),
            tr("Show Fountain screenplays in the text font rather than a font "
               "of their own."),
            config.fountainUsesTextFont(),
            &VaultConfig::setFountainUsesTextFont,
            tr("Fountain font"),
            tr("The font used for Fountain files in the editor."),
            config.fountainFontFamily(),
            &VaultConfig::setFountainFontFamily);

        auto* bold = new ToggleSwitch(content());
        bold->setChecked(config.textFontBold());
        connect(bold, &QAbstractButton::toggled, this, [this](bool checked) {
            vault()->setConfig(&VaultConfig::setTextFontBold, checked);
        });
        addRow(tr("Bold"), tr("Show the text in bold."), bold);

        auto* italic = new ToggleSwitch(content());
        italic->setChecked(config.textFontItalic());
        connect(italic, &QAbstractButton::toggled, this, [this](bool checked) {
            vault()->setConfig(&VaultConfig::setTextFontItalic, checked);
        });
        addRow(tr("Italic"), tr("Show the text in italics."), italic);

        // Applies live while dragging; the Vault writes once it settles
        auto* size = new DisplaySlider(
            VaultConfig::MIN_TEXT_FONT_SIZE,
            VaultConfig::MAX_TEXT_FONT_SIZE,
            config.textFontSize(),
            content());
        connect(size, &DisplaySlider::valueChanged, this, [this](int value) {
            vault()->setConfig(&VaultConfig::setTextFontSize, value);
        });
        addRow(tr("Font size"), tr("The text's size, in points."), size);

        // Ctrl+wheel and the zoom actions change the size while the dialog is
        // open, so the slider follows. The setConfig its valueChanged sends
        // back carries the value already set, which changes nothing
        connect(vault(), &Vault::configChanged, size, [this, size] {
            size->setValue(vault()->config().textFontSize());
        });
    }

    // A file type's own font: a switch to use the text font for the type, then
    // the type's family box, which applies only while the switch is off. Read
    // through family(), as the text font's box is
    void addOwnFont_(
        const QString& usesName,
        const QString& usesDescription,
        bool uses,
        bool (VaultConfig::*usesSetter)(bool),
        const QString& familyName,
        const QString& familyDescription,
        const QString& family,
        bool (VaultConfig::*familySetter)(const QString&))
    {
        auto uses_text_font =
            addSwitch(usesName, usesDescription, uses, usesSetter);

        auto* box = new FontFamilyBox(family, content());
        connect(
            box,
            &QComboBox::currentIndexChanged,
            this,
            [this, box, familySetter] {
                vault()->setConfig(familySetter, box->family());
            });
        auto* row = addRow(familyName, familyDescription, box);

        row->setEnabled(!uses_text_font.toggle->isChecked());
        connect(
            uses_text_font.toggle,
            &QAbstractButton::toggled,
            row,
            [row](bool checked) { row->setEnabled(!checked); });
    }

    void setupInterfaceSection_()
    {
        const auto& config = vault()->config();

        addHeading(tr("Interface"));

        auto* header = new ToggleSwitch(content());
        header->setChecked(config.tabHeader());
        connect(header, &QAbstractButton::toggled, this, [this](bool checked) {
            vault()->setConfig(&VaultConfig::setTabHeader, checked);
        });
        addRow(
            tr("Show tab title bar"),
            tr("Show a header at the top of every tab, with its back and "
               "forward arrows and its file's path."),
            header);

#if !defined(Q_OS_MACOS)
        auto* menu_bar = new ToggleSwitch(content());
        menu_bar->setChecked(config.menuBar());
        connect(
            menu_bar,
            &QAbstractButton::toggled,
            this,
            [this](bool checked) {
                vault()->setConfig(&VaultConfig::setMenuBar, checked);
            });
        addRow(
            tr("Show menu bar"),
            tr("Show the File, Edit, and View menus at the top of the window. "
               "Ctrl+M shows or hides it at any time."),
            menu_bar);

        // Ctrl+M changes the setting while the dialog is hidden, so the switch
        // follows. Not signal-blocked, since toggled moves the thumb; the
        // setConfig it sends back carries the value already set, which changes
        // nothing
        connect(vault(), &Vault::configChanged, menu_bar, [this, menu_bar] {
            menu_bar->setChecked(vault()->config().menuBar());
        });
#endif

        addSwitch(
            tr("PDFs follow dark mode"),
            tr("When the editor is dark, show PDF pages with light text on a "
               "dark page. Pictures are recolored too."),
            config.pdfFollowsDarkMode(),
            &VaultConfig::setPdfFollowsDarkMode);
        addSwitch(
            tr("Use theme colors in PDFs"),
            tr("Show PDF pages in a custom editor theme's colors. With a dark "
               "theme, this needs \"PDFs follow dark mode\" to be on too."),
            config.pdfUsesThemeColors(),
            &VaultConfig::setPdfUsesThemeColors);
    }
};

} // namespace Fernanda::Ui
