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

#include <QColor>
#include <QCoreApplication>
#include <QImage>
#include <QObject>
#include <QPalette>
#include <QPoint>
#include <QPointF>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>
#include <QWheelEvent>
#include <QWidget>

#include "views/ViewConstants.h"
#include "views/text/TextEditor.h"

using namespace Qt::StringLiterals;
using Fernanda::TextEditor;

// Which words the text editor checks the spelling of
// (views/text/TextEditor.h): in any text, not those in a web address, and in
// styled Markdown, not those in code or a link's destination, which are found
// from the lines' syntax and the state the highlighter leaves on each block.
// How the wheel turned with Ctrl held asks for the font size to step. And that
// the current line's highlight is one unbroken band, on the caret's row alone.
//
// Qt Test runs every private slot as a test
class TextEditorTest : public QObject
{
    Q_OBJECT

private:
    using Syntax_ = Fernanda::TextHighlighter::Syntax;

    // An editor showing text, as a view sets one up, styled as a syntax. The
    // owner holds it for the test
    [[nodiscard]] static TextEditor*
    editorWith_(QWidget& owner, const QString& text, Syntax_ syntax)
    {
        auto* editor = new TextEditor(&owner);
        editor->setDocument(editor->buildDocument());
        editor->document()->setPlainText(text);
        editor->setSyntax(syntax);
        return editor;
    }

    // Whether the editor checks the first word matching word
    [[nodiscard]] static bool
    checks_(const TextEditor& editor, const QString& word)
    {
        auto cursor = editor.document()->find(word);
        return editor.isSpellChecked(cursor);
    }

    // The wheel turned angle units on the editor's text area, with or
    // without Ctrl held
    static void turnWheel_(TextEditor& editor, int angle, bool ctrl)
    {
        QPointF center = editor.viewport()->rect().center();
        QWheelEvent event(
            center,
            editor.viewport()->mapToGlobal(center),
            QPoint{},
            QPoint{ 0, angle },
            Qt::NoButton,
            ctrl ? Qt::ControlModifier : Qt::NoModifier,
            Qt::NoScrollPhase,
            false);
        QCoreApplication::sendEvent(editor.viewport(), &event);
    }

    // An editor with its line highlight on, and its text in the highlight's
    // color, so what's painted in that color is a whole band or has a gap
    [[nodiscard]] static TextEditor*
    editorWithBand_(QWidget& owner, const QString& text)
    {
        auto* editor = editorWith_(owner, text, Syntax_::Plain);

        auto palette = editor->palette();
        palette.setColor(QPalette::Base, Qt::white);
        palette.setColor(QPalette::Text, Qt::blue);
        palette.setColor(Fernanda::LINE_HIGHLIGHT_ROLE, Qt::blue);
        editor->setPalette(palette);

        editor->resize(600, 200);
        editor->setLineHighlight(true);
        owner.resize(600, 200);
        owner.show();
        return editor;
    }

    // Whether the caret's row is the band's color all the way across, within
    // the document's margins
    [[nodiscard]] static bool bandIsWhole_(TextEditor& editor)
    {
        auto image = editor.viewport()->grab().toImage();
        auto ratio = image.devicePixelRatio();
        auto margin = editor.document()->documentMargin() + 1;
        auto y = qRound(editor.cursorRect().center().y() * ratio);
        auto left = qRound(margin * ratio);
        auto right = qRound((editor.viewport()->width() - margin) * ratio);

        for (auto x = left; x < right; ++x) {
            if (image.pixelColor(x, y) != QColor(Qt::blue)) {
                return false;
            }
        }

        return true;
    }

    // Whether the band is on the row at a caret position: its right end is,
    // past any text. The editor is painted first, since placing a cursor lays
    // out the paragraph it's in, which the paint must do for itself
    [[nodiscard]] static bool bandIsAt_(TextEditor& editor, int position)
    {
        auto image = editor.viewport()->grab().toImage();

        QTextCursor cursor(editor.document());
        cursor.setPosition(position);

        auto ratio = image.devicePixelRatio();
        auto inset = editor.document()->documentMargin() + 1;
        auto x = qRound((editor.viewport()->width() - inset) * ratio);
        auto y = qRound(editor.cursorRect(cursor).center().y() * ratio);
        return image.pixelColor(x, y) == QColor(Qt::blue);
    }

