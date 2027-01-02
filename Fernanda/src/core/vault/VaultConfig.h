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

#include <optional>
#include <utility>

#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1StringView>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QtMinMax>

#include <Coco/Path.h>

#include "core/files/Io.h"
#include "core/files/JsonIo.h"
#include "core/vault/ThemeChoice.h"
#include "core/vault/VaultDotDir.h"

// Per-vault configuration: the committed files in <vaultRoot>/.fernanda/, the
// vault's counterpart of AppConfig. Vault owns it by value, and the settings
// dialog edits it only through Vault::setConfig, so every change is announced
// and saved.
//
// Like AppConfig, a plain value type whose getters fall back to defaults when
// a key is unset, so no caller knows whether a value came from disk. Its
// defaults are the constants below, apart from the spelling language, which
// follows the system's locale (defaultSpellcheckLanguage).
//
// Only set keys are written, so a fresh vault's files stay minimal, as
// Obsidian's do. A setter that leaves the resolved value unchanged stores
// nothing and returns false, so the Vault announces and saves only real
// changes.
//
// Two files: appearance.json holds the themes, whether the two are matched, the
// accent colors, the text, Markdown, and Fountain fonts, whether tabs show
// their header, as Obsidian's does, whether the window shows its menu bar, and
// whether PDFs follow dark mode; settings.json (Obsidian's app.json) holds the
// rest. load and save handle both.
//
// Each status bar item (WordCounter, CursorPosition) has a switch, and one for
// each part it shows; parts keep their values while the item is off. The focus
// timer has a switch and its lengths; the Git page, a switch; snapshots, a
// switch, how often, and how many to keep.
//
// QtCore-only, like the Vault: it stores the font's parts, and
// TextFileView::applyConfig builds the QFont
namespace Fernanda {

using namespace Qt::StringLiterals;

class VaultConfig
{
public:
    // --- Defaults ------------------------------------------------------------

    // The window and the editor are both the system's until chosen otherwise
    static constexpr auto DEFAULT_WINDOW_THEME = ThemeChoice::System;
    static constexpr auto DEFAULT_EDITOR_THEME = ThemeChoice::System;

    // The custom theme each has until one is picked, so choosing Custom shows
    // one at once. One of the shipped ones (resources/themes/)
    static constexpr auto DEFAULT_CUSTOM_THEME = "Cuttlefish";

    // Whether choosing a theme for the window or the editor chooses it for the
    // other too (Ui::SettingsAppearancePage). On, as Obsidian has one theme for
    // both
    static constexpr bool DEFAULT_MATCH_THEMES = true;

    // The accent colors have no constant: none chosen means the theme's, or
    // the system's, which only the palettes know (Ui::ThemePalettes).
    //
    // Literata is bundled (BundledFonts), so the default renders the same on
    // every machine. Sizes are in points, as QFont takes them, so they scale
    // with the display like the rest of the UI. The MIN/MAX bounds are the
    // size slider's range too, and clamp a hand-edited file on load
    static constexpr auto DEFAULT_TEXT_FONT_FAMILY = "Literata";
    static constexpr int DEFAULT_TEXT_FONT_SIZE = 12;
    static constexpr bool DEFAULT_TEXT_FONT_BOLD = false;
    static constexpr bool DEFAULT_TEXT_FONT_ITALIC = false;

    // Markdown files (.md, .markdown) are shown in a family of their own, Lato,
    // bundled beside the text font and matching it in x-height, unless the
    // vault uses the text font for them too. Size, bold, and italic are the
    // text font's either way
    static constexpr auto DEFAULT_MARKDOWN_FONT_FAMILY = "Lato";
    static constexpr bool DEFAULT_MARKDOWN_USES_TEXT_FONT = false;

    // Fountain files (.fountain), screenplays, are shown in Courier Prime, the
    // bundled screenplay face, unless the vault uses the text font for them
    // too. Size, bold, and italic are the text font's either way
    static constexpr auto DEFAULT_FOUNTAIN_FONT_FAMILY = "Courier Prime";
    static constexpr bool DEFAULT_FOUNTAIN_USES_TEXT_FONT = false;

    static constexpr int MIN_TEXT_FONT_SIZE = 8;
    static constexpr int MAX_TEXT_FONT_SIZE = 48;

    // The header over each pane's pages (TabHeader): the back and forward
    // arrows and the page's path. On, as Obsidian's tab title bar is
    static constexpr bool DEFAULT_TAB_HEADER = true;

    // The window's menu bar. Hidden, since every shortcut works without it.
    // Kept on every platform, though only Windows and Linux show the switch: a
    // vault opened on a Mac, where the system owns the menu bar, keeps the
    // choice made on another machine
    static constexpr bool DEFAULT_MENU_BAR = false;

    // Whether PDF pages are recolored in dark mode (PdfPageView).
    // On; Obsidian's "Adapt to theme" is off until switched on
    static constexpr bool DEFAULT_PDF_FOLLOWS_DARK_MODE = true;

    // Whether PDF pages take a custom editor theme's colors, a light one's
    // included. Off, as Obsidian's are plain in any theme, and colored text can
    // be hard to read in a strongly colored one
    static constexpr bool DEFAULT_PDF_USES_THEME_COLORS = false;

    // The status bar. The word counter is on, showing what Obsidian's shows
    // (words and characters) plus selection counts; the cursor position is
    // off, as Obsidian has none, and shows both parts once switched on
    static constexpr bool DEFAULT_WORD_COUNTER_ENABLED = true;
    static constexpr bool DEFAULT_WORD_COUNTER_WORDS = true;
    static constexpr bool DEFAULT_WORD_COUNTER_CHARACTERS = true;
    static constexpr bool DEFAULT_WORD_COUNTER_LINES = false;
    static constexpr bool DEFAULT_WORD_COUNTER_SELECTION = true;

    static constexpr bool DEFAULT_CURSOR_POSITION_ENABLED = false;
    static constexpr bool DEFAULT_CURSOR_POSITION_LINE = true;
    static constexpr bool DEFAULT_CURSOR_POSITION_COLUMN = true;

    // The editor's line-number gutter (views/text/TextEditor.h). Off: Fernanda
    // is for prose, where a line is a paragraph
    static constexpr bool DEFAULT_LINE_NUMBERS = false;

    // The rest of the editor's settings (views/text/TextEditor.h). Wrapping on
    // is how QPlainTextEdit wraps by default: at a word boundary, or anywhere
    // in a word wider than the view. The left/right margin is a percentage of
    // the editor's width, kept clear on each side of the text; the tab width is
    // in spaces of the text font. The MIN/MAX bounds are the sliders' ranges
    // and clamp a hand-edited file on load, as the font size's do
    static constexpr bool DEFAULT_WRAP_LINES = true;
    static constexpr int DEFAULT_LEFT_RIGHT_MARGIN = 0;
    static constexpr int DEFAULT_TAB_WIDTH = 4;
    static constexpr bool DEFAULT_CENTER_ON_SCROLL = false;
    static constexpr bool DEFAULT_LINE_HIGHLIGHT = false;
    static constexpr bool DEFAULT_DOUBLE_CLICK_WHITESPACE = true;
    static constexpr bool DEFAULT_SELECTION_HANDLES = false;

    // Markdown styled in place (views/text/TextHighlighter.h): a switch
    // for it, and one each for the larger headings and the accent color.
    // Those two keep their values while the switch is off, as the typing
    // helpers do. All on
    static constexpr bool DEFAULT_STYLE_MARKDOWN = true;
    static constexpr bool DEFAULT_MARKDOWN_LARGE_HEADINGS = true;
    static constexpr bool DEFAULT_MARKDOWN_ACCENT_COLOR = true;

    // Fountain styled in place, the same way: a switch for it, and one for the
    // accent color, which keeps its value while the switch is off. Both on
    static constexpr bool DEFAULT_STYLE_FOUNTAIN = true;
    static constexpr bool DEFAULT_FOUNTAIN_ACCENT_COLOR = true;

