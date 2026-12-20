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

#include <QChar>
#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QObject>
#include <QPalette>
#include <QPlainTextDocumentLayout>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>

#include "models/text/PrimeDocument.h"
#include "views/ViewConstants.h"
#include "views/text/TextHighlighter.h"

using namespace Qt::StringLiterals;
using Fernanda::PrimeDocument;
using Fernanda::TextHighlighter;

// Markdown and Fountain styled in place (views/text/TextHighlighter.h): which
// formats a line's parts get, that a Fountain line is restyled when the line
// after it turns blank or not, and that styling a document, switching its
// syntax, or ceasing to style it is never an edit. The last tests style a
// view's document on a prime, as the app does, and check that the buffer hears
// only the typing.
//
// Qt Test runs every private slot as a test
class TextHighlighterTest : public QObject
{
    Q_OBJECT

private:
    using Kind_ = Fernanda::MarkdownSyntax::Kind;
    using Syntax_ = Fernanda::TextHighlighter::Syntax;

    static constexpr qreal FONT_SIZE_ = 12.0;

    [[nodiscard]] static QFont font_(bool italic)
    {
        QFont font(u"Literata"_s);
        font.setPointSizeF(FONT_SIZE_);
        font.setItalic(italic);
        return font;
    }

    [[nodiscard]] static QPalette palette_()
    {
        QPalette palette{};
        palette.setColor(Fernanda::MARKUP_TEXT_ROLE, QColor(1, 2, 3));
        palette.setColor(Fernanda::MARKUP_ACCENT_ROLE, QColor(4, 5, 6));
        palette.setColor(Fernanda::MARKUP_LINK_ROLE, QColor(7, 8, 9));
        return palette;
    }

    // The tests' markup opacity, and the colors it fades
    static constexpr int OPACITY_ = 40;

    [[nodiscard]] static QColor faded_(QColor color, int percent = OPACITY_)
    {
        color.setAlphaF(color.alphaF() * static_cast<float>(percent) / 100.0f);
        return color;
    }

    [[nodiscard]] static QColor mark_() { return faded_(QColor(4, 5, 6)); }
    [[nodiscard]] static QColor fadedText_() { return faded_(QColor(1, 2, 3)); }
    [[nodiscard]] static QColor fadedLink_() { return faded_(QColor(7, 8, 9)); }

    static void setUpDocument_(QTextDocument& document, const QString& text)
    {
        document.setDocumentLayout(new QPlainTextDocumentLayout(&document));
        document.setPlainText(text);
    }

    // A highlighter on a document, owned by it as in the app, with the test's
    // look and markup opacity, styling it as syntax. The pending first pass Qt
    // schedules on attaching is let run, so what a test sees afterward is its
    // own doing
    static TextHighlighter&
    attach_(QTextDocument& document, bool italic, Syntax_ syntax)
    {
        auto* highlighter = new TextHighlighter(&document);
        highlighter->setLook(font_(italic), palette_());
        highlighter->setMarkupOpacity(OPACITY_);
        QCoreApplication::processEvents();
        highlighter->setSyntax(syntax);

        return *highlighter;
    }

    // The format a block's layout gives the character at position, or an
    // empty one when it gives none
    [[nodiscard]] static QTextCharFormat
    formatAt_(const QTextDocument& document, int blockNumber, int position)
    {
        auto block = document.findBlockByNumber(blockNumber);

        for (const auto& range : block.layout()->formats()) {
            if (position >= range.start &&
                position < range.start + range.length) {
                return range.format;
            }
        }

        return {};
    }

    // The parsed line kept on a block (TextHighlighter::markdownLineOf), or
    // null
    [[nodiscard]] static const Fernanda::MarkdownSyntax::Line*
    keptLine_(const QTextDocument& document, int blockNumber)
    {
        return TextHighlighter::markdownLineOf(
            document.findBlockByNumber(blockNumber));
    }

