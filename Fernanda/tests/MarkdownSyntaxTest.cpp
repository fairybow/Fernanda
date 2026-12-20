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

#include <algorithm>

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>

#include "views/text/MarkdownSyntax.h"

using namespace Qt::StringLiterals;
using Fernanda::MarkdownSyntax::Fence;
using Fernanda::MarkdownSyntax::Kind;
using Fernanda::MarkdownSyntax::Line;
using Fernanda::MarkdownSyntax::Span;

namespace MarkdownSyntax = Fernanda::MarkdownSyntax;

// Which stretches of a line of Markdown are which part of its syntax
// (views/text/MarkdownSyntax.h).
//
// A line's spans are written as "Kind text", ordered by where they start and
// then by kind, so a case reads as the line does.
//
// Qt Test runs every private slot as a test. A slot named <test>_data fills a
// table, and <test> then runs once per row, reported under the row's name
class MarkdownSyntaxTest : public QObject
{
    Q_OBJECT

private:
    static constexpr Fence BACKTICKS_3_{ u'`', 3 };

    [[nodiscard]] static QString nameOf_(Kind kind)
    {
        switch (kind) {
        case Kind::Marker:
            return u"Marker"_s;
        case Kind::ListMarker:
            return u"ListMarker"_s;
        case Kind::TaskBox:
            return u"TaskBox"_s;
        case Kind::Heading:
            return u"Heading"_s;
        case Kind::Quote:
            return u"Quote"_s;
        case Kind::Emphasis:
            return u"Emphasis"_s;
        case Kind::Strong:
            return u"Strong"_s;
        case Kind::Strikethrough:
            return u"Strikethrough"_s;
        case Kind::Highlight:
            return u"Highlight"_s;
        case Kind::Code:
            return u"Code"_s;
        case Kind::LinkMarker:
            return u"LinkMarker"_s;
        case Kind::LinkText:
            return u"LinkText"_s;
        case Kind::LinkUrl:
            return u"LinkUrl"_s;
        case Kind::Url:
            return u"Url"_s;
        }

        return {};
    }

    // A line's spans as "Kind text", in reading order
    [[nodiscard]] static QStringList
    describe_(const QString& text, const Line& line)
    {
        auto spans = line.spans;

        std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) {
            if (a.start != b.start) {
                return a.start < b.start;
            }

            return a.kind < b.kind;
        });

        QStringList described{};

        for (const auto& span : spans) {
            described << nameOf_(span.kind) + u" "_s +
                             text.mid(span.start, span.length);
        }

        return described;
    }

    static void addRow_(
        const char* name,
        const QString& text,
        const QStringList& expected,
        int headingLevel)
    {
        QTest::newRow(name) << text << expected << headingLevel;
    }

    static void addColumns_()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QStringList>("expected");
        QTest::addColumn<int>("headingLevel");
    }