    // How strongly Markdown's and Fountain's marks show, as a percentage: faded
    // to about what ghostwriter shows. The MIN/MAX bounds are the slider's
    // range and clamp a hand-edited file on load
    static constexpr int DEFAULT_MARKUP_OPACITY = 40;
    static constexpr int MIN_MARKUP_OPACITY = 10;
    static constexpr int MAX_MARKUP_OPACITY = 100;

    // The extension a new file is given (Vault::createUntitledFile, the file
    // switcher): .txt or .md. Plain text, as new files have always been
    static inline const QString DEFAULT_NEW_FILE_EXTENSION = u".txt"_s;

    // The typing helpers (views/text/TypingHelpers.h): a switch for all of
    // them, and one for each. A helper keeps its own value while the switch is
    // off, as the status bar's parts do. Auto-pairing is on, as Obsidian's is,
    // and so is stepping past closers (barging), as Hearth's was
    static constexpr bool DEFAULT_TYPING_HELPERS = true;
    static constexpr bool DEFAULT_AUTO_PAIRS = true;
    static constexpr bool DEFAULT_BARGING = true;

    // Spellcheck (core/spell/SpellChecker.h). The language is a dictionary's
    // name, the stem of its .aff and .dic files (core/spell/SpellCheckers.h)
    static constexpr bool DEFAULT_SPELLCHECK = true;

    // The language a vault checks until one is chosen, from locale (the
    // system's, in use). English outside the United States is British
    // English, since Commonwealth English mostly spells as Britain does; in
    // it, and with no locale set (the C locale), US English. Any other
    // language is the locale's own name ("uk_UA"), as dictionaries are named,
    // whether or not its dictionary is installed: one that isn't is shown as
    // not installed and checks nothing, which is better than checking text in
    // one language against another's dictionary
    [[nodiscard]] static QString
    defaultSpellcheckLanguage(const QLocale& locale)
    {
        if (locale.language() == QLocale::C) {
            return u"en_US"_s;
        }

        if (locale.language() == QLocale::English) {
            return locale.territory() == QLocale::UnitedStates ? u"en_US"_s
                                                               : u"en_GB"_s;
        }

        return locale.name();
    }

    static constexpr int MIN_LEFT_RIGHT_MARGIN = 0;
    static constexpr int MAX_LEFT_RIGHT_MARGIN = 40;

    static constexpr int MIN_TAB_WIDTH = 1;
    static constexpr int MAX_TAB_WIDTH = 16;

    // The focus timer (core/writing/FocusTimer.h): off, and when on, the usual
    // 25 minutes of focus, 5 of short break, and 15 of long break after every 4
    // focus periods. Lengths are in minutes. The MIN/MAX bounds are the
    // sliders' ranges and clamp a hand-edited file on load
    static constexpr bool DEFAULT_FOCUS_TIMER_ENABLED = false;
    static constexpr int DEFAULT_FOCUS_TIMER_FOCUS = 25;
    static constexpr int DEFAULT_FOCUS_TIMER_SHORT_BREAK = 5;
    static constexpr int DEFAULT_FOCUS_TIMER_LONG_BREAK = 15;
    static constexpr int DEFAULT_FOCUS_TIMER_LONG_BREAK_EVERY = 4;

    // The sidebar's Git page (core/git/GitRepository.h): on. While it's on, a
    // window runs the installed git to find the vault's repository and read
    // its status; while it's off, git is never run for the vault. A vault
    // outside any repository shows no Git page either way
    static constexpr bool DEFAULT_GIT_ENABLED = true;

    // Zipped snapshots of the vault (core/vault/VaultArchiver.h): on, every 15
    // minutes while anything in the vault has changed, keeping the 20 newest.
    // The interval is in minutes. The MIN/MAX bounds are the sliders' ranges
    // and clamp a hand-edited file on load
    static constexpr bool DEFAULT_SNAPSHOTS_ENABLED = true;
    static constexpr int DEFAULT_SNAPSHOT_INTERVAL = 15;
    static constexpr int DEFAULT_SNAPSHOTS_KEPT = 20;

    static constexpr int MIN_SNAPSHOT_INTERVAL = 5;
    static constexpr int MAX_SNAPSHOT_INTERVAL = 240;

    static constexpr int MIN_SNAPSHOTS_KEPT = 1;
    static constexpr int MAX_SNAPSHOTS_KEPT = 100;

    static constexpr int MIN_FOCUS_TIMER_FOCUS = 1;
    static constexpr int MAX_FOCUS_TIMER_FOCUS = 120;

    // Short and long breaks share one range
    static constexpr int MIN_FOCUS_TIMER_BREAK = 1;
    static constexpr int MAX_FOCUS_TIMER_BREAK = 60;

    static constexpr int MIN_FOCUS_TIMER_LONG_BREAK_EVERY = 1;
    static constexpr int MAX_FOCUS_TIMER_LONG_BREAK_EVERY = 10;

    VaultConfig() = default;

    // --- Getters -------------------------------------------------------------

    [[nodiscard]] ThemeChoice windowTheme() const
    {
        return windowTheme_.value_or(DEFAULT_WINDOW_THEME);
    }

    // The theme of the current tab and the page under it
    [[nodiscard]] ThemeChoice editorTheme() const
    {
        return editorTheme_.value_or(DEFAULT_EDITOR_THEME);
    }

    // The custom theme picked for each, by name. Kept while another choice is
    // in use, so going back to Custom goes back to it. It may name a theme this
    // computer doesn't have
    [[nodiscard]] QString customWindowTheme() const
    {
        return customWindowTheme_.value_or(
            QString::fromLatin1(DEFAULT_CUSTOM_THEME));
    }

    [[nodiscard]] QString customEditorTheme() const
    {
        return customEditorTheme_.value_or(
            QString::fromLatin1(DEFAULT_CUSTOM_THEME));
    }

    [[nodiscard]] bool matchThemes() const
    {
        return matchThemes_.value_or(DEFAULT_MATCH_THEMES);
    }

    // The accent colors chosen for the window and the editor as "#rrggbb", or
    // empty to follow that part's theme
    [[nodiscard]] QString windowAccent() const { return windowAccent_; }
    [[nodiscard]] QString editorAccent() const { return editorAccent_; }

    [[nodiscard]] QString textFontFamily() const
    {
        return textFontFamily_.isEmpty()
                   ? QString::fromLatin1(DEFAULT_TEXT_FONT_FAMILY)
                   : textFontFamily_;
    }

    [[nodiscard]] int textFontSize() const
    {
        return textFontSize_.value_or(DEFAULT_TEXT_FONT_SIZE);
    }

    [[nodiscard]] bool textFontBold() const
    {
        return textFontBold_.value_or(DEFAULT_TEXT_FONT_BOLD);
    }

    [[nodiscard]] bool textFontItalic() const
    {
        return textFontItalic_.value_or(DEFAULT_TEXT_FONT_ITALIC);
    }

    [[nodiscard]] QString markdownFontFamily() const
    {
        return markdownFontFamily_.isEmpty()
                   ? QString::fromLatin1(DEFAULT_MARKDOWN_FONT_FAMILY)
                   : markdownFontFamily_;
    }

    [[nodiscard]] bool markdownUsesTextFont() const
    {
        return markdownUsesTextFont_.value_or(DEFAULT_MARKDOWN_USES_TEXT_FONT);
    }

    [[nodiscard]] QString fountainFontFamily() const
    {
        return fountainFontFamily_.isEmpty()
                   ? QString::fromLatin1(DEFAULT_FOUNTAIN_FONT_FAMILY)
                   : fountainFontFamily_;
    }

    [[nodiscard]] bool fountainUsesTextFont() const
    {
        return fountainUsesTextFont_.value_or(DEFAULT_FOUNTAIN_USES_TEXT_FONT);
    }

    [[nodiscard]] bool tabHeader() const
    {
        return tabHeader_.value_or(DEFAULT_TAB_HEADER);
    }

    [[nodiscard]] bool menuBar() const
    {
        return menuBar_.value_or(DEFAULT_MENU_BAR);
    }