    // Whether a line has a span of kind
    [[nodiscard]] static bool
    hasKind_(const Fernanda::MarkdownSyntax::Line& line, Kind_ kind)
    {
        for (const auto& span : line.spans) {
            if (span.kind == kind) {
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] static bool isStyled_(const QTextDocument& document)
    {
        for (auto block = document.begin(); block.isValid();
             block = block.next()) {
            if (!block.layout()->formats().isEmpty()) {
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] static QString textOf_(const QTextDocument& document)
    {
        auto text = document.toRawText();
        text.replace(QChar::ParagraphSeparator, QChar(u'\n'));
        return text;
    }

private slots:
    // --- Formats ------------------------------------------------------------

    void stylesNothingWhileOff()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\n*em*"_s);
        attach_(document, false, Syntax_::Plain);

        QVERIFY(!isStyled_(document));
    }

    void aHeadingIsBoldLargerAndAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        attach_(document, false, Syntax_::Markdown);

        auto text = formatAt_(document, 0, 2);

        QCOMPARE(text.fontWeight(), int(QFont::Bold));
        QCOMPARE(
            text.fontPointSize(),
            FONT_SIZE_ * Fernanda::MARKDOWN_HEADING_SCALES[0]);
        QCOMPARE(text.foreground().color(), QColor(4, 5, 6));
    }

    void aHeadingsMarkerIsLargeAndMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"## Title"_s);
        attach_(document, false, Syntax_::Markdown);

        auto marker = formatAt_(document, 0, 0);

        QCOMPARE(
            marker.fontPointSize(),
            FONT_SIZE_ * Fernanda::MARKDOWN_HEADING_SCALES[1]);
        QCOMPARE(marker.foreground().color(), mark_());
    }

