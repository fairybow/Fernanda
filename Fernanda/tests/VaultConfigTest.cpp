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

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <Coco/Path.h>

#include "core/vault/ThemeChoice.h"
#include "core/vault/VaultConfig.h"

using namespace Qt::StringLiterals;
using Fernanda::ThemeChoice;
using Fernanda::VaultConfig;

// The spelling language a vault checks until one is chosen
// (core/vault/VaultConfig.h): British English for an English locale outside the
// United States, US English in it or with no locale, and the locale's own name
// for any other language. The locale is given here, not read from the system,
// which differs from machine to machine. And how the themes and the accent
// color are kept, where the tab header's switch is kept, how the snapshot
// settings are kept and bounded, and how the Markdown and Fountain fonts, the
// Markdown and Fountain switches, the markup opacity, and the new-file type are
// kept, in a vault's files in a temporary folder.
//
// Qt Test runs every private slot as a test. A slot named <test>_data fills a
// table, and <test> then runs once per row, reported under the row's name
class VaultConfigTest : public QObject
{
    Q_OBJECT

private slots:
    void defaultSpellcheckLanguageFollowsTheLocale_data()
    {
        QTest::addColumn<QString>("locale");
        QTest::addColumn<QString>("expected");

        QTest::newRow("United States") << u"en_US"_s << u"en_US"_s;
        QTest::newRow("United Kingdom") << u"en_GB"_s << u"en_GB"_s;
        QTest::newRow("Singapore") << u"en_SG"_s << u"en_GB"_s;
        QTest::newRow("Australia") << u"en_AU"_s << u"en_GB"_s;
        QTest::newRow("India") << u"en_IN"_s << u"en_GB"_s;

        // English with no territory is taken as the United States, as QLocale
        // takes it
        QTest::newRow("English alone") << u"en"_s << u"en_US"_s;

        // Another language is named as its dictionary would be, installed or
        // not
        QTest::newRow("Ukrainian") << u"uk_UA"_s << u"uk_UA"_s;
        QTest::newRow("Spanish") << u"es_MX"_s << u"es_MX"_s;
        QTest::newRow("German") << u"de_DE"_s << u"de_DE"_s;

        // A language alone takes QLocale's usual territory for it
        QTest::newRow("Ukrainian alone") << u"uk"_s << u"uk_UA"_s;

        // No locale set
        QTest::newRow("C locale") << u"C"_s << u"en_US"_s;
    }

    void defaultSpellcheckLanguageFollowsTheLocale()
    {
        QFETCH(QString, locale);
        QFETCH(QString, expected);

        QCOMPARE(
            VaultConfig::defaultSpellcheckLanguage(QLocale(locale)),
            expected);
    }

    // Left as it is, with nothing saved over it, while the other file still
    // saves
    void aDamagedFileIsNotWritten()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(config.setWindowTheme(ThemeChoice::Dark));
        QVERIFY(config.setSnapshotsKept(VaultConfig::MIN_SNAPSHOTS_KEPT));
        QVERIFY(config.save(root));