    [[nodiscard]] bool pdfFollowsDarkMode() const
    {
        return pdfFollowsDarkMode_.value_or(DEFAULT_PDF_FOLLOWS_DARK_MODE);
    }

    [[nodiscard]] bool pdfUsesThemeColors() const
    {
        return pdfUsesThemeColors_.value_or(DEFAULT_PDF_USES_THEME_COLORS);
    }

    [[nodiscard]] bool wordCounterEnabled() const
    {
        return wordCounterEnabled_.value_or(DEFAULT_WORD_COUNTER_ENABLED);
    }

    [[nodiscard]] bool wordCounterWords() const
    {
        return wordCounterWords_.value_or(DEFAULT_WORD_COUNTER_WORDS);
    }

    [[nodiscard]] bool wordCounterCharacters() const
    {
        return wordCounterCharacters_.value_or(DEFAULT_WORD_COUNTER_CHARACTERS);
    }

    [[nodiscard]] bool wordCounterLines() const
    {
        return wordCounterLines_.value_or(DEFAULT_WORD_COUNTER_LINES);
    }

    // Whether a selection's counts are shown against the document's
    [[nodiscard]] bool wordCounterSelection() const
    {
        return wordCounterSelection_.value_or(DEFAULT_WORD_COUNTER_SELECTION);
    }

    [[nodiscard]] bool cursorPositionEnabled() const
    {
        return cursorPositionEnabled_.value_or(DEFAULT_CURSOR_POSITION_ENABLED);
    }

    [[nodiscard]] bool cursorPositionLine() const
    {
        return cursorPositionLine_.value_or(DEFAULT_CURSOR_POSITION_LINE);
    }

    [[nodiscard]] bool cursorPositionColumn() const
    {
        return cursorPositionColumn_.value_or(DEFAULT_CURSOR_POSITION_COLUMN);
    }

    [[nodiscard]] bool lineNumbers() const
    {
        return lineNumbers_.value_or(DEFAULT_LINE_NUMBERS);
    }

    [[nodiscard]] bool wrapLines() const
    {
        return wrapLines_.value_or(DEFAULT_WRAP_LINES);
    }

    // Percent of the editor's width, per side
    [[nodiscard]] int leftRightMargin() const
    {
        return leftRightMargin_.value_or(DEFAULT_LEFT_RIGHT_MARGIN);
    }

    // In spaces of the text font
    [[nodiscard]] int tabWidth() const
    {
        return tabWidth_.value_or(DEFAULT_TAB_WIDTH);
    }

    [[nodiscard]] bool centerOnScroll() const
    {
        return centerOnScroll_.value_or(DEFAULT_CENTER_ON_SCROLL);
    }

    [[nodiscard]] bool lineHighlight() const
    {
        return lineHighlight_.value_or(DEFAULT_LINE_HIGHLIGHT);
    }

    [[nodiscard]] bool doubleClickWhitespace() const
    {
        return doubleClickWhitespace_.value_or(DEFAULT_DOUBLE_CLICK_WHITESPACE);
    }

    [[nodiscard]] bool selectionHandles() const
    {
        return selectionHandles_.value_or(DEFAULT_SELECTION_HANDLES);
    }

    [[nodiscard]] bool styleMarkdown() const
    {
        return styleMarkdown_.value_or(DEFAULT_STYLE_MARKDOWN);
    }

    [[nodiscard]] bool markdownLargeHeadings() const
    {
        return markdownLargeHeadings_.value_or(DEFAULT_MARKDOWN_LARGE_HEADINGS);
    }

    [[nodiscard]] bool markdownAccentColor() const
    {
        return markdownAccentColor_.value_or(DEFAULT_MARKDOWN_ACCENT_COLOR);
    }

    [[nodiscard]] bool styleFountain() const
    {
        return styleFountain_.value_or(DEFAULT_STYLE_FOUNTAIN);
    }

    [[nodiscard]] bool fountainAccentColor() const
    {
        return fountainAccentColor_.value_or(DEFAULT_FOUNTAIN_ACCENT_COLOR);
    }

    // Percent
    [[nodiscard]] int markupOpacity() const
    {
        return markupOpacity_.value_or(DEFAULT_MARKUP_OPACITY);
    }

    [[nodiscard]] bool typingHelpers() const
    {
        return typingHelpers_.value_or(DEFAULT_TYPING_HELPERS);
    }

    [[nodiscard]] bool autoPairs() const
    {
        return autoPairs_.value_or(DEFAULT_AUTO_PAIRS);
    }

    [[nodiscard]] bool barging() const
    {
        return barging_.value_or(DEFAULT_BARGING);
    }

    [[nodiscard]] bool spellcheck() const
    {
        return spellcheck_.value_or(DEFAULT_SPELLCHECK);
    }

    [[nodiscard]] QString newFileExtension() const
    {
        return newFileExtension_.isEmpty() ? DEFAULT_NEW_FILE_EXTENSION
                                           : newFileExtension_;
    }

    [[nodiscard]] QString spellcheckLanguage() const
    {
        return spellcheckLanguage_.isEmpty()
                   ? defaultSpellcheckLanguage(QLocale::system())
                   : spellcheckLanguage_;
    }

    [[nodiscard]] bool focusTimerEnabled() const
    {
        return focusTimerEnabled_.value_or(DEFAULT_FOCUS_TIMER_ENABLED);
    }

    [[nodiscard]] bool gitEnabled() const
    {
        return gitEnabled_.value_or(DEFAULT_GIT_ENABLED);
    }

    [[nodiscard]] bool snapshotsEnabled() const
    {
        return snapshotsEnabled_.value_or(DEFAULT_SNAPSHOTS_ENABLED);
    }

    // In minutes
    [[nodiscard]] int snapshotInterval() const
    {
        return snapshotInterval_.value_or(DEFAULT_SNAPSHOT_INTERVAL);
    }

    [[nodiscard]] int snapshotsKept() const
    {
        return snapshotsKept_.value_or(DEFAULT_SNAPSHOTS_KEPT);
    }

    // In minutes
    [[nodiscard]] int focusTimerFocus() const
    {
        return focusTimerFocus_.value_or(DEFAULT_FOCUS_TIMER_FOCUS);
    }

    // In minutes
    [[nodiscard]] int focusTimerShortBreak() const
    {
        return focusTimerShortBreak_.value_or(DEFAULT_FOCUS_TIMER_SHORT_BREAK);
    }

    // In minutes
    [[nodiscard]] int focusTimerLongBreak() const
    {
        return focusTimerLongBreak_.value_or(DEFAULT_FOCUS_TIMER_LONG_BREAK);
    }

    // Focus periods before each long break
    [[nodiscard]] int focusTimerLongBreakEvery() const
    {
        return focusTimerLongBreakEvery_.value_or(
            DEFAULT_FOCUS_TIMER_LONG_BREAK_EVERY);
    }

    // --- Setters -------------------------------------------------------------

    // Each returns whether the resolved value changed (see class note). Memory
    // only; the Vault decides when to save

    [[nodiscard]] bool setWindowTheme(ThemeChoice theme)
    {
        return setTheme_(windowTheme_, windowTheme(), theme);
    }

    [[nodiscard]] bool setEditorTheme(ThemeChoice theme)
    {
        return setTheme_(editorTheme_, editorTheme(), theme);
    }

    // Changes neither theme
    [[nodiscard]] bool setMatchThemes(bool match)
    {
        return setBool_(matchThemes_, matchThemes(), match);
    }

    [[nodiscard]] bool setCustomWindowTheme(const QString& name)
    {
        return setCustomTheme_(customWindowTheme_, customWindowTheme(), name);
    }

    [[nodiscard]] bool setCustomEditorTheme(const QString& name)
    {
        return setCustomTheme_(customEditorTheme_, customEditorTheme(), name);
    }

    // Empty goes back to the theme's. Anything else that isn't "#rrggbb" is
    // refused
    [[nodiscard]] bool setWindowAccent(const QString& color)
    {
        return setAccent_(windowAccent_, color);
    }

    [[nodiscard]] bool setEditorAccent(const QString& color)
    {
        return setAccent_(editorAccent_, color);
    }