private slots:
    void inlineSyntax_data()
    {
        addColumns_();

        addRow_("plain text", u"plain text"_s, {}, 0);
        addRow_("empty", u""_s, {}, 0);

        addRow_(
            "star emphasis",
            u"an *em* word"_s,
            { u"Marker *"_s, u"Emphasis em"_s, u"Marker *"_s },
            0);

        addRow_(
            "underscore emphasis",
            u"_em_"_s,
            { u"Marker _"_s, u"Emphasis em"_s, u"Marker _"_s },
            0);

        addRow_(
            "strong",
            u"**strong**"_s,
            { u"Marker **"_s, u"Strong strong"_s, u"Marker **"_s },
            0);

        addRow_(
            "underscore strong",
            u"__strong__"_s,
            { u"Marker __"_s, u"Strong strong"_s, u"Marker __"_s },
            0);

        addRow_(
            "strong emphasis",
            u"***both***"_s,
            { u"Marker *"_s,
              u"Marker **"_s,
              u"Emphasis **both**"_s,
              u"Strong both"_s,
              u"Marker **"_s,
              u"Marker *"_s },
            0);

        addRow_(
            "emphasis inside strong",
            u"**a *b* c**"_s,
            { u"Marker **"_s,
              u"Strong a *b* c"_s,
              u"Marker *"_s,
              u"Emphasis b"_s,
              u"Marker *"_s,
              u"Marker **"_s },
            0);

        addRow_(
            "one mark left over",
            u"**a*"_s,
            { u"Marker *"_s, u"Emphasis a"_s, u"Marker *"_s },
            0);

        addRow_("stars between spaces", u"a * b * c"_s, {}, 0);
        addRow_("unclosed", u"*unclosed"_s, {}, 0);
        addRow_("closer after a space", u"*a *"_s, {}, 0);
        addRow_("underscores inside a word", u"snake_case_name"_s, {}, 0);
        addRow_("underscore opening inside a word", u"snake_case_ x"_s, {}, 0);

        addRow_(
            "stars inside a word",
            u"un*frigging*believable"_s,
            { u"Marker *"_s, u"Emphasis frigging"_s, u"Marker *"_s },
            0);

        addRow_(
            "emphasis ending at punctuation",
            u"*so*."_s,
            { u"Marker *"_s, u"Emphasis so"_s, u"Marker *"_s },
            0);

        addRow_(
            "code",
            u"a `code` span"_s,
            { u"Marker `"_s, u"Code `code`"_s, u"Marker `"_s },
            0);

        addRow_(
            "code holding a backtick",
            u"``a`b``"_s,
            { u"Marker ``"_s, u"Code ``a`b``"_s, u"Marker ``"_s },
            0);

        addRow_(
            "no emphasis in code",
            u"`*not em*`"_s,
            { u"Marker `"_s, u"Code `*not em*`"_s, u"Marker `"_s },
            0);

        addRow_("unclosed backtick", u"a `b"_s, {}, 0);

        addRow_(
            "escaped stars",
            u"\\*not em\\*"_s,
            { u"Marker \\"_s, u"Marker \\"_s },
            0);

        addRow_("a backslash before a letter is text", u"C:\\temp"_s, {}, 0);

        addRow_(
            "strikethrough",
            u"~~gone~~"_s,
            { u"Marker ~~"_s, u"Strikethrough gone"_s, u"Marker ~~"_s },
            0);

        addRow_("one tilde", u"~not~"_s, {}, 0);
        addRow_("three tildes", u"a ~~~not~~~ b"_s, {}, 0);

        addRow_(
            "highlight",
            u"==marked=="_s,
            { u"Marker =="_s, u"Highlight marked"_s, u"Marker =="_s },
            0);

        addRow_("equals between spaces", u"a == b == c"_s, {}, 0);

        addRow_(
            "link",
            u"[text](https://a.b)"_s,
            { u"LinkMarker ["_s,
              u"LinkText text"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl https://a.b"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "image",
            u"![alt](p.png)"_s,
            { u"LinkMarker !["_s,
              u"LinkText alt"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl p.png"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "image in link text",
            u"[![alt](src)](href)"_s,
            { u"LinkMarker ["_s,
              u"LinkMarker !["_s,
              u"LinkText ![alt](src)"_s,
              u"LinkText alt"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl src"_s,
              u"LinkMarker )"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl href"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "parentheses in a destination",
            u"[w](a_(b))"_s,
            { u"LinkMarker ["_s,
              u"LinkText w"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl a_(b)"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "emphasis in link text",
            u"[*em* link](u)"_s,
            { u"LinkMarker ["_s,
              u"Marker *"_s,
              u"LinkText *em* link"_s,
              u"Emphasis em"_s,
              u"Marker *"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl u"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "emphasis around a link",
            u"*a [b](c_d_e) f*"_s,
            { u"Marker *"_s,
              u"Emphasis a [b](c_d_e) f"_s,
              u"LinkMarker ["_s,
              u"LinkText b"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl c_d_e"_s,
              u"LinkMarker )"_s,
              u"Marker *"_s },
            0);

        addRow_(
            "no emphasis across a link's frame",
            u"*a [b* c](d)"_s,
            { u"LinkMarker ["_s,
              u"LinkText b* c"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl d"_s,
              u"LinkMarker )"_s },
            0);

        addRow_("brackets alone", u"[not a link]"_s, {}, 0);
        addRow_("brackets then text", u"[a] (b)"_s, {}, 0);

        // A link can't hold a link: the innermost is the link, and the
        // brackets around it are text
        addRow_(
            "link in link text",
            u"[a [b](c) d](e)"_s,
            { u"LinkMarker ["_s,
              u"LinkText b"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl c"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "links nested three deep",
            u"[a [b [c](d)](e)](f)"_s,
            { u"LinkMarker ["_s,
              u"LinkText c"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl d"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "an unclosed bracket before a link",
            u"[a [b c](d)"_s,
            { u"LinkMarker ["_s,
              u"LinkText b c"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl d"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "brackets in link text",
            u"[a [b] c](d)"_s,
            { u"LinkMarker ["_s,
              u"LinkText a [b] c"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl d"_s,
              u"LinkMarker )"_s },
            0);

        // An image can hold a link in its text, and is still an image
        addRow_(
            "link in image text",
            u"![a [b](c)](d)"_s,
            { u"LinkMarker !["_s,
              u"LinkText a [b](c)"_s,
              u"LinkMarker ["_s,
              u"LinkText b"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl c"_s,
              u"LinkMarker )"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl d"_s,
              u"LinkMarker )"_s },
            0);

        addRow_(
            "angle-bracket link",
            u"see <https://x.y/a_b_c>"_s,
            { u"LinkMarker <"_s,
              u"Url https://x.y/a_b_c"_s,
              u"LinkMarker >"_s },
            0);

        addRow_("angle brackets in text", u"a < b > c"_s, {}, 0);

        addRow_(
            "bare address",
            u"see https://a.b/c_d_e."_s,
            { u"Url https://a.b/c_d_e"_s },
            0);

        addRow_(
            "bare www address",
            u"go www.x.org, now"_s,
            { u"Url www.x.org"_s },
            0);

        addRow_(
            "bare address in parentheses",
            u"(see https://x.y/a)"_s,
            { u"Url https://x.y/a"_s },
            0);

        addRow_(
            "bare address with its own parentheses",
            u"https://w.org/A_(b)"_s,
            { u"Url https://w.org/A_(b)"_s },
            0);

        addRow_(
            "bare address in emphasis",
            u"*https://x.y*"_s,
            { u"Marker *"_s,
              u"Emphasis https://x.y"_s,
              u"Url https://x.y"_s,
              u"Marker *"_s },
            0);

        addRow_(
            "bare address as link text",
            u"[https://a.b](u)"_s,
            { u"LinkMarker ["_s,
              u"LinkText https://a.b"_s,
              u"LinkMarker ]("_s,
              u"LinkUrl u"_s,
              u"LinkMarker )"_s },
            0);

        addRow_("address inside a word", u"xhttps://a.b"_s, {}, 0);
        addRow_("prefixes alone", u"see www. and http://"_s, {}, 0);
    }

    void inlineSyntax()
    {
        QFETCH(QString, text);
        QFETCH(QStringList, expected);
        QFETCH(int, headingLevel);

        auto line = MarkdownSyntax::parseLine(text, Fence{});

        QCOMPARE(describe_(text, line), expected);
        QCOMPARE(line.headingLevel, headingLevel);
        QVERIFY(!line.fence.isOpen());
    }

    void blockSyntax_data()
    {
        addColumns_();

        addRow_(
            "heading",
            u"# Title"_s,
            { u"Marker #"_s, u"Heading # Title"_s },
            1);

        addRow_(
            "level six",
            u"###### Six"_s,
            { u"Marker ######"_s, u"Heading ###### Six"_s },
            6);

        addRow_("seven hashes", u"####### Seven"_s, {}, 0);
        addRow_("no space after the hashes", u"#hashtag"_s, {}, 0);

        addRow_(
            "hashes alone",
            u"##"_s,
            { u"Marker ##"_s, u"Heading ##"_s },
            2);

        addRow_(
            "closing hashes",
            u"### Title ###"_s,
            { u"Marker ###"_s, u"Heading ### Title ###"_s, u"Marker ###"_s },
            3);

        addRow_(
            "hashes ending a word",
            u"# C#"_s,
            { u"Marker #"_s, u"Heading # C#"_s },
            1);

        addRow_(
            "emphasis in a heading",
            u"## An *em* head"_s,
            { u"Marker ##"_s,
              u"Heading ## An *em* head"_s,
              u"Marker *"_s,
              u"Emphasis em"_s,
              u"Marker *"_s },
            2);

        addRow_(
            "three spaces in",
            u"   # Three"_s,
            { u"Marker #"_s, u"Heading # Three"_s },
            1);

        addRow_("four spaces in", u"    # Four"_s, {}, 0);

        addRow_(
            "quote",
            u"> quoted"_s,
            { u"Marker >"_s, u"Quote quoted"_s },
            0);

        addRow_(
            "nested quote",
            u"> > nested *em*"_s,
            { u"Marker >"_s,
              u"Marker >"_s,
              u"Quote nested *em*"_s,
              u"Marker *"_s,
              u"Emphasis em"_s,
              u"Marker *"_s },
            0);

        addRow_(
            "quoted heading",
            u"> # Head"_s,
            { u"Marker >"_s,
              u"Marker #"_s,
              u"Heading # Head"_s,
              u"Quote # Head"_s },
            1);

        addRow_(
            "indented text in a quote",
            u">     four"_s,
            { u"Marker >"_s, u"Quote     four"_s },
            0);

        addRow_("dash item", u"- item"_s, { u"ListMarker -"_s }, 0);
        addRow_("star item", u"* item"_s, { u"ListMarker *"_s }, 0);
        addRow_("plus item", u"+ item"_s, { u"ListMarker +"_s }, 0);
        addRow_("numbered item", u"1. item"_s, { u"ListMarker 1."_s }, 0);
        addRow_("parenthesis item", u"10) item"_s, { u"ListMarker 10)"_s }, 0);
        addRow_("dash in a sentence", u"-not an item"_s, {}, 0);
        addRow_("year and period", u"1984.Then"_s, {}, 0);

        addRow_(
            "item with emphasis",
            u"* an *em* item"_s,
            { u"ListMarker *"_s,
              u"Marker *"_s,
              u"Emphasis em"_s,
              u"Marker *"_s },
            0);

        addRow_(
            "open task",
            u"- [ ] task"_s,
            { u"ListMarker -"_s, u"TaskBox [ ]"_s },
            0);

        addRow_(
            "done task",
            u"- [x] done"_s,
            { u"ListMarker -"_s, u"TaskBox [x]"_s },
            0);

        // A nested item's marker follows its parent's indent, which a line
        // alone can't show, so any run of spaces and tabs is taken
        addRow_("item after a tab", u"\t* item"_s, { u"ListMarker *"_s }, 0);
        addRow_(
            "item after four spaces",
            u"    * item"_s,
            { u"ListMarker *"_s },
            0);
        addRow_(
            "item after two tabs",
            u"\t\t- item"_s,
            { u"ListMarker -"_s },
            0);
        addRow_(
            "nested task",
            u"\t- [ ] task"_s,
            { u"ListMarker -"_s, u"TaskBox [ ]"_s },
            0);
        addRow_(
            "quote after four spaces",
            u"    > quoted"_s,
            { u"Marker >"_s, u"Quote quoted"_s },
            0);
        addRow_(
            "item in a quote after four spaces",
            u">     - item"_s,
            { u"Marker >"_s, u"Quote     - item"_s, u"ListMarker -"_s },
            0);
        addRow_(
            "heading in a nested item",
            u"\t- # Head"_s,
            { u"ListMarker -"_s, u"Marker #"_s, u"Heading # Head"_s },
            1);
        addRow_("heading after a tab", u"\t# Tab"_s, {}, 0);
        addRow_("rule after four spaces", u"    ***"_s, {}, 0);

        addRow_("star rule", u"***"_s, { u"Marker ***"_s }, 0);
        addRow_("spaced dash rule", u"- - -"_s, { u"Marker - - -"_s }, 0);
        addRow_("underscore rule", u"___"_s, { u"Marker ___"_s }, 0);
        addRow_("two dashes", u"--"_s, {}, 0);
    }

    void blockSyntax()
    {
        QFETCH(QString, text);
        QFETCH(QStringList, expected);
        QFETCH(int, headingLevel);

        auto line = MarkdownSyntax::parseLine(text, Fence{});

        QCOMPARE(describe_(text, line), expected);
        QCOMPARE(line.headingLevel, headingLevel);
    }

    void backticksOpenAFence()
    {
        auto line = MarkdownSyntax::parseLine(u"```cpp"_s, Fence{});

        QCOMPARE(
            describe_(u"```cpp"_s, line),
            (QStringList{ u"Marker ```cpp"_s, u"Code ```cpp"_s }));
        QCOMPARE(line.fence, BACKTICKS_3_);
    }

    void tildesOpenAFence()
    {
        auto line = MarkdownSyntax::parseLine(u"  ~~~~"_s, Fence{});
        QCOMPARE(line.fence, (Fence{ u'~', 4 }));
    }

    void aBacktickInTheInfoStringOpensNoFence()
    {
        auto line = MarkdownSyntax::parseLine(u"``` a ` b"_s, Fence{});

        QVERIFY(!line.fence.isOpen());
        QVERIFY(line.spans.isEmpty());
    }

    void twoBackticksOpenNoFence()
    {
        auto line = MarkdownSyntax::parseLine(u"``"_s, Fence{});
        QVERIFY(!line.fence.isOpen());
    }

    void fourSpacesInOpensNoFence()
    {
        auto line = MarkdownSyntax::parseLine(u"    ```"_s, Fence{});
        QVERIFY(!line.fence.isOpen());
    }

    void aLineInAFenceIsCode()
    {
        auto text = u"# not *a* heading"_s;
        auto line = MarkdownSyntax::parseLine(text, BACKTICKS_3_);

        QCOMPARE(describe_(text, line), QStringList{ u"Code "_s + text });
        QCOMPARE(line.headingLevel, 0);
        QCOMPARE(line.fence, BACKTICKS_3_);
    }

    // Each of a fenced block's lines is part of it, its fences and its empty
    // lines too, and no line outside it is
    void aFencedBlocksLinesAreACodeBlock()
    {
        QVERIFY(MarkdownSyntax::parseLine(u"```"_s, Fence{}).codeBlock);
        QVERIFY(MarkdownSyntax::parseLine(u"int"_s, BACKTICKS_3_).codeBlock);
        QVERIFY(MarkdownSyntax::parseLine(u""_s, BACKTICKS_3_).codeBlock);
        QVERIFY(MarkdownSyntax::parseLine(u"```"_s, BACKTICKS_3_).codeBlock);
        QVERIFY(!MarkdownSyntax::parseLine(u"int"_s, Fence{}).codeBlock);
        QVERIFY(!MarkdownSyntax::parseLine(u"a `b` c"_s, Fence{}).codeBlock);
    }

    // A quote marker alone makes a quoted line, indented by any spaces or
    // tabs, and one after text or in a fence doesn't
    void aQuotedLineIsAQuote()
    {
        QVERIFY(MarkdownSyntax::parseLine(u"> a"_s, Fence{}).quote);
        QVERIFY(MarkdownSyntax::parseLine(u">"_s, Fence{}).quote);
        QVERIFY(MarkdownSyntax::parseLine(u"   > a"_s, Fence{}).quote);
        QVERIFY(MarkdownSyntax::parseLine(u"    > a"_s, Fence{}).quote);
        QVERIFY(MarkdownSyntax::parseLine(u"\t> a"_s, Fence{}).quote);
        QVERIFY(!MarkdownSyntax::parseLine(u"a > b"_s, Fence{}).quote);
        QVERIFY(!MarkdownSyntax::parseLine(u"> a"_s, BACKTICKS_3_).quote);
    }

    // Each followable link, with its whole stretch and its destination as
    // written. Angle-bracket links are found first, then inline links and
    // images, then bare addresses
    void linksAreListedWithTheirDestinations()
    {
        auto text = u"[a](u \"t\") <https://x.y> www.z.org ![i](p.png)"_s;
        auto line = MarkdownSyntax::parseLine(text, Fence{});

        QStringList described{};

        for (const auto& link : line.links) {
            described << text.mid(link.start, link.length) + u" -> "_s +
                             text.mid(
                                 link.destinationStart,
                                 link.destinationLength);
        }

        QCOMPARE(
            described,
            QStringList(
                { u"<https://x.y> -> https://x.y"_s,
                  u"[a](u \"t\") -> u \"t\""_s,
                  u"![i](p.png) -> p.png"_s,
                  u"www.z.org -> www.z.org"_s }));
    }

    // A link comes before an image in its text
    void aLinkedImageFollowsItsLink()
    {
        auto line = MarkdownSyntax::parseLine(u"[![a](p.png)](u)"_s, Fence{});

        QCOMPARE(line.links.size(), 2);
        QCOMPARE(line.links.at(0).start, 0);
        QCOMPARE(line.links.at(1).start, 1);
    }

    // Of a link written in another link's text, only the inner one is followed
    void aLinkInALinksTextIsTheOneFollowed()
    {
        auto text = u"[a [b](c) d](e)"_s;
        auto line = MarkdownSyntax::parseLine(text, Fence{});

        QCOMPARE(line.links.size(), 1);
        QCOMPARE(
            text.mid(
                line.links.at(0).destinationStart,
                line.links.at(0).destinationLength),
            u"c"_s);
    }

    void aMatchingFenceCloses()
    {
        auto line = MarkdownSyntax::parseLine(u"```  "_s, BACKTICKS_3_);

        QCOMPARE(
            describe_(u"```  "_s, line),
            (QStringList{ u"Marker ```  "_s, u"Code ```  "_s }));
        QVERIFY(!line.fence.isOpen());
    }

    void aLongerFenceCloses()
    {
        auto line = MarkdownSyntax::parseLine(u"`````"_s, BACKTICKS_3_);
        QVERIFY(!line.fence.isOpen());
    }

    void aShorterFenceDoesNotClose()
    {
        auto line = MarkdownSyntax::parseLine(u"``"_s, BACKTICKS_3_);
        QCOMPARE(line.fence, BACKTICKS_3_);
    }

    void theOtherMarkDoesNotClose()
    {
        auto line = MarkdownSyntax::parseLine(u"~~~"_s, BACKTICKS_3_);
        QCOMPARE(line.fence, BACKTICKS_3_);
    }

    void aFenceWithTextAfterDoesNotClose()
    {
        auto line = MarkdownSyntax::parseLine(u"``` x"_s, BACKTICKS_3_);
        QCOMPARE(line.fence, BACKTICKS_3_);
    }

    void isSpellChecked_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("word");
        QTest::addColumn<bool>("expected");

        QTest::newRow("prose") << u"a wrod here"_s << u"wrod"_s << true;
        QTest::newRow("emphasis") << u"an *wrod* here"_s << u"wrod"_s << true;
        QTest::newRow("heading") << u"# Wrod"_s << u"Wrod"_s << true;
        QTest::newRow("quote") << u"> a wrod"_s << u"wrod"_s << true;
        QTest::newRow("code") << u"a `wrod` here"_s << u"wrod"_s << false;
        QTest::newRow("link text") << u"[wrod](u)"_s << u"wrod"_s << true;
        QTest::newRow("link destination")
            << u"[text](http://wrod.com)"_s << u"wrod"_s << false;
        QTest::newRow("angle-bracket link")
            << u"<https://wrod.com>"_s << u"wrod"_s << false;
        QTest::newRow("image destination in link text")
            << u"[![alt](wrod.png)](u)"_s << u"wrod"_s << false;
        QTest::newRow("bare address")
            << u"see https://wrod.com"_s << u"wrod"_s << false;
        QTest::newRow("fence info string") << u"```cpp"_s << u"cpp"_s << false;
    }

    void isSpellChecked()
    {
        QFETCH(QString, text);
        QFETCH(QString, word);
        QFETCH(bool, expected);

        auto line = MarkdownSyntax::parseLine(text, Fence{});
        auto start = text.indexOf(word);

        QCOMPARE(
            MarkdownSyntax::isSpellChecked(line, start, word.size()),
            expected);
    }

    void aLineInAFenceIsNotSpellChecked()
    {
        auto line = MarkdownSyntax::parseLine(u"int mian"_s, BACKTICKS_3_);
        QVERIFY(!MarkdownSyntax::isSpellChecked(line, 4, 4));
    }

    void blockStateRoundTrips()
    {
        QCOMPARE(MarkdownSyntax::toBlockState(Fence{}), 0);
        QVERIFY(!MarkdownSyntax::fromBlockState(0).isOpen());

        for (const auto& fence : {
                 BACKTICKS_3_,
                 Fence{ u'~', 3  },
                 Fence{ u'`', 12 }
        }) {
            auto state = MarkdownSyntax::toBlockState(fence);

            QVERIFY(state > 0);
            QCOMPARE(MarkdownSyntax::fromBlockState(state), fence);
        }
    }

    // A block not yet highlighted has state -1
    void anUnsetBlockStateIsNoFence()
    {
        QVERIFY(!MarkdownSyntax::fromBlockState(-1).isOpen());
    }

    void schemeLength_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<qsizetype>("length");

        QTest::newRow("https") << u"https://example.com"_s << qsizetype(5);
        QTest::newRow("mailto") << u"mailto:a@b.c"_s << qsizetype(6);
        QTest::newRow("plus, dot, and hyphen")
            << u"a+b.c-d:x"_s << qsizetype(7);
        QTest::newRow("thirty-two characters")
            << QString(32, u'a') + u":x"_s << qsizetype(32);
        QTest::newRow("thirty-three characters")
            << QString(33, u'a') + u":x"_s << qsizetype(0);
        QTest::newRow("a drive letter") << u"C:/notes.md"_s << qsizetype(0);
        QTest::newRow("starts with a digit") << u"1ab:x"_s << qsizetype(0);
        QTest::newRow("a space before the colon") << u"a b:x"_s << qsizetype(0);
        QTest::newRow("no colon") << u"notes.md"_s << qsizetype(0);
        QTest::newRow("a heading") << u"#a:b"_s << qsizetype(0);
        QTest::newRow("empty") << QString{} << qsizetype(0);
    }

    void schemeLength()
    {
        QFETCH(QString, text);
        QFETCH(qsizetype, length);

        QCOMPARE(MarkdownSyntax::schemeLength(text), length);
    }

    // Every ASCII punctuation character, and nothing else
    void isEscapableTakesAsciiPunctuationOnly()
    {
        const QString punctuation = u"!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~"_s;

        for (char16_t c = 0; c < 128; ++c) {
            QCOMPARE(
                MarkdownSyntax::isEscapable(QChar(c)),
                punctuation.contains(QChar(c)));
        }

        QVERIFY(!MarkdownSyntax::isEscapable(QChar(u'\u00A7')));
        QVERIFY(!MarkdownSyntax::isEscapable(QChar(u'\u2014')));
    }
};

QTEST_GUILESS_MAIN(MarkdownSyntaxTest)
#include "MarkdownSyntaxTest.moc"
