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

#include <QCoreApplication>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>
#include <QWheelEvent>
#include <QWidget>

#include "views/text/TextEditor.h"

using namespace Qt::StringLiterals;
using Fernanda::TextEditor;

// Which words the text editor checks the spelling of
// (views/text/TextEditor.h): in any text, not those in a web address, and in
// styled Markdown, not those in code or a link's destination, which are found
// from the lines' syntax and the state the highlighter leaves on each block.
// And how the wheel turned with Ctrl held asks for the font size to step.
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
};

QTEST_MAIN(TextEditorTest)
#include "TextEditorTest.moc"