    [[nodiscard]] bool setTextFontFamily(const QString& family)
    {
        if (family.isEmpty() || family == textFontFamily()) {
            return false;
        }

        textFontFamily_ = family;
        return true;
    }

    [[nodiscard]] bool setTextFontSize(int size)
    {
        return setInt_(
            textFontSize_,
            textFontSize(),
            size,
            MIN_TEXT_FONT_SIZE,
            MAX_TEXT_FONT_SIZE);
    }

    [[nodiscard]] bool setTextFontBold(bool bold)
    {
        return setBool_(textFontBold_, textFontBold(), bold);
    }

    [[nodiscard]] bool setTextFontItalic(bool italic)
    {
        return setBool_(textFontItalic_, textFontItalic(), italic);
    }

    [[nodiscard]] bool setMarkdownFontFamily(const QString& family)
    {
        if (family.isEmpty() || family == markdownFontFamily()) {
            return false;
        }

        markdownFontFamily_ = family;
        return true;
    }

    [[nodiscard]] bool setMarkdownUsesTextFont(bool uses)
    {
        return setBool_(markdownUsesTextFont_, markdownUsesTextFont(), uses);
    }

    [[nodiscard]] bool setFountainFontFamily(const QString& family)
    {
        if (family.isEmpty() || family == fountainFontFamily()) {
            return false;
        }

        fountainFontFamily_ = family;
        return true;
    }

    [[nodiscard]] bool setFountainUsesTextFont(bool uses)
    {
        return setBool_(fountainUsesTextFont_, fountainUsesTextFont(), uses);
    }

    [[nodiscard]] bool setTabHeader(bool shown)
    {
        return setBool_(tabHeader_, tabHeader(), shown);
    }

    [[nodiscard]] bool setMenuBar(bool shown)
    {
        return setBool_(menuBar_, menuBar(), shown);
    }

    [[nodiscard]] bool setPdfFollowsDarkMode(bool follows)
    {
        return setBool_(pdfFollowsDarkMode_, pdfFollowsDarkMode(), follows);
    }

    [[nodiscard]] bool setPdfUsesThemeColors(bool uses)
    {
        return setBool_(pdfUsesThemeColors_, pdfUsesThemeColors(), uses);
    }

    [[nodiscard]] bool setWordCounterEnabled(bool enabled)
    {
        return setBool_(wordCounterEnabled_, wordCounterEnabled(), enabled);
    }

    [[nodiscard]] bool setWordCounterWords(bool shown)
    {
        return setBool_(wordCounterWords_, wordCounterWords(), shown);
    }

    [[nodiscard]] bool setWordCounterCharacters(bool shown)
    {
        return setBool_(wordCounterCharacters_, wordCounterCharacters(), shown);
    }

    [[nodiscard]] bool setWordCounterLines(bool shown)
    {
        return setBool_(wordCounterLines_, wordCounterLines(), shown);
    }

    [[nodiscard]] bool setWordCounterSelection(bool shown)
    {
        return setBool_(wordCounterSelection_, wordCounterSelection(), shown);
    }

    [[nodiscard]] bool setCursorPositionEnabled(bool enabled)
    {
        return setBool_(
            cursorPositionEnabled_,
            cursorPositionEnabled(),
            enabled);
    }

    [[nodiscard]] bool setCursorPositionLine(bool shown)
    {
        return setBool_(cursorPositionLine_, cursorPositionLine(), shown);
    }

    [[nodiscard]] bool setCursorPositionColumn(bool shown)
    {
        return setBool_(cursorPositionColumn_, cursorPositionColumn(), shown);
    }

    [[nodiscard]] bool setLineNumbers(bool shown)
    {
        return setBool_(lineNumbers_, lineNumbers(), shown);
    }

    [[nodiscard]] bool setWrapLines(bool wrapped)
    {
        return setBool_(wrapLines_, wrapLines(), wrapped);
    }

    [[nodiscard]] bool setLeftRightMargin(int percent)
    {
        return setInt_(
            leftRightMargin_,
            leftRightMargin(),
            percent,
            MIN_LEFT_RIGHT_MARGIN,
            MAX_LEFT_RIGHT_MARGIN);
    }

    [[nodiscard]] bool setTabWidth(int spaces)
    {
        return setInt_(
            tabWidth_,
            tabWidth(),
            spaces,
            MIN_TAB_WIDTH,
            MAX_TAB_WIDTH);
    }

    [[nodiscard]] bool setCenterOnScroll(bool enabled)
    {
        return setBool_(centerOnScroll_, centerOnScroll(), enabled);
    }

    [[nodiscard]] bool setLineHighlight(bool shown)
    {
        return setBool_(lineHighlight_, lineHighlight(), shown);
    }

    [[nodiscard]] bool setDoubleClickWhitespace(bool enabled)
    {
        return setBool_(
            doubleClickWhitespace_,
            doubleClickWhitespace(),
            enabled);
    }

    [[nodiscard]] bool setSelectionHandles(bool shown)
    {
        return setBool_(selectionHandles_, selectionHandles(), shown);
    }

    [[nodiscard]] bool setStyleMarkdown(bool styled)
    {
        return setBool_(styleMarkdown_, styleMarkdown(), styled);
    }

    [[nodiscard]] bool setMarkdownLargeHeadings(bool large)
    {
        return setBool_(markdownLargeHeadings_, markdownLargeHeadings(), large);
    }

    [[nodiscard]] bool setMarkdownAccentColor(bool colored)
    {
        return setBool_(markdownAccentColor_, markdownAccentColor(), colored);
    }

    [[nodiscard]] bool setStyleFountain(bool styled)
    {
        return setBool_(styleFountain_, styleFountain(), styled);
    }

    [[nodiscard]] bool setFountainAccentColor(bool colored)
    {
        return setBool_(fountainAccentColor_, fountainAccentColor(), colored);
    }

    [[nodiscard]] bool setMarkupOpacity(int percent)
    {
        return setInt_(
            markupOpacity_,
            markupOpacity(),
            percent,
            MIN_MARKUP_OPACITY,
            MAX_MARKUP_OPACITY);
    }

    [[nodiscard]] bool setTypingHelpers(bool enabled)
    {
        return setBool_(typingHelpers_, typingHelpers(), enabled);
    }

    [[nodiscard]] bool setAutoPairs(bool enabled)
    {
        return setBool_(autoPairs_, autoPairs(), enabled);
    }

    [[nodiscard]] bool setBarging(bool enabled)
    {
        return setBool_(barging_, barging(), enabled);
    }

    [[nodiscard]] bool setSpellcheck(bool enabled)
    {
        return setBool_(spellcheck_, spellcheck(), enabled);
    }

    // Only .txt and .md are taken
    [[nodiscard]] bool setNewFileExtension(const QString& extension)
    {
        if (!isNewFileExtension_(extension) ||
            extension == newFileExtension()) {
            return false;
        }

        newFileExtension_ = extension;
        return true;
    }

    [[nodiscard]] bool setSpellcheckLanguage(const QString& language)
    {
        if (language.isEmpty() || language == spellcheckLanguage()) {
            return false;
        }

        spellcheckLanguage_ = language;
        return true;
    }

    [[nodiscard]] bool setFocusTimerEnabled(bool enabled)
    {
        return setBool_(focusTimerEnabled_, focusTimerEnabled(), enabled);
    }

    [[nodiscard]] bool setGitEnabled(bool enabled)
    {
        return setBool_(gitEnabled_, gitEnabled(), enabled);
    }

    [[nodiscard]] bool setSnapshotsEnabled(bool enabled)
    {
        return setBool_(snapshotsEnabled_, snapshotsEnabled(), enabled);
    }

    [[nodiscard]] bool setSnapshotInterval(int minutes)
    {
        return setInt_(
            snapshotInterval_,
            snapshotInterval(),
            minutes,
            MIN_SNAPSHOT_INTERVAL,
            MAX_SNAPSHOT_INTERVAL);
    }

