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

#include <utility>

#include <QFont>
#include <QList>
#include <QObject>
#include <QPalette>
#include <QString>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextBlockUserData>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QtMinMax>
#include <QtTypes>

#include <Coco/Debug.h>

#include "views/ViewConstants.h"
#include "views/text/FountainSyntax.h"
#include "views/text/MarkdownSyntax.h"

namespace Fernanda {

namespace Internal {

// A block's parsed line, kept on the block, which owns and deletes it
class MarkdownBlockData_ : public QTextBlockUserData
{
public:
    MarkdownSyntax::Line line{};
};

// A block's parsed Fountain line, and whether the line after it was blank
// when it was parsed, which decides some of what it is
class FountainBlockData_ : public QTextBlockUserData
{
public:
    FountainSyntax::Line line{};
    bool blankAfter = true;
};

} // namespace Internal

// Styles a text view's document in place, as Markdown or as a Fountain
// screenplay: marks muted, headings and the like set apart by weight, size, and
// color, emphasis italic or bold. The text is never touched: the styling is
// each block's layout formats, not the document's character formats, so none
// of it is an edit.
//
// One per view's document, owned by it so it goes only with the document, and
// never detached, since Qt reports a detach as a change to all of the text. Its
// syntax is switched instead (setSyntax), which runs over the whole document.
// Plain styles nothing, and running it clears what was styled.
//
// What each part of a line is comes from MarkdownSyntax or FountainSyntax.
// Where their spans overlap, a character takes every kind it is in: a Markdown
// heading's marker is large and muted. What a line leaves for the next (an
// open fence, or where a screenplay is) passes along as the block's state.
//
// A Fountain line is also decided by whether the line after it is blank, which
// Qt doesn't restyle for: it restyles the lines an edit touches and those below
// whose state changes. So after each edit, the line above it is styled again
// if the line below that one turned blank or not (restyleLineAbove_). Typing
// dialogue under a name makes the name a cue, as the spec has it.
//
// The formats are built from the editor's font and palette (setLook), which the
// editor passes on whenever either changes. Marks are in the accent color, or
// the text's color with the accent off, faded to the markup opacity
// (setMarkupOpacity); a Markdown link's destination is its color faded, and
// what Fountain mutes is the text's color faded. Markdown's larger headings and
// the accent color can each be turned off. Colors come from the palette's
// Active group: following the window's activation would mean styling the whole
// document again each time it changed.
//
// Each block's parsed line is kept on the block (markdownLineOf,
// fountainLineOf), as Qt Creator's editors keep their per-line syntax, so the
// editor's paint, link lookups, and spelling read it there rather than parsing
// again. Qt highlights every block an edit reaches, so the kept line is never
// older than the text.
//
// See docs/Architecture.md, "The prime document".
class TextHighlighter : public QSyntaxHighlighter
{
public:
    enum class Syntax
    {
        Plain,
        Markdown,
        Fountain,
    };

    explicit TextHighlighter(QTextDocument* parentDocument)
        : QSyntaxHighlighter(parentDocument)
    {
        // After QSyntaxHighlighter's own connection, so the edit's lines are
        // styled before the line above them is looked at
        connect(
            parentDocument,
            &QTextDocument::contentsChange,
            this,
            &TextHighlighter::restyleLineAbove_);
    }

    ~TextHighlighter() override { TRACER; }

    [[nodiscard]] Syntax syntax() const noexcept { return syntax_; }

    // The parsed Markdown line kept on a block, or null for one not styled as
    // Markdown: while the syntax is another, or before the block's first
    // highlight
    [[nodiscard]] static const MarkdownSyntax::Line*
    markdownLineOf(const QTextBlock& block)
    {
        const auto* data =
            dynamic_cast<const Internal::MarkdownBlockData_*>(block.userData());
        return data ? &data->line : nullptr;
    }

    // The same for a Fountain line
    [[nodiscard]] static const FountainSyntax::Line*
    fountainLineOf(const QTextBlock& block)
    {
        const auto* data =
            dynamic_cast<const Internal::FountainBlockData_*>(block.userData());
        return data ? &data->line : nullptr;
    }

    // Style the document as this syntax. Runs over the whole document when
    // this changes
    void setSyntax(Syntax syntax)
    {
        if (syntax == syntax_) {
            return;
        }

        syntax_ = syntax;
        rehighlight();
    }

    // The text's font and the editor's palette. Runs over the whole document
    // when either changes and the document is styled, as the two below do
    void setLook(const QFont& font, const QPalette& palette)
    {
        if (font == font_ && palette == palette_) {
            return;
        }

        font_ = font;
        palette_ = palette;
        restyle_();
    }

    // Markdown's headings sized up by level (MARKDOWN_HEADING_SCALES), or kept
    // at the text's size and only made bold
    void setLargeHeadings(bool large)
    {
        if (large == largeHeadings_) {
            return;
        }

        largeHeadings_ = large;

        if (syntax_ == Syntax::Markdown) {
            rehighlight();
        }
    }

