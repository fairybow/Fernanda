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

#include <optional>

#include <QAction>
#include <QChar>
#include <QClipboard>
#include <QDesktopServices>
#include <QEvent>
#include <QFont>
#include <QGuiApplication>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QList>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPoint>
#include <QScrollBar>
#include <QShowEvent>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <QtMinMax>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/WorkspaceKeys.h"
#include "core/files/FileTypes.h"
#include "core/spell/Misspelling.h"
#include "core/spell/SpellChecker.h"
#include "core/spell/WordList.h"
#include "core/vault/VaultConfig.h"
#include "models/text/TextFileModel.h"
#include "ui/widgets/MenuText.h"
#include "views/AbstractFileView.h"
#include "views/ViewConstants.h"
#include "views/text/FindBar.h"
#include "views/text/MarkdownLinks.h"
#include "views/text/TextEditor.h"
#include "views/text/TextSearch.h"

namespace Fernanda {

// A text editor over a TextFileModel. Owns its own QTextDocument so its layout
// (line wrapping) is independent of every other view on the same file; the
// model's prime keeps the documents in sync.
//
// Search: a FindBar across the top, hidden until asked for, over the matches
// TextSearch finds in this view's document. The match the search is on is the
// editor's selection; the rest are tinted by the editor. Replacing is done in
// this view's document, so it reaches the buffer as typing does. Nothing of a
// search is saved.
//
// Links in styled Markdown (TextEditor::linkActivated, and the context menu):
// a web address opens in the system's browser, a heading link moves to the
// heading in this file, and a file link goes to the window to open
// (fileLinkActivated), since a view doesn't know its vault. Others go nowhere.
//
// See docs/Architecture.md, "The prime document".
class TextFileView : public AbstractFileView
{
    Q_OBJECT

public:
    explicit TextFileView(TextFileModel* fileModel)
        : AbstractFileView(fileModel)
        , model_(fileModel)
    {
        setup_();
    }

    ~TextFileView() override { TRACER; }

    [[nodiscard]] QPlainTextEdit* editor() const noexcept { return editor_; }

    // This view's own document, the one its editor shows and edits: local to
    // the view, not the model's shared prime (PrimeDocument), which every view
    // of the file feeds. An edit or undo made here names it as its source
    // (TextFileModel::userEdited)
    [[nodiscard]] QTextDocument* localDocument() const noexcept
    {
        return editor_->document();
    }

    // --- Workspace persistence -----------------------------------------------

    // Per-view state: the caret offset and the scroll position (both axes) into
    // the opaque blob. The view owns its schema; the window layer never names
    // these keys. The scroll pair mirrors PdfFileView; the horizontal value is
    // 0 while the editor wraps lines (its helpers are private, below)
    void writeViewState(QJsonObject& state) const override
    {
        state[WorkspaceKeys::VIEW_CURSOR] = cursorPosition_();
        state[WorkspaceKeys::VIEW_SCROLL_X] = scrollX_();
        state[WorkspaceKeys::VIEW_SCROLL_Y] = scrollY_();
    }

    void readViewState(const QJsonObject& state) override
    {
        setCursorPosition_(state.value(WorkspaceKeys::VIEW_CURSOR).toInt(0));

        // Both axes ride one optional — applied together on the first show (see
        // showEvent), since the scrollbar ranges are only valid post-layout
        if (state.contains(WorkspaceKeys::VIEW_SCROLL_Y) ||
            state.contains(WorkspaceKeys::VIEW_SCROLL_X)) {
            pendingScroll_ =
                QPoint{ state.value(WorkspaceKeys::VIEW_SCROLL_X).toInt(0),
                        state.value(WorkspaceKeys::VIEW_SCROLL_Y).toInt(0) };
        }
    }

