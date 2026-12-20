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

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <Coco/Path.h>

#include "views/text/MarkdownLinks.h"

using namespace Qt::StringLiterals;
using Fernanda::MarkdownLinks::Target;

namespace MarkdownLinks = Fernanda::MarkdownLinks;

Q_DECLARE_METATYPE(Target::Kind)

// Where a link's destination, as written, leads: the destination freed of its
// brackets, title, and escapes; which kind of place it is; the form a heading
// and a heading link are matched in; and where a file link's file may be, and
// which file it opens, from files in a temporary folder.
//
// Qt Test runs every private slot as a test
class MarkdownLinksTest : public QObject
{
    Q_OBJECT

private:
    // An empty file at path, relative to folder, its folders made
    static void touch_(const QTemporaryDir& folder, const QString& path)
    {
        auto absolute = folder.filePath(path);
        QDir().mkpath(QFileInfo(absolute).absolutePath());

        QFile file(absolute);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

    [[nodiscard]] static Coco::Path
    linked_(const QTemporaryDir& folder, const QString& path)
    {
        Coco::Path root(folder.path());
        return MarkdownLinks::linkedFile(
            root / Coco::Path(u"sub"_s),
            root,
            path);
    }

    [[nodiscard]] static Coco::Path
    at_(const QTemporaryDir& folder, const QString& path)
    {
        return Coco::Path(folder.filePath(path));
    }

private slots:
    void destinationOf_data()
    {
        QTest::addColumn<QString>("written");
        QTest::addColumn<QString>("expected");

        QTest::newRow("plain") << u"notes.md"_s << u"notes.md"_s;
        QTest::newRow("title") << u"notes.md \"A title\""_s << u"notes.md"_s;
        QTest::newRow("spaces around") << u"  notes.md  "_s << u"notes.md"_s;
        QTest::newRow("angle brackets")
            << u"<my notes.md> \"t\""_s << u"my notes.md"_s;
        QTest::newRow("unclosed angle bracket")
            << u"<my notes.md"_s << u"my notes.md"_s;
        QTest::newRow("escape") << u"a\\(b\\).md"_s << u"a(b).md"_s;
        QTest::newRow("backslash before a letter")
            << u"a\\b.md"_s << u"a\\b.md"_s;
        QTest::newRow("empty") << u""_s << u""_s;
    }

    void destinationOf()
    {
        QFETCH(QString, written);
        QFETCH(QString, expected);

        QCOMPARE(MarkdownLinks::destinationOf(written), expected);
    }

    void targetOf_data()
    {
        QTest::addColumn<QString>("destination");
        QTest::addColumn<Target::Kind>("kind");
        QTest::addColumn<QString>("value");

        QTest::newRow("https")
            << u"https://a.b/c"_s << Target::Kind::Web << u"https://a.b/c"_s;
        QTest::newRow("http in capitals")
            << u"HTTP://a.b"_s << Target::Kind::Web << u"HTTP://a.b"_s;
        QTest::newRow("mailto")
            << u"mailto:me@a.b"_s << Target::Kind::Web << u"mailto:me@a.b"_s;
        QTest::newRow("www")
            << u"www.a.b"_s << Target::Kind::Web << u"http://www.a.b"_s;
        QTest::newRow("file scheme")
            << u"file:///C:/x.exe"_s << Target::Kind::None << u""_s;
        QTest::newRow("javascript scheme")
            << u"javascript:alert(1)"_s << Target::Kind::None << u""_s;
        QTest::newRow("heading")
            << u"#My%20Heading"_s << Target::Kind::Heading << u"My Heading"_s;
        QTest::newRow("bare hash") << u"#"_s << Target::Kind::None << u""_s;
        QTest::newRow("relative file")
            << u"sub/My%20Notes.md"_s << Target::Kind::File
            << u"sub/My Notes.md"_s;
        QTest::newRow("file with heading")
            << u"notes.md#part"_s << Target::Kind::File << u"notes.md"_s;
        QTest::newRow("windows drive")
            << u"C:/notes.md"_s << Target::Kind::File << u"C:/notes.md"_s;
        QTest::newRow("empty") << u""_s << Target::Kind::None << u""_s;
    }

    void targetOf()
    {
        QFETCH(QString, destination);
        QFETCH(Target::Kind, kind);
        QFETCH(QString, value);

        auto target = MarkdownLinks::targetOf(destination);

        QCOMPARE(target.kind, kind);
        QCOMPARE(target.value, value);
    }

    void headingSlug_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected");

        QTest::newRow("heading line") << u"## My Heading!"_s << u"my-heading"_s;
        QTest::newRow("closing markers")
            << u"# My Heading ##"_s << u"my-heading"_s;
        QTest::newRow("link text") << u"My Heading"_s << u"my-heading"_s;
        QTest::newRow("github form") << u"my-heading"_s << u"my-heading"_s;
        QTest::newRow("accented")
            << u"# Caf\u00E9 Scene"_s << u"caf\u00E9-scene"_s;
        QTest::newRow("digits") << u"# Part 2"_s << u"part-2"_s;
    }