    [[nodiscard]] bool setSnapshotsKept(int count)
    {
        return setInt_(
            snapshotsKept_,
            snapshotsKept(),
            count,
            MIN_SNAPSHOTS_KEPT,
            MAX_SNAPSHOTS_KEPT);
    }

    [[nodiscard]] bool setFocusTimerFocus(int minutes)
    {
        return setInt_(
            focusTimerFocus_,
            focusTimerFocus(),
            minutes,
            MIN_FOCUS_TIMER_FOCUS,
            MAX_FOCUS_TIMER_FOCUS);
    }

    [[nodiscard]] bool setFocusTimerShortBreak(int minutes)
    {
        return setInt_(
            focusTimerShortBreak_,
            focusTimerShortBreak(),
            minutes,
            MIN_FOCUS_TIMER_BREAK,
            MAX_FOCUS_TIMER_BREAK);
    }

    [[nodiscard]] bool setFocusTimerLongBreak(int minutes)
    {
        return setInt_(
            focusTimerLongBreak_,
            focusTimerLongBreak(),
            minutes,
            MIN_FOCUS_TIMER_BREAK,
            MAX_FOCUS_TIMER_BREAK);
    }

    [[nodiscard]] bool setFocusTimerLongBreakEvery(int focusPeriods)
    {
        return setInt_(
            focusTimerLongBreakEvery_,
            focusTimerLongBreakEvery(),
            focusPeriods,
            MIN_FOCUS_TIMER_LONG_BREAK_EVERY,
            MAX_FOCUS_TIMER_LONG_BREAK_EVERY);
    }

    // --- IO ------------------------------------------------------------------

    // Read the vault's config files into memory. A missing file (a new vault,
    // or a deleted .fernanda/) or a missing key leaves that value unset, so its
    // getter returns the default. A value of the wrong JSON type is ignored the
    // same way; an out-of-range number is clamped.
    //
    // A file that's there but can't be read, damaged (by a merge conflict,
    // say) or locked by another program, leaves its values unset too, and save
    // won't write it. That lasts until the vault next opens, even if the file
    // is mended sooner, since these values aren't the ones in it. The number of
    // snapshots to keep is the exception: it's the maximum, so none is deleted
    void load(const Coco::Path& vaultRoot)
    {
        auto appearance =
            readFile_(appearancePath_(vaultRoot), appearanceUnread_);

        readTheme_(appearance, WINDOW_THEME_KEY_, windowTheme_);
        readTheme_(appearance, EDITOR_THEME_KEY_, editorTheme_);
        readCustomTheme_(
            appearance,
            CUSTOM_WINDOW_THEME_KEY_,
            customWindowTheme_);
        readCustomTheme_(
            appearance,
            CUSTOM_EDITOR_THEME_KEY_,
            customEditorTheme_);
        readBool_(appearance, MATCH_THEMES_KEY_, matchThemes_);

        readAccent_(appearance, WINDOW_ACCENT_KEY_, windowAccent_);
        readAccent_(appearance, EDITOR_ACCENT_KEY_, editorAccent_);

        if (auto value = appearance.value(TEXT_FONT_FAMILY_KEY_);
            value.isString() && !value.toString().isEmpty()) {
            textFontFamily_ = value.toString();
        }

        readInt_(
            appearance,
            TEXT_FONT_SIZE_KEY_,
            textFontSize_,
            MIN_TEXT_FONT_SIZE,
            MAX_TEXT_FONT_SIZE);

        readBool_(appearance, TEXT_FONT_BOLD_KEY_, textFontBold_);
        readBool_(appearance, TEXT_FONT_ITALIC_KEY_, textFontItalic_);

        if (auto value = appearance.value(MARKDOWN_FONT_FAMILY_KEY_);
            value.isString() && !value.toString().isEmpty()) {
            markdownFontFamily_ = value.toString();
        }

        readBool_(
            appearance,
            MARKDOWN_USES_TEXT_FONT_KEY_,
            markdownUsesTextFont_);

        if (auto value = appearance.value(FOUNTAIN_FONT_FAMILY_KEY_);
            value.isString() && !value.toString().isEmpty()) {
            fountainFontFamily_ = value.toString();
        }

        readBool_(
            appearance,
            FOUNTAIN_USES_TEXT_FONT_KEY_,
            fountainUsesTextFont_);
        readBool_(appearance, TAB_HEADER_KEY_, tabHeader_);
        readBool_(appearance, MENU_BAR_KEY_, menuBar_);
        readBool_(appearance, PDF_FOLLOWS_DARK_MODE_KEY_, pdfFollowsDarkMode_);
        readBool_(appearance, PDF_USES_THEME_COLORS_KEY_, pdfUsesThemeColors_);

        auto settings = readFile_(settingsPath_(vaultRoot), settingsUnread_);

        readBool_(settings, WORD_COUNTER_ENABLED_KEY_, wordCounterEnabled_);
        readBool_(settings, WORD_COUNTER_WORDS_KEY_, wordCounterWords_);
        readBool_(
            settings,
            WORD_COUNTER_CHARACTERS_KEY_,
            wordCounterCharacters_);
        readBool_(settings, WORD_COUNTER_LINES_KEY_, wordCounterLines_);
        readBool_(settings, WORD_COUNTER_SELECTION_KEY_, wordCounterSelection_);
        readBool_(
            settings,
            CURSOR_POSITION_ENABLED_KEY_,
            cursorPositionEnabled_);
        readBool_(settings, CURSOR_POSITION_LINE_KEY_, cursorPositionLine_);
        readBool_(settings, CURSOR_POSITION_COLUMN_KEY_, cursorPositionColumn_);
        readBool_(settings, LINE_NUMBERS_KEY_, lineNumbers_);
        readBool_(settings, WRAP_LINES_KEY_, wrapLines_);
        readInt_(
            settings,
            LEFT_RIGHT_MARGIN_KEY_,
            leftRightMargin_,
            MIN_LEFT_RIGHT_MARGIN,
            MAX_LEFT_RIGHT_MARGIN);
        readInt_(
            settings,
            TAB_WIDTH_KEY_,
            tabWidth_,
            MIN_TAB_WIDTH,
            MAX_TAB_WIDTH);
        readBool_(settings, CENTER_ON_SCROLL_KEY_, centerOnScroll_);
        readBool_(settings, LINE_HIGHLIGHT_KEY_, lineHighlight_);
        readBool_(
            settings,
            DOUBLE_CLICK_WHITESPACE_KEY_,
            doubleClickWhitespace_);
        readBool_(settings, SELECTION_HANDLES_KEY_, selectionHandles_);
        readBool_(settings, STYLE_MARKDOWN_KEY_, styleMarkdown_);
        readBool_(
            settings,
            MARKDOWN_LARGE_HEADINGS_KEY_,
            markdownLargeHeadings_);
        readBool_(settings, MARKDOWN_ACCENT_COLOR_KEY_, markdownAccentColor_);
        readBool_(settings, STYLE_FOUNTAIN_KEY_, styleFountain_);
        readBool_(settings, FOUNTAIN_ACCENT_COLOR_KEY_, fountainAccentColor_);
        readInt_(
            settings,
            MARKUP_OPACITY_KEY_,
            markupOpacity_,
            MIN_MARKUP_OPACITY,
            MAX_MARKUP_OPACITY);
        if (auto value = settings.value(NEW_FILE_EXTENSION_KEY_);
            value.isString() && isNewFileExtension_(value.toString())) {
            newFileExtension_ = value.toString();
        }

        readBool_(settings, TYPING_HELPERS_KEY_, typingHelpers_);
        readBool_(settings, AUTO_PAIRS_KEY_, autoPairs_);
        readBool_(settings, BARGING_KEY_, barging_);
        readBool_(settings, SPELLCHECK_KEY_, spellcheck_);

        if (auto value = settings.value(SPELLCHECK_LANGUAGE_KEY_);
            value.isString() && !value.toString().isEmpty()) {
            spellcheckLanguage_ = value.toString();
        }

        readBool_(settings, FOCUS_TIMER_ENABLED_KEY_, focusTimerEnabled_);
        readInt_(
            settings,
            FOCUS_TIMER_FOCUS_KEY_,
            focusTimerFocus_,
            MIN_FOCUS_TIMER_FOCUS,
            MAX_FOCUS_TIMER_FOCUS);
        readInt_(
            settings,
            FOCUS_TIMER_SHORT_BREAK_KEY_,
            focusTimerShortBreak_,
            MIN_FOCUS_TIMER_BREAK,
            MAX_FOCUS_TIMER_BREAK);
        readInt_(
            settings,
            FOCUS_TIMER_LONG_BREAK_KEY_,
            focusTimerLongBreak_,
            MIN_FOCUS_TIMER_BREAK,
            MAX_FOCUS_TIMER_BREAK);
        readInt_(
            settings,
            FOCUS_TIMER_LONG_BREAK_EVERY_KEY_,
            focusTimerLongBreakEvery_,
            MIN_FOCUS_TIMER_LONG_BREAK_EVERY,
            MAX_FOCUS_TIMER_LONG_BREAK_EVERY);

        readBool_(settings, GIT_ENABLED_KEY_, gitEnabled_);

        readBool_(settings, SNAPSHOTS_ENABLED_KEY_, snapshotsEnabled_);
        readInt_(
            settings,
            SNAPSHOT_INTERVAL_KEY_,
            snapshotInterval_,
            MIN_SNAPSHOT_INTERVAL,
            MAX_SNAPSHOT_INTERVAL);
        readInt_(
            settings,
            SNAPSHOTS_KEPT_KEY_,
            snapshotsKept_,
            MIN_SNAPSHOTS_KEPT,
            MAX_SNAPSHOTS_KEPT);

        // The vault may be set to keep more snapshots than the default, and the
        // next snapshot would delete the rest
        if (settingsUnread_) {
            snapshotsKept_ = MAX_SNAPSHOTS_KEPT;
        }
    }