    static constexpr auto MARKDOWN_ =
        u"a `cdoe` span, a [lnik](http://exmple.com), <https://anothr.com>\n"
        "```wrod\n"
        "int mian\n"
        "```\n"
        "prose aftr";

private slots:
    void codeAndDestinationsAreNotCheckedInStyledMarkdown()
    {
        QWidget owner{};
        auto* editor =
            editorWith_(owner, QString(MARKDOWN_), Syntax_::Markdown);

        QVERIFY(!checks_(*editor, u"cdoe"_s));
        QVERIFY(checks_(*editor, u"lnik"_s));
        QVERIFY(!checks_(*editor, u"exmple"_s));
        QVERIFY(!checks_(*editor, u"anothr"_s));
        QVERIFY(!checks_(*editor, u"wrod"_s));
        QVERIFY(!checks_(*editor, u"mian"_s));
        QVERIFY(checks_(*editor, u"aftr"_s));
    }

    // A heading's prefix, a scene number, and a cue are names and
    // abbreviations; the rest of a screenplay is prose
    void cuesAndPrefixesAreNotCheckedInAStyledScreenplay()
    {
        QWidget owner{};
        auto* editor = editorWith_(
            owner,
            u"INT. KICTHEN - NIGHT #12#\n\nHANS (on the rado)\nWhre are "
            u"you?\n\nA detctive arrives."_s,
            Syntax_::Fountain);

        QVERIFY(!checks_(*editor, u"INT"_s));
        QVERIFY(checks_(*editor, u"KICTHEN"_s));
        QVERIFY(!checks_(*editor, u"HANS"_s));
        QVERIFY(!checks_(*editor, u"rado"_s));
        QVERIFY(checks_(*editor, u"Whre"_s));
        QVERIFY(checks_(*editor, u"detctive"_s));
    }

    // The syntax means nothing, so only the web addresses are left out
    void allButAddressesAreCheckedUnstyled()
    {
        QWidget owner{};
        auto* editor = editorWith_(owner, QString(MARKDOWN_), Syntax_::Plain);

        for (const auto& word :
             { u"cdoe"_s, u"lnik"_s, u"wrod"_s, u"mian"_s, u"aftr"_s }) {
            QVERIFY2(checks_(*editor, word), qPrintable(word));
        }

        QVERIFY(!checks_(*editor, u"exmple"_s));
        QVERIFY(!checks_(*editor, u"anothr"_s));
    }

    void aBareAddressIsNotCheckedInAnyText()
    {
        for (auto syntax :
             { Syntax_::Plain, Syntax_::Markdown, Syntax_::Fountain }) {
            QWidget owner{};
            auto* editor =
                editorWith_(owner, u"Se www.exmple.com nwo."_s, syntax);

            QVERIFY(checks_(*editor, u"Se"_s));
            QVERIFY(!checks_(*editor, u"www"_s));
            QVERIFY(!checks_(*editor, u"exmple"_s));
            QVERIFY(checks_(*editor, u"nwo"_s));
        }
    }

    // The caret goes to the first heading the slug matches, and nowhere when
    // none does or the text isn't styled
    void goToHeadingMovesTheCaretToTheHeading()
    {
        QWidget owner{};
        auto text = u"intro\n## My Heading\nbody\n# My Heading"_s;
        auto* editor = editorWith_(owner, text, Syntax_::Markdown);

        editor->goToHeading(u"my-heading"_s);
        QCOMPARE(editor->textCursor().blockNumber(), 1);
        QCOMPARE(editor->textCursor().positionInBlock(), 0);

        editor->goToHeading(u"intro"_s);
        QCOMPARE(editor->textCursor().blockNumber(), 1);

        auto* plain = editorWith_(owner, text, Syntax_::Plain);
        auto before = plain->textCursor().position();
        plain->goToHeading(u"my-heading"_s);
        QCOMPARE(plain->textCursor().position(), before);
    }