    // What the syntax accents, in the accent color: its marks, faded; in
    // Markdown, list markers, headings, quoted text, emphasized text, and code,
    // with task boxes in the link color; in Fountain, scene headings and
    // sections. Off, all of them in the text's own color, with marks and
    // Markdown's list markers and task boxes faded
    void setAccentColor(bool colored)
    {
        if (colored == accentColor_) {
            return;
        }

        accentColor_ = colored;
        restyle_();
    }

    // How strongly faded markup shows, as a percentage of its color's own
    // opacity. Full until set
    void setMarkupOpacity(int percent)
    {
        percent = qBound(0, percent, 100);

        if (percent == markupOpacity_) {
            return;
        }

        markupOpacity_ = percent;
        restyle_();
    }

protected:
    void highlightBlock(const QString& text) override
    {
        switch (syntax_) {
        case Syntax::Plain:
            setCurrentBlockState(-1);
            setCurrentBlockUserData(nullptr);
            return;

        case Syntax::Markdown:
            highlightMarkdown_(text);
            return;

        case Syntax::Fountain:
            highlightFountain_(text);
            return;
        }
    }

private:
    Syntax syntax_ = Syntax::Plain;
    bool largeHeadings_ = true;
    bool accentColor_ = true;
    int markupOpacity_ = 100;
    QFont font_{};
    QPalette palette_{};

    // Runs over the whole document to apply a new look, if it's styled
    void restyle_()
    {
        if (syntax_ != Syntax::Plain) {
            rehighlight();
        }
    }

    // A palette color faded to the markup opacity
    [[nodiscard]] QColor faded_(QPalette::ColorRole role) const
    {
        auto color = palette_.color(QPalette::Active, role);
        color.setAlphaF(
            color.alphaF() * static_cast<float>(markupOpacity_) / 100.0f);
        return color;
    }

    // The color of a syntax's marks, Markdown's and Fountain's alike: the
    // accent, faded, or the text's color, faded, with the accent off
    [[nodiscard]] QColor markColor_() const
    {
        return faded_(accentColor_ ? MARKUP_ACCENT_ROLE : MARKUP_TEXT_ROLE);
    }

    // Sets a format on each run of characters in the same kinds, given every
    // kind each span is in, one bit per kind
    template <typename SpanT, typename FormatForT>
    void applyFormats_(
        const QString& text,
        const QList<SpanT>& spans,
        FormatForT formatFor)
    {
        QList<int> kinds(text.size(), 0);

        for (const auto& span : spans) {
            auto bit = 1 << static_cast<int>(span.kind);

            for (auto i = span.start; i < span.start + span.length; ++i) {
                kinds[i] |= bit;
            }
        }

        for (qsizetype start = 0; start < text.size();) {
            auto end = start + 1;

            while (end < text.size() && kinds.at(end) == kinds.at(start)) {
                ++end;
            }

            if (kinds.at(start) != 0) {
                setFormat(
                    static_cast<int>(start),
                    static_cast<int>(end - start),
                    formatFor(kinds.at(start)));
            }

            start = end;
        }
    }

    // Keep the current block's parsed line on it, reusing the data the block
    // already has when it's of the same syntax
    template <typename DataT> [[nodiscard]] DataT& keptData_()
    {
        auto* data = dynamic_cast<DataT*>(currentBlockUserData());

        if (!data) {
            data = new DataT{};
            setCurrentBlockUserData(data);
        }

        return *data;
    }

    void highlightMarkdown_(const QString& text)
    {
        auto line = MarkdownSyntax::parseLine(
            text,
            MarkdownSyntax::fromBlockState(previousBlockState()));

        setCurrentBlockState(MarkdownSyntax::toBlockState(line.fence));
        applyFormats_(text, line.spans, [this, &line](int kinds) {
            return markdownFormatFor_(kinds, line.headingLevel);
        });

        keptData_<Internal::MarkdownBlockData_>().line = std::move(line);
    }

    void highlightFountain_(const QString& text)
    {
        auto next = currentBlock().next();
        auto blank_after =
            !next.isValid() || FountainSyntax::isBlank(next.text());

        auto line = FountainSyntax::parseLine(
            text,
            FountainSyntax::fromBlockState(previousBlockState()),
            blank_after);

        setCurrentBlockState(FountainSyntax::toBlockState(line.after));
        applyFormats_(text, line.spans, [this](int kinds) {
            return fountainFormatFor_(kinds);
        });

        auto& data = keptData_<Internal::FountainBlockData_>();
        data.line = std::move(line);
        data.blankAfter = blank_after;
    }