    // The names of the files that were there when load ran but couldn't be
    // read, so save won't write them
    [[nodiscard]] QStringList unreadFiles() const
    {
        QStringList names{};

        if (appearanceUnread_) {
            names << APPEARANCE_FILE_NAME_;
        }

        if (settingsUnread_) {
            names << SETTINGS_FILE_NAME_;
        }

        return names;
    }

    // Serialize the set keys and write both files, each atomically, apart from
    // one load couldn't read (unreadFiles). Both are attempted even if the
    // first fails, so one bad file doesn't cost the other its changes. Never
    // recreates a vault folder deleted outside Fernanda: ensureVaultDotDir
    // refuses a missing root, and the writes themselves make no directories.
    // Returns false on that refusal or if either write failed — already logged
    bool save(const Coco::Path& vaultRoot) const
    {
        if (!ensureVaultDotDir(vaultRoot)) {
            return false;
        }

        QJsonObject appearance{};

        writeTheme_(appearance, WINDOW_THEME_KEY_, windowTheme_);
        writeTheme_(appearance, EDITOR_THEME_KEY_, editorTheme_);

        if (customWindowTheme_) {
            appearance[CUSTOM_WINDOW_THEME_KEY_] = *customWindowTheme_;
        }

        if (customEditorTheme_) {
            appearance[CUSTOM_EDITOR_THEME_KEY_] = *customEditorTheme_;
        }

        writeBool_(appearance, MATCH_THEMES_KEY_, matchThemes_);

        if (!windowAccent_.isEmpty()) {
            appearance[WINDOW_ACCENT_KEY_] = windowAccent_;
        }

        if (!editorAccent_.isEmpty()) {
            appearance[EDITOR_ACCENT_KEY_] = editorAccent_;
        }

        if (!textFontFamily_.isEmpty()) {
            appearance[TEXT_FONT_FAMILY_KEY_] = textFontFamily_;
        }

        writeInt_(appearance, TEXT_FONT_SIZE_KEY_, textFontSize_);

        writeBool_(appearance, TEXT_FONT_BOLD_KEY_, textFontBold_);
        writeBool_(appearance, TEXT_FONT_ITALIC_KEY_, textFontItalic_);

        if (!markdownFontFamily_.isEmpty()) {
            appearance[MARKDOWN_FONT_FAMILY_KEY_] = markdownFontFamily_;
        }

        writeBool_(
            appearance,
            MARKDOWN_USES_TEXT_FONT_KEY_,
            markdownUsesTextFont_);

        if (!fountainFontFamily_.isEmpty()) {
            appearance[FOUNTAIN_FONT_FAMILY_KEY_] = fountainFontFamily_;
        }

        writeBool_(
            appearance,
            FOUNTAIN_USES_TEXT_FONT_KEY_,
            fountainUsesTextFont_);
        writeBool_(appearance, TAB_HEADER_KEY_, tabHeader_);
        writeBool_(appearance, MENU_BAR_KEY_, menuBar_);
        writeBool_(appearance, PDF_FOLLOWS_DARK_MODE_KEY_, pdfFollowsDarkMode_);
        writeBool_(appearance, PDF_USES_THEME_COLORS_KEY_, pdfUsesThemeColors_);

        QJsonObject settings{};

        writeBool_(settings, WORD_COUNTER_ENABLED_KEY_, wordCounterEnabled_);
        writeBool_(settings, WORD_COUNTER_WORDS_KEY_, wordCounterWords_);
        writeBool_(
            settings,
            WORD_COUNTER_CHARACTERS_KEY_,
            wordCounterCharacters_);
        writeBool_(settings, WORD_COUNTER_LINES_KEY_, wordCounterLines_);
        writeBool_(
            settings,
            WORD_COUNTER_SELECTION_KEY_,
            wordCounterSelection_);
        writeBool_(
            settings,
            CURSOR_POSITION_ENABLED_KEY_,
            cursorPositionEnabled_);
        writeBool_(settings, CURSOR_POSITION_LINE_KEY_, cursorPositionLine_);
        writeBool_(
            settings,
            CURSOR_POSITION_COLUMN_KEY_,
            cursorPositionColumn_);
        writeBool_(settings, LINE_NUMBERS_KEY_, lineNumbers_);
        writeBool_(settings, WRAP_LINES_KEY_, wrapLines_);
        writeInt_(settings, LEFT_RIGHT_MARGIN_KEY_, leftRightMargin_);
        writeInt_(settings, TAB_WIDTH_KEY_, tabWidth_);
        writeBool_(settings, CENTER_ON_SCROLL_KEY_, centerOnScroll_);
        writeBool_(settings, LINE_HIGHLIGHT_KEY_, lineHighlight_);
        writeBool_(
            settings,
            DOUBLE_CLICK_WHITESPACE_KEY_,
            doubleClickWhitespace_);
        writeBool_(settings, SELECTION_HANDLES_KEY_, selectionHandles_);
        writeBool_(settings, STYLE_MARKDOWN_KEY_, styleMarkdown_);
        writeBool_(
            settings,
            MARKDOWN_LARGE_HEADINGS_KEY_,
            markdownLargeHeadings_);
        writeBool_(settings, MARKDOWN_ACCENT_COLOR_KEY_, markdownAccentColor_);
        writeBool_(settings, STYLE_FOUNTAIN_KEY_, styleFountain_);
        writeBool_(settings, FOUNTAIN_ACCENT_COLOR_KEY_, fountainAccentColor_);
        writeInt_(settings, MARKUP_OPACITY_KEY_, markupOpacity_);

        if (!newFileExtension_.isEmpty()) {
            settings[NEW_FILE_EXTENSION_KEY_] = newFileExtension_;
        }

        writeBool_(settings, TYPING_HELPERS_KEY_, typingHelpers_);
        writeBool_(settings, AUTO_PAIRS_KEY_, autoPairs_);
        writeBool_(settings, BARGING_KEY_, barging_);
        writeBool_(settings, SPELLCHECK_KEY_, spellcheck_);

        if (!spellcheckLanguage_.isEmpty()) {
            settings[SPELLCHECK_LANGUAGE_KEY_] = spellcheckLanguage_;
        }

        writeBool_(settings, FOCUS_TIMER_ENABLED_KEY_, focusTimerEnabled_);
        writeInt_(settings, FOCUS_TIMER_FOCUS_KEY_, focusTimerFocus_);
        writeInt_(
            settings,
            FOCUS_TIMER_SHORT_BREAK_KEY_,
            focusTimerShortBreak_);
        writeInt_(settings, FOCUS_TIMER_LONG_BREAK_KEY_, focusTimerLongBreak_);
        writeInt_(
            settings,
            FOCUS_TIMER_LONG_BREAK_EVERY_KEY_,
            focusTimerLongBreakEvery_);

        writeBool_(settings, GIT_ENABLED_KEY_, gitEnabled_);

        writeBool_(settings, SNAPSHOTS_ENABLED_KEY_, snapshotsEnabled_);
        writeInt_(settings, SNAPSHOT_INTERVAL_KEY_, snapshotInterval_);
        writeInt_(settings, SNAPSHOTS_KEPT_KEY_, snapshotsKept_);

        auto appearance_saved =
            appearanceUnread_ || JsonIo::write(
                                     appearance,
                                     appearancePath_(vaultRoot),
                                     Io::CreateDirs::No);

        auto settings_saved = settingsUnread_ || JsonIo::write(
                                                     settings,
                                                     settingsPath_(vaultRoot),
                                                     Io::CreateDirs::No);

        return appearance_saved && settings_saved;
    }

private:
    // Named once because load and save both use each one. An accent is held as
    // Obsidian's one accentColor is, "#rrggbb". Obsidian's key for the family
    // is textFontFamily, and for its tab title bar showViewHeader; its size is
    // baseFontSize (in px), not mirrored here since ours is points. Obsidian
    // has no menu bar switch, so showMenuBar is named to match showViewHeader
    static inline const QString APPEARANCE_FILE_NAME_ = u"appearance.json"_s;
    static inline const QString WINDOW_THEME_KEY_ = u"windowTheme"_s;
    static inline const QString EDITOR_THEME_KEY_ = u"editorTheme"_s;
    static inline const QString CUSTOM_WINDOW_THEME_KEY_ =
        u"customWindowTheme"_s;
    static inline const QString CUSTOM_EDITOR_THEME_KEY_ =
        u"customEditorTheme"_s;
    static inline const QString MATCH_THEMES_KEY_ = u"matchThemes"_s;
    static inline const QString WINDOW_ACCENT_KEY_ = u"windowAccent"_s;
    static inline const QString EDITOR_ACCENT_KEY_ = u"editorAccent"_s;
    static inline const QString TEXT_FONT_FAMILY_KEY_ = u"textFontFamily"_s;
    static inline const QString TEXT_FONT_SIZE_KEY_ = u"textFontSize"_s;
    static inline const QString TEXT_FONT_BOLD_KEY_ = u"textFontBold"_s;
    static inline const QString TEXT_FONT_ITALIC_KEY_ = u"textFontItalic"_s;
    static inline const QString MARKDOWN_FONT_FAMILY_KEY_ =
        u"markdownFontFamily"_s;
    static inline const QString MARKDOWN_USES_TEXT_FONT_KEY_ =
        u"markdownUsesTextFont"_s;
    static inline const QString FOUNTAIN_FONT_FAMILY_KEY_ =
        u"fountainFontFamily"_s;
    static inline const QString FOUNTAIN_USES_TEXT_FONT_KEY_ =
        u"fountainUsesTextFont"_s;
    static inline const QString TAB_HEADER_KEY_ = u"showViewHeader"_s;
    static inline const QString MENU_BAR_KEY_ = u"showMenuBar"_s;
    static inline const QString PDF_FOLLOWS_DARK_MODE_KEY_ =
        u"pdfFollowsDarkMode"_s;
    static inline const QString PDF_USES_THEME_COLORS_KEY_ =
        u"pdfUsesThemeColors"_s;