    // A link in a heading is matched by what it shows, as GitHub matches it
    void goToHeadingMatchesAHeadingWithALink()
    {
        QWidget owner{};
        auto* editor = editorWith_(
            owner,
            u"intro\n## See [the notes](notes.md \"Notes\")"_s,
            Syntax_::Markdown);

        editor->goToHeading(u"see-the-notes"_s);
        QCOMPARE(editor->textCursor().blockNumber(), 1);
    }

    // Typing a fence makes the lines below it code at once
    void typingAFenceStopsCheckingTheLinesBelow()
    {
        QWidget owner{};
        auto* editor =
            editorWith_(owner, u"one\nint mian"_s, Syntax_::Markdown);

        QVERIFY(checks_(*editor, u"mian"_s));

        QTextCursor cursor(editor->document());
        cursor.insertText(u"```\n"_s);

        QVERIFY(!checks_(*editor, u"mian"_s));
    }

    // A step per notch, either way; parts of a notch add up to one, and a
    // turn without Ctrl asks for nothing
    void ctrlWheelStepsTheFontSizePerNotch()
    {
        QWidget owner{};
        auto* editor = editorWith_(owner, u"text"_s, Syntax_::Plain);
        QSignalSpy spy(editor, &TextEditor::fontSizeStepped);

        turnWheel_(*editor, 120, true);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), 1);

        turnWheel_(*editor, -240, true);
        QCOMPARE(spy.count(), 2);
        QCOMPARE(spy.at(1).at(0).toInt(), -2);

        turnWheel_(*editor, 60, true);
        QCOMPARE(spy.count(), 2);
        turnWheel_(*editor, 60, true);
        QCOMPARE(spy.count(), 3);
        QCOMPARE(spy.at(2).at(0).toInt(), 1);

        turnWheel_(*editor, 120, false);
        QCOMPARE(spy.count(), 3);
    }

    // Whatever fraction of a pixel the text ends on, so at many lengths and
    // sizes
    void theLineHighlightHasNoGapWhereTheTextEnds()
    {
        QWidget owner{};
        auto* editor = editorWithBand_(owner, QString{});
        auto text = u"The quick brown fox jumps over the lazy dog, again"_s;

        for (auto size : { 10.0, 11.0, 12.0, 13.0, 14.0 }) {
            auto font = editor->font();
            font.setPointSizeF(size);
            editor->setFont(font);

            for (auto length = 0; length <= text.size(); ++length) {
                editor->document()->setPlainText(text.left(length));
                QVERIFY2(
                    bandIsWhole_(*editor),
                    qPrintable(
                        u"%1 characters at %2 points"_s.arg(length).arg(size)));
            }
        }
    }

    // The row, not the whole paragraph where it wraps
    void theLineHighlightIsOnTheCaretsRowAlone()
    {
        QWidget owner{};
        auto wrapped = u"word "_s.repeated(60);
        auto* editor = editorWithBand_(owner, u"one\n"_s + wrapped);
        auto wrapped_end = editor->document()->characterCount() - 1;

        editor->moveCursor(QTextCursor::Start);
        QVERIFY(bandIsAt_(*editor, 0));
        QVERIFY(!bandIsAt_(*editor, 4));

        editor->moveCursor(QTextCursor::End);
        QVERIFY(bandIsAt_(*editor, wrapped_end));
        QVERIFY(!bandIsAt_(*editor, 0));
        QVERIFY(!bandIsAt_(*editor, 4));

        editor->setLineHighlight(false);
        QVERIFY(!bandIsAt_(*editor, wrapped_end));
    }

    // As when a window opens with the caret where it was left: the paint comes
    // before focus does, and nothing has measured the caret's paragraph yet
    void theLineHighlightIsInTheFirstPaint()
    {
        QWidget owner{};
        auto* editor = editorWithBand_(owner, u"line\n"_s.repeated(200));

        QTextCursor cursor(editor->document()->findBlockByNumber(4));
        editor->setTextCursor(cursor);

        // Lays the text out again, as a new width does when a window opens
        editor->resize(500, 200);

        QVERIFY(bandIsAt_(*editor, cursor.position()));
    }
};

QTEST_MAIN(TextEditorTest)
#include "TextEditorTest.moc"