    // After an edit, the line above the first one it touched is styled again if
    // the line below that one turned blank or not since it was styled. Its own
    // text is unchanged, so no line above it needs looking at, and styling
    // reports no change to the text, so this doesn't run again for it
    void restyleLineAbove_(int position, int, int)
    {
        if (syntax_ != Syntax::Fountain) {
            return;
        }

        auto above = document()->findBlock(position).previous();
        const auto* data =
            dynamic_cast<const Internal::FountainBlockData_*>(above.userData());

        if (!data) {
            return;
        }

        auto next = above.next();
        auto blank_after =
            !next.isValid() || FountainSyntax::isBlank(next.text());

        if (blank_after != data->blankAfter) {
            rehighlightBlock(above);
        }
    }

    // A Markdown format for characters in every kind in kinds. Size, weight,
    // slant, and face add up from each kind. The color is one kind's, first
    // match: the mark color for marks, and with the accent off for list markers
    // and task boxes too; the link color faded for a link's destination; the
    // link color for a link's brackets and text, a web address, and a task box;
    // the accent for the other accented kinds. Emphasis flips the font's slant,
    // so in an italic font it reads upright, as in print
    [[nodiscard]] QTextCharFormat
    markdownFormatFor_(int kinds, int headingLevel) const
    {
        using MarkdownSyntax::Kind;

        auto has = [kinds](Kind kind) {
            return (kinds & (1 << static_cast<int>(kind))) != 0;
        };

        QTextCharFormat format{};
        auto accented = false;

        if (has(Kind::ListMarker)) {
            format.setFontWeight(QFont::Bold);
            accented = true;
        }

        if (has(Kind::Quote)) {
            accented = true;
        }

        if (has(Kind::Heading)) {
            format.setFontWeight(QFont::Bold);
            accented = true;

            auto size = font_.pointSizeF();
            auto level = qBound(1, headingLevel, 6);

            if (largeHeadings_ && size > 0) {
                format.setFontPointSize(
                    size * MARKDOWN_HEADING_SCALES[level - 1]);
            }
        }

        if (has(Kind::Emphasis)) {
            format.setFontItalic(!font_.italic());
            accented = true;
        }

        if (has(Kind::Strong)) {
            format.setFontWeight(QFont::Bold);
            accented = true;
        }

        if (has(Kind::Strikethrough)) {
            format.setFontStrikeOut(true);
        }

        if (has(Kind::Highlight)) {
            format.setBackground(MARKDOWN_HIGHLIGHT_COLOR);
        }

        if (has(Kind::Code)) {
            format.setFontFamilies({ QString(MARKDOWN_CODE_FONT_FAMILY) });
            accented = true;
        }

        auto marked =
            has(Kind::Marker) ||
            (!accentColor_ && (has(Kind::ListMarker) || has(Kind::TaskBox)));

        if (marked) {
            format.setForeground(markColor_());
        } else if (has(Kind::LinkUrl)) {
            format.setForeground(faded_(MARKUP_LINK_ROLE));
        } else if (
            has(Kind::LinkMarker) || has(Kind::LinkText) || has(Kind::Url) ||
            has(Kind::TaskBox)) {
            format.setForeground(
                palette_.color(QPalette::Active, MARKUP_LINK_ROLE));
        } else if (accentColor_ && accented) {
            format.setForeground(
                palette_.color(QPalette::Active, MARKUP_ACCENT_ROLE));
        }

        return format;
    }

    // A Fountain format for characters in every kind in kinds. Scene headings
    // and sections are bold and accented, cues bold, transitions bold and
    // muted. Marks are in the mark color. What isn't printed (notes, boneyard,
    // synopses) is muted, the text's color faded, as are scene numbers, a cue's
    // extension, parentheticals, and title page keys. Lyrics and emphasis each
    // flip the font's slant, as Markdown's emphasis does
    [[nodiscard]] QTextCharFormat fountainFormatFor_(int kinds) const
    {
        using FountainSyntax::Kind;

        auto has = [kinds](Kind kind) {
            return (kinds & (1 << static_cast<int>(kind))) != 0;
        };

        QTextCharFormat format{};

        if (has(Kind::SceneHeading) || has(Kind::Section) ||
            has(Kind::Character) || has(Kind::Transition) ||
            has(Kind::Strong)) {
            format.setFontWeight(QFont::Bold);
        }

        if (has(Kind::Lyrics) != has(Kind::Emphasis)) {
            format.setFontItalic(!font_.italic());
        }

        if (has(Kind::Underline)) {
            format.setFontUnderline(true);
        }

        auto muted = has(Kind::SceneNumber) || has(Kind::Extension) ||
                     has(Kind::Parenthetical) || has(Kind::Transition) ||
                     has(Kind::Synopsis) || has(Kind::TitleKey) ||
                     has(Kind::Note) || has(Kind::Boneyard);

        if (has(Kind::Marker)) {
            format.setForeground(markColor_());
        } else if (muted) {
            format.setForeground(faded_(MARKUP_TEXT_ROLE));
        } else if (
            accentColor_ && (has(Kind::SceneHeading) || has(Kind::Section))) {
            format.setForeground(
                palette_.color(QPalette::Active, MARKUP_ACCENT_ROLE));
        }

        return format;
    }
};

} // namespace Fernanda