    void emphasisIsItalic()
    {
        QTextDocument document{};
        setUpDocument_(document, u"an *em* word"_s);
        attach_(document, false, Syntax_::Markdown);

        QVERIFY(formatAt_(document, 0, 4).fontItalic());
        QCOMPARE(
            formatAt_(document, 0, 4).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(formatAt_(document, 0, 3).foreground().color(), mark_());
        QVERIFY(
            !formatAt_(document, 0, 0).hasProperty(QTextFormat::FontItalic));
    }

    // In an italic font, emphasis reads upright, as in print
    void emphasisIsUprightInAnItalicFont()
    {
        QTextDocument document{};
        setUpDocument_(document, u"an *em* word"_s);
        attach_(document, true, Syntax_::Markdown);

        auto emphasis = formatAt_(document, 0, 4);

        QVERIFY(emphasis.hasProperty(QTextFormat::FontItalic));
        QVERIFY(!emphasis.fontItalic());
    }

    // Its backticks too, as a fence is
    void codeIsInTheCodeFace()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a `b` c"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 3).fontFamilies().toStringList(),
            QStringList{ QString(Fernanda::MARKDOWN_CODE_FONT_FAMILY) });
        QCOMPARE(
            formatAt_(document, 0, 2).fontFamilies().toStringList(),
            QStringList{ QString(Fernanda::MARKDOWN_CODE_FONT_FAMILY) });
    }

    void codeIsAccentedAndItsBackticksMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a `b` c"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 3).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(formatAt_(document, 0, 2).foreground().color(), mark_());
    }

    // A fence's lines are muted, the code between them accented
    void aFencedBlocksCodeIsAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"```\nint\n```"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(formatAt_(document, 0, 0).foreground().color(), mark_());
        QCOMPARE(
            formatAt_(document, 1, 0).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(formatAt_(document, 2, 0).foreground().color(), mark_());
    }

    // Inline code's panel is painted by the editor, with rounded corners. A
    // character background would be square, and would tint the code twice
    void codeHasNoCharacterBackground()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a `b` c\n```\nint\n```"_s);
        attach_(document, false, Syntax_::Markdown);

        QVERIFY(!formatAt_(document, 0, 3)
                     .hasProperty(QTextFormat::BackgroundBrush));
        QVERIFY(!formatAt_(document, 2, 0)
                     .hasProperty(QTextFormat::BackgroundBrush));
    }

    void quotedTextIsAccentedAndItsMarkerMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"> quoted"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(formatAt_(document, 0, 0).foreground().color(), mark_());
    }

    void aListMarkerIsBoldAndAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"- item"_s);
        attach_(document, false, Syntax_::Markdown);

        auto marker = formatAt_(document, 0, 0);

        QCOMPARE(marker.fontWeight(), int(QFont::Bold));
        QCOMPARE(marker.foreground().color(), QColor(4, 5, 6));
        QVERIFY(!formatAt_(document, 0, 2)
                     .hasProperty(QTextFormat::ForegroundBrush));
    }

    void aTaskBoxIsInTheLinkColor()
    {
        QTextDocument document{};
        setUpDocument_(document, u"- [ ] task"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(7, 8, 9));
    }

    // A web address shown as itself is in the link color, bare or in angle
    // brackets, its brackets too. The accent doesn't change it
    void aWebAddressIsInTheLinkColor()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# see www.a.b <https://c.d>"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 6).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 15).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 14).foreground().color(),
            QColor(7, 8, 9));
    }

    // A link's brackets and text in the link color, its destination faded
    void aLinksTextAndDestinationAreColoredApart()
    {
        QTextDocument document{};
        setUpDocument_(document, u"[text](url)"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 0).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 1).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 5).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(formatAt_(document, 0, 8).foreground().color(), fadedLink_());
    }

    void aFenceCarriesAcrossLines()
    {
        QTextDocument document{};
        setUpDocument_(document, u"```\n# not a heading\n```\n# heading"_s);
        attach_(document, false, Syntax_::Markdown);

        auto in_fence = formatAt_(document, 1, 2);

        QCOMPARE(
            in_fence.fontFamilies().toStringList(),
            QStringList{ QString(Fernanda::MARKDOWN_CODE_FONT_FAMILY) });
        QVERIFY(!in_fence.hasProperty(QTextFormat::FontWeight));
        QCOMPARE(formatAt_(document, 3, 2).fontWeight(), int(QFont::Bold));
    }

    // Typing a fence restyles the lines below it as code, and removing it
    // restyles them back
    void typingAFenceRestylesTheLinesBelow()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a\n# heading"_s);
        attach_(document, false, Syntax_::Markdown);

        QTextCursor cursor(&document);
        cursor.insertText(u"```\n"_s);

        QVERIFY(
            !formatAt_(document, 2, 2).hasProperty(QTextFormat::FontWeight));

        cursor.setPosition(0);
        cursor.setPosition(4, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();

        QCOMPARE(formatAt_(document, 1, 2).fontWeight(), int(QFont::Bold));
    }

    void smallHeadingsKeepTheTextsSize()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        highlighter.setLargeHeadings(false);

        auto text = formatAt_(document, 0, 2);

        QCOMPARE(text.fontWeight(), int(QFont::Bold));
        QVERIFY(!text.hasProperty(QTextFormat::FontPointSize));
    }

    // Without the accent, headings and emphasis take the text's color, and
    // markers are the text's color, faded
    void withoutTheAccentOnlyMarkersAreColored()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title *em*"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        highlighter.setAccentColor(false);

        QVERIFY(!formatAt_(document, 0, 2)
                     .hasProperty(QTextFormat::ForegroundBrush));
        QVERIFY(!formatAt_(document, 0, 9)
                     .hasProperty(QTextFormat::ForegroundBrush));
        QCOMPARE(formatAt_(document, 0, 0).foreground().color(), fadedText_());
    }

    // Without the accent, quotes and code take the text's color, and list
    // markers and task boxes are faded like the other markers. List markers
    // stay bold
    void withoutTheAccentListsAndTasksAreMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"- [ ] task\n> quoted `code`"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        highlighter.setAccentColor(false);

        auto marker = formatAt_(document, 0, 0);

        QCOMPARE(marker.fontWeight(), int(QFont::Bold));
        QCOMPARE(marker.foreground().color(), fadedText_());
        QCOMPARE(formatAt_(document, 0, 2).foreground().color(), fadedText_());
        QVERIFY(!formatAt_(document, 1, 2)
                     .hasProperty(QTextFormat::ForegroundBrush));
        QVERIFY(!formatAt_(document, 1, 10)
                     .hasProperty(QTextFormat::ForegroundBrush));
    }

    // Each block keeps the line the highlighter parsed, as parseLine gives it
    void eachBlockKeepsItsParsedLine()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\na `code` span"_s);
        attach_(document, false, Syntax_::Markdown);

        const auto* heading = keptLine_(document, 0);
        QVERIFY(heading);
        QCOMPARE(heading->headingLevel, 1);

        const auto* code = keptLine_(document, 1);
        QVERIFY(code);
        QCOMPARE(code->headingLevel, 0);
        QVERIFY(hasKind_(*code, Kind_::Code));
    }

    void nothingIsKeptWhileOff()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        attach_(document, false, Syntax_::Plain);

        QVERIFY(!keptLine_(document, 0));
    }

    // Typing on a line parses it again
    void anEditUpdatesTheKeptLine()
    {
        QTextDocument document{};
        setUpDocument_(document, u"Title"_s);
        attach_(document, false, Syntax_::Markdown);

        const auto* before = keptLine_(document, 0);
        QVERIFY(before);
        QCOMPARE(before->headingLevel, 0);

        QTextCursor cursor(&document);
        cursor.insertText(u"## "_s);

        const auto* after = keptLine_(document, 0);
        QVERIFY(after);
        QCOMPARE(after->headingLevel, 2);
    }

    // Typing a fence parses the lines below it again, as code, and removing
    // it parses them back
    void typingAFenceUpdatesTheLinesBelow()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a\n# heading"_s);
        attach_(document, false, Syntax_::Markdown);

        QTextCursor cursor(&document);
        cursor.insertText(u"```\n"_s);

        const auto* fenced = keptLine_(document, 2);
        QVERIFY(fenced);
        QVERIFY(fenced->codeBlock);
        QCOMPARE(fenced->headingLevel, 0);

        cursor.setPosition(0);
        cursor.setPosition(4, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();

        const auto* unfenced = keptLine_(document, 1);
        QVERIFY(unfenced);
        QVERIFY(!unfenced->codeBlock);
        QCOMPARE(unfenced->headingLevel, 1);
    }

    void turningOffClearsTheKeptLines()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\n*em*"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        QVERIFY(keptLine_(document, 0));

        highlighter.setSyntax(Syntax_::Plain);

        QVERIFY(!keptLine_(document, 0));
        QVERIFY(!keptLine_(document, 1));
    }

    void turningOffClearsTheStyling()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\n*em*"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        QVERIFY(isStyled_(document));

        highlighter.setSyntax(Syntax_::Plain);

        QVERIFY(!isStyled_(document));
    }

    void aNewLookRestyles()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        auto bigger = font_(false);
        bigger.setPointSizeF(FONT_SIZE_ * 2);
        highlighter.setLook(bigger, palette_());

        QCOMPARE(
            formatAt_(document, 0, 2).fontPointSize(),
            FONT_SIZE_ * 2 * Fernanda::MARKDOWN_HEADING_SCALES[0]);
    }

    // A new opacity restyles the marks, and leaves the rest as it was
    void aNewOpacityRestylesTheMarks()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        highlighter.setMarkupOpacity(80);

        QCOMPARE(
            formatAt_(document, 0, 0).foreground().color(),
            faded_(QColor(4, 5, 6), 80));
        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(4, 5, 6));
    }

    // A nested list's markers are styled, by tabs or by four spaces
    void aNestedListsMarkersAreAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"- a\n\t- b\n        - c"_s);
        attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 1, 1).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(
            formatAt_(document, 2, 8).foreground().color(),
            QColor(4, 5, 6));
    }

    // --- Never an edit ------------------------------------------------------

    // Fountain

    void aSceneHeadingIsBoldAndAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"INT. HOUSE - DAY"_s);
        attach_(document, false, Syntax_::Fountain);

        auto heading = formatAt_(document, 0, 5);

        QCOMPARE(heading.fontWeight(), int(QFont::Bold));
        QCOMPARE(heading.foreground().color(), QColor(4, 5, 6));
    }

    // Its marks the accent, faded, as Markdown's are
    void aSectionIsBoldAndAccentedAndItsMarksMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"## Act One"_s);
        attach_(document, false, Syntax_::Fountain);

        QCOMPARE(formatAt_(document, 0, 3).fontWeight(), int(QFont::Bold));
        QCOMPARE(
            formatAt_(document, 0, 3).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(formatAt_(document, 0, 0).foreground().color(), mark_());
    }

    void aCueIsBoldAndItsExtensionMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"\nBOB (V.O.)\nHi."_s);
        attach_(document, false, Syntax_::Fountain);

        auto name = formatAt_(document, 1, 0);

        QCOMPARE(name.fontWeight(), int(QFont::Bold));
        QVERIFY(!name.hasProperty(QTextFormat::ForegroundBrush));
        QCOMPARE(formatAt_(document, 1, 5).foreground().color(), fadedText_());
    }

    void aParentheticalIsMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"\nBOB\n(beat)\nHi."_s);
        attach_(document, false, Syntax_::Fountain);

        QCOMPARE(formatAt_(document, 2, 1).foreground().color(), fadedText_());
        QVERIFY(formatAt_(document, 3, 0).isEmpty());
    }

    // After action: as the first line, `CUT TO:` would be a title page key
    void aTransitionIsBoldAndMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"He looks up.\n\nCUT TO:\n"_s);
        attach_(document, false, Syntax_::Fountain);

        auto transition = formatAt_(document, 2, 0);

        QCOMPARE(transition.fontWeight(), int(QFont::Bold));
        QCOMPARE(transition.foreground().color(), fadedText_());
    }

    // Lyrics flip the slant, as emphasis does
    void lyricsAreItalicAndUprightInAnItalicFont()
    {
        QTextDocument roman{};
        setUpDocument_(roman, u"~La la"_s);
        attach_(roman, false, Syntax_::Fountain);
        QVERIFY(formatAt_(roman, 0, 2).fontItalic());

        QTextDocument italic{};
        setUpDocument_(italic, u"~La la"_s);
        attach_(italic, true, Syntax_::Fountain);

        auto lyric = formatAt_(italic, 0, 2);
        QVERIFY(lyric.hasProperty(QTextFormat::FontItalic));
        QVERIFY(!lyric.fontItalic());
    }

    // Italic, bold, and underlined, in the text's own color
    void fountainEmphasis()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a *b* **c** _d_"_s);
        attach_(document, false, Syntax_::Fountain);

        QVERIFY(formatAt_(document, 0, 3).fontItalic());
        QCOMPARE(formatAt_(document, 0, 8).fontWeight(), int(QFont::Bold));
        QVERIFY(formatAt_(document, 0, 13).fontUnderline());
        QVERIFY(!formatAt_(document, 0, 3)
                     .hasProperty(QTextFormat::ForegroundBrush));
        QCOMPARE(formatAt_(document, 0, 2).foreground().color(), mark_());
    }

    // Neither is printed
    void notesAndBoneyardAreMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a [[n]] b /* c */"_s);
        attach_(document, false, Syntax_::Fountain);

        QCOMPARE(formatAt_(document, 0, 4).foreground().color(), fadedText_());
        QCOMPARE(formatAt_(document, 0, 13).foreground().color(), fadedText_());
        QVERIFY(formatAt_(document, 0, 8).isEmpty());
    }

    // And its marks the text's color, faded
    void withoutTheAccentASceneHeadingIsOnlyBold()
    {
        QTextDocument document{};
        setUpDocument_(document, u".INT. HOUSE - DAY"_s);
        auto& highlighter = attach_(document, false, Syntax_::Fountain);

        highlighter.setAccentColor(false);

        auto heading = formatAt_(document, 0, 6);
        QCOMPARE(heading.fontWeight(), int(QFont::Bold));
        QVERIFY(!heading.hasProperty(QTextFormat::ForegroundBrush));
        QCOMPARE(formatAt_(document, 0, 0).foreground().color(), fadedText_());
    }

    // The line after a name decides whether it's a cue, and Qt restyles only
    // the lines an edit touches and below, so the name's line is restyled
    // when the line after it turns blank or not
    void typingDialogueUnderANameMakesItACue()
    {
        QTextDocument document{};
        setUpDocument_(document, u"\nBOB\n"_s);
        attach_(document, false, Syntax_::Fountain);

        QVERIFY(formatAt_(document, 1, 0).isEmpty());

        QTextCursor cursor(document.findBlockByNumber(2));
        cursor.insertText(u"Hi."_s);

        QCOMPARE(formatAt_(document, 1, 0).fontWeight(), int(QFont::Bold));

        cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
        cursor.removeSelectedText();

        QVERIFY(formatAt_(document, 1, 0).isEmpty());
    }

    // Pressing Enter after a name, then typing, is the usual way
    void aNewLineOfDialogueMakesTheNameACue()
    {
        QTextDocument document{};
        setUpDocument_(document, u"\nBOB"_s);
        attach_(document, false, Syntax_::Fountain);

        QTextCursor cursor(&document);
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(u"\n"_s);
        QVERIFY(formatAt_(document, 1, 0).isEmpty());

        cursor.insertText(u"H"_s);
        QCOMPARE(formatAt_(document, 1, 0).fontWeight(), int(QFont::Bold));
    }

    void eachFountainBlockKeepsItsLine()
    {
        QTextDocument document{};
        setUpDocument_(document, u"INT. HOUSE - DAY"_s);
        attach_(document, false, Syntax_::Fountain);

        auto block = document.firstBlock();
        const auto* line = TextHighlighter::fountainLineOf(block);

        QVERIFY(line);
        QCOMPARE(
            line->element,
            Fernanda::FountainSyntax::Element::SceneHeading);
        QVERIFY(!TextHighlighter::markdownLineOf(block));
    }

    // From one syntax to another, the whole document is styled again, and
    // each block keeps the new syntax's line
    void switchingSyntaxRestylesTheDocument()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Act"_s);
        auto& highlighter = attach_(document, false, Syntax_::Markdown);

        QCOMPARE(
            formatAt_(document, 0, 2).fontPointSize(),
            FONT_SIZE_ * Fernanda::MARKDOWN_HEADING_SCALES[0]);

        highlighter.setSyntax(Syntax_::Fountain);

        auto section = formatAt_(document, 0, 2);
        QCOMPARE(section.fontWeight(), int(QFont::Bold));
        QVERIFY(!section.hasProperty(QTextFormat::FontPointSize));
        QVERIFY(TextHighlighter::fountainLineOf(document.firstBlock()));
        QVERIFY(!TextHighlighter::markdownLineOf(document.firstBlock()));

        highlighter.setSyntax(Syntax_::Plain);

        QVERIFY(!isStyled_(document));
        QVERIFY(!TextHighlighter::fountainLineOf(document.firstBlock()));
    }

    // Styling, or ceasing to, reports no change to the text: the view's find
    // bar and the buffer listen for contentsChange
    void switchingReportsNoChangeToTheText()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\n*em* and `code`"_s);
        auto& highlighter = attach_(document, false, Syntax_::Plain);

        QSignalSpy changes(&document, &QTextDocument::contentsChange);

        highlighter.setSyntax(Syntax_::Markdown);
        highlighter.setLook(font_(true), palette_());
        highlighter.setSyntax(Syntax_::Plain);

        QCOMPARE(changes.count(), 0);
    }

    // Owned by its document, the highlighter goes with it and reports nothing
    // on the way out
    void destroyingAStyledDocumentReportsNoChange()
    {
        auto* document = new QTextDocument(this);
        setUpDocument_(*document, u"# Title\n*em*"_s);
        attach_(*document, false, Syntax_::Markdown);

        auto changes = 0;
        connect(document, &QTextDocument::contentsChange, this, [&changes] {
            ++changes;
        });

        delete document;

        QCOMPARE(changes, 0);
    }

    // A view's document styled on a prime: switching is no edit, and typing is
    // one edit, with the same text everywhere
    void throughThePrimeOnlyTypingIsAnEdit()
    {
        PrimeDocument prime(nullptr);
        prime.setText(u"# Title"_s);
        prime.setModified(false);

        QTextDocument a{};
        QTextDocument b{};
        a.setDocumentLayout(new QPlainTextDocumentLayout(&a));
        b.setDocumentLayout(new QPlainTextDocumentLayout(&b));

        auto* highlighter = new TextHighlighter(&a);
        highlighter->setLook(font_(false), palette_());

        prime.registerView(&a);
        prime.registerView(&b);
        QCoreApplication::processEvents();

        QSignalSpy edits(&prime, &PrimeDocument::userEdited);

        highlighter->setSyntax(Syntax_::Markdown);
        highlighter->setSyntax(Syntax_::Plain);
        highlighter->setSyntax(Syntax_::Markdown);

        QCOMPARE(edits.count(), 0);
        QVERIFY(!prime.isModified());
        QVERIFY(!prime.isUndoAvailable());

        QTextCursor cursor(&a);
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(u"\n*em*"_s);

        QCOMPARE(edits.count(), 1);
        QCOMPARE(prime.text(), u"# Title\n*em*"_s);
        QCOMPARE(textOf_(b), prime.text());
        QVERIFY(formatAt_(a, 1, 1).fontItalic());
    }

    // Restyling the name above typed dialogue is no edit either
    void throughThePrimeACueIsNoEdit()
    {
        PrimeDocument prime(nullptr);
        prime.setText(u"\nBOB\n"_s);
        prime.setModified(false);

        QTextDocument a{};
        QTextDocument b{};
        a.setDocumentLayout(new QPlainTextDocumentLayout(&a));
        b.setDocumentLayout(new QPlainTextDocumentLayout(&b));

        auto* highlighter = new TextHighlighter(&a);
        highlighter->setLook(font_(false), palette_());

        prime.registerView(&a);
        prime.registerView(&b);
        QCoreApplication::processEvents();
        highlighter->setSyntax(Syntax_::Fountain);

        QSignalSpy edits(&prime, &PrimeDocument::userEdited);

        QTextCursor cursor(a.findBlockByNumber(2));
        cursor.insertText(u"Hi."_s);

        QCOMPARE(edits.count(), 1);
        QCOMPARE(prime.text(), u"\nBOB\nHi."_s);
        QCOMPARE(textOf_(b), prime.text());
        QCOMPARE(formatAt_(a, 1, 0).fontWeight(), int(QFont::Bold));
    }
};

QTEST_MAIN(TextHighlighterTest)
#include "TextHighlighterTest.moc"