    // The fonts from the hosting vault's config (see
    // AbstractFileView::applyConfig): the text font, and Markdown's and
    // Fountain's, which differ from it only in family. Which one the view
    // shows, and whether it's styled, is chosen by the file's extension
    // (applyFontAndStyle_). The styling's own switches come first, so turning
    // it on styles the document once, with them.
    //
    // Then the editor's own settings, each of which returns early when
    // unchanged. The tab width follows the font, so it is set after it
    void applyConfig(const VaultConfig& config) override
    {
        textFont_ = QFont(config.textFontFamily(), config.textFontSize());
        textFont_.setBold(config.textFontBold());
        textFont_.setItalic(config.textFontItalic());

        markdownFont_ = textFont_;
        if (!config.markdownUsesTextFont()) {
            markdownFont_.setFamily(config.markdownFontFamily());
        }

        fountainFont_ = textFont_;
        if (!config.fountainUsesTextFont()) {
            fountainFont_.setFamily(config.fountainFontFamily());
        }

        editor_->setMarkdownLargeHeadings(config.markdownLargeHeadings());
        styleMarkdown_ = config.styleMarkdown();
        markdownAccentColor_ = config.markdownAccentColor();
        styleFountain_ = config.styleFountain();
        fountainAccentColor_ = config.fountainAccentColor();
        markupOpacity_ = config.markupOpacity();
        applyFontAndStyle_();

        editor_->setLineNumbers(config.lineNumbers());
        editor_->setWrapLines(config.wrapLines());
        editor_->setLeftRightMargin(config.leftRightMargin());
        editor_->setTabWidth(config.tabWidth());
        editor_->setCenterOnScroll(config.centerOnScroll());
        editor_->setLineHighlight(config.lineHighlight());
        editor_->setDoubleClickWhitespace(config.doubleClickWhitespace());
        editor_->setSelectionHandles(config.selectionHandles());

        // The typing helpers' switch turns them all off, each keeping its own
        // setting for when it's turned back on
        editor_->setAutoPairs(config.typingHelpers() && config.autoPairs());
        editor_->setBarging(config.typingHelpers() && config.barging());
    }

    void setSpellChecker(SpellChecker* borrowedSpellChecker) override
    {
        editor_->setSpellChecker(borrowedSpellChecker);
    }

    void setAcceptedWords(const WordList& words) override
    {
        editor_->setAcceptedWords(words);
    }

    // --- Undo / redo ---------------------------------------------------------

    // On the model's shared stack, naming this view's local document as the
    // requester, which the edit then names as its source (userEdited)
    void undo() override { model_->undo(localDocument()); }
    void redo() override { model_->redo(localDocument()); }

    // --- Zoom ----------------------------------------------------------------

    // A text view's zoom is the vault's font size: a point at a time, or back
    // to the default (fontSizeStepRequested, fontSizeResetRequested)
    void zoomIn() override { emit fontSizeStepRequested(1); }
    void zoomOut() override { emit fontSizeStepRequested(-1); }
    void zoomReset() override { emit fontSizeResetRequested(); }

    // --- Search --------------------------------------------------------------

    // Open the find bar, or return to it. A selection within one line becomes
    // the term; the search then starts from the selection, so it lands on the
    // text that was selected
    void showFind() override
    {
        // selectedText gives a line break as a paragraph separator
        auto selected = editor_->textCursor().selectedText();
        auto fills_term = !selected.isEmpty() &&
                          !selected.contains(QChar::ParagraphSeparator);

        findBar_->show();

        // setTerm starts the search itself when the text differs
        if (fills_term && selected != findBar_->term()) {
            findBar_->setTerm(selected);
        } else {
            search_();
        }

        findBar_->focusTerm();
    }

    // The same, with the row to replace with
    void showReplace() override
    {
        findBar_->setReplaceShown(true);
        showFind();
    }

    // The match after the selection, wrapping to the first. With the bar
    // closed, opens it
    void findNext() override
    {
        if (findBar_->isHidden()) {
            showFind();
            return;
        }

        goToMatch_(
            TextSearch::nextIndex(
                matches_,
                editor_->textCursor().selectionEnd()));
    }

    // The match before the selection, wrapping to the last
    void findPrevious() override
    {
        if (findBar_->isHidden()) {
            showFind();
            return;
        }

        goToMatch_(
            TextSearch::previousIndex(
                matches_,
                editor_->textCursor().selectionStart()));
    }

signals:
    // From the context menu, for the host to pass to the vault
    void addToDictionaryRequested(const QString& word);
    void ignoreWordRequested(const QString& word);

