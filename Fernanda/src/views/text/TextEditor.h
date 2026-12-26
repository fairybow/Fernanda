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

#pragma once

#include <algorithm>
#include <optional>

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QChar>
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetricsF>
#include <QFrame>
#include <QGuiApplication>
#include <QHideEvent>
#include <QKeyEvent>
#include <QList>
#include <QMargins>
#include <QMimeData>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPlainTextDocumentLayout>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QResizeEvent>
#include <QShowEvent>
#include <QString>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextLine>
#include <QWheelEvent>
#include <QWidget>
#include <QtMath>
#include <QtMinMax>

#include <Coco/Debug.h>

#include "core/spell/Misspelling.h"
#include "core/spell/SpellChecker.h"
#include "core/spell/SpellWords.h"
#include "core/spell/WordList.h"
#include "views/ViewConstants.h"
#include "views/text/MarkdownLinks.h"
#include "views/text/MarkdownSyntax.h"
#include "views/text/SelectionHandles.h"
#include "views/text/TextHighlighter.h"
#include "views/text/TextSearch.h"
#include "views/text/TypingHelpers.h"
#include "views/text/WebAddress.h"

namespace Fernanda {

class TextEditor;

namespace Internal {

// The strip the line numbers are drawn in: a child of the editor, sitting
// in the left viewport margin the editor reserves for it. It only forwards
// its paint event — the editor does the drawing, since the block geometry
// it needs is protected on QPlainTextEdit. Defined below TextEditor, which
// it has to see whole
class LineNumberArea_ : public QWidget
{
public:
    explicit LineNumberArea_(TextEditor* parentTextEditor);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    TextEditor* editor_;
};

} // namespace Internal

// The text editor widget TextFileView holds: a QPlainTextEdit with an optional
// line-number gutter, a left/right margin, and a tab width in spaces. A
// subclass because the gutter needs QPlainTextEdit's protected block geometry
// and setViewportMargins, as in Qt's Code Editor example. Each setter returns
// early when nothing changed, so TextFileView::applyConfig can hand over the
// whole config on any change.
//
// Line numbers count hard lines (QTextBlocks), as the status bar does. Unlike
// the example: block tops are summed as qreal, never rounded, which would drift
// the numbers off their lines; each number sits on its block's first baseline;
// digits are tabular, so they line up in a proportional face; the width is
// recomputed on FontChange; and the gutter never narrows below
// LINE_NUMBER_MIN_DIGITS, since each widening rewraps the document.
//
// The margin, a percentage of the width per side, is viewport margin between
// the gutter and the text. Those strips are the editor's own surface, so the
// editor fills itself with the viewport's background, and a click there
// doesn't reach the text.
//
// The text is styled in place, as Markdown or as Fountain, by a TextHighlighter
// owned by the editor's document, its syntax switched but the highlighter never
// removed (setSyntax).
//
// The current-line highlight is a band under the caret's visual row
// (paintLineHighlight_). A double-click on whitespace selects the run under the
// mouse. Misspelled words in view get a wavy underline (paintMisspellings_),
// looked up at each paint, with nothing stored; which words are checked is
// isSpellCheckedIn_'s. SelectionHandles are painted after the text and offered
// each mouse event first; TypingHelpers get each key press first, and hear when
// the caret moves.
//
// In styled Markdown, Ctrl+click on a link (Cmd+click on macOS) reports its
// destination (linkActivated), and the pointer is a hand over a link while
// Ctrl is held, wherever focus is. What a destination leads to is the view's.
// The editor alone sets the viewport's pointer (updatePointer_).
//
// See docs/Architecture.md, "The text editor".
class TextEditor : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit TextEditor(QWidget* parentTextFileView)
        : QPlainTextEdit(parentTextFileView)
    {
        setup_();
    }

    // Lets go of the link hand (setHand_)
    ~TextEditor() override
    {
        TRACER;
        setHand_(false);
    }

    // A document for this editor to show, with Qt's plain-text layout and the
    // margin the selection handles need (TEXT_DOCUMENT_MARGIN). Owned by the
    // editor; the caller shares it with the buffer, then sets it.
    //
    // Its formatting is all set here, before the buffer shares it
    // (PrimeDocument::registerView). Qt reports a change to a document's
    // format, such as its margin, as a change to all its text, and a shared
    // document's changes are edits to the file.
    //
    // The highlighter is made here too, owned by the document, since detaching
    // it would be reported the same way (see TextHighlighter)
    [[nodiscard]] QTextDocument* buildDocument()
    {
        auto* document = new QTextDocument(this);
        document->setDocumentLayout(new QPlainTextDocumentLayout(document));
        document->setDocumentMargin(TEXT_DOCUMENT_MARGIN);

        highlighter_ = new TextHighlighter(document);
        highlighter_->setLook(font(), palette());

        return document;
    }

    // Plain until a document is built
    [[nodiscard]] TextHighlighter::Syntax syntax() const noexcept
    {
        return highlighter_ ? highlighter_->syntax()
                            : TextHighlighter::Syntax::Plain;
    }

    // Style the text as Markdown or Fountain, or show it plain. Returns early
    // when unchanged, as the others do. This and the two setters after it do
    // nothing before a document is built
    void setSyntax(TextHighlighter::Syntax syntax)
    {
        if (!highlighter_ || syntax == highlighter_->syntax()) {
            return;
        }

        highlighter_->setSyntax(syntax);

        // Links come and go with Markdown's styling, so the pointer follows
        refreshPointer_();
    }

    void setMarkdownLargeHeadings(bool large)
    {
        if (highlighter_) {
            highlighter_->setLargeHeadings(large);
        }
    }

    void setAccentColor(bool colored)
    {
        if (highlighter_) {
            highlighter_->setAccentColor(colored);
        }
    }

    void setMarkupOpacity(int percent)
    {
        if (highlighter_) {
            highlighter_->setMarkupOpacity(percent);
        }
    }

