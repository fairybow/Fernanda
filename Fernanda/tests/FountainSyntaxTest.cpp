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

#include "views/text/FountainSyntax.h"

using namespace Qt::StringLiterals;
using Fernanda::FountainSyntax::Element;
using Fernanda::FountainSyntax::Kind;
using Fernanda::FountainSyntax::Line;
using Fernanda::FountainSyntax::Part;
using Fernanda::FountainSyntax::Span;
using Fernanda::FountainSyntax::State;

namespace FountainSyntax = Fernanda::FountainSyntax;

// Which element of a Fountain screenplay a line is, and which stretches of it
// are which part of its syntax (views/text/FountainSyntax.h).
//
// Single lines are parsed with what comes before and after them given (lines);
// whole scripts are parsed line by line, as a highlighter does, each line
// taking what the one before it left and whether the one after it is blank.
// A line's spans are written as "Kind text", ordered by where they start and
// then by kind, so a case reads as the line does.
//
// Qt Test runs every private slot as a test. A slot named <test>_data fills a
// table, and <test> then runs once per row, reported under the row's name
class FountainSyntaxTest : public QObject
{
    Q_OBJECT

private:
    [[nodiscard]] static QString nameOf_(Kind kind)
    {
        switch (kind) {
        case Kind::Marker:
            return u"Marker"_s;
        case Kind::SceneHeading:
            return u"SceneHeading"_s;
        case Kind::ScenePrefix:
            return u"ScenePrefix"_s;
        case Kind::SceneNumber:
            return u"SceneNumber"_s;
        case Kind::Character:
            return u"Character"_s;
        case Kind::Extension:
            return u"Extension"_s;
        case Kind::Parenthetical:
            return u"Parenthetical"_s;
        case Kind::Transition:
            return u"Transition"_s;
        case Kind::Lyrics:
            return u"Lyrics"_s;
        case Kind::Section:
            return u"Section"_s;
        case Kind::Synopsis:
            return u"Synopsis"_s;
        case Kind::TitleKey:
            return u"TitleKey"_s;
        case Kind::Emphasis:
            return u"Emphasis"_s;
        case Kind::Strong:
            return u"Strong"_s;
        case Kind::Underline:
            return u"Underline"_s;
        case Kind::Note:
            return u"Note"_s;
        case Kind::Boneyard:
            return u"Boneyard"_s;
        }

        return {};
    }