    // A link to a file was followed: path is as the link spells it,
    // percent-decoded, for the window to find and open, in a new tab if
    // newTab. The window opens it once the click is done, as opening it in
    // this view's own tab replaces this view
    void fileLinkActivated(const QString& path, bool newTab);

    // The text's size asked to change by steps points, or back to its
    // default, by Ctrl+wheel or the window's zoom actions. The size is the
    // vault's, so the window changes it there, and every text view follows
    void fontSizeStepRequested(int steps);
    void fontSizeResetRequested();

protected:
    // Ctrl+Z and Ctrl+Y go to the window's document.undo and document.redo,
    // the only undo path. This view's document has undo disabled (the model's
    // prime holds the shared stack), so the editor would swallow them to no
    // effect. It claims them by accepting the ShortcutOverride; ignoring that
    // here and returning true lets the window's shortcut fire instead. Every
    // other edit changes the view's document, which the prime relays, so none
    // is intercepted.
    //
    // Esc in the editor closes the find bar while it is open
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == editor_ && event->type() == QEvent::KeyPress &&
            !findBar_->isHidden()) {
            auto* key_event = static_cast<QKeyEvent*>(event);

            if (key_event->key() == Qt::Key_Escape) {
                closeFind_();
                return true;
            }
        }

        if (watched == editor_ && event->type() == QEvent::ShortcutOverride) {
            auto* key_event = static_cast<QKeyEvent*>(event);

            if (key_event->matches(QKeySequence::Undo) ||
                key_event->matches(QKeySequence::Redo)) {
                event->ignore();
                return true;
            }
        }

        return AbstractFileView::eventFilter(watched, event);
    }

    // Apply a stashed scroll once the editor is actually on screen and its
    // document has laid out. Deferred one tick past show so the scrollbar
    // ranges are valid; consumed once, so a later show (un-minimize, tab
    // re-select) never yanks the user's viewport back. A restored-but-unviewed
    // tab defers its own scroll to the moment it's first selected, which is
    // exactly right. Each axis is clamped to its own scrollbar's max at that
    // instant
    void showEvent(QShowEvent* event) override
    {
        AbstractFileView::showEvent(event);

        if (pendingScroll_) {
            Coco::Time::onNextTick(this, [this] {
                if (!pendingScroll_) {
                    return;
                }

                auto* h = editor_->horizontalScrollBar();
                auto* v = editor_->verticalScrollBar();
                h->setValue(qMin(pendingScroll_->x(), h->maximum()));
                v->setValue(qMin(pendingScroll_->y(), v->maximum()));
                pendingScroll_.reset();
            });
        }
    }

