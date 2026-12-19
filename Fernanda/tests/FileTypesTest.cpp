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

#include <QList>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>

#include <Coco/Path.h>

#include "core/files/FileTypes.h"

using namespace Qt::StringLiterals;
using Fernanda::FileTypes::Type;

// Lets a Type sit in a test table's column
Q_DECLARE_METATYPE(Fernanda::FileTypes::Type)

// Which files Fernanda opens, and as what (core/files/FileTypes.h).
//
// Qt Test runs every private slot as a test. A slot named <test>_data fills a
// table, and <test> then runs once per row, reported under the row's name
class FileTypesTest : public QObject
{
    Q_OBJECT

private slots:
    void typeOf_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<Type>("expected");

        QTest::newRow("txt") << u"a.txt"_s << Type::Text;
        QTest::newRow("md") << u"a.md"_s << Type::Text;
        QTest::newRow("markdown") << u"a.markdown"_s << Type::Text;
        QTest::newRow("fountain") << u"a.fountain"_s << Type::Text;
        QTest::newRow("pdf") << u"a.pdf"_s << Type::Pdf;
        QTest::newRow("png") << u"a.png"_s << Type::Image;
        QTest::newRow("jpg") << u"a.jpg"_s << Type::Image;
        QTest::newRow("jpeg") << u"a.jpeg"_s << Type::Image;
        QTest::newRow("gif") << u"a.gif"_s << Type::Image;
        QTest::newRow("bmp") << u"a.bmp"_s << Type::Image;
        QTest::newRow("tif") << u"a.tif"_s << Type::Image;
        QTest::newRow("tiff") << u"a.tiff"_s << Type::Image;
        QTest::newRow("webp") << u"a.webp"_s << Type::Image;

        // Letter case doesn't matter
        QTest::newRow("upper case") << u"a.TXT"_s << Type::Text;
        QTest::newRow("mixed case") << u"a.Md"_s << Type::Text;
        QTest::newRow("upper case image") << u"a.PNG"_s << Type::Image;

        // Only the last extension counts, and only the name is read
        QTest::newRow("two extensions") << u"a.tar.md"_s << Type::Text;
        QTest::newRow("in folders") << u"one/two/a.pdf"_s << Type::Pdf;
        QTest::newRow("dotted folder") << u"v1.0/a.txt"_s << Type::Text;
        QTest::newRow("name outside ASCII") << u"\u00E9.txt"_s << Type::Text;

        // Anything not in the table is unsupported: text is never the
        // fallback
        QTest::newRow("docx") << u"a.docx"_s << Type::Unsupported;
        QTest::newRow("svg") << u"a.svg"_s << Type::Unsupported;
        QTest::newRow("no extension") << u"Makefile"_s << Type::Unsupported;
        QTest::newRow("empty") << u""_s << Type::Unsupported;
        QTest::newRow("backup of a text file")
            << u"a.txt.bak"_s << Type::Unsupported;
        QTest::newRow("trailing period") << u"a."_s << Type::Unsupported;

        // A leading period starts a name, not an extension
        QTest::newRow("dotfile named like an extension")
            << u".txt"_s << Type::Unsupported;