    [[nodiscard]] bool lineNumbers() const noexcept { return lineNumbers_; }

    void setLineNumbers(bool shown)
    {
        if (shown == lineNumbers_) {
            return;
        }

        lineNumbers_ = shown;
        lineNumberArea_->setVisible(shown);
        updateViewportMargins_();
    }

    // On: wrap to the editor's width (at a word boundary, or anywhere in a
    // word wider than the view — QPlainTextEdit's default word wrap mode,
    // left as it is). Off: no wrapping, and a horizontal scrollbar. The base
    // setter returns early when unchanged
    void setWrapLines(bool wrapped)
    {
        setLineWrapMode(
            wrapped ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    }

    // Percent of the editor's width kept clear on each side of the text
    [[nodiscard]] int leftRightMargin() const noexcept
    {
        return leftRightMargin_;
    }

    void setLeftRightMargin(int percent)
    {
        if (percent == leftRightMargin_) {
            return;
        }

        leftRightMargin_ = percent;
        updateViewportMargins_();
    }

    // How wide a tab is, in spaces of the editor's font
    [[nodiscard]] int tabWidth() const noexcept { return tabWidth_; }

    void setTabWidth(int spaces)
    {
        if (spaces == tabWidth_) {
            return;
        }

        tabWidth_ = spaces;
        updateTabStopDistance_();
    }

    [[nodiscard]] bool lineHighlight() const noexcept { return lineHighlight_; }

    void setLineHighlight(bool shown)
    {
        if (shown == lineHighlight_) {
            return;
        }

        lineHighlight_ = shown;
        viewport()->update();
    }

    // What a search found, to tint (paintSearchMatches_). An empty list
    // clears the tint. The list is in document order, as TextSearch::findAll
    // gives it
    void setSearchMatches(const QList<TextSearch::Match>& matches)
    {
        searchMatches_ = matches;
        viewport()->update();
    }

    // The dictionary misspellings are judged by, or nullptr to mark none.
    // Borrowed
    void setSpellChecker(SpellChecker* borrowedSpellChecker)
    {
        if (borrowedSpellChecker == spellChecker_) {
            return;
        }

        spellChecker_ = borrowedSpellChecker;
        viewport()->update();
    }

    [[nodiscard]] SpellChecker* spellChecker() const noexcept
    {
        return spellChecker_;
    }

    // Words to take as correctly spelled whatever the checker says
    void setAcceptedWords(const WordList& words)
    {
        acceptedWords_ = words;

        if (spellChecker_) {
            viewport()->update();
        }
    }

    // False whenever no checker is set
    [[nodiscard]] bool isMisspelled(const QString& word) const
    {
        return spellChecker_ &&
               Misspelling::isMisspelled(*spellChecker_, acceptedWords_, word);
    }

    // Whether the word a cursor selects is checked at all (isSpellCheckedIn_)
    [[nodiscard]] bool isSpellChecked(const QTextCursor& word) const
    {
        auto block = word.block();

        return isSpellCheckedIn_(
            block,
            WebAddress::find(block.text()),
            word.selectionStart() - block.position(),
            word.selectionEnd() - word.selectionStart());
    }

    // A cursor selecting the word (SpellWords::find) at a viewport position,
    // or one with no selection when there is no word there. The position is
    // in the word when it is between two of its characters or at either end
    [[nodiscard]] QTextCursor wordAt(const QPoint& viewportPosition) const
    {
        auto cursor = cursorForPosition(viewportPosition);
        auto block = cursor.block();
        auto in_block = cursor.position() - block.position();

        for (const auto& word : SpellWords::find(block.text())) {
            if (in_block >= word.start &&
                in_block <= word.start + word.length) {
                cursor.setPosition(block.position() + word.start);
                cursor.setPosition(
                    block.position() + word.start + word.length,
                    QTextCursor::KeepAnchor);
                break;
            }
        }

        return cursor;
    }

    [[nodiscard]] bool doubleClickWhitespace() const noexcept
    {
        return doubleClickWhitespace_;
    }

    // Read at the next double-click; there is nothing to update now
    void setDoubleClickWhitespace(bool enabled)
    {
        doubleClickWhitespace_ = enabled;
    }

    [[nodiscard]] bool selectionHandles() const noexcept
    {
        return selectionHandles_.isEnabled();
    }

    // Returns early when unchanged, as the others do
    void setSelectionHandles(bool shown)
    {
        if (shown == selectionHandles_.isEnabled()) {
            return;
        }

        selectionHandles_.setEnabled(shown);
        refreshPointer_();
    }

    [[nodiscard]] bool autoPairs() const noexcept
    {
        return typingHelpers_.autoPairs();
    }

    // Returns early when unchanged, as the others do
    void setAutoPairs(bool enabled) { typingHelpers_.setAutoPairs(enabled); }

    [[nodiscard]] bool barging() const noexcept
    {
        return typingHelpers_.barging();
    }

    // Returns early when unchanged, as the others do
    void setBarging(bool enabled) { typingHelpers_.setBarging(enabled); }

    // The destination, as written, of the link under a point in the
    // viewport, while styling is on. The character under the point must be
    // in the link, so a point past a line's end is under none. An image in a
    // link's text is under the link
    [[nodiscard]] std::optional<QString>
    linkDestinationAt(const QPoint& viewportPosition) const
    {
        auto character = characterAt_(viewportPosition);
        if (character.isNull()) {
            return std::nullopt;
        }

        auto block = character.block();
        const auto* line = TextHighlighter::markdownLineOf(block);
        if (!line) {
            return std::nullopt;
        }

        auto at = character.positionInBlock();

        for (const auto& link : line->links) {
            if (at >= link.start && at < link.start + link.length) {
                return block.text().mid(
                    link.destinationStart,
                    link.destinationLength);
            }
        }

        return std::nullopt;
    }

    // Put the caret at the first heading whose text matches slug
    // (MarkdownLinks::headingSlug, headingText) and bring it into view.
    // Nothing moves when none does or styling is off
    void goToHeading(const QString& slug)
    {
        for (auto block = document()->begin(); block.isValid();
             block = block.next()) {
            const auto* line = TextHighlighter::markdownLineOf(block);
            if (!line || line->headingLevel == 0) {
                continue;
            }

            if (MarkdownLinks::headingSlug(
                    MarkdownLinks::headingText(block.text(), *line)) == slug) {
                setTextCursor(QTextCursor(block));
                centerCursor();
                return;
            }
        }
    }

signals:
    // A link was Ctrl+clicked (Cmd+clicked on macOS), with Shift held for a
    // new tab
    void linkActivated(const QString& destination, bool newTab);

    // The wheel turned with Ctrl held (Cmd on macOS): steps notches, positive
    // away from the user, for the text to grow by
    void fontSizeStepped(int steps);

protected:
    // What a copy, a cut, or a drag of the selection carries: the selected
    // text exactly as stored, as plain text only, with paragraph breaks as
    // '\n' as in a saved file. Qt's own rewrites a no-break space as a space
    // and U+2028 as a line break, and adds rich formats that carry the
    // editor's font into whatever the text is pasted into
    QMimeData* createMimeDataFromSelection() const override
    {
        auto text = textCursor().selectedText();
        text.replace(QChar::ParagraphSeparator, QChar(u'\n'));

        auto* data = new QMimeData;
        data->setText(text);

        return data;
    }

    // The base applies a new font to the document; the gutter's width and the
    // tab width are measured in that font, so they follow. The Markdown formats
    // are built from the font and the palette
    void changeEvent(QEvent* event) override
    {
        QPlainTextEdit::changeEvent(event);

        if (event->type() == QEvent::FontChange) {
            updateViewportMargins_();
            updateTabStopDistance_();
            updateHighlighterLook_();
        } else if (event->type() == QEvent::PaletteChange) {
            updateHighlighterLook_();
        }
    }

    // The Markdown panels and the line highlight are drawn under the text, so
    // before it, the highlight over the panels, and the search tint, the
    // spelling underlines, and the selection handles over it, so after. This is
    // the viewport's paint event (QAbstractScrollArea hands those here). Each
    // painter is finished before the next begins
    void paintEvent(QPaintEvent* event) override
    {
        paintMarkdownPanels_();
        paintLineHighlight_();
        QPlainTextEdit::paintEvent(event);
        paintSearchMatches_(event);
        paintMisspellings_(event);
        selectionHandles_.paint();
    }

    // The typing helpers get each key press first, and one they take goes no
    // further: the base would type the character a second time
    void keyPressEvent(QKeyEvent* event) override
    {
        if (typingHelpers_.keyPress(event)) {
            event->accept();
            return;
        }

        QPlainTextEdit::keyPressEvent(event);
    }

    // With Ctrl held, the wheel steps the font size rather than scrolling, read
    // or not: Qt's own zoom of read-only text would change one view's size
    // until the vault's font is next applied. A notch is 120 units of the
    // wheel's angle; a trackpad or free-spinning wheel sends smaller ones, so
    // they're added up (wheelRemainder_) and one step is taken per notch's
    // worth. A turn the other way starts the sum again
    void wheelEvent(QWheelEvent* event) override
    {
        if (!event->modifiers().testFlag(Qt::ControlModifier)) {
            wheelRemainder_ = 0;
            QPlainTextEdit::wheelEvent(event);
            return;
        }

        event->accept();

        auto delta = event->angleDelta().y();
        if ((delta > 0 && wheelRemainder_ < 0) ||
            (delta < 0 && wheelRemainder_ > 0)) {
            wheelRemainder_ = 0;
        }

        wheelRemainder_ += delta;
        auto steps = wheelRemainder_ / WHEEL_NOTCH_;
        wheelRemainder_ %= WHEEL_NOTCH_;

        if (steps != 0) {
            emit fontSizeStepped(steps);
        }
    }

    // A Ctrl+click on a link is taken first, and placing the caret is left
    // undone. Then the selection handles get each mouse event, and one they
    // take goes no further: a press on a handle must not also place the
    // caret. Every mouse event sets the pointer, after the handles have seen
    // it
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton &&
            event->modifiers().testFlag(Qt::ControlModifier)) {
            if (auto destination =
                    linkDestinationAt(event->position().toPoint())) {
                event->accept();
                emit linkActivated(
                    *destination,
                    event->modifiers().testFlag(Qt::ShiftModifier));

                // A heading link scrolls other text under the pointer
                refreshPointer_();
                return;
            }
        }

