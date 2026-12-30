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

#include <QApplication>
#include <QFontMetrics>
#include <QPainter>
#include <QPalette>
#include <QRect>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QWidget>
#include <QtMinMax>
#include <QtTypes>

#include "ui/UiConstants.h"

// Drawing an item-view row that has something of ours at its right end: a label
// (ui/widgets/RowBadges.h), or a mark. Free functions for the delegates that do
// it, so names end the same way in every list and tree.
//
// Each takes the row's option as initStyleOption filled it in
namespace Fernanda::Ui::ItemRow {

namespace Internal {

[[nodiscard]] inline QStyle* styleOf_(const QStyleOptionViewItem& option)
{
    return option.widget ? option.widget->style() : QApplication::style();
}

} // namespace Internal

// The palette group a row paints in right now, the way QWidget::palette()
// picks one for a widget: Disabled if disabled, Normal (Active) if the view's
// window has focus, else Inactive
[[nodiscard]] inline QPalette::ColorGroup
colorGroupOf(const QStyleOptionViewItem& option)
{
    return !(option.state & QStyle::State_Enabled) ? QPalette::Disabled
           : (option.state & QStyle::State_Active) ? QPalette::Normal
                                                   : QPalette::Inactive;
}

// The device pixel ratio to render a row's glyphs at
[[nodiscard]] inline qreal
devicePixelRatioOf(const QStyleOptionViewItem& option)
{
    return option.widget ? option.widget->devicePixelRatioF()
                         : qApp->devicePixelRatio();
}

// Where the style starts the row's name: its text rect's left edge plus a
// margin (QCommonStyle's PM_FocusFrameHMargin + 1)
[[nodiscard]] inline int nameLeft(const QStyleOptionViewItem& option)
{
    auto style = Internal::styleOf_(option);
    auto text_rect = style->subElementRect(
        QStyle::SE_ItemViewItemText,
        &option,
        option.widget);
    auto text_margin = style->pixelMetric(
                           QStyle::PM_FocusFrameHMargin,
                           nullptr,
                           option.widget) +
                       1;

    return text_rect.left() + text_margin;
}

// The square for a mark at the row's right end, vertically centered, its right
// edge where a label's would be (RowBadges::rects)
[[nodiscard]] inline QRect markRect(const QRect& rowRect, int extent)
{
    return QRect(
        rowRect.right() - ROW_BADGE_RIGHT_MARGIN - extent + 1,
        rowRect.top() + (rowRect.height() - extent) / 2,
        extent,
        extent);
}

// Let the style draw the row, with its name elided to end ROW_BADGE_GAP short
// of x, the left edge of whatever is at the right end. A name that already fits
// is unchanged. Only the name is touched, so selection, hover, and colors are
// what any row gets
inline void
drawWithNameBefore(QPainter* painter, const QStyleOptionViewItem& option, int x)
{
    auto elided = option;
    auto room = x - ROW_BADGE_GAP - nameLeft(option);
    elided.text =
        QFontMetrics(option.font)
            .elidedText(option.text, option.textElideMode, qMax(room, 0));

    Internal::styleOf_(option)
        ->drawControl(QStyle::CE_ItemViewItem, &elided, painter, option.widget);
}

} // namespace Fernanda::Ui::ItemRow
