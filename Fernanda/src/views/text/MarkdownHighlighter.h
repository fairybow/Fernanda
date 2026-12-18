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
#include "views/text/MarkdownSyntax.h"

namespace Fernanda {

namespace Internal {

// A block's parsed line, kept on the block, which owns and deletes it
class MarkdownBlockData_ : public QTextBlockUserData
{
public:
    MarkdownSyntax::Line line{};
};

} // namespace Internal

// Styles a text view's document as Markdown, in place: markers muted, headings
// larger, emphasis italic or bold, code in a fixed-width face. The text is
// never touched: the styling is each block's layout formats, not the document's
// character formats, so none of it is an edit.
//
// One per view's document, owned by it so it goes only with the document, and
// never detached, since Qt reports a detach as a change to all of the text. It
// is switched on and off instead (setEnabled). Switched off, it styles nothing,
// and running it again clears what it styled.
//
// What each part of a line is comes from MarkdownSyntax. Where its spans
// overlap, a character takes every kind it is in: a heading's marker is large
// and muted. Whether a fenced code block is open passes from line to line as
// the block's state (MarkdownSyntax::toBlockState).
//
// The formats are built from the editor's font and palette (setLook), which the
// editor passes on whenever either changes. Larger headings and the accent
// color can each be turned off; markers are muted either way. Colors come from
// the palette's Active group: following the window's activation would mean
// styling the whole document again each time it changed.
//
// Each block's parsed line is kept on the block (lineOf), as Qt Creator's
// editors keep their per-line syntax, so the editor's paint, link lookups, and
// spelling read it there rather than parsing again. Qt highlights every block
// an edit reaches, so the kept line is never older than the text.
//
// See docs/Architecture.md, "The prime document".
class MarkdownHighlighter : public QSyntaxHighlighter
{
public:
    explicit MarkdownHighlighter(QTextDocument* parentDocument)
        : QSyntaxHighlighter(parentDocument)
    {
    }

    ~MarkdownHighlighter() override { TRACER; }

    [[nodiscard]] bool isEnabled() const noexcept { return enabled_; }

    // The parsed line kept on a block, or null for one not styled: while
    // styling is off, or before the block's first highlight
    [[nodiscard]] static const MarkdownSyntax::Line*
    lineOf(const QTextBlock& block)
    {
        const auto* data =
            dynamic_cast<const Internal::MarkdownBlockData_*>(block.userData());
        return data ? &data->line : nullptr;
    }

    // Style the document, or clear its styling. Runs over the whole document
    // when this changes
    void setEnabled(bool enabled)
    {
        if (enabled == enabled_) {
            return;
        }

        enabled_ = enabled;
        rehighlight();
    }

    // The text's font and the editor's palette. Runs over the whole document
    // when either changes and styling is on, as the two below do
    void setLook(const QFont& font, const QPalette& palette)
    {
        if (font == font_ && palette == palette_) {
            return;
        }

        font_ = font;
        palette_ = palette;
        restyle_();
    }

    // Headings sized up by level (MARKDOWN_HEADING_SCALES), or kept at the
    // text's size and only made bold
    void setLargeHeadings(bool large)
    {
        if (large == largeHeadings_) {
            return;
        }

        largeHeadings_ = large;
        restyle_();
    }

    // List markers, headings, quoted text, emphasized text, and code in the
    // accent color, and task boxes in the link color; or all of them in the
    // text's own, with list markers and task boxes muted
    void setAccentColor(bool colored)
    {
        if (colored == accentColor_) {
            return;
        }

        accentColor_ = colored;
        restyle_();
    }

protected:
    void highlightBlock(const QString& text) override
    {
        if (!enabled_) {
            setCurrentBlockState(-1);
            setCurrentBlockUserData(nullptr);
            return;
        }

        auto line = MarkdownSyntax::parseLine(
            text,
            MarkdownSyntax::fromBlockState(previousBlockState()));

        setCurrentBlockState(MarkdownSyntax::toBlockState(line.fence));

        // Every kind each character is in, one bit per kind
        QList<int> kinds(text.size(), 0);

        for (const auto& span : line.spans) {
            auto bit = bitOf_(span.kind);

            for (auto i = span.start; i < span.start + span.length; ++i) {
                kinds[i] |= bit;
            }
        }

        // One format per run of characters in the same kinds
        for (qsizetype start = 0; start < text.size();) {
            auto end = start + 1;

            while (end < text.size() && kinds.at(end) == kinds.at(start)) {
                ++end;
            }

            if (kinds.at(start) != 0) {
                setFormat(
                    static_cast<int>(start),
                    static_cast<int>(end - start),
                    formatFor_(kinds.at(start), line.headingLevel));
            }

            start = end;
        }

        keepLine_(std::move(line));
    }

private:
    bool enabled_ = false;
    bool largeHeadings_ = true;
    bool accentColor_ = true;
    QFont font_{};
    QPalette palette_{};

    // Keep the current block's parsed line on it (lineOf), reusing the data
    // the block already has
    void keepLine_(MarkdownSyntax::Line line)
    {
        auto* data =
            dynamic_cast<Internal::MarkdownBlockData_*>(currentBlockUserData());

        if (!data) {
            data = new Internal::MarkdownBlockData_{};
            setCurrentBlockUserData(data);
        }

        data->line = std::move(line);
    }

    // Runs over the whole document to apply a new look, if styling is on
    void restyle_()
    {
        if (enabled_) {
            rehighlight();
        }
    }

    [[nodiscard]] static int bitOf_(MarkdownSyntax::Kind kind)
    {
        return 1 << static_cast<int>(kind);
    }

    // The format for characters in every kind in kinds. Size, weight, slant,
    // and face add up from each kind. The color is one kind's, first match:
    // muted for markers and a link's destination; the link color for a link's
    // text, a web address, and a task box; the accent for the other accented
    // kinds. With the accent off, list markers and task boxes are muted too.
    // Emphasis flips the font's slant, so in an italic font it reads upright,
    // as in print
    [[nodiscard]] QTextCharFormat formatFor_(int kinds, int headingLevel) const
    {
        using MarkdownSyntax::Kind;

        auto has = [kinds](Kind kind) { return (kinds & bitOf_(kind)) != 0; };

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

        auto muted =
            has(Kind::Marker) || has(Kind::LinkUrl) ||
            (!accentColor_ && (has(Kind::ListMarker) || has(Kind::TaskBox)));

        if (muted) {
            format.setForeground(
                palette_.color(QPalette::Active, MARKDOWN_MARKER_ROLE));
        } else if (
            has(Kind::LinkText) || has(Kind::Url) || has(Kind::TaskBox)) {
            format.setForeground(
                palette_.color(QPalette::Active, MARKDOWN_LINK_ROLE));
        } else if (accentColor_ && accented) {
            format.setForeground(
                palette_.color(QPalette::Active, MARKDOWN_ACCENT_ROLE));
        }

        return format;
    }
};

} // namespace Fernanda