        auto taken = selectionHandles_.mousePress(event);
        updatePointer_(event);

        if (taken) {
            event->accept();
            return;
        }

        QPlainTextEdit::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        auto taken = selectionHandles_.mouseMove(event);
        updatePointer_(event);

        if (taken) {
            event->accept();
            return;
        }

        QPlainTextEdit::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        auto taken = selectionHandles_.mouseRelease(event);
        updatePointer_(event);

        if (taken) {
            event->accept();
            return;
        }

        QPlainTextEdit::mouseReleaseEvent(event);
    }

    // While shown, the editor watches the application's events (eventFilter):
    // Ctrl changes the pointer over a link wherever focus is
    void showEvent(QShowEvent* event) override
    {
        QPlainTextEdit::showEvent(event);
        QCoreApplication::instance()->installEventFilter(this);
        refreshPointer_();
    }

    // Lets go of the link hand (setHand_)
    void hideEvent(QHideEvent* event) override
    {
        QCoreApplication::instance()->removeEventFilter(this);
        setHand_(false);
        QPlainTextEdit::hideEvent(event);
    }

    // Ctrl pressed or released anywhere, and, while the link hand is up, the
    // mouse moving anywhere, which may take it off the link. Nothing is taken
    bool eventFilter([[maybe_unused]] QObject* watched, QEvent* event) override
    {
        auto type = event->type();

        if (type == QEvent::KeyPress || type == QEvent::KeyRelease) {
            auto* key_event = static_cast<QKeyEvent*>(event);

            if (key_event->key() == Qt::Key_Control &&
                !key_event->isAutoRepeat()) {
                refreshPointer_(type == QEvent::KeyPress);
            }
        } else if (type == QEvent::MouseMove && handUp_) {
            refreshPointer_(
                static_cast<QMouseEvent*>(event)->modifiers().testFlag(
                    Qt::ControlModifier));
        } else if (type == QEvent::ApplicationDeactivate) {
            setHand_(false);
        }

        return false;
    }

    // Focus may come back with Ctrl held or released elsewhere
    void focusInEvent(QFocusEvent* event) override
    {
        QPlainTextEdit::focusInEvent(event);
        refreshPointer_();
    }

    // A double-click on a whitespace run selects it; anything else is Qt's
    // (word selection). The base never sees a click handled here, so it
    // doesn't start its own word-by-word drag or count toward a triple-click.
    // Either way, the selection handles wait for the release
    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        selectionHandles_.mouseDoubleClick(event);

        if (doubleClickWhitespace_ && event->button() == Qt::LeftButton &&
            selectWhitespaceRunAt_(event->position().toPoint())) {
            event->accept();
            return;
        }

        QPlainTextEdit::mouseDoubleClickEvent(event);
    }

    // QAbstractScrollArea hands its viewport's resize events here, and the
    // viewport resizes whenever the editor does. The text margin is a share
    // of the editor's width, so it is recomputed first, for the base to lay
    // the document out at the width that results; the gutter is as tall as
    // the viewport, so it follows too. Setting new margins resizes the
    // viewport again and re-enters this once, where the margins are already
    // right and nothing more is set
    void resizeEvent(QResizeEvent* event) override
    {
        updateViewportMargins_();
        QPlainTextEdit::resizeEvent(event);
    }