        // A period inside a name starts an extension, wanted or not
        QTest::newRow("sentence-like name")
            << u"Chapter 1. The Start"_s << Type::Unsupported;
    }

    void typeOf()
    {
        QFETCH(QString, path);
        QFETCH(Type, expected);

        QCOMPARE(Fernanda::FileTypes::typeOf(Coco::Path(path)), expected);
    }

    // isSupported is "typeOf isn't Unsupported", for every row of typeOf's
    // table
    void isSupported_data() { typeOf_data(); }

    void isSupported()
    {
        QFETCH(QString, path);
        QFETCH(Type, expected);

        QCOMPARE(
            Fernanda::FileTypes::isSupported(Coco::Path(path)),
            expected != Type::Unsupported);
    }

    void isMarkdown_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("expected");

        QTest::newRow("md") << u"a.md"_s << true;
        QTest::newRow("markdown") << u"a.markdown"_s << true;
        QTest::newRow("uppercase") << u"A.MD"_s << true;
        QTest::newRow("in a folder") << u"notes/a.md"_s << true;
        QTest::newRow("txt") << u"a.txt"_s << false;
        QTest::newRow("fountain") << u"a.fountain"_s << false;
        QTest::newRow("md inside the name") << u"a.md.txt"_s << false;
        QTest::newRow("no extension") << u"md"_s << false;
    }

    void isMarkdown()
    {
        QFETCH(QString, path);
        QFETCH(bool, expected);

        QCOMPARE(Fernanda::FileTypes::isMarkdown(Coco::Path(path)), expected);
    }

    void isFountain_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("expected");

        QTest::newRow("fountain") << u"a.fountain"_s << true;
        QTest::newRow("uppercase") << u"A.FOUNTAIN"_s << true;
        QTest::newRow("in a folder") << u"scripts/a.fountain"_s << true;
        QTest::newRow("md") << u"a.md"_s << false;
        QTest::newRow("txt") << u"a.txt"_s << false;
        QTest::newRow("fountain inside the name")
            << u"a.fountain.txt"_s << false;
        QTest::newRow("no extension") << u"fountain"_s << false;
    }

    void isFountain()
    {
        QFETCH(QString, path);
        QFETCH(bool, expected);

        QCOMPARE(Fernanda::FileTypes::isFountain(Coco::Path(path)), expected);
    }

    void convertedName_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("expected");

        QTest::newRow("txt") << u"notes/a.txt"_s << u"a.md"_s;
        QTest::newRow("uppercase txt") << u"A.TXT"_s << u"A.md"_s;
        QTest::newRow("md") << u"a.md"_s << u"a.txt"_s;
        QTest::newRow("markdown") << u"a.markdown"_s << u"a.txt"_s;
        QTest::newRow("dots in the name") << u"v1.2.txt"_s << u"v1.2.md"_s;
        QTest::newRow("fountain") << u"a.fountain"_s << QString{};
        QTest::newRow("pdf") << u"a.pdf"_s << QString{};
        QTest::newRow("no extension") << u"txt"_s << QString{};
    }

    void convertedName()
    {
        QFETCH(QString, path);
        QFETCH(QString, expected);

        QCOMPARE(
            Fernanda::FileTypes::convertedName(Coco::Path(path)),
            expected);
    }

    void typesListsEachTypeOnceInTableOrder()
    {
        QCOMPARE(
            Fernanda::FileTypes::types(),
            (QList<Type>{ Type::Text, Type::Pdf, Type::Image }));
    }

    void patternsOf()
    {
        QCOMPARE(
            Fernanda::FileTypes::patternsOf(Type::Text),
            (QStringList{ u"*.txt"_s,
                          u"*.md"_s,
                          u"*.markdown"_s,
                          u"*.fountain"_s }));
        QCOMPARE(
            Fernanda::FileTypes::patternsOf(Type::Pdf),
            QStringList{ u"*.pdf"_s });
        QVERIFY(Fernanda::FileTypes::patternsOf(Type::Unsupported).isEmpty());
    }

    // Every pattern names its own type, so a file dialog's filter and typeOf
    // agree on what each file is
    void everyPatternIsItsOwnType()
    {
        for (auto type : Fernanda::FileTypes::types()) {
            for (const auto& pattern : Fernanda::FileTypes::patternsOf(type)) {
                auto name = u"a"_s + pattern.mid(1);
                QCOMPARE(Fernanda::FileTypes::typeOf(Coco::Path(name)), type);
            }
        }
    }

    void isHiddenName_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("expected");

        QTest::newRow("vault folder") << u".fernanda"_s << true;
        QTest::newRow("git folder") << u".git"_s << true;
        QTest::newRow("dotfile") << u".gitignore"_s << true;
        QTest::newRow("file") << u"a.txt"_s << false;
        QTest::newRow("folder") << u"Drafts"_s << false;
        QTest::newRow("period inside") << u"v1.0"_s << false;
        QTest::newRow("empty") << u""_s << false;
    }

    void isHiddenName()
    {
        QFETCH(QString, name);
        QFETCH(bool, expected);

        QCOMPARE(Fernanda::FileTypes::isHiddenName(name), expected);
    }
};

QTEST_GUILESS_MAIN(FileTypesTest)

#include "FileTypesTest.moc"
