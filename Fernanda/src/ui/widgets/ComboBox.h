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

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QComboBox>
#include <QEvent>
#include <QGuiApplication>
#include <QMargins>
#include <QObject>
#include <QRect>
#include <QScreen>
#include <QStyle>
#include <QWidget>
#include <QtMinMax>

#include <Coco/Debug.h>

#include "ui/UiConstants.h"

namespace Fernanda::Ui {

// A drop-down list for Fernanda's own style (Style), which draws the list as a
// menu. Qt opens such a list with the selected row over the box, but grows it
// to hold every item, whatever maxVisibleItems says, and one that reaches the
// screen's edge slides off that row.
//
// This one's list is COMBO_POPUP_MAX_ROWS tall at most, with a scroll bar past
// that, and opens with the selected row over the box. Staying on the screen
// comes first: near an edge the list moves as far as it must, and on a screen
// too short for all its rows it shows fewer (Qt shortens it)
class ComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit ComboBox(QWidget* parent)
        : QComboBox(parent)
    {
    }

    ~ComboBox() override { TRACER; }

    void showPopup() override
    {
        // Qt turns a menu-style list's scroll bar off, for arrows at its ends
        // that Style leaves out
        view()->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        view()->window()->setMaximumHeight(maxPopupHeight_());
        view()->window()->installEventFilter(this);

        QComboBox::showPopup();

        // Qt scrolls the list again once it's shown
        scrollToSelected_();
    }

protected:
    // The list is put in place on its window's Show event, which Qt sends
    // after sizing the window but before the system shows it. Moved any later,
    // it could be seen to jump
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show && watched == view()->window()) {
            scrollToSelected_();
            placePopup_();
        }

        return QComboBox::eventFilter(watched, event);
    }

private:
    // The height of a list showing the most rows it may: the rows, and what
    // the list's window has around them, as QComboBox::showPopup adds it up
    [[nodiscard]] int maxPopupHeight_() const
    {
        auto margins = view()->window()->contentsMargins();

        return COMBO_POPUP_MAX_ROWS * view()->sizeHintForRow(0) +
               margins.top() + margins.bottom() +
               2 * style()->pixelMetric(QStyle::PM_MenuVMargin, nullptr, this);
    }

    // Scroll a long list so the selected row is halfway down it, or as near as
    // the list's ends allow. Qt has already scrolled to the row, but one near
    // the start it puts halfway down the rows above it alone, which leaves the
    // first items scrolled away when there was room for them.
    //
    // Goes by the rows the list has room for, which on a short screen can be
    // fewer than COMBO_POPUP_MAX_ROWS
    void scrollToSelected_()
    {
        auto rows = view()->viewport()->height() / view()->sizeHintForRow(0);
        auto first = qMax(0, currentIndex() - rows / 2);

        view()->scrollTo(
            model()->index(first, modelColumn(), rootModelIndex()),
            QAbstractItemView::PositionAtTop);
    }

    // Put the selected row over the box, once the list is scrolled to it. The
    // row is measured within the list's window: until that is shown, asking
    // for a place on the screen can answer from where it last opened
    void placePopup_()
    {
        auto row = view()->visualRect(view()->currentIndex());

        if (!row.isValid()) {
            return;
        }

        auto* popup = view()->window();
        auto row_y = view()->viewport()->mapTo(popup, row.center()).y();
        auto box_y = mapToGlobal(rect().center()).y();
        auto top = box_y - row_y;

        // The screen Qt fitted the list to, which is the box's. The window's
        // own can be another, when it lies across two
        auto* fitted = QGuiApplication::screenAt(popup->geometry().center());
        auto available = (fitted ? fitted : screen())->availableGeometry();
        auto lowest = available.bottom() + 1 - popup->height();

        popup->move(popup->x(), qMax(available.top(), qMin(top, lowest)));
    }
};

} // namespace Fernanda::Ui
