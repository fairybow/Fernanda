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

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QtTypes>

#include "views/text/WebAddress.h"

using namespace Qt::StringLiterals;
namespace WebAddress = Fernanda::WebAddress;

// Which stretches of text are web addresses (views/text/WebAddress.h), and
// which words are in one.
//
// Qt Test runs every private slot as a test
class WebAddressTest : public QObject
{
    Q_OBJECT

private slots:
    void lengthAt_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<qsizetype>("at");
        QTest::addColumn<QString>("address");

        auto row = [](const char* name,
                      const QString& text,
                      qsizetype at,
                      const QString& address) {
            QTest::newRow(name) << text << at << address;
        };

        row("https", u"https://a.b"_s, 0, u"https://a.b"_s);
        row("http", u"see http://a.b now"_s, 4, u"http://a.b"_s);
        row("www", u"www.a.b"_s, 0, u"www.a.b"_s);
        row("any case", u"HTTPS://A.B"_s, 0, u"HTTPS://A.B"_s);
        row("trailing punctuation", u"www.a.b?!.,:'"_s, 0, u"www.a.b"_s);
        row("in parentheses", u"(www.a.b)"_s, 1, u"www.a.b"_s);
        row("own parentheses", u"www.a.b/C_(d)"_s, 0, u"www.a.b/C_(d)"_s);
        row("to a <", u"www.a.b<br>"_s, 0, u"www.a.b"_s);
        row("a prefix alone", u"http://"_s, 0, {});
        row("a prefix and punctuation", u"www..."_s, 0, {});
        row("inside a word", u"xwww.a.b"_s, 1, {});
        row("no prefix", u"github.com"_s, 0, {});
        row("another scheme", u"ftp://a.b"_s, 0, {});
        row("in quotation marks", u"\"www.a.b\""_s, 1, {});
        row("in square brackets", u"[www.a.b]"_s, 1, {});
    }

    void lengthAt()
    {
        QFETCH(QString, text);
        QFETCH(qsizetype, at);
        QFETCH(QString, address);

        auto length = WebAddress::lengthAt(text, at);
        QCOMPARE(text.sliced(at, length), address);
    }

    void findGivesEveryAddressInOrder()
    {
        auto text = u"(www.a.b), http://c.d and https://e.f."_s;
        QStringList found{};

        for (const auto& address : WebAddress::find(text)) {
            found << text.sliced(address.start, address.length);
        }

        QCOMPARE(
            found,
            (QStringList{ u"www.a.b"_s, u"http://c.d"_s, u"https://e.f"_s }));
    }

    void overlaps_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("word");
        QTest::addColumn<bool>("expected");

        QTest::newRow("the prefix") << u"a www.b.c"_s << u"www"_s << true;
        QTest::newRow("the middle") << u"a http://b.c/d"_s << u"b"_s << true;
        QTest::newRow("the end") << u"http://b.c/end"_s << u"end"_s << true;
        QTest::newRow("before one") << u"see www.b.c"_s << u"see"_s << false;
        QTest::newRow("after one") << u"www.b.c then"_s << u"then"_s << false;
        QTest::newRow("no address") << u"b.c is it"_s << u"c"_s << false;
        QTest::newRow("a path") << u"/home/wrod"_s << u"wrod"_s << false;

        QTest::newRow("in angle brackets")
            << u"<https://b.c>"_s << u"b"_s << true;
        QTest::newRow("a link's destination")
            << u"[wrod](https://b.c)"_s << u"b"_s << true;
        QTest::newRow("a link's text")
            << u"[wrod](https://b.c)"_s << u"wrod"_s << false;

        QTest::newRow("in straight quotes")
            << u"\"https://b.c\""_s << u"b"_s << true;
        QTest::newRow("in curly quotes")
            << u"\u201Cwww.b.c\u201D"_s << u"b"_s << true;
        QTest::newRow("in single curly quotes")
            << u"\u2018www.b.c\u2019"_s << u"b"_s << true;
        QTest::newRow("in guillemets")
            << u"\u00ABwww.b.c\u00BB"_s << u"b"_s << true;
        QTest::newRow("past a closing quote")
            << u"\"www.b.c\"\u2014wrod"_s << u"wrod"_s << false;
        QTest::newRow("past a closing curly quote")
            << u"\u201Cwww.b.c\u201D\u2014wrod"_s << u"wrod"_s << false;
        QTest::newRow("after a dash")
            << u"wrod\u2014www.b.c"_s << u"b"_s << true;
        QTest::newRow("before a dash and one")
            << u"wrod\u2014www.b.c"_s << u"wrod"_s << false;
        QTest::newRow("in square brackets") << u"[www.b.c]"_s << u"b"_s << true;
        QTest::newRow("after a letter") << u"wrodwww.b.c"_s << u"b"_s << false;
        QTest::newRow("a prefix alone in quotes")
            << u"\"www.\" wrod"_s << u"wrod"_s << false;
    }

    void overlaps()
    {
        QFETCH(QString, text);
        QFETCH(QString, word);
        QFETCH(bool, expected);

        QCOMPARE(
            WebAddress::overlaps(
                WebAddress::find(text),
                text.indexOf(word),
                word.size()),
            expected);
    }
};

QTEST_MAIN(WebAddressTest)

#include "WebAddressTest.moc"