    // settings.json. The bare item name is the item's own switch; its parts
    // carry the name as a prefix
    static inline const QString SETTINGS_FILE_NAME_ = u"settings.json"_s;
    static inline const QString WORD_COUNTER_ENABLED_KEY_ = u"wordCounter"_s;
    static inline const QString WORD_COUNTER_WORDS_KEY_ = u"wordCounterWords"_s;
    static inline const QString WORD_COUNTER_CHARACTERS_KEY_ =
        u"wordCounterCharacters"_s;
    static inline const QString WORD_COUNTER_LINES_KEY_ = u"wordCounterLines"_s;
    static inline const QString WORD_COUNTER_SELECTION_KEY_ =
        u"wordCounterSelection"_s;
    static inline const QString CURSOR_POSITION_ENABLED_KEY_ =
        u"cursorPosition"_s;
    static inline const QString CURSOR_POSITION_LINE_KEY_ =
        u"cursorPositionLine"_s;
    static inline const QString CURSOR_POSITION_COLUMN_KEY_ =
        u"cursorPositionColumn"_s;
    static inline const QString LINE_NUMBERS_KEY_ = u"lineNumbers"_s;
    static inline const QString WRAP_LINES_KEY_ = u"wrapLines"_s;
    static inline const QString LEFT_RIGHT_MARGIN_KEY_ = u"leftRightMargin"_s;
    static inline const QString TAB_WIDTH_KEY_ = u"tabWidth"_s;
    static inline const QString CENTER_ON_SCROLL_KEY_ = u"centerOnScroll"_s;
    static inline const QString LINE_HIGHLIGHT_KEY_ = u"lineHighlight"_s;
    static inline const QString DOUBLE_CLICK_WHITESPACE_KEY_ =
        u"doubleClickWhitespace"_s;
    static inline const QString SELECTION_HANDLES_KEY_ = u"selectionHandles"_s;
    static inline const QString STYLE_MARKDOWN_KEY_ = u"styleMarkdown"_s;
    static inline const QString MARKDOWN_LARGE_HEADINGS_KEY_ =
        u"markdownLargeHeadings"_s;
    static inline const QString MARKDOWN_ACCENT_COLOR_KEY_ =
        u"markdownAccentColor"_s;
    static inline const QString STYLE_FOUNTAIN_KEY_ = u"styleFountain"_s;
    static inline const QString FOUNTAIN_ACCENT_COLOR_KEY_ =
        u"fountainAccentColor"_s;
    static inline const QString MARKUP_OPACITY_KEY_ = u"markupOpacity"_s;
    static inline const QString NEW_FILE_EXTENSION_KEY_ = u"newFileExtension"_s;
    static inline const QString TYPING_HELPERS_KEY_ = u"typingHelpers"_s;
    static inline const QString AUTO_PAIRS_KEY_ = u"autoPairs"_s;
    static inline const QString BARGING_KEY_ = u"barging"_s;
    static inline const QString SPELLCHECK_KEY_ = u"spellcheck"_s;
    static inline const QString SPELLCHECK_LANGUAGE_KEY_ =
        u"spellcheckLanguage"_s;
    static inline const QString FOCUS_TIMER_ENABLED_KEY_ = u"focusTimer"_s;
    static inline const QString FOCUS_TIMER_FOCUS_KEY_ = u"focusTimerFocus"_s;
    static inline const QString FOCUS_TIMER_SHORT_BREAK_KEY_ =
        u"focusTimerShortBreak"_s;
    static inline const QString FOCUS_TIMER_LONG_BREAK_KEY_ =
        u"focusTimerLongBreak"_s;
    static inline const QString FOCUS_TIMER_LONG_BREAK_EVERY_KEY_ =
        u"focusTimerLongBreakEvery"_s;
    static inline const QString GIT_ENABLED_KEY_ = u"git"_s;
    static inline const QString SNAPSHOTS_ENABLED_KEY_ = u"snapshots"_s;
    static inline const QString SNAPSHOT_INTERVAL_KEY_ = u"snapshotInterval"_s;
    static inline const QString SNAPSHOTS_KEPT_KEY_ = u"snapshotsKept"_s;

