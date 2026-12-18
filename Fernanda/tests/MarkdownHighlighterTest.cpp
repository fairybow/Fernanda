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
#include "views/text/MarkdownHighlighter.h"

using namespace Qt::StringLiterals;
using Fernanda::MarkdownHighlighter;
using Fernanda::PrimeDocument;

// Markdown styled in place (views/text/MarkdownHighlighter.h): which formats a
// line's parts get, and that styling a document, or ceasing to, is never an
// edit. The last tests style a view's document on a prime, as the app does,
// and check that the buffer hears only the typing.
//
// Qt Test runs every private slot as a test
class MarkdownHighlighterTest : public QObject
{
    Q_OBJECT

private:
    using Kind_ = Fernanda::MarkdownSyntax::Kind;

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
        palette.setColor(Fernanda::MARKDOWN_MARKER_ROLE, QColor(1, 2, 3));
        palette.setColor(Fernanda::MARKDOWN_ACCENT_ROLE, QColor(4, 5, 6));
        palette.setColor(Fernanda::MARKDOWN_LINK_ROLE, QColor(7, 8, 9));
        return palette;
    }

    static void setUpDocument_(QTextDocument& document, const QString& text)
    {
        document.setDocumentLayout(new QPlainTextDocumentLayout(&document));
        document.setPlainText(text);
    }

    // A highlighter on a document, owned by it as in the app, with the test's
    // look, styling it or not. The pending first pass Qt schedules on
    // attaching is let run, so what a test sees afterward is its own doing
    static MarkdownHighlighter&
    attach_(QTextDocument& document, bool italic, bool enabled)
    {
        auto* highlighter = new MarkdownHighlighter(&document);
        highlighter->setLook(font_(italic), palette_());
        QCoreApplication::processEvents();
        highlighter->setEnabled(enabled);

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

    // The parsed line kept on a block (MarkdownHighlighter::lineOf), or null
    [[nodiscard]] static const Fernanda::MarkdownSyntax::Line*
    keptLine_(const QTextDocument& document, int blockNumber)
    {
        return MarkdownHighlighter::lineOf(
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
        attach_(document, false, false);

        QVERIFY(!isStyled_(document));
    }

    void aHeadingIsBoldLargerAndAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        attach_(document, false, true);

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
        attach_(document, false, true);

        auto marker = formatAt_(document, 0, 0);

        QCOMPARE(
            marker.fontPointSize(),
            FONT_SIZE_ * Fernanda::MARKDOWN_HEADING_SCALES[1]);
        QCOMPARE(marker.foreground().color(), QColor(1, 2, 3));
    }

    void emphasisIsItalic()
    {
        QTextDocument document{};
        setUpDocument_(document, u"an *em* word"_s);
        attach_(document, false, true);

        QVERIFY(formatAt_(document, 0, 4).fontItalic());
        QCOMPARE(
            formatAt_(document, 0, 4).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(
            formatAt_(document, 0, 3).foreground().color(),
            QColor(1, 2, 3));
        QVERIFY(
            !formatAt_(document, 0, 0).hasProperty(QTextFormat::FontItalic));
    }

    // In an italic font, emphasis reads upright, as in print
    void emphasisIsUprightInAnItalicFont()
    {
        QTextDocument document{};
        setUpDocument_(document, u"an *em* word"_s);
        attach_(document, true, true);

        auto emphasis = formatAt_(document, 0, 4);

        QVERIFY(emphasis.hasProperty(QTextFormat::FontItalic));
        QVERIFY(!emphasis.fontItalic());
    }

    // Its backticks too, as a fence is
    void codeIsInTheCodeFace()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a `b` c"_s);
        attach_(document, false, true);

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
        attach_(document, false, true);

        QCOMPARE(
            formatAt_(document, 0, 3).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(1, 2, 3));
    }

    // A fence's lines are muted, the code between them accented
    void aFencedBlocksCodeIsAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"```\nint\n```"_s);
        attach_(document, false, true);

        QCOMPARE(
            formatAt_(document, 0, 0).foreground().color(),
            QColor(1, 2, 3));
        QCOMPARE(
            formatAt_(document, 1, 0).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(
            formatAt_(document, 2, 0).foreground().color(),
            QColor(1, 2, 3));
    }

    // Inline code's panel is painted by the editor, with rounded corners. A
    // character background would be square, and would tint the code twice
    void codeHasNoCharacterBackground()
    {
        QTextDocument document{};
        setUpDocument_(document, u"a `b` c\n```\nint\n```"_s);
        attach_(document, false, true);

        QVERIFY(!formatAt_(document, 0, 3)
                     .hasProperty(QTextFormat::BackgroundBrush));
        QVERIFY(!formatAt_(document, 2, 0)
                     .hasProperty(QTextFormat::BackgroundBrush));
    }

    void quotedTextIsAccentedAndItsMarkerMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"> quoted"_s);
        attach_(document, false, true);

        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(4, 5, 6));
        QCOMPARE(
            formatAt_(document, 0, 0).foreground().color(),
            QColor(1, 2, 3));
    }

    void aListMarkerIsBoldAndAccented()
    {
        QTextDocument document{};
        setUpDocument_(document, u"- item"_s);
        attach_(document, false, true);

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
        attach_(document, false, true);

        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(7, 8, 9));
    }

    // A web address shown as itself is in the link color, bare or in angle
    // brackets, and the brackets are muted. The accent doesn't change it
    void aWebAddressIsInTheLinkColor()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# see www.a.b <https://c.d>"_s);
        attach_(document, false, true);

        QCOMPARE(
            formatAt_(document, 0, 6).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 15).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 14).foreground().color(),
            QColor(1, 2, 3));
    }

    void aLinksTextAndDestinationAreColoredApart()
    {
        QTextDocument document{};
        setUpDocument_(document, u"[text](url)"_s);
        attach_(document, false, true);

        QCOMPARE(
            formatAt_(document, 0, 1).foreground().color(),
            QColor(7, 8, 9));
        QCOMPARE(
            formatAt_(document, 0, 8).foreground().color(),
            QColor(1, 2, 3));
    }

    void aFenceCarriesAcrossLines()
    {
        QTextDocument document{};
        setUpDocument_(document, u"```\n# not a heading\n```\n# heading"_s);
        attach_(document, false, true);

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
        attach_(document, false, true);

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
        auto& highlighter = attach_(document, false, true);

        highlighter.setLargeHeadings(false);

        auto text = formatAt_(document, 0, 2);

        QCOMPARE(text.fontWeight(), int(QFont::Bold));
        QVERIFY(!text.hasProperty(QTextFormat::FontPointSize));
    }

    // Without the accent, headings and emphasis take the text's color, and
    // markers stay muted
    void withoutTheAccentOnlyMarkersAreColored()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title *em*"_s);
        auto& highlighter = attach_(document, false, true);

        highlighter.setAccentColor(false);

        QVERIFY(!formatAt_(document, 0, 2)
                     .hasProperty(QTextFormat::ForegroundBrush));
        QVERIFY(!formatAt_(document, 0, 9)
                     .hasProperty(QTextFormat::ForegroundBrush));
        QCOMPARE(
            formatAt_(document, 0, 0).foreground().color(),
            QColor(1, 2, 3));
    }

    // Without the accent, quotes and code take the text's color, and list
    // markers and task boxes are muted like the other markers. List markers
    // stay bold
    void withoutTheAccentListsAndTasksAreMuted()
    {
        QTextDocument document{};
        setUpDocument_(document, u"- [ ] task\n> quoted `code`"_s);
        auto& highlighter = attach_(document, false, true);

        highlighter.setAccentColor(false);

        auto marker = formatAt_(document, 0, 0);

        QCOMPARE(marker.fontWeight(), int(QFont::Bold));
        QCOMPARE(marker.foreground().color(), QColor(1, 2, 3));
        QCOMPARE(
            formatAt_(document, 0, 2).foreground().color(),
            QColor(1, 2, 3));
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
        attach_(document, false, true);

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
        attach_(document, false, false);

        QVERIFY(!keptLine_(document, 0));
    }

    // Typing on a line parses it again
    void anEditUpdatesTheKeptLine()
    {
        QTextDocument document{};
        setUpDocument_(document, u"Title"_s);
        attach_(document, false, true);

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
        attach_(document, false, true);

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
        auto& highlighter = attach_(document, false, true);

        QVERIFY(keptLine_(document, 0));

        highlighter.setEnabled(false);

        QVERIFY(!keptLine_(document, 0));
        QVERIFY(!keptLine_(document, 1));
    }

    void turningOffClearsTheStyling()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\n*em*"_s);
        auto& highlighter = attach_(document, false, true);

        QVERIFY(isStyled_(document));

        highlighter.setEnabled(false);

        QVERIFY(!isStyled_(document));
    }

    void aNewLookRestyles()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title"_s);
        auto& highlighter = attach_(document, false, true);

        auto bigger = font_(false);
        bigger.setPointSizeF(FONT_SIZE_ * 2);
        highlighter.setLook(bigger, palette_());

        QCOMPARE(
            formatAt_(document, 0, 2).fontPointSize(),
            FONT_SIZE_ * 2 * Fernanda::MARKDOWN_HEADING_SCALES[0]);
    }

    // --- Never an edit ------------------------------------------------------

    // Styling, or ceasing to, reports no change to the text: the view's find
    // bar and the buffer listen for contentsChange
    void switchingReportsNoChangeToTheText()
    {
        QTextDocument document{};
        setUpDocument_(document, u"# Title\n*em* and `code`"_s);
        auto& highlighter = attach_(document, false, false);

        QSignalSpy changes(&document, &QTextDocument::contentsChange);

        highlighter.setEnabled(true);
        highlighter.setLook(font_(true), palette_());
        highlighter.setEnabled(false);

        QCOMPARE(changes.count(), 0);
    }

    // Owned by its document, the highlighter goes with it and reports nothing
    // on the way out
    void destroyingAStyledDocumentReportsNoChange()
    {
        auto* document = new QTextDocument(this);
        setUpDocument_(*document, u"# Title\n*em*"_s);
        attach_(*document, false, true);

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

        auto* highlighter = new MarkdownHighlighter(&a);
        highlighter->setLook(font_(false), palette_());

        prime.registerView(&a);
        prime.registerView(&b);
        QCoreApplication::processEvents();

        QSignalSpy edits(&prime, &PrimeDocument::userEdited);

        highlighter->setEnabled(true);
        highlighter->setEnabled(false);
        highlighter->setEnabled(true);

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
};

QTEST_MAIN(MarkdownHighlighterTest)
#include "MarkdownHighlighterTest.moc"