        QByteArray damaged("<<<<<<< HEAD\n{}\n=======\n{}\n>>>>>>> other\n");
        QFile settings(folder.filePath(u".fernanda/settings.json"_s));
        QVERIFY(settings.open(QIODevice::WriteOnly));
        settings.write(damaged);
        settings.close();

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.unreadFiles(), QStringList{ u"settings.json"_s });
        QCOMPARE(loaded.windowTheme(), ThemeChoice::Dark);

        // No snapshot is deleted for want of the vault's own number
        QCOMPARE(loaded.snapshotsKept(), VaultConfig::MAX_SNAPSHOTS_KEPT);

        QVERIFY(loaded.setLineNumbers(!loaded.lineNumbers()));
        QVERIFY(loaded.setWindowTheme(ThemeChoice::Light));
        QVERIFY(loaded.save(root));

        QVERIFY(settings.open(QIODevice::ReadOnly));
        QCOMPARE(settings.readAll(), damaged);

        VaultConfig next{};
        next.load(root);
        QCOMPARE(next.windowTheme(), ThemeChoice::Light);
    }

    void aMissingFileIsNotAnUnreadOne()
    {
        QTemporaryDir folder{};

        VaultConfig config{};
        config.load(Coco::Path{ folder.path() });
        QVERIFY(config.unreadFiles().isEmpty());
    }

    void theThemesAreTheSystemsUntilChosen()
    {
        VaultConfig config{};

        QCOMPARE(config.windowTheme(), ThemeChoice::System);
        QCOMPARE(config.editorTheme(), ThemeChoice::System);
        QVERIFY(!config.setWindowTheme(ThemeChoice::System));
        QVERIFY(config.setWindowTheme(ThemeChoice::Dark));
        QVERIFY(!config.setWindowTheme(ThemeChoice::Dark));
        QCOMPARE(config.windowTheme(), ThemeChoice::Dark);
        QCOMPARE(config.editorTheme(), ThemeChoice::System);
    }

    // Each in appearance.json by name. A name that isn't one is ignored
    void theThemesAreKeptInAppearance()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(config.setWindowTheme(ThemeChoice::Dark));
        QVERIFY(config.setEditorTheme(ThemeChoice::Light));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/appearance.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto appearance = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        QCOMPARE(appearance.value(u"windowTheme"_s).toString(), u"dark"_s);
        QCOMPARE(appearance.value(u"editorTheme"_s).toString(), u"light"_s);

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.windowTheme(), ThemeChoice::Dark);
        QCOMPARE(loaded.editorTheme(), ThemeChoice::Light);

        appearance[u"windowTheme"_s] = u"sepia"_s;
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(appearance).toJson());
        file.close();

        VaultConfig edited{};
        edited.load(root);
        QCOMPARE(edited.windowTheme(), ThemeChoice::System);
    }

    // Picked for each, whether or not it's in use, and kept through a change to
    // another choice and back
    void theCustomThemesAreKept()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(!config.customWindowTheme().isEmpty());
        QVERIFY(config.setWindowTheme(ThemeChoice::Custom));
        QVERIFY(config.setCustomWindowTheme(u"Pocket (Alt)"_s));
        QVERIFY(!config.setCustomWindowTheme(u"Pocket (Alt)"_s));
        QVERIFY(!config.setCustomEditorTheme(QString{}));
        QVERIFY(config.setWindowTheme(ThemeChoice::Light));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.windowTheme(), ThemeChoice::Light);
        QCOMPARE(loaded.customWindowTheme(), u"Pocket (Alt)"_s);
        QCOMPARE(loaded.customEditorTheme(), config.customEditorTheme());
    }

    void eachAccentIsItsThemesUntilChosen()
    {
        VaultConfig config{};

        QCOMPARE(config.windowAccent(), QString{});
        QCOMPARE(config.editorAccent(), QString{});
        QVERIFY(!config.setWindowAccent(QString{}));

        QVERIFY(config.setWindowAccent(u"#8b5cf6"_s));
        QVERIFY(!config.setWindowAccent(u"#8b5cf6"_s));
        QCOMPARE(config.windowAccent(), u"#8b5cf6"_s);
        QCOMPARE(config.editorAccent(), QString{});

        QVERIFY(config.setEditorAccent(u"#ff0000"_s));
        QVERIFY(config.setWindowAccent(QString{}));
        QCOMPARE(config.windowAccent(), QString{});
        QCOMPARE(config.editorAccent(), u"#ff0000"_s);
    }

    void anAccentThatIsNotAColorIsRefused()
    {
        VaultConfig config{};

        for (const auto& text :
             { u"purple"_s, u"#8b5"_s, u"8b5cf6"_s, u"#8b5cf6\n"_s }) {
            QVERIFY(!config.setWindowAccent(text));
            QVERIFY(!config.setEditorAccent(text));
        }

        QCOMPARE(config.windowAccent(), QString{});
        QCOMPARE(config.editorAccent(), QString{});
    }

    // In appearance.json, with no key at all for one that isn't chosen
    void theAccentsAreKeptInAppearance()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        auto saved_appearance = [&folder] {
            QFile file(folder.filePath(u".fernanda/appearance.json"_s));
            return file.open(QIODevice::ReadOnly)
                       ? QJsonDocument::fromJson(file.readAll()).object()
                       : QJsonObject{};
        };

        VaultConfig config{};
        QVERIFY(config.setWindowAccent(u"#8b5cf6"_s));
        QVERIFY(config.save(root));
        QCOMPARE(
            saved_appearance().value(u"windowAccent"_s).toString(),
            u"#8b5cf6"_s);
        QVERIFY(!saved_appearance().contains(u"editorAccent"_s));

        QVERIFY(config.setEditorAccent(u"#ff0000"_s));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.windowAccent(), u"#8b5cf6"_s);
        QCOMPARE(loaded.editorAccent(), u"#ff0000"_s);

        QVERIFY(loaded.setWindowAccent(QString{}));
        QVERIFY(loaded.save(root));
        QVERIFY(!saved_appearance().contains(u"windowAccent"_s));
        QVERIFY(saved_appearance().contains(u"editorAccent"_s));
    }

    void theTabHeaderIsShownUntilSwitchedOff()
    {
        VaultConfig config{};

        QVERIFY(config.tabHeader());
        QVERIFY(!config.setTabHeader(true));
        QVERIFY(config.setTabHeader(false));
        QVERIFY(!config.tabHeader());
    }

    // In appearance.json, under Obsidian's own key, and read back on load
    void theTabHeaderSwitchIsKeptInAppearance()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(config.setTabHeader(false));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/appearance.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto appearance = QJsonDocument::fromJson(file.readAll()).object();
        QVERIFY(appearance.contains(u"showViewHeader"_s));
        QCOMPARE(appearance.value(u"showViewHeader"_s).toBool(), false);

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(!loaded.tabHeader());
    }

    void pdfsFollowDarkModeUntilSwitchedOff()
    {
        VaultConfig config{};

        QVERIFY(config.pdfFollowsDarkMode());
        QVERIFY(!config.setPdfFollowsDarkMode(true));
        QVERIFY(config.setPdfFollowsDarkMode(false));
        QVERIFY(!config.pdfFollowsDarkMode());
    }

    // In appearance.json, and read back on load
    void thePdfDarkModeSwitchIsKeptInAppearance()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(config.setPdfFollowsDarkMode(false));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/appearance.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto appearance = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(appearance.value(u"pdfFollowsDarkMode"_s).toBool(true), false);

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(!loaded.pdfFollowsDarkMode());
    }

    void theThemesAreMatchedUntilSwitchedOff()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(config.matchThemes());
        QVERIFY(!config.setMatchThemes(true));
        QVERIFY(config.setMatchThemes(false));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(!loaded.matchThemes());
    }

    void pdfsUseThemeColorsOnceSwitchedOn()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(!config.pdfUsesThemeColors());
        QVERIFY(!config.setPdfUsesThemeColors(false));
        QVERIFY(config.setPdfUsesThemeColors(true));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(loaded.pdfUsesThemeColors());
        QVERIFY(loaded.pdfFollowsDarkMode());
    }

    void theMenuBarIsHiddenUntilSwitchedOn()
    {
        VaultConfig config{};

        QVERIFY(!config.menuBar());
        QVERIFY(!config.setMenuBar(false));
        QVERIFY(config.setMenuBar(true));
        QVERIFY(config.menuBar());
    }

    // In appearance.json, beside the tab header's switch, and read back on
    // load
    void theMenuBarSwitchIsKeptInAppearance()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QVERIFY(config.setMenuBar(true));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/appearance.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto appearance = QJsonDocument::fromJson(file.readAll()).object();
        QVERIFY(appearance.contains(u"showMenuBar"_s));
        QCOMPARE(appearance.value(u"showMenuBar"_s).toBool(), true);

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(loaded.menuBar());
    }

    // On every 15 minutes, keeping 20, until changed. Kept in settings.json,
    // and a hand-edited number outside a slider's range is brought into it
    void snapshotSettingsAreKeptAndBounded()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig defaults{};
        QVERIFY(defaults.snapshotsEnabled());
        QCOMPARE(defaults.snapshotInterval(), 15);
        QCOMPARE(defaults.snapshotsKept(), 20);

        VaultConfig config{};
        QVERIFY(config.setSnapshotsEnabled(false));
        QVERIFY(config.setSnapshotInterval(60));
        QVERIFY(config.setSnapshotsKept(5));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(!loaded.snapshotsEnabled());
        QCOMPARE(loaded.snapshotInterval(), 60);
        QCOMPARE(loaded.snapshotsKept(), 5);

        QFile file(folder.filePath(u".fernanda/settings.json"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({ "snapshotInterval": 1, "snapshotsKept": 1000 })");
        file.close();

        VaultConfig bounded{};
        bounded.load(root);
        QCOMPARE(
            bounded.snapshotInterval(),
            VaultConfig::MIN_SNAPSHOT_INTERVAL);
        QCOMPARE(bounded.snapshotsKept(), VaultConfig::MAX_SNAPSHOTS_KEPT);
    }

    // 40% until set, and kept in settings.json. A number outside the slider's
    // range, set or hand-edited, is brought into it
    void theMarkupOpacityIsKeptAndBounded()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig defaults{};
        QCOMPARE(defaults.markupOpacity(), 40);

        VaultConfig config{};
        QVERIFY(config.setMarkupOpacity(75));
        QVERIFY(config.setMarkupOpacity(0));
        QCOMPARE(config.markupOpacity(), VaultConfig::MIN_MARKUP_OPACITY);
        QVERIFY(config.setMarkupOpacity(75));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.markupOpacity(), 75);

        QFile file(folder.filePath(u".fernanda/settings.json"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({ "markupOpacity": 500 })");
        file.close();

        VaultConfig bounded{};
        bounded.load(root);
        QCOMPARE(bounded.markupOpacity(), VaultConfig::MAX_MARKUP_OPACITY);
    }

    // Plain text until set to Markdown, and kept in settings.json. Any other
    // extension is refused, set or hand-edited
    void newFilesArePlainTextUntilSetAndKept()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QCOMPARE(config.newFileExtension(), u".txt"_s);
        QVERIFY(!config.setNewFileExtension(u".txt"_s));
        QVERIFY(!config.setNewFileExtension(u".fountain"_s));
        QVERIFY(!config.setNewFileExtension(u"md"_s));
        QVERIFY(config.setNewFileExtension(u".md"_s));
        QVERIFY(config.save(root));

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.newFileExtension(), u".md"_s);

        QFile file(folder.filePath(u".fernanda/settings.json"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({ "newFileExtension": ".exe" })");
        file.close();

        VaultConfig refused{};
        refused.load(root);
        QCOMPARE(refused.newFileExtension(), u".txt"_s);
    }

    // Lato, used, until set, and kept in appearance.json. An empty family is
    // refused
    void theMarkdownFontIsItsOwnUntilSetAndKept()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QCOMPARE(config.markdownFontFamily(), u"Lato"_s);
        QVERIFY(!config.markdownUsesTextFont());
        QVERIFY(!config.setMarkdownFontFamily(u"Lato"_s));
        QVERIFY(!config.setMarkdownFontFamily(QString{}));
        QVERIFY(config.setMarkdownFontFamily(u"Courier Prime"_s));
        QVERIFY(!config.setMarkdownUsesTextFont(false));
        QVERIFY(config.setMarkdownUsesTextFont(true));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/appearance.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto appearance = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(
            appearance.value(u"markdownFontFamily"_s).toString(),
            u"Courier Prime"_s);
        QCOMPARE(
            appearance.value(u"markdownUsesTextFont"_s).toBool(false),
            true);

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.markdownFontFamily(), u"Courier Prime"_s);
        QVERIFY(loaded.markdownUsesTextFont());
    }

    // Courier Prime, used, until set, and kept in appearance.json. An empty
    // family is refused
    void theFountainFontIsItsOwnUntilSetAndKept()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig config{};
        QCOMPARE(config.fountainFontFamily(), u"Courier Prime"_s);
        QVERIFY(!config.fountainUsesTextFont());
        QVERIFY(!config.setFountainFontFamily(u"Courier Prime"_s));
        QVERIFY(!config.setFountainFontFamily(QString{}));
        QVERIFY(config.setFountainFontFamily(u"mononoki"_s));
        QVERIFY(!config.setFountainUsesTextFont(false));
        QVERIFY(config.setFountainUsesTextFont(true));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/appearance.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto appearance = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(
            appearance.value(u"fountainFontFamily"_s).toString(),
            u"mononoki"_s);
        QCOMPARE(
            appearance.value(u"fountainUsesTextFont"_s).toBool(false),
            true);

        VaultConfig loaded{};
        loaded.load(root);
        QCOMPARE(loaded.fountainFontFamily(), u"mononoki"_s);
        QVERIFY(loaded.fountainUsesTextFont());
    }

    // Both on until switched off, and kept in settings.json
    void fountainSwitchesAreOnUntilSwitchedOffAndKept()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig defaults{};
        QVERIFY(defaults.styleFountain());
        QVERIFY(defaults.fountainAccentColor());

        VaultConfig config{};
        QVERIFY(!config.setStyleFountain(true));
        QVERIFY(config.setStyleFountain(false));
        QVERIFY(config.setFountainAccentColor(false));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/settings.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto settings = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(settings.value(u"styleFountain"_s).toBool(true), false);
        QCOMPARE(settings.value(u"fountainAccentColor"_s).toBool(true), false);

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(!loaded.styleFountain());
        QVERIFY(!loaded.fountainAccentColor());
        QVERIFY(loaded.styleMarkdown());
    }

    // All three on until switched off, and kept in settings.json
    void markdownSwitchesAreOnUntilSwitchedOffAndKept()
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };

        VaultConfig defaults{};
        QVERIFY(defaults.styleMarkdown());
        QVERIFY(defaults.markdownLargeHeadings());
        QVERIFY(defaults.markdownAccentColor());

        VaultConfig config{};
        QVERIFY(!config.setStyleMarkdown(true));
        QVERIFY(config.setStyleMarkdown(false));
        QVERIFY(config.setMarkdownLargeHeadings(false));
        QVERIFY(config.setMarkdownAccentColor(false));
        QVERIFY(config.save(root));

        QFile file(folder.filePath(u".fernanda/settings.json"_s));
        QVERIFY(file.open(QIODevice::ReadOnly));

        auto settings = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(settings.value(u"styleMarkdown"_s).toBool(true), false);
        QCOMPARE(
            settings.value(u"markdownLargeHeadings"_s).toBool(true),
            false);
        QCOMPARE(settings.value(u"markdownAccentColor"_s).toBool(true), false);

        VaultConfig loaded{};
        loaded.load(root);
        QVERIFY(!loaded.styleMarkdown());
        QVERIFY(!loaded.markdownLargeHeadings());
        QVERIFY(!loaded.markdownAccentColor());
    }
};

QTEST_GUILESS_MAIN(VaultConfigTest)

#include "VaultConfigTest.moc"