    void headingSlug()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);

        QCOMPARE(MarkdownLinks::headingSlug(text), expected);
    }

    void headingText_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("expected");

        QTest::newRow("plain heading")
            << u"## My Heading"_s << u"## My Heading"_s;
        QTest::newRow("a link's destination left out")
            << u"## See [the notes](notes.md)"_s << u"## See [the notes]()"_s;
        QTest::newRow("its title too")
            << u"# [A](a.md \"Title\") b"_s << u"# [A]() b"_s;
        QTest::newRow("after a list marker") << u"- # Head"_s << u"# Head"_s;
        QTest::newRow("not a heading") << u"See [x](y)"_s << QString{};
    }

    // What a heading reads as, for headingSlug: a link's destination and
    // title aren't shown, so they don't count
    void headingText()
    {
        QFETCH(QString, line);
        QFETCH(QString, expected);

        auto parsed = Fernanda::MarkdownSyntax::parseLine(line, {});
        QCOMPARE(MarkdownLinks::headingText(line, parsed), expected);
    }

    // GitHub's slug of a heading with a link is that of what it shows
    void aHeadingWithALinkSlugsAsItReads()
    {
        auto line = u"## See [the notes](notes.md)"_s;
        auto parsed = Fernanda::MarkdownSyntax::parseLine(line, {});

        QCOMPARE(
            MarkdownLinks::headingSlug(
                MarkdownLinks::headingText(line, parsed)),
            u"see-the-notes"_s);
    }

    // Beside the linking file first, then from the vault's root
    void aRelativeFileLinkIsLookedForBesideThenFromTheRoot()
    {
        auto root = Coco::Path::Temp("vault");
        auto folder = root / Coco::Path(u"chapters"_s);

        QCOMPARE(
            MarkdownLinks::fileLinkCandidates(folder, root, u"notes.md"_s),
            Coco::PathList(
                { folder / Coco::Path(u"notes.md"_s),
                  root / Coco::Path(u"notes.md"_s) }));
    }

    // From the vault's root only, however many slashes lead
    void aFileLinkFromSlashIsFromTheRoot()
    {
        auto root = Coco::Path::Temp("vault");
        auto folder = root / Coco::Path(u"chapters"_s);

        QCOMPARE(
            MarkdownLinks::fileLinkCandidates(folder, root, u"//a/b.md"_s),
            Coco::PathList({ root / Coco::Path(u"a/b.md"_s) }));
    }

    // The file named, though another is named that before its extension
    void aLinkedFileIsTheOneNamed()
    {
        QTemporaryDir folder{};
        touch_(folder, u"sub/a.txt"_s);
        touch_(folder, u"sub/a.txt.md"_s);

        QCOMPARE(linked_(folder, u"a.txt"_s), at_(folder, u"sub/a.txt"_s));
    }

    // Without its extension, the first by name of the types Fernanda opens,
    // the same each time
    void aLinkWithoutAnExtensionFindsTheFirstByName()
    {
        QTemporaryDir folder{};
        touch_(folder, u"sub/ass.txt"_s);
        touch_(folder, u"sub/ass.pdf"_s);
        touch_(folder, u"sub/notes.exe"_s);
        touch_(folder, u"sub/notes.txt"_s);
        touch_(folder, u"sub/Part 2.5.md"_s);

        QCOMPARE(linked_(folder, u"ass"_s), at_(folder, u"sub/ass.pdf"_s));
        QCOMPARE(linked_(folder, u"ass"_s), at_(folder, u"sub/ass.pdf"_s));
        QCOMPARE(linked_(folder, u"notes"_s), at_(folder, u"sub/notes.txt"_s));
        QCOMPARE(
            linked_(folder, u"Part 2.5"_s),
            at_(folder, u"sub/Part 2.5.md"_s));
    }

    // Beside the linking file before the vault's root, and nothing when
    // neither has it
    void aLinkedFileBesideComesFirst()
    {
        QTemporaryDir folder{};
        touch_(folder, u"c.md"_s);
        touch_(folder, u"sub/c.txt"_s);
        touch_(folder, u"d.md"_s);

        QCOMPARE(linked_(folder, u"c"_s), at_(folder, u"sub/c.txt"_s));
        QCOMPARE(linked_(folder, u"d"_s), at_(folder, u"d.md"_s));
        QVERIFY(linked_(folder, u"e"_s).isEmpty());
    }
};

QTEST_MAIN(MarkdownLinksTest)
#include "MarkdownLinksTest.moc"
