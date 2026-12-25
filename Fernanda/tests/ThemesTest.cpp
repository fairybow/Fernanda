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
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <Coco/Path.h>

#include "core/app/ThemeColors.h"
#include "core/app/Themes.h"
#include "core/vault/VaultConfig.h"

using namespace Qt::StringLiterals;
using Fernanda::ThemePart;
using Fernanda::Themes;
using Fernanda::VaultConfig;

// The custom themes (core/app/Themes.h): the ones that ship, and the user's, in
// a real folder that changes while it's watched.
//
// Qt Test runs every private slot as a test
class ThemesTest : public QObject
{
    Q_OBJECT

private:
    // A theme with one section, of the two colors it needs
    [[nodiscard]] static QByteArray
    theme_(const QString& section, const QString& background)
    {
        QJsonObject colors{
            { u"background"_s, background   },
            { u"text"_s,       u"#f0f0f0"_s }
        };
        return QJsonDocument(
                   QJsonObject{
                       { section, colors }
        })
            .toJson();
    }

    static void write_(
        const QTemporaryDir& folder,
        const QString& name,
        const QByteArray& json)
    {
        QFile file(folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(json);
    }

    [[nodiscard]] static Coco::Path pathOf_(const QTemporaryDir& folder)
    {
        return Coco::Path(folder.path());
    }

private slots:
    // Each has a part, or two, and the one a vault starts with has both
    void theShippedThemesAllLoad()
    {
        QTemporaryDir users{};
        Themes themes(Coco::Path(":/themes"), pathOf_(users));
        themes.load();

        auto files = QDir(u":/themes"_s).entryInfoList(QDir::Files);
        QVERIFY(!files.isEmpty());

        for (const auto& file : files) {
            auto name = file.completeBaseName();
            QVERIFY2(
                themes.colors(ThemePart::Window, name) ||
                    themes.colors(ThemePart::Editor, name),
                qPrintable(name));
        }

        auto first = QString::fromLatin1(VaultConfig::DEFAULT_CUSTOM_THEME);
        QVERIFY(themes.colors(ThemePart::Window, first));
        QVERIFY(themes.colors(ThemePart::Editor, first));
    }

    void aThemeIsOfferedForThePartsItHas()
    {
        QTemporaryDir users{};
        write_(
            users,
            u"Night Window.json"_s,
            theme_(u"window"_s, u"#101010"_s));
        write_(users, u"Night Page.json"_s, theme_(u"editor"_s, u"#202020"_s));
        write_(users, u"notes.txt"_s, theme_(u"window"_s, u"#101010"_s));
        Themes themes({}, pathOf_(users));
        themes.load();

        QCOMPARE(themes.names(ThemePart::Window), { u"Night Window"_s });
        QCOMPARE(themes.names(ThemePart::Editor), { u"Night Page"_s });
        QCOMPARE(
            themes.colors(ThemePart::Window, u"Night Window"_s)->background,
            QColor(0x10, 0x10, 0x10));
        QVERIFY(!themes.colors(ThemePart::Editor, u"Night Window"_s));
        QVERIFY(!themes.colors(ThemePart::Window, u"Nothing"_s));
    }

    void aPartWithoutBothColorsIsLeftOut()
    {
        QTemporaryDir users{};
        write_(users, u"Misspelled.json"_s, theme_(u"window"_s, u"whit"_s));
        write_(
            users,
            u"Half.json"_s,
            "{ \"editor\": { \"background\": \"#202020\" } }");
        Themes themes({}, pathOf_(users));
        themes.load();

        QVERIFY(themes.names(ThemePart::Window).isEmpty());
        QVERIFY(themes.names(ThemePart::Editor).isEmpty());
    }

    void aColorIsAnyThatQtReadsAndOpaque()
    {
        QTemporaryDir users{};
        write_(users, u"Long.json"_s, theme_(u"window"_s, u"#112233"_s));
        write_(users, u"Short.json"_s, theme_(u"window"_s, u"#123"_s));
        write_(users, u"Named.json"_s, theme_(u"window"_s, u"navy"_s));

        // Orange on the web, and purple to Qt
        write_(users, u"Alpha.json"_s, theme_(u"window"_s, u"#ff8800ff"_s));
        write_(users, u"Clear.json"_s, theme_(u"window"_s, u"transparent"_s));
        write_(users, u"Commas.json"_s, theme_(u"window"_s, u"0, 0, 0"_s));
        Themes themes({}, pathOf_(users));
        themes.load();

        auto expected = QStringList{ u"Long"_s, u"Named"_s, u"Short"_s };
        QCOMPARE(themes.names(ThemePart::Window), expected);

        auto background = [&themes](const QString& name) {
            return themes.colors(ThemePart::Window, name)->background;
        };
        QCOMPARE(background(u"Short"_s), QColor(0x11, 0x22, 0x33));
        QCOMPARE(background(u"Named"_s), QColor(0, 0, 0x80));
    }

    void aUsersThemeStandsInForAShippedOne()
    {
        QTemporaryDir shipped{};
        QTemporaryDir users{};
        write_(shipped, u"Night.json"_s, theme_(u"window"_s, u"#101010"_s));
        write_(users, u"Night.json"_s, theme_(u"editor"_s, u"#202020"_s));
        Themes themes(pathOf_(shipped), pathOf_(users));
        themes.load();

        QVERIFY(themes.names(ThemePart::Window).isEmpty());
        QCOMPARE(themes.names(ThemePart::Editor), { u"Night"_s });

        QSignalSpy changed(&themes, &Themes::changed);
        QVERIFY(QFile::remove(users.filePath(u"Night.json"_s)));
        QVERIFY(changed.wait());
        QCOMPARE(themes.names(ThemePart::Window), { u"Night"_s });
    }

    // The shipped one's colors would hide the mistake
    void aUsersBrokenThemeStillStandsInForAShippedOne()
    {
        QTemporaryDir shipped{};
        QTemporaryDir users{};
        write_(shipped, u"Night.json"_s, theme_(u"window"_s, u"#101010"_s));
        write_(users, u"Night.json"_s, "{ \"window\"");
        Themes themes(pathOf_(shipped), pathOf_(users));
        themes.load();

        QVERIFY(themes.names(ThemePart::Window).isEmpty());
        QVERIFY(!themes.colors(ThemePart::Window, u"Night"_s));
    }

    // Edited in place, then left broken, then mended
    void anEditShowsAndAMistakeTakesTheColorsAway()
    {
        QTemporaryDir users{};
        write_(users, u"Night.json"_s, theme_(u"window"_s, u"#101010"_s));
        Themes themes({}, pathOf_(users));
        themes.load();
        QSignalSpy changed(&themes, &Themes::changed);

        write_(users, u"Night.json"_s, theme_(u"window"_s, u"#303030"_s));
        QVERIFY(changed.wait());
        QCOMPARE(
            themes.colors(ThemePart::Window, u"Night"_s)->background,
            QColor(0x30, 0x30, 0x30));

        write_(users, u"Night.json"_s, "{ \"window\"");
        QVERIFY(changed.wait());
        QVERIFY(!themes.colors(ThemePart::Window, u"Night"_s));

        write_(users, u"Night.json"_s, theme_(u"window"_s, u"#101010"_s));
        QVERIFY(changed.wait());
        QCOMPARE(
            themes.colors(ThemePart::Window, u"Night"_s)->background,
            QColor(0x10, 0x10, 0x10));
    }

    // The folder isn't there until it's asked for, and is watched from then on
    void theFolderIsMadeWhenAskedForAndThenWatched()
    {
        QTemporaryDir parent{};
        auto folder = pathOf_(parent) / ".themes";
        Themes themes({}, folder);
        themes.load();
        QVERIFY(!folder.exists());

        themes.ensureUserFolder();
        QVERIFY(folder.isDir());

        QSignalSpy changed(&themes, &Themes::changed);
        write_(
            parent,
            u".themes/Night.json"_s,
            theme_(u"window"_s, u"#101010"_s));
        QVERIFY(changed.wait());
        QCOMPARE(themes.names(ThemePart::Window), { u"Night"_s });
    }

    // The user can make the folder by hand, with a theme in it, while Fernanda
    // runs. Asking for the folder finds the theme, and watches it
    void aFolderMadeByHandIsReadWhenAskedFor()
    {
        QTemporaryDir parent{};
        Themes themes({}, pathOf_(parent) / ".themes");
        themes.load();

        QVERIFY(QDir(parent.path()).mkdir(u".themes"_s));
        write_(
            parent,
            u".themes/Night.json"_s,
            theme_(u"window"_s, u"#101010"_s));

        themes.ensureUserFolder();
        QCOMPARE(themes.names(ThemePart::Window), { u"Night"_s });

        QSignalSpy changed(&themes, &Themes::changed);
        write_(
            parent,
            u".themes/Night.json"_s,
            theme_(u"window"_s, u"#202020"_s));
        QVERIFY(changed.wait());
    }
};

QTEST_MAIN(ThemesTest)

#include "ThemesTest.moc"