    [[nodiscard]] static QString nameOf_(Element element)
    {
        switch (element) {
        case Element::Blank:
            return u"Blank"_s;
        case Element::Action:
            return u"Action"_s;
        case Element::SceneHeading:
            return u"SceneHeading"_s;
        case Element::Character:
            return u"Character"_s;
        case Element::Dialogue:
            return u"Dialogue"_s;
        case Element::Parenthetical:
            return u"Parenthetical"_s;
        case Element::Transition:
            return u"Transition"_s;
        case Element::Centered:
            return u"Centered"_s;
        case Element::Lyrics:
            return u"Lyrics"_s;
        case Element::PageBreak:
            return u"PageBreak"_s;
        case Element::Section:
            return u"Section"_s;
        case Element::Synopsis:
            return u"Synopsis"_s;
        case Element::TitlePage:
            return u"TitlePage"_s;
        case Element::Boneyard:
            return u"Boneyard"_s;
        case Element::Note:
            return u"Note"_s;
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

    // A line in the script's body, after a blank line or not, in dialogue or
    // not, before a blank line or not
    [[nodiscard]] static Line parseBodyLine_(
        const QString& text,
        bool blankBefore,
        bool inDialogue,
        bool blankAfter)
    {
        State before{};
        before.part = Part::Body;
        before.blank = blankBefore;
        before.dialogue = inDialogue;
        return FountainSyntax::parseLine(text, before, blankAfter);
    }

    // A script, line by line, as a highlighter parses it: from the default
    // state, each line given what the one before left and whether the one
    // after is blank. The last line has none after it
    [[nodiscard]] static QList<Line> parseScript_(const QStringList& lines)
    {
        QList<Line> parsed{};
        State state{};

        for (qsizetype i = 0; i < lines.size(); ++i) {
            auto blank_after =
                i + 1 == lines.size() || FountainSyntax::isBlank(lines[i + 1]);
            auto line = FountainSyntax::parseLine(lines[i], state, blank_after);
            state = line.after;
            parsed << line;
        }

        return parsed;
    }

    [[nodiscard]] static QStringList elementsOf_(const QList<Line>& lines)
    {
        QStringList names{};

        for (const auto& line : lines) {
            names << nameOf_(line.element);
        }

        return names;
    }

    static void addRow_(
        const char* name,
        const QString& text,
        bool blankBefore,
        bool inDialogue,
        bool blankAfter,
        const QString& element,
        const QStringList& spans)
    {
        QTest::newRow(name) << text << blankBefore << inDialogue << blankAfter
                            << element << spans;
    }

private slots:
    void lines_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("blankBefore");
        QTest::addColumn<bool>("inDialogue");
        QTest::addColumn<bool>("blankAfter");
        QTest::addColumn<QString>("element");
        QTest::addColumn<QStringList>("spans");

        // Scene headings
        addRow_(
            "scene heading",
            u"INT. HOUSE - DAY"_s,
            true,
            false,
            true,
            u"SceneHeading"_s,
            { u"SceneHeading INT. HOUSE - DAY"_s, u"ScenePrefix INT."_s });
        addRow_(
            "scene heading in lowercase",
            u"ext. park"_s,
            true,
            false,
            true,
            u"SceneHeading"_s,
            { u"SceneHeading ext. park"_s, u"ScenePrefix ext."_s });
        addRow_(
            "INT./EXT prefix",
            u"INT./EXT. CAR - NIGHT"_s,
            true,
            false,
            true,
            u"SceneHeading"_s,
            { u"SceneHeading INT./EXT. CAR - NIGHT"_s,
              u"ScenePrefix INT./EXT."_s });
        addRow_(
            "I/E prefix with a space",
            u"I/E HOUSE"_s,
            true,
            false,
            true,
            u"SceneHeading"_s,
            { u"SceneHeading I/E HOUSE"_s, u"ScenePrefix I/E"_s });
        addRow_(
            "scene number",
            u"INT. HOUSE - DAY #1A#"_s,
            true,
            false,
            true,
            u"SceneHeading"_s,
            { u"SceneHeading INT. HOUSE - DAY"_s,
              u"ScenePrefix INT."_s,
              u"Marker #"_s,
              u"SceneNumber #1A#"_s,
              u"Marker #"_s });
        addRow_(
            "forced scene heading",
            u".SNIPER SCOPE POV"_s,
            false,
            false,
            false,
            u"SceneHeading"_s,
            { u"Marker ."_s, u"SceneHeading .SNIPER SCOPE POV"_s });
        addRow_(
            "an ellipsis forces no heading",
            u"...and then"_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "a prefix with no blank line before",
            u"INT. HOUSE - DAY"_s,
            false,
            false,
            true,
            u"Action"_s,
            {});

        // With text after it, an uppercase line is a cue, whatever it says
        addRow_(
            "a prefix with text after",
            u"INT. HOUSE - DAY"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character INT. HOUSE - DAY"_s });
        addRow_(
            "a word starting with a prefix",
            u"INTERIOR DESIGN"_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "! stops a heading",
            u"!INT. HOUSE"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker !"_s });

        // Cues
        addRow_(
            "cue",
            u"BOB"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character BOB"_s });
        addRow_(
            "cue with an extension",
            u"BOB (V.O.)"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character BOB"_s, u"Extension (V.O.)"_s });
        addRow_(
            "cue with cont'd",
            u"BOB (cont'd)"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character BOB"_s, u"Extension (cont'd)"_s });
        addRow_(
            "cue with a lowercase extension",
            u"HANS (on the radio)"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character HANS"_s, u"Extension (on the radio)"_s });
        addRow_(
            "a name with a digit",
            u"R2D2"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character R2D2"_s });
        addRow_(
            "digits are no name",
            u"1984"_s,
            true,
            false,
            false,
            u"Action"_s,
            {});
        addRow_(
            "a mixed-case name",
            u"Bob"_s,
            true,
            false,
            false,
            u"Action"_s,
            {});
        addRow_(
            "an uppercase line with a blank after",
            u"THE END."_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "an uppercase line with no blank before",
            u"BOB"_s,
            false,
            false,
            false,
            u"Action"_s,
            {});
        addRow_(
            "forced cue",
            u"@McCLANE"_s,
            false,
            false,
            true,
            u"Character"_s,
            { u"Marker @"_s, u"Character McCLANE"_s });
        addRow_(
            "dual dialogue",
            u"STEEL ^"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Character STEEL"_s, u"Marker ^"_s });
        addRow_(
            "forced dual dialogue",
            u"@Hans ^"_s,
            true,
            false,
            false,
            u"Character"_s,
            { u"Marker @"_s, u"Character Hans"_s, u"Marker ^"_s });

        // Dialogue
        addRow_(
            "dialogue",
            u"Hello there."_s,
            false,
            true,
            false,
            u"Dialogue"_s,
            {});
        addRow_(
            "parenthetical",
            u"(beat)"_s,
            false,
            true,
            false,
            u"Parenthetical"_s,
            { u"Parenthetical (beat)"_s });
        addRow_(
            "lyrics in dialogue",
            u"~Willy Wonka!"_s,
            false,
            true,
            false,
            u"Lyrics"_s,
            { u"Marker ~"_s, u"Lyrics ~Willy Wonka!"_s });
        addRow_(
            "two spaces in dialogue",
            u"  "_s,
            false,
            true,
            false,
            u"Dialogue"_s,
            {});
        addRow_(
            "two spaces outside dialogue",
            u"  "_s,
            true,
            false,
            true,
            u"Action"_s,
            {});

        // Transitions and centered text
        addRow_(
            "transition",
            u"CUT TO:"_s,
            true,
            false,
            true,
            u"Transition"_s,
            { u"Transition CUT TO:"_s });
        addRow_(
            "a space after a transition's colon",
            u"CUT TO: "_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "forced transition",
            u"> Burn to White."_s,
            false,
            false,
            false,
            u"Transition"_s,
            { u"Marker >"_s, u"Transition > Burn to White."_s });
        addRow_(
            "centered",
            u">THE END<"_s,
            true,
            false,
            true,
            u"Centered"_s,
            { u"Marker >"_s, u"Marker <"_s });

        // Forced action, lyrics, sections, synopses, page breaks
        addRow_(
            "forced action",
            u"!SCANNING THE AISLES..."_s,
            true,
            false,
            false,
            u"Action"_s,
            { u"Marker !"_s });
        addRow_(
            "lyrics",
            u"~Willy Wonka! Willy Wonka!"_s,
            true,
            false,
            true,
            u"Lyrics"_s,
            { u"Marker ~"_s, u"Lyrics ~Willy Wonka! Willy Wonka!"_s });
        addRow_(
            "section",
            u"## Act Two"_s,
            true,
            false,
            true,
            u"Section"_s,
            { u"Marker ##"_s, u"Section ## Act Two"_s });
        addRow_(
            "synopsis",
            u"= Set up the characters"_s,
            true,
            false,
            true,
            u"Synopsis"_s,
            { u"Marker ="_s, u"Synopsis = Set up the characters"_s });
        addRow_(
            "page break",
            u"==="_s,
            true,
            false,
            true,
            u"PageBreak"_s,
            { u"Marker ==="_s });
        addRow_(
            "a longer page break",
            u"====="_s,
            true,
            false,
            true,
            u"PageBreak"_s,
            { u"Marker ====="_s });

        // Emphasis
        addRow_(
            "emphasis",
            u"a *b* c"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker *"_s, u"Emphasis b"_s, u"Marker *"_s });
        addRow_(
            "strong",
            u"**b**"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker **"_s, u"Strong b"_s, u"Marker **"_s });
        addRow_(
            "bold italics",
            u"***b***"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker *"_s,
              u"Marker **"_s,
              u"Emphasis **b**"_s,
              u"Strong b"_s,
              u"Marker **"_s,
              u"Marker *"_s });
        addRow_(
            "underline",
            u"_u_"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker _"_s, u"Underline u"_s, u"Marker _"_s });
        addRow_(
            "underline inside a word",
            u"snake_case_name"_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "underline can't open inside a word",
            u"a_b c_"_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "spaces after both asterisks",
            u"He dialed *69 and then *23"_s,
            true,
            false,
            true,
            u"Action"_s,
            {});
        addRow_(
            "the spec's accidental italics",
            u"He dialed *69 and then 23*, and"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker *"_s, u"Emphasis 69 and then 23"_s, u"Marker *"_s });
        addRow_(
            "escaped asterisks",
            u"\\*not italic\\*"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker \\"_s, u"Marker \\"_s });

        // Notes and boneyard on one line
        addRow_(
            "note",
            u"He waits. [[a note]] Then"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker [["_s, u"Note [[a note]]"_s, u"Marker ]]"_s });
        addRow_(
            "no emphasis in a note",
            u"[[*x*]]"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker [["_s, u"Note [[*x*]]"_s, u"Marker ]]"_s });
        addRow_(
            "boneyard",
            u"a /* cut */ b"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker /*"_s, u"Boneyard /* cut */"_s, u"Marker */"_s });
        addRow_(
            "emphasis around a note",
            u"*a [[n]] b*"_s,
            true,
            false,
            true,
            u"Action"_s,
            { u"Marker *"_s,
              u"Emphasis a [[n]] b"_s,
              u"Marker [["_s,
              u"Note [[n]]"_s,
              u"Marker ]]"_s,
              u"Marker *"_s });
    }

    void lines()
    {
        QFETCH(QString, text);
        QFETCH(bool, blankBefore);
        QFETCH(bool, inDialogue);
        QFETCH(bool, blankAfter);
        QFETCH(QString, element);
        QFETCH(QStringList, spans);

        auto line = parseBodyLine_(text, blankBefore, inDialogue, blankAfter);

        QCOMPARE(nameOf_(line.element), element);
        QCOMPARE(describe_(text, line), spans);
    }

    void aSectionsDepthIsItsCountOfHashes()
    {
        QCOMPARE(
            parseBodyLine_(u"### Scene"_s, true, false, true).sectionDepth,
            3);
        QCOMPARE(parseBodyLine_(u"# Act"_s, true, false, true).sectionDepth, 1);
    }

    void aScriptWithoutATitlePage()
    {
        auto lines = parseScript_(
            { u"INT. HOUSE - DAY"_s,
              u""_s,
              u"BOB"_s,
              u"Hi."_s,
              u"(beat)"_s,
              u"Bye."_s,
              u""_s,
              u"He leaves."_s });

        QCOMPARE(
            elementsOf_(lines),
            QStringList(
                { u"SceneHeading"_s,
                  u"Blank"_s,
                  u"Character"_s,
                  u"Dialogue"_s,
                  u"Parenthetical"_s,
                  u"Dialogue"_s,
                  u"Blank"_s,
                  u"Action"_s }));
    }

    // Keys and values to the first blank line, then the body
    void aTitlePageEndsAtTheFirstBlankLine()
    {
        QStringList text{ u"Title: Big Fish"_s,  u"Credit: written by"_s,
                          u"Authors:"_s,         u"    John August"_s,
                          u"\tDaniel Wallace"_s, u""_s,
                          u"INT. HOUSE - DAY"_s };
        auto lines = parseScript_(text);

        QCOMPARE(
            elementsOf_(lines),
            QStringList(
                { u"TitlePage"_s,
                  u"TitlePage"_s,
                  u"TitlePage"_s,
                  u"TitlePage"_s,
                  u"TitlePage"_s,
                  u"Blank"_s,
                  u"SceneHeading"_s }));
        QCOMPARE(
            describe_(text[0], lines[0]),
            QStringList{ u"TitleKey Title:"_s });
        QCOMPARE(describe_(text[3], lines[3]), QStringList{});
    }

    // Blank lines before the first key leave the title page possible
    void aTitlePageCanFollowBlankLines()
    {
        auto lines =
            parseScript_({ u""_s, u"Title: X"_s, u""_s, u"Action."_s });

        QCOMPARE(
            elementsOf_(lines),
            QStringList(
                { u"Blank"_s, u"TitlePage"_s, u"Blank"_s, u"Action"_s }));
    }

    // Only at the start: past it, a key is action
    void aKeyInTheBodyIsAction()
    {
        auto lines = parseScript_({ u"He looks up."_s, u""_s, u"Title: X"_s });

        QCOMPARE(lines.last().element, Element::Action);
    }

    // The last line has nothing after it, which counts as a blank line
    void theScriptsEndIsABlankLine()
    {
        auto lines = parseScript_({ u"He looks up."_s, u""_s, u"CUT TO:"_s });
        QCOMPARE(lines.last().element, Element::Transition);

        auto cue = parseScript_({ u"He looks up."_s, u""_s, u"BOB"_s });
        QCOMPARE(cue.last().element, Element::Action);
    }

    // Lines wholly in a boneyard are passed over, and what follows its close
    // on the same line is parsed
    void aBoneyardSpansLines()
    {
        QStringList text{
            u"He waits. /* cut"_s,   u"INT. GONE"_s, u""_s,
            u"still cut */ Kept."_s, u""_s,          u"INT. HOUSE - DAY"_s
        };
        auto lines = parseScript_(text);

        QCOMPARE(
            elementsOf_(lines),
            QStringList(
                { u"Action"_s,
                  u"Boneyard"_s,
                  u"Boneyard"_s,
                  u"Action"_s,
                  u"Blank"_s,
                  u"SceneHeading"_s }));
        QVERIFY(lines[0].after.boneyard);
        QVERIFY(!lines[3].after.boneyard);
        QCOMPARE(
            describe_(text[3], lines[3]),
            QStringList({ u"Boneyard still cut */"_s, u"Marker */"_s }));
    }

    // Dialogue carries on through it
    void aBoneyardInDialogue()
    {
        auto lines = parseScript_(
            { u"BOB"_s,
              u"Hi."_s,
              u"/*"_s,
              u"Cut line."_s,
              u"*/"_s,
              u"Bye."_s });

        QCOMPARE(
            elementsOf_(lines),
            QStringList(
                { u"Character"_s,
                  u"Dialogue"_s,
                  u"Dialogue"_s,
                  u"Boneyard"_s,
                  u"Boneyard"_s,
                  u"Dialogue"_s }));
    }

    void aNoteSpansLines()
    {
        QStringList text{ u"He waits. [[a note"_s,
                          u"  "_s,
                          u"that continues]] Then leaves."_s };
        auto lines = parseScript_(text);

        QCOMPARE(
            elementsOf_(lines),
            QStringList({ u"Action"_s, u"Note"_s, u"Action"_s }));
        QCOMPARE(
            describe_(text[2], lines[2]),
            QStringList({ u"Note that continues]]"_s, u"Marker ]]"_s }));
    }

    // Syntax stops at a blank line, a boneyard aside
    void aBlankLineEndsAnOpenNote()
    {
        auto lines = parseScript_(
            { u"[[never closed"_s, u""_s, u"INT. HOUSE - DAY"_s, u""_s });

        QCOMPARE(lines[2].element, Element::SceneHeading);
        QVERIFY(!lines[1].after.note);
    }

    // A cue becomes one only when text follows it: typing dialogue under
    // a name turns the name into a cue
    void theLineAfterDecidesACue()
    {
        QCOMPARE(
            parseScript_({ u""_s, u"BOB"_s, u""_s })[1].element,
            Element::Action);
        QCOMPARE(
            parseScript_({ u""_s, u"BOB"_s, u"Hi."_s })[1].element,
            Element::Character);
    }

    void isBlank_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("blank");

        QTest::newRow("empty") << QString{} << true;
        QTest::newRow("spaces") << u"   "_s << true;
        QTest::newRow("a tab") << u"\t"_s << true;
        QTest::newRow("one space") << u" "_s << true;
        QTest::newRow("two spaces") << u"  "_s << false;
        QTest::newRow("text") << u"a"_s << false;
    }

    void isBlank()
    {
        QFETCH(QString, text);
        QFETCH(bool, blank);

        QCOMPARE(FountainSyntax::isBlank(text), blank);
    }

    void aStateSurvivesTheBlockState()
    {
        QList<State> states{ State{} };

        for (auto part : { Part::Start, Part::TitlePage, Part::Body }) {
            for (auto bits = 0; bits < 16; ++bits) {
                State state{};
                state.part = part;
                state.blank = (bits & 1) != 0;
                state.dialogue = (bits & 2) != 0;
                state.boneyard = (bits & 4) != 0;
                state.note = (bits & 8) != 0;
                states << state;
            }
        }

        for (const auto& state : states) {
            QCOMPARE(
                FountainSyntax::fromBlockState(
                    FountainSyntax::toBlockState(state)),
                state);
        }

        QCOMPARE(FountainSyntax::toBlockState(State{}), 0);
        QCOMPARE(FountainSyntax::fromBlockState(-1), State{});
        QCOMPARE(FountainSyntax::fromBlockState(3).part, Part::Body);
    }

    // A heading's prefix, a scene number, and a cue are names and
    // abbreviations, not prose
    void isSpellChecked()
    {
        auto heading_text = u"INT. KITCHEN - NIGHT #12#"_s;
        auto heading = parseBodyLine_(heading_text, true, false, true);

        QVERIFY(!FountainSyntax::isSpellChecked(heading, 0, 3));
        QVERIFY(FountainSyntax::isSpellChecked(heading, 5, 7));
        QVERIFY(!FountainSyntax::isSpellChecked(heading, 22, 2));

        auto cue = parseBodyLine_(u"HANS (on the radio)"_s, true, false, false);

        QVERIFY(!FountainSyntax::isSpellChecked(cue, 0, 4));
        QVERIFY(!FountainSyntax::isSpellChecked(cue, 6, 2));

        auto dialogue = parseBodyLine_(u"Helo there."_s, false, true, false);

        QVERIFY(FountainSyntax::isSpellChecked(dialogue, 0, 4));
    }
};

QTEST_GUILESS_MAIN(FountainSyntaxTest)
#include "FountainSyntaxTest.moc"