private:
    friend class Internal::LineNumberArea_;

    Internal::LineNumberArea_* lineNumberArea_ = nullptr;
    bool lineNumbers_ = false;
    int leftRightMargin_ = 0;

    // 0 until first set (TextFileView::applyConfig), which leaves Qt's own
    // tab stop distance in place
    int tabWidth_ = 0;

    bool lineHighlight_ = false;
    QList<TextSearch::Match> searchMatches_{};
    SpellChecker* spellChecker_ = nullptr;
    WordList acceptedWords_{};
    // The number of the block the caret was in when it last moved
    int caretBlock_ = 0;
    bool doubleClickWhitespace_ = false;
    // Made by buildDocument and owned by the document
    TextHighlighter* highlighter_ = nullptr;
    SelectionHandles selectionHandles_{ this };
    TypingHelpers typingHelpers_{ this };
    // Whether this editor has the link hand up (setHand_)
    bool handUp_ = false;

    // The wheel's angle for one notch, in eighths of a degree (QWheelEvent)
    static constexpr int WHEEL_NOTCH_ = 120;
    // Ctrl+wheel angle not yet a whole notch (wheelEvent)
    int wheelRemainder_ = 0;

    void setup_()
    {
        // The editor is the pane: nothing is drawn around it
        setFrameShape(QFrame::NoFrame);

        // The margins around the viewport are this widget's surface. Fill it
        // as the viewport fills itself, so the text margin reads as part of
        // the text area
        setBackgroundRole(viewport()->backgroundRole());
        setAutoFillBackground(true);

        lineNumberArea_ = new Internal::LineNumberArea_(this);
        lineNumberArea_->hide();

        // Moves with no button held change the pointer over a selection
        // handle and, with Ctrl, over a link
        viewport()->setMouseTracking(true);

        // A tenth, hundredth, thousandth line needs another digit
        connect(
            this,
            &QPlainTextEdit::blockCountChanged,
            this,
            &TextEditor::updateViewportMargins_);

        connect(
            this,
            &QPlainTextEdit::updateRequest,
            this,
            &TextEditor::onUpdateRequest_);

        connect(
            this,
            &QPlainTextEdit::cursorPositionChanged,
            this,
            &TextEditor::onCursorPositionChanged_);
    }

    // The editor's font with tabular numerals. Built on demand rather than
    // set on the gutter: a font set on a widget stops following its parent's,
    // and the gutter should always track the editor's
    [[nodiscard]] QFont lineNumberFont_() const
    {
        auto number_font = font();
        number_font.setFeature(QFont::Tag("tnum"), 1);
        return number_font;
    }

    // Padding, then room for the last line's number (or MIN_DIGITS, if that
    // is wider). 0 while line numbers are off, which removes the margin.
    // Measured as a string, not a QChar: only shaped text has the font's
    // features applied
    [[nodiscard]] int lineNumberAreaWidth_() const
    {
        if (!lineNumbers_) {
            return 0;
        }

        auto digits = 1;

        for (auto count = qMax(1, blockCount()); count >= 10; count /= 10) {
            ++digits;
        }

        digits = qMax(digits, LINE_NUMBER_MIN_DIGITS);

        QFontMetricsF metrics(lineNumberFont_());
        auto numbers_width =
            metrics.horizontalAdvance(QString(digits, QChar(u'9')));

        return LINE_NUMBER_LEFT_PADDING + qCeil(numbers_width) +
               LINE_NUMBER_RIGHT_PADDING;
    }

    // The text margin on each side, in pixels: its share of the editor's
    // whole width (not the viewport's, which the margin itself narrows)
    [[nodiscard]] int textMargin_() const
    {
        return width() * leftRightMargin_ / 100;
    }

    // The one place the viewport's margins are set: the gutter's width plus
    // the text margin on the left, the text margin on the right, and the
    // padding that keeps the text off the pane's edges on both. The padding is
    // split between the document's margin, inside the viewport, where the
    // selection handles need room (TEXT_DOCUMENT_MARGIN, set by
    // buildDocument), and the viewport's margins, outside it. Set only when
    // they differ, since setting them lays the viewport out again (see
    // resizeEvent)
    void updateViewportMargins_()
    {
        auto text_margin =
            textMargin_() + TEXT_SIDE_PADDING - TEXT_DOCUMENT_MARGIN;
        QMargins margins(
            lineNumberAreaWidth_() + text_margin,
            0,
            text_margin,
            0);

        if (margins != viewportMargins()) {
            setViewportMargins(margins);
        }

        layoutLineNumberArea_();
    }

    // The character under a point in the viewport, as a cursor just before
    // it, or a null cursor if the point is past a line's end or off the text
    [[nodiscard]] QTextCursor characterAt_(const QPoint& viewportPosition) const
    {
        auto block = cursorForPosition(viewportPosition).block();
        if (!block.isValid()) {
            return {};
        }

        auto geometry =
            blockBoundingGeometry(block).translated(contentOffset());
        auto local = QPointF(viewportPosition) - geometry.topLeft();
        const auto* layout = block.layout();

        for (auto i = 0; i < layout->lineCount(); ++i) {
            auto text_line = layout->lineAt(i);

            if (local.y() < text_line.y() ||
                local.y() >= text_line.y() + text_line.height()) {
                continue;
            }

            if (local.x() < text_line.x() ||
                local.x() >= text_line.x() + text_line.naturalTextWidth()) {
                return {};
            }

            QTextCursor cursor(block);
            cursor.setPosition(
                block.position() +
                text_line.xToCursor(local.x(), QTextLine::CursorOnCharacter));
            return cursor;
        }

        return {};
    }

    // The one place the pointer over the text is decided: a closed hand
    // dragging a selection handle, an open hand over one, a pointing hand over
    // a link while Ctrl is held, and the text area's I-beam otherwise. The
    // link hand is the application's override pointer (setHand_), and the
    // rest the viewport's own (updateViewportPointer_). The link is only
    // looked for while Ctrl is held
    void updatePointer_(const QPoint& viewportPosition, bool ctrlHeld)
    {
        setHand_(
            ctrlHeld && !selectionHandles_.isDragging() &&
            !selectionHandles_.isHovering() &&
            viewport()->rect().contains(viewportPosition) &&
            linkDestinationAt(viewportPosition).has_value());

        updateViewportPointer_();
    }

    // The viewport's own pointer, from the selection handles' state: a closed
    // hand dragging, an open hand hovering, and the I-beam otherwise. Compared
    // with the one set, not a remembered one
    void updateViewportPointer_()
    {
        auto shape = selectionHandles_.isDragging()   ? Qt::ClosedHandCursor
                     : selectionHandles_.isHovering() ? Qt::OpenHandCursor
                                                      : Qt::IBeamCursor;

        if (viewport()->cursor().shape() != shape) {
            viewport()->setCursor(shape);
        }
    }

    // The link hand, as the application's override pointer, pushed once and
    // popped once on any way out (hidden, destroyed, the app left).
    //
    // The viewport's own pointer won't do. Qt shows a widget's pointer only
    // while it believes the mouse is in that widget, and it loses track when a
    // widget under a pressed mouse is replaced, as following a link does: Enter
    // and Leave stop coming, and the old widget's pointer stays on screen. For
    // the same reason, refreshPointer_ asks where the pointer is.
    //
    // Override pointers are a stack, and a pop takes whichever is on top.
    // Nothing else may push one while the hand can be up, or lowering the hand
    // would remove that one instead
    void setHand_(bool up)
    {
        if (up == handUp_) {
            return;
        }

        handUp_ = up;

        if (up) {
            QGuiApplication::setOverrideCursor(Qt::PointingHandCursor);
        } else {
            QGuiApplication::restoreOverrideCursor();
        }
    }

    // A mouse event carries the keys held, and a link only counts with no
    // button held
    void updatePointer_(const QMouseEvent* event)
    {
        updatePointer_(
            event->position().toPoint(),
            event->buttons() == Qt::NoButton &&
                event->modifiers().testFlag(Qt::ControlModifier));
    }

    // From where the pointer is now, when no mouse event on this editor says.
    // Over this editor's text means this viewport is the widget at that spot
    // on screen, which a window or pane above it would be instead. Elsewhere,
    // the link hand comes down, and the viewport's own pointer is set for when
    // the mouse returns, so a hand left from handles since turned off is gone
    void refreshPointer_(bool ctrlHeld)
    {
        auto position = QCursor::pos();

        if (QApplication::widgetAt(position) != viewport()) {
            setHand_(false);
            updateViewportPointer_();
            return;
        }

        updatePointer_(viewport()->mapFromGlobal(position), ctrlHeld);
    }

    // With the keys held now, asked of the system
    void refreshPointer_()
    {
        refreshPointer_(
            QGuiApplication::queryKeyboardModifiers().testFlag(
                Qt::ControlModifier));
    }

    // Which panel a block sits on (paintMarkdownPanels_), if any
    enum class Panel_
    {
        None,
        Code,
        Quote,
    };

    [[nodiscard]] static Panel_ panelOf_(const MarkdownSyntax::Line& line)
    {
        if (line.codeBlock) {
            return Panel_::Code;
        }

        return line.quote ? Panel_::Quote : Panel_::None;
    }

    [[nodiscard]] Panel_ panelOf_(const QTextBlock& block) const
    {
        if (!block.isValid() || !block.isVisible()) {
            return Panel_::None;
        }

        const auto* line = TextHighlighter::markdownLineOf(block);
        return line ? panelOf_(*line) : Panel_::None;
    }

    // Whether a word in a block is checked. A web address's words aren't, in
    // any text. The rest goes by the syntax the block is styled as: in
    // Markdown, words in code or a link's destination aren't prose; in a
    // screenplay, nor are a scene heading's prefix, a scene number, or a cue.
    // addresses is the block's text's (WebAddress::find), found once for all
    // its words
    [[nodiscard]] static bool isSpellCheckedIn_(
        const QTextBlock& block,
        const QList<WebAddress::Range>& addresses,
        qsizetype start,
        qsizetype length)
    {
        if (WebAddress::overlaps(addresses, start, length)) {
            return false;
        }

        if (const auto* markdown = TextHighlighter::markdownLineOf(block)) {
            return MarkdownSyntax::isSpellChecked(*markdown, start, length);
        }

        if (const auto* fountain = TextHighlighter::fountainLineOf(block)) {
            return FountainSyntax::isSpellChecked(*fountain, start, length);
        }

        return true;
    }

    // A faint rounded panel behind each fenced code block, quote, and stretch
    // of inline code, while styling is on. A run of lines on the same kind of
    // block panel shares one, and inline code's covers its backticks, one panel
    // to each line the code wraps onto.
    //
    // Every block in view is walked, not only those in the paint's rectangle,
    // and a block panel that goes on past the view is drawn past its edge, so a
    // panel is rounded only at its real ends
    void paintMarkdownPanels_()
    {
        if (syntax() != TextHighlighter::Syntax::Markdown) {
            return;
        }

        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);

        auto color = palette().color(MARKDOWN_PANEL_ROLE);
        color.setAlpha(MARKDOWN_PANEL_ALPHA);
        painter.setBrush(color);

        auto run = Panel_::None;
        QRectF run_rect{};

        auto finish_run = [&] {
            if (run != Panel_::None) {
                drawPanel_(painter, run_rect);
            }

            run = Panel_::None;
        };

        auto block = firstVisibleBlock();
        auto offset = contentOffset();
        qreal view_height = viewport()->height();
        auto first = true;

        while (block.isValid()) {
            auto geometry = blockBoundingGeometry(block).translated(offset);
            if (geometry.top() > view_height) {
                break;
            }

            const auto* line = block.isVisible()
                                   ? TextHighlighter::markdownLineOf(block)
                                   : nullptr;
            auto panel = line ? panelOf_(*line) : Panel_::None;

            if (panel != run) {
                finish_run();

                if (panel != Panel_::None) {
                    run = panel;
                    run_rect = geometry;

                    if (first && panelOf_(block.previous()) == panel) {
                        run_rect.setTop(
                            qMin(geometry.top(), 0.0) - MARKDOWN_PANEL_RADIUS);
                    }
                }
            } else if (run != Panel_::None) {
                run_rect.setBottom(geometry.bottom());
            }

            if (line && !line->codeBlock) {
                paintInlineCodePanels_(painter, block, *line, geometry);
            }

            first = false;
            block = block.next();
        }

        // Stopped below the view with a panel still going: what follows may
        // carry it on
        if (run != Panel_::None && block.isValid()) {
            run_rect.setBottom(
                qMax(run_rect.bottom(), view_height) + MARKDOWN_PANEL_RADIUS);
        }

        finish_run();
    }

    // One panel for each stretch of inline code in a block, on each line it
    // reaches. geometry is the block's, in viewport coordinates
    void paintInlineCodePanels_(
        QPainter& painter,
        const QTextBlock& block,
        const MarkdownSyntax::Line& line,
        const QRectF& geometry) const
    {
        const auto* layout = block.layout();

        for (const auto& span : line.spans) {
            if (span.kind != MarkdownSyntax::Kind::Code) {
                continue;
            }

            auto start = static_cast<int>(span.start);
            auto end = static_cast<int>(span.start + span.length);
            auto text_line = layout->lineForTextPosition(start);

            while (text_line.isValid() && text_line.textStart() < end) {
                auto line_end = text_line.textStart() + text_line.textLength();
                auto left =
                    text_line.cursorToX(qMax(start, text_line.textStart()));
                auto right = text_line.cursorToX(qMin(end, line_end));

                drawPanel_(
                    painter,
                    QRectF(
                        geometry.left() + left,
                        geometry.top() + text_line.y(),
                        right - left,
                        text_line.height()));

                text_line = layout->lineAt(text_line.lineNumber() + 1);
            }
        }
    }

    static void drawPanel_(QPainter& painter, const QRectF& rect)
    {
        painter.drawRoundedRect(
            rect,
            MARKDOWN_PANEL_RADIUS,
            MARKDOWN_PANEL_RADIUS);
    }

    // The highlighter's formats are built from the editor's font and palette
    void updateHighlighterLook_()
    {
        if (highlighter_) {
            highlighter_->setLook(font(), palette());
        }
    }

    // tabWidth_ spaces, measured in the editor's font
    void updateTabStopDistance_()
    {
        if (tabWidth_ <= 0) {
            return;
        }

        QFontMetricsF metrics(font());
        setTabStopDistance(tabWidth_ * metrics.horizontalAdvance(QChar(u' ')));
    }

    // The current-line band: one rectangle across the row the caret is on, from
    // the document's left margin to its right. Its right end leaves room for
    // the caret after the longest text, where Qt also stops painting
    // (QPlainTextEdit::paintEvent).
    //
    // Not Qt's own full-width extra selection, which is painted in two pieces,
    // behind the text and after it. Their edges are worked out separately, and
    // don't always meet, which leaves a hairline gap where the text ends.
    //
    // Walks the visible blocks to the caret's, as updateBlocks_ does, and so
    // never measures a block out of view
    void paintLineHighlight_()
    {
        if (!lineHighlight_) {
            return;
        }

        auto cursor = textCursor();
        auto block = firstVisibleBlock();
        auto geometry =
            blockBoundingGeometry(block).translated(contentOffset());
        auto left = geometry.left();
        auto top = geometry.top();

        while (block.isValid() && block != cursor.block() &&
               top <= viewport()->height()) {
            top += blockBoundingRect(block).height();
            block = block.next();
        }

        if (block != cursor.block() || !block.isVisible()) {
            return;
        }

        // A block has no rows until something measures it. Before the editor
        // has focus, nothing else may have
        blockBoundingRect(block);

        auto line =
            block.layout()->lineForTextPosition(cursor.positionInBlock());

        if (!line.isValid()) {
            return;
        }

        auto width = qMax<qreal>(
            viewport()->width(),
            document()->documentLayout()->documentSize().width());
        auto right =
            left + width - document()->documentMargin() + cursorWidth();
        auto line_left = left + line.x();

        QPainter painter(viewport());
        painter.fillRect(
            QRectF(line_left, top + line.y(), right - line_left, line.height()),
            palette().color(LINE_HIGHLIGHT_ROLE));
    }

    // Tint each search match in view: a translucent rectangle over its text,
    // one for each line the match is on. The match that is the selection is
    // left alone, since the selection already marks it.
    //
    // Painted here and not given to the editor as extra selections. Painting
    // those costs more than in proportion to how many are in view, and a
    // single letter matches hundreds of times on a screen of prose. This costs
    // one rectangle per match.
    //
    // Walks the visible blocks top-down as paintLineNumberArea_ does. The
    // matches are in order, so the first in view is found by bisection and
    // each block takes its own from where the last one stopped
    void paintSearchMatches_(const QPaintEvent* event)
    {
        if (searchMatches_.isEmpty()) {
            return;
        }

        QPainter painter(viewport());

        auto tint = palette().color(SEARCH_MATCH_ROLE);
        tint.setAlphaF(static_cast<float>(SEARCH_MATCH_ALPHA));

        auto selection = textCursor();
        auto selection_start = selection.selectionStart();
        auto selection_length = selection.selectionEnd() - selection_start;

        auto block = firstVisibleBlock();
        auto offset = contentOffset();

        auto it = std::lower_bound(
            searchMatches_.cbegin(),
            searchMatches_.cend(),
            block.position(),
            [](const TextSearch::Match& match, int position) {
                return match.position < position;
            });

        while (block.isValid() && it != searchMatches_.cend()) {
            auto geometry = blockBoundingGeometry(block).translated(offset);
            if (geometry.top() > event->rect().bottom()) {
                break;
            }

            auto block_start = block.position();
            auto block_end = block_start + block.length();
            const auto* layout = block.layout();

            for (; it != searchMatches_.cend() && it->position < block_end;
                 ++it) {
                if (!block.isVisible() || (it->position == selection_start &&
                                           it->length == selection_length)) {
                    continue;
                }

                auto start = it->position - block_start;
                auto end = start + it->length;
                auto line = layout->lineForTextPosition(start);

                while (line.isValid() && line.textStart() < end) {
                    auto line_end = line.textStart() + line.textLength();
                    auto left = line.cursorToX(qMax(start, line.textStart()));
                    auto right = line.cursorToX(qMin(end, line_end));

                    painter.fillRect(
                        QRectF(
                            geometry.left() + left,
                            geometry.top() + line.y(),
                            right - left,
                            line.height()),
                        tint);

                    line = layout->lineAt(line.lineNumber() + 1);
                }
            }

            block = block.next();
        }
    }

    // Underline each misspelled word in view. Walks the visible blocks as
    // paintSearchMatches_ does, and finds each one's words afresh
    // (SpellWords::find); the checker has usually seen the word before and
    // answers from its cache.
    //
    // The word the caret is at the end of is left alone: it is most likely
    // still being typed, and half a word is nearly always a misspelling.
    //
    // A word is on one line unless it is wider than the view, and then each
    // line's part of it is underlined
    void paintMisspellings_(const QPaintEvent* event)
    {
        if (!spellChecker_) {
            return;
        }

        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(MISSPELLING_COLOR, MISSPELLING_WIDTH));

        auto caret = textCursor().position();
        auto offset = contentOffset();

        for (auto block = firstVisibleBlock(); block.isValid();
             block = block.next()) {
            auto geometry = blockBoundingGeometry(block).translated(offset);
            if (geometry.top() > event->rect().bottom()) {
                break;
            }

            if (!block.isVisible() || geometry.bottom() < event->rect().top()) {
                continue;
            }

            auto text = block.text();
            auto addresses = WebAddress::find(text);
            auto caret_in_block = caret - block.position();
            const auto* layout = block.layout();

            for (const auto& word : SpellWords::find(text)) {
                auto end = word.start + word.length;

                if (end == caret_in_block ||
                    !isSpellCheckedIn_(
                        block,
                        addresses,
                        word.start,
                        word.length) ||
                    !isMisspelled(text.mid(word.start, word.length))) {
                    continue;
                }

                auto line = layout->lineForTextPosition(word.start);

                while (line.isValid() && line.textStart() < end) {
                    auto line_end = line.textStart() + line.textLength();
                    auto left =
                        line.cursorToX(qMax(word.start, line.textStart()));
                    auto right = line.cursorToX(qMin(end, line_end));

                    painter.drawPath(wave_(
                        geometry.left() + left,
                        geometry.left() + right,
                        geometry.top() + line.y() + line.ascent() +
                            MISSPELLING_GAP));

                    line = layout->lineAt(line.lineNumber() + 1);
                }
            }
        }
    }

    // A zigzag from left to right about the height y, starting on a rise.
    // Antialiased at this size it reads as a wave
    [[nodiscard]] static QPainterPath wave_(qreal left, qreal right, qreal y)
    {
        QPainterPath path(QPointF(left, y + MISSPELLING_AMPLITUDE));
        auto rising = true;

        for (auto x = left + MISSPELLING_HALF_PERIOD; x < right;
             x += MISSPELLING_HALF_PERIOD) {
            path.lineTo(
                x,
                rising ? y - MISSPELLING_AMPLITUDE : y + MISSPELLING_AMPLITUDE);
            rising = !rising;
        }

        path.lineTo(
            right,
            rising ? y - MISSPELLING_AMPLITUDE : y + MISSPELLING_AMPLITUDE);

        return path;
    }

    // The line highlight (paintLineHighlight_) moves with the caret. So does
    // the one word spared an underline (paintMisspellings_). Qt repaints only
    // the caret's own rectangle on a move, which would leave the highlight
    // behind, the word the caret left unmarked, and the one it arrived at
    // marked. All are in the block the caret left or the one it is in now, so
    // those two are repainted and no more
    void onCursorPositionChanged_()
    {
        auto block_number = textCursor().blockNumber();

        if (lineHighlight_ || spellChecker_) {
            updateBlocks_(caretBlock_, block_number);
        }

        caretBlock_ = block_number;
        typingHelpers_.caretMoved();
    }

    // Repaint the rows of two blocks (or of one, given twice), where in view.
    // Walks the visible blocks as paintLineNumberArea_ does, and so never
    // measures a block out of view: asking Qt for the geometry of a distant
    // block lays out every block between it and the top of the view.
    //
    // Each rectangle reaches a little below its block, as far as an underline
    // on the block's last row does
    void updateBlocks_(int blockNumber, int otherBlockNumber)
    {
        auto reach =
            qCeil(MISSPELLING_GAP + MISSPELLING_AMPLITUDE + MISSPELLING_WIDTH);

        auto block = firstVisibleBlock();
        auto top =
            blockBoundingGeometry(block).translated(contentOffset()).top();

        while (block.isValid() && top <= viewport()->height()) {
            auto height = blockBoundingRect(block).height();
            auto number = block.blockNumber();

            if (number == blockNumber || number == otherBlockNumber) {
                viewport()->update(QRect(
                    0,
                    qFloor(top),
                    viewport()->width(),
                    qCeil(height) + reach + 1));
            }

            top += height;
            block = block.next();
        }
    }

    // Select the run of whitespace under a viewport position, and report
    // whether there was one to select. A single ordinary space doesn't count:
    // that is the gap between two words, and is left to Qt.
    //
    // cursorForPosition gives the nearest position BETWEEN characters, so the
    // character under the mouse is the one after it when the mouse is at or
    // right of the caret there, and the one before it otherwise. (Left-to-
    // right text only, like the gutter.) A run never crosses a line break, so
    // the paragraph's own text is all that's read; a click past the end of
    // the text lands on no character
    bool selectWhitespaceRunAt_(const QPoint& viewportPosition)
    {
        auto cursor = cursorForPosition(viewportPosition);
        auto block = cursor.block();
        auto text = block.text();

        auto index = static_cast<qsizetype>(cursor.positionInBlock());
        if (viewportPosition.x() < cursorRect(cursor).left()) {
            --index;
        }

        if (index < 0 || index >= text.size() || !text.at(index).isSpace()) {
            return false;
        }

        auto start = index;
        while (start > 0 && text.at(start - 1).isSpace()) {
            --start;
        }

        auto end = index + 1;
        while (end < text.size() && text.at(end).isSpace()) {
            ++end;
        }

        if (end - start == 1 && text.at(start) == QChar(u' ')) {
            return false;
        }

        cursor.setPosition(block.position() + static_cast<int>(start));
        cursor.setPosition(
            block.position() + static_cast<int>(end),
            QTextCursor::KeepAnchor);
        setTextCursor(cursor);

        return true;
    }

    // At the editor's left edge, in the margin kept for it (the text margin,
    // if any, lies between it and the viewport): the viewport's own top and
    // height, so a y in one is the same y in the other
    void layoutLineNumberArea_()
    {
        auto viewport_rect = viewport()->geometry();

        lineNumberArea_->setGeometry(
            contentsRect().left(),
            viewport_rect.top(),
            lineNumberAreaWidth_(),
            viewport_rect.height());
    }

    // The viewport scrolled by deltaY, or needs rect repainted: the gutter
    // does the same, so the numbers move and refresh with their lines
    void onUpdateRequest_(const QRect& rect, int deltaY)
    {
        if (!lineNumbers_) {
            return;
        }

        if (deltaY != 0) {
            lineNumberArea_->scroll(0, deltaY);
        } else {
            lineNumberArea_
                ->update(0, rect.y(), lineNumberArea_->width(), rect.height());
        }
    }

    void paintLineNumberArea_(QPaintEvent* event)
    {
        QPainter painter(lineNumberArea_);

        // The text area's background, so the gutter reads as part of it. The
        // viewport fills itself with its background role; do exactly that
        if (viewport()->autoFillBackground()) {
            painter.fillRect(
                event->rect(),
                viewport()->palette().brush(viewport()->backgroundRole()));
        }

        auto number_font = lineNumberFont_();
        QFontMetricsF metrics(number_font);

        painter.setFont(number_font);
        painter.setPen(lineNumberArea_->palette().color(LINE_NUMBER_ROLE));

        qreal right = lineNumberArea_->width() - LINE_NUMBER_RIGHT_PADDING;

        // Walk the visible blocks top-down in viewport coordinates, as
        // QPlainTextEdit's own paint does
        auto block = firstVisibleBlock();
        auto top =
            blockBoundingGeometry(block).translated(contentOffset()).top();

        while (block.isValid() && top <= event->rect().bottom()) {
            auto height = blockBoundingRect(block).height();

            if (block.isVisible() && top + height >= event->rect().top()) {
                auto first_line = block.layout()->lineAt(0);

                if (first_line.isValid()) {
                    auto number = QString::number(block.blockNumber() + 1);
                    auto baseline = top + first_line.y() + first_line.ascent();

                    painter.drawText(
                        QPointF(
                            right - metrics.horizontalAdvance(number),
                            baseline),
                        number);
                }
            }

            top += height;
            block = block.next();
        }
    }
};

namespace Internal {

inline LineNumberArea_::LineNumberArea_(TextEditor* parentTextEditor)
    : QWidget(parentTextEditor)
    , editor_(parentTextEditor)
{
}

inline void LineNumberArea_::paintEvent(QPaintEvent* event)
{
    editor_->paintLineNumberArea_(event);
}

} // namespace Internal

} // namespace Fernanda