    // Empty / nullopt == unset; the getter substitutes the default
    std::optional<ThemeChoice> windowTheme_{};
    std::optional<ThemeChoice> editorTheme_{};
    std::optional<QString> customWindowTheme_{};
    std::optional<QString> customEditorTheme_{};
    std::optional<bool> matchThemes_{};
    QString windowAccent_{};
    QString editorAccent_{};
    QString textFontFamily_{};
    std::optional<int> textFontSize_{};
    std::optional<bool> textFontBold_{};
    std::optional<bool> textFontItalic_{};
    QString markdownFontFamily_{};
    std::optional<bool> markdownUsesTextFont_{};
    QString fountainFontFamily_{};
    std::optional<bool> fountainUsesTextFont_{};
    std::optional<bool> tabHeader_{};
    std::optional<bool> menuBar_{};
    std::optional<bool> pdfFollowsDarkMode_{};
    std::optional<bool> pdfUsesThemeColors_{};

    std::optional<bool> wordCounterEnabled_{};
    std::optional<bool> wordCounterWords_{};
    std::optional<bool> wordCounterCharacters_{};
    std::optional<bool> wordCounterLines_{};
    std::optional<bool> wordCounterSelection_{};

    std::optional<bool> cursorPositionEnabled_{};
    std::optional<bool> cursorPositionLine_{};
    std::optional<bool> cursorPositionColumn_{};

    std::optional<bool> lineNumbers_{};
    std::optional<bool> wrapLines_{};
    std::optional<int> leftRightMargin_{};
    std::optional<int> tabWidth_{};
    std::optional<bool> centerOnScroll_{};
    std::optional<bool> lineHighlight_{};
    std::optional<bool> doubleClickWhitespace_{};
    std::optional<bool> selectionHandles_{};
    std::optional<bool> styleMarkdown_{};
    std::optional<bool> markdownLargeHeadings_{};
    std::optional<bool> markdownAccentColor_{};
    std::optional<bool> styleFountain_{};
    std::optional<bool> fountainAccentColor_{};
    std::optional<int> markupOpacity_{};
    QString newFileExtension_{};
    std::optional<bool> typingHelpers_{};
    std::optional<bool> autoPairs_{};
    std::optional<bool> barging_{};

    std::optional<bool> spellcheck_{};
    QString spellcheckLanguage_{};

    std::optional<bool> focusTimerEnabled_{};
    std::optional<int> focusTimerFocus_{};
    std::optional<int> focusTimerShortBreak_{};
    std::optional<int> focusTimerLongBreak_{};
    std::optional<int> focusTimerLongBreakEvery_{};

    std::optional<bool> gitEnabled_{};

    std::optional<bool> snapshotsEnabled_{};
    std::optional<int> snapshotInterval_{};
    std::optional<int> snapshotsKept_{};

    // Whether each file was there at load, but couldn't be read
    bool appearanceUnread_ = false;
    bool settingsUnread_ = false;

    [[nodiscard]] static QJsonObject
    readFile_(const Coco::Path& path, bool& unread)
    {
        auto result = JsonIo::tryRead(path);

        unread = result.status == JsonIo::Status::Damaged ||
                 result.status == JsonIo::Status::Unreadable;

        return result.object;
    }

    // The names the themes are written by
    static constexpr std::pair<ThemeChoice, QLatin1StringView>
        THEME_NAMES_[] = {
            { ThemeChoice::System, QLatin1StringView("system") },
            { ThemeChoice::Light,  QLatin1StringView("light")  },
            { ThemeChoice::Dark,   QLatin1StringView("dark")   },
            { ThemeChoice::Custom, QLatin1StringView("custom") }
    };

    [[nodiscard]] static bool setTheme_(
        std::optional<ThemeChoice>& stored,
        ThemeChoice current,
        ThemeChoice theme)
    {
        if (theme == current) {
            return false;
        }

        stored = theme;
        return true;
    }

    [[nodiscard]] static bool setCustomTheme_(
        std::optional<QString>& stored,
        const QString& current,
        const QString& name)
    {
        if (name.isEmpty() || name == current) {
            return false;
        }

        stored = name;
        return true;
    }

    static void readCustomTheme_(
        const QJsonObject& json,
        const QString& key,
        std::optional<QString>& stored)
    {
        if (auto name = json.value(key).toString(); !name.isEmpty()) {
            stored = name;
        }
    }

    // Whether text is "#rrggbb", the one way an accent is stored
    [[nodiscard]] static bool isHexColor_(const QString& text)
    {
        static const QRegularExpression color(u"^#[0-9A-Fa-f]{6}\\z"_s);
        return color.match(text).hasMatch();
    }

    [[nodiscard]] static bool setAccent_(QString& stored, const QString& color)
    {
        if (color == stored || (!color.isEmpty() && !isHexColor_(color))) {
            return false;
        }

        stored = color;
        return true;
    }

    static void
    readAccent_(const QJsonObject& json, const QString& key, QString& stored)
    {
        if (auto color = json.value(key).toString(); isHexColor_(color)) {
            stored = color;
        }
    }

    static void readTheme_(
        const QJsonObject& json,
        const QString& key,
        std::optional<ThemeChoice>& stored)
    {
        auto written = json.value(key).toString();

        for (const auto& [theme, name] : THEME_NAMES_) {
            if (written == name) {
                stored = theme;
            }
        }
    }

    static void writeTheme_(
        QJsonObject& json,
        const QString& key,
        const std::optional<ThemeChoice>& stored)
    {
        for (const auto& [theme, name] : THEME_NAMES_) {
            if (stored == theme) {
                json[key] = QString(name);
            }
        }
    }

    static Coco::Path appearancePath_(const Coco::Path& vaultRoot)
    {
        return vaultDotDir(vaultRoot) / APPEARANCE_FILE_NAME_;
    }

    static Coco::Path settingsPath_(const Coco::Path& vaultRoot)
    {
        return vaultDotDir(vaultRoot) / SETTINGS_FILE_NAME_;
    }

    // The extensions a new file can be given (DEFAULT_NEW_FILE_EXTENSION)
    [[nodiscard]] static bool isNewFileExtension_(const QString& extension)
    {
        return extension == u".txt"_s || extension == u".md"_s;
    }

    // The three steps every on/off setting shares, so each one's getter,
    // setter, and key are all that's written out per setting.
    //
    // setBool_: store value unless it's what the getter already resolves to
    // (current), and report whether it changed — the setters' contract.
    // readBool_: take a key from a loaded file, leaving stored unset if the
    // key is missing or isn't a bool. writeBool_: put a set value into a
    // file being saved, and nothing for an unset one
    [[nodiscard]] static bool
    setBool_(std::optional<bool>& stored, bool current, bool value)
    {
        if (value == current) {
            return false;
        }

        stored = value;
        return true;
    }

    static void readBool_(
        const QJsonObject& file,
        const QString& key,
        std::optional<bool>& stored)
    {
        if (auto value = file.value(key); value.isBool()) {
            stored = value.toBool();
        }
    }

    static void writeBool_(
        QJsonObject& file,
        const QString& key,
        const std::optional<bool>& stored)
    {
        if (stored.has_value()) {
            file[key] = *stored;
        }
    }

    // The same three steps for a number kept within [minimum, maximum].
    //
    // setInt_ clamps before comparing, so an out-of-range request that lands
    // on the current value is no change. readInt_ clamps what it reads, so a
    // hand-edited file can't put a value outside its slider's range
    [[nodiscard]] static bool setInt_(
        std::optional<int>& stored,
        int current,
        int value,
        int minimum,
        int maximum)
    {
        auto clamped = qBound(minimum, value, maximum);
        if (clamped == current) {
            return false;
        }

        stored = clamped;
        return true;
    }

    static void readInt_(
        const QJsonObject& file,
        const QString& key,
        std::optional<int>& stored,
        int minimum,
        int maximum)
    {
        if (auto value = file.value(key); value.isDouble()) {
            stored = qBound(minimum, value.toInt(), maximum);
        }
    }

    static void writeInt_(
        QJsonObject& file,
        const QString& key,
        const std::optional<int>& stored)
    {
        if (stored.has_value()) {
            file[key] = *stored;
        }
    }
};

} // namespace Fernanda