private:
    TextFileModel* model_ = nullptr;
    TextEditor* editor_ = nullptr;
    FindBar* findBar_ = nullptr;

    // The vault's text, Markdown, and Fountain fonts, kept to choose between
    // again when the file is renamed (applyFontAndStyle_)
    QFont textFont_{};
    QFont markdownFont_{};
    QFont fountainFont_{};

    // The vault's Style Markdown and Style Fountain switches and each one's
    // accent color, kept to weigh against the file's extension again when the
    // file is renamed (syntaxFor_). Off until applyConfig gives the vault's, so
    // the file is styled once, in the vault's font, rather than first in the
    // editor's default font and again in the vault's. The markup opacity is
    // shared by both syntaxes
    bool styleMarkdown_ = false;
    bool markdownAccentColor_ = false;
    bool styleFountain_ = false;
    bool fountainAccentColor_ = false;
    int markupOpacity_ = VaultConfig::DEFAULT_MARKUP_OPACITY;

    // What the find bar's term matches in this view's document, in order.
    // Empty while the bar is closed. "Closed" is isHidden, the bar's own
    // state, and not isVisible, which is also false while this view's tab is
    // behind another
    QList<TextSearch::Match> matches_{};

    // A restored scroll position (both axes) awaiting the first show (see
    // readViewState / showEvent). Empty once applied — scrollX_ / scrollY_ then
    // report the live scrollbars
    std::optional<QPoint> pendingScroll_;

    // The caret's document offset
    [[nodiscard]] int cursorPosition_() const
    {
        return editor_->textCursor().position();
    }

    // The live scrollbar value on each axis, or the pending restored value
    // until the first show applies it — so a save before this tab is ever
    // viewed keeps the saved scroll instead of overwriting it with an
    // un-laid-out 0
    [[nodiscard]] int scrollX_() const
    {
        return pendingScroll_ ? pendingScroll_->x()
                              : editor_->horizontalScrollBar()->value();
    }

    [[nodiscard]] int scrollY_() const
    {
        return pendingScroll_ ? pendingScroll_->y()
                              : editor_->verticalScrollBar()->value();
    }

    // Restore the caret to a saved document offset. A document op, so it takes
    // effect immediately (pre-show is fine); clamped against the current length
    // in case the file shrank between sessions (an external edit)
    void setCursorPosition_(int position)
    {
        auto max = qMax(0, localDocument()->characterCount() - 1);
        auto cursor = editor_->textCursor();
        cursor.setPosition(qBound(0, position, max));
        editor_->setTextCursor(cursor);
    }

    // The vault's font for a file of this extension
    [[nodiscard]] const QFont& fontFor_(const Coco::Path& path) const
    {
        if (FileTypes::isMarkdown(path)) {
            return markdownFont_;
        }

        if (FileTypes::isFountain(path)) {
            return fountainFont_;
        }

        return textFont_;
    }

    // How a file of this extension is styled: Markdown and Fountain files as
    // their syntax while the vault's switch for it is on, and anything else
    // plain
    [[nodiscard]] TextHighlighter::Syntax
    syntaxFor_(const Coco::Path& path) const
    {
        if (styleMarkdown_ && FileTypes::isMarkdown(path)) {
            return TextHighlighter::Syntax::Markdown;
        }

        if (styleFountain_ && FileTypes::isFountain(path)) {
            return TextHighlighter::Syntax::Fountain;
        }

        return TextHighlighter::Syntax::Plain;
    }

    // The file's font and styling, by its extension (fontFor_, syntaxFor_). A
    // Markdown or Fountain file has its type's font whether or not it's styled.
    // A changing syntax goes plain first, then the accent, opacity, and font
    // are set, then the new syntax, so the document is styled once, in its
    // font. A syntax that stays restyles only for what changed.
    //
    // The font goes on the editor widget, which copies it into its document's
    // default font on each FontChange. An unchanged font raises none, so an
    // unrelated config change costs nothing here
    void applyFontAndStyle_()
    {
        auto path = model_->key().path();
        auto syntax = syntaxFor_(path);

        if (syntax != editor_->syntax()) {
            editor_->setSyntax(TextHighlighter::Syntax::Plain);
        }

        editor_->setAccentColor(
            syntax == TextHighlighter::Syntax::Fountain ? fountainAccentColor_
                                                        : markdownAccentColor_);
        editor_->setMarkupOpacity(markupOpacity_);
        editor_->setFont(fontFor_(path));
        editor_->setSyntax(syntax);
    }

    void setup_()
    {
        // The find bar above the editor, in one content widget. Focus given
        // to the view goes on to the editor
        auto* content = new QWidget(this);
        findBar_ = new FindBar(content);
        findBar_->hide();
        editor_ = new TextEditor(content);
        editor_->installEventFilter(this);
        content->setFocusProxy(editor_);

        auto* content_layout = new QVBoxLayout(content);
        content_layout->setContentsMargins(0, 0, 0, 0);
        content_layout->setSpacing(0);
        content_layout->addWidget(findBar_);
        content_layout->addWidget(editor_, 1);

        // Replace QPlainTextEdit's built-in context menu — whose Undo/Redo bind
        // to this view's disabled document, and which also offers cut/paste we
        // don't surface here — with our own Undo/Redo pair routed to the model.
        // The right-click event propagates from the viewport up to the editor,
        // so the editor's policy is what's honored
        editor_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(
            editor_,
            &QWidget::customContextMenuRequested,
            this,
            &TextFileView::onEditorContextMenuRequested_);

        // Each view gets its own document for independent layout. The model
        // routes content between it, the prime, and the other views' documents
        auto* view_doc = editor_->buildDocument();

        // Register BEFORE handing the doc to the editor: registerView seeds it
        // with the prime's current text and disables its per-document undo so
        // the model's single shared stack is authoritative
        model_->registerView(view_doc);
        editor_->setDocument(view_doc);

        connect(
            editor_,
            &TextEditor::linkActivated,
            editor_,
            [this](const QString& written, bool newTab) {
                followLink_(written, newTab);
            });

        connect(
            editor_,
            &TextEditor::fontSizeStepped,
            this,
            &TextFileView::fontSizeStepRequested);

        // A rename can change the file's extension
        connect(model_, &AbstractFileModel::renamed, editor_, [this] {
            applyFontAndStyle_();
        });

        // After an undo/redo this view didn't originate, its visible cursor has
        // no reason to move (it saw an incoming edit, not a native undo). The
        // model hints where the change was; only the focused view acts on it
        connect(
            model_,
            &TextFileModel::cursorPositionHint,
            this,
            [this](int position) {
                if (!editor_ || !editor_->hasFocus()) {
                    return;
                }

                auto cursor = editor_->textCursor();
                cursor.setPosition(position);
                editor_->setTextCursor(cursor);
                editor_->ensureCursorVisible();
            });

        setupFind_(view_doc);
        setWidget(content);
    }

    void setupFind_(QTextDocument* viewDoc)
    {
        connect(
            findBar_,
            &FindBar::searchChanged,
            this,
            &TextFileView::search_);

        connect(
            findBar_,
            &FindBar::nextRequested,
            this,
            &TextFileView::findNext);

        connect(
            findBar_,
            &FindBar::previousRequested,
            this,
            &TextFileView::findPrevious);

        connect(
            findBar_,
            &FindBar::replaceRequested,
            this,
            &TextFileView::replace_);

        connect(
            findBar_,
            &FindBar::replaceAllRequested,
            this,
            &TextFileView::replaceAll_);

        connect(
            findBar_,
            &FindBar::closeRequested,
            this,
            &TextFileView::closeFind_);

        // The text changed, here or in another view: what matched may have
        // moved, gone, or appeared. The selection is left where it is
        //
        // These two read the find bar, so the find bar is their context: they
        // end with it, and a view torn down child by child can't reach one
        // already gone
        connect(viewDoc, &QTextDocument::contentsChange, findBar_, [this] {
            if (!findBar_->isHidden()) {
                findMatches_();
            }
        });

        // The cursor moved: the count says whether the selection is a match
        connect(
            editor_,
            &QPlainTextEdit::cursorPositionChanged,
            findBar_,
            [this] {
                if (!findBar_->isHidden()) {
                    updateFindCount_();
                }
            });
    }

    // Find the bar's term again, tint what it matches, and show the count
    void findMatches_()
    {
        matches_ = TextSearch::findAll(
            localDocument(),
            findBar_->term(),
            findBar_->options());

        editor_->setSearchMatches(matches_);
        updateFindCount_();
    }

    // A new term or option: find it, and go to the first match at or after
    // the start of the selection. Starting from the selection's start keeps
    // the search on one match while more of its letters are typed
    void search_()
    {
        findMatches_();

        goToMatch_(
            TextSearch::nextIndex(
                matches_,
                editor_->textCursor().selectionStart()));
    }

    // Select a match, which scrolls it into view. -1, when there are no
    // matches, does nothing
    void goToMatch_(int index)
    {
        if (index < 0) {
            return;
        }

        const auto& match = matches_.at(index);

        auto cursor = editor_->textCursor();
        cursor.setPosition(match.position);
        cursor.setPosition(
            match.position + match.length,
            QTextCursor::KeepAnchor);
        editor_->setTextCursor(cursor);

        updateFindCount_();
    }

    // The index of the match the selection covers exactly, or -1
    [[nodiscard]] int selectedMatchIndex_() const
    {
        auto cursor = editor_->textCursor();
        auto start = cursor.selectionStart();
        auto length = cursor.selectionEnd() - start;

        for (auto i = 0; i < matches_.size(); ++i) {
            const auto& match = matches_.at(i);

            if (match.position == start && match.length == length) {
                return i;
            }

            if (match.position > start) {
                break;
            }
        }

        return -1;
    }

    void updateFindCount_()
    {
        findBar_->setCount(
            selectedMatchIndex_(),
            static_cast<int>(matches_.size()));
    }

    // Replace the match the search is on, then go to the next. When the
    // selection is not a match, only goes to the next, so the first press
    // shows what the second will replace. A match that already reads as the
    // replacement is stepped over unchanged.
    //
    // The match is copied: the edit refreshes matches_ before replaceOne
    // returns
    void replace_()
    {
        auto index = selectedMatchIndex_();
        auto replacement = findBar_->replacement();

        if (index >= 0 && editor_->textCursor().selectedText() != replacement) {
            auto match = matches_.at(index);
            TextSearch::replaceOne(localDocument(), match, replacement);
        }

        findNext();
    }

    // Replace every match, as one undo step, and say how many were replaced.
    // The edit has refreshed the matches and the count by the time
    // replaceAll returns, so the message is set after it
    void replaceAll_()
    {
        auto replaced = TextSearch::replaceAll(
            localDocument(),
            findBar_->term(),
            findBar_->replacement(),
            findBar_->options());

        if (replaced > 0) {
            findBar_->setMessage(tr("%Ln replaced", nullptr, replaced));
        }
    }

    // Hide the bar and its row to replace with, drop the tint, and return to
    // the text. The selection stays on the match the search was on
    void closeFind_()
    {
        findBar_->hide();
        findBar_->setReplaceShown(false);
        matches_.clear();
        editor_->setSearchMatches(matches_);
        editor_->setFocus();
    }

    // The link a destination as written leads to: a web address, opened in
    // the system's browser; a heading in this file, moved to; or a file, for
    // the window. Nothing for anything else. A new tab matters to a file link
    // only
    void followLink_(const QString& written, bool newTab)
    {
        using Kind = MarkdownLinks::Target::Kind;

        auto target =
            MarkdownLinks::targetOf(MarkdownLinks::destinationOf(written));

        if (target.kind == Kind::Web) {
            QDesktopServices::openUrl(QUrl(target.value));
        } else if (target.kind == Kind::Heading) {
            editor_->goToHeading(MarkdownLinks::headingSlug(target.value));
        } else if (target.kind == Kind::File) {
            emit fileLinkActivated(target.value, newTab);
        }
    }

    // Whether followLink_ does anything with a destination as written. A file
    // link may still find no file
    [[nodiscard]] static bool isFollowable_(const QString& written)
    {
        using Kind = MarkdownLinks::Target::Kind;

        auto kind =
            MarkdownLinks::targetOf(MarkdownLinks::destinationOf(written)).kind;

        return kind != Kind::None;
    }

    // The editor's context menu: a link's items, a misspelled word's, then the
    // ones that are always there. Shortcuts are display-only hints
    // (Ui::MenuText::withKey), so none competes with the window's actions or
    // the editor's keys. Items that can't apply are disabled.
    //
    // A file deleted outside Fernanda takes this view away while the menu is
    // open. So the menu deletes itself when it's closed or the editor goes, and
    // never runs an event loop here. The editor is every item's context, as
    // the first of what they use to go.
    //
    // The request's position is in viewport coordinates, so the menu is placed
    // from the viewport
    void onEditorContextMenuRequested_(const QPoint& pos)
    {
        // The window's, not the editor's: a menu takes its parent's font and
        // palette (Style::polish), and this one isn't in the text's font
        auto* menu = new QMenu(window());
        menu->setAttribute(Qt::WA_DeleteOnClose);
        connect(editor_, &QObject::destroyed, menu, &QObject::deleteLater);

        if (auto link = editor_->linkDestinationAt(pos)) {
            addLinkActions_(menu, *link);
        }

        auto word_cursor = editor_->wordAt(pos);

        if (editor_->isSpellChecked(word_cursor) &&
            editor_->isMisspelled(word_cursor.selectedText())) {
            addSpellingActions_(menu, word_cursor);
        }

        addEditActions_(menu);
        menu->popup(editor_->viewport()->mapToGlobal(pos));
    }

    // Open link, when followLink_ goes somewhere from it, and Copy link
    // address, which copies the link's destination without its title or
    // backslash escapes (MarkdownLinks::destinationOf)
    void addLinkActions_(QMenu* menu, const QString& written)
    {
        if (isFollowable_(written)) {
            menu->addAction(tr("Open link"), editor_, [this, written] {
                followLink_(written, false);
            });
        }

        menu->addAction(tr("Copy link address"), editor_, [written] {
            QGuiApplication::clipboard()->setText(
                MarkdownLinks::destinationOf(written));
        });

        menu->addSeparator();
    }

    // The dictionary's suggestions for the word a cursor selects, then Add to
    // dictionary and Ignore, sent as requests since a view doesn't know its
    // vault
    void addSpellingActions_(QMenu* menu, const QTextCursor& wordCursor)
    {
        auto word = wordCursor.selectedText();
        auto suggestions = suggestionsFor_(word);

        for (const auto& suggestion : suggestions) {
            // One edit, so one undo step. The text is the suggestion, not the
            // action's, which a style may have given a shortcut marker. A
            // reload while the menu is open can take the word from under the
            // cursor, which then has no place for a suggestion
            menu->addAction(
                suggestion,
                editor_,
                [cursor = wordCursor, word, suggestion]() mutable {
                    if (cursor.selectedText() == word) {
                        cursor.insertText(suggestion);
                    }
                });
        }

        if (suggestions.isEmpty()) {
            menu->addAction(tr("No suggestions"))->setEnabled(false);
        }

        menu->addSeparator();

        menu->addAction(tr("Add to dictionary"), editor_, [this, word] {
            emit addToDictionaryRequested(Misspelling::withoutPossessive(word));
        });

        menu->addAction(tr("Ignore"), editor_, [this, word] {
            emit ignoreWordRequested(Misspelling::withoutPossessive(word));
        });

        menu->addSeparator();
    }

    // Undo and Redo, the clipboard items, Delete (the selection only), and
    // Select All. Undo and Redo go to the model's shared stack, not the
    // editor's disabled document; the rest are the editor's own, reaching the
    // buffer as typing does
    void addEditActions_(QMenu* menu)
    {
        auto has_selection = editor_->textCursor().hasSelection();
        auto writable = !editor_->isReadOnly();

        auto* undo_action = menu->addAction(
            Ui::MenuText::withKey(tr("Undo"), QKeySequence::Undo),
            editor_,
            [this] { undo(); });
        undo_action->setEnabled(model_->isUndoAvailable());

        auto* redo_action = menu->addAction(
            Ui::MenuText::withKey(tr("Redo"), QKeySequence::Redo),
            editor_,
            [this] { redo(); });
        redo_action->setEnabled(model_->isRedoAvailable());

        menu->addSeparator();

        auto* cut = menu->addAction(
            Ui::MenuText::withKey(tr("Cut"), QKeySequence::Cut),
            editor_,
            &QPlainTextEdit::cut);
        cut->setEnabled(has_selection && writable);

        auto* copy = menu->addAction(
            Ui::MenuText::withKey(tr("Copy"), QKeySequence::Copy),
            editor_,
            &QPlainTextEdit::copy);
        copy->setEnabled(has_selection);

        auto* paste = menu->addAction(
            Ui::MenuText::withKey(tr("Paste"), QKeySequence::Paste),
            editor_,
            &QPlainTextEdit::paste);
        paste->setEnabled(editor_->canPaste());

        auto* remove = menu->addAction(
            Ui::MenuText::withKey(tr("Delete"), QKeySequence::Delete),
            editor_,
            [this] { editor_->textCursor().removeSelectedText(); });
        remove->setEnabled(has_selection && writable);

        menu->addSeparator();

        auto* select_all = menu->addAction(
            Ui::MenuText::withKey(tr("Select All"), QKeySequence::SelectAll),
            editor_,
            &QPlainTextEdit::selectAll);
        select_all->setEnabled(!localDocument()->isEmpty());
    }

    // What the dictionary offers for a word. The dictionary gives a plain
    // apostrophe; a word typed with typographic ones gets them back, so a
    // correction matches the text around it
    [[nodiscard]] QStringList suggestionsFor_(const QString& word) const
    {
        auto suggestions = editor_->spellChecker()->suggestions(
            word,
            SPELLING_SUGGESTIONS_MAX);

        if (word.contains(QChar(0x2019))) {
            for (auto& suggestion : suggestions) {
                suggestion.replace(QChar(u'\''), QChar(0x2019));
            }
        }

        return suggestions;
    }
};

} // namespace Fernanda
