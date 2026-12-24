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

#include <QColor>
#include <QEvent>
#include <QLineF>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QRect>
#include <QRectF>
#include <QResizeEvent>
#include <QSplitter>
#include <QSplitterHandle>
#include <QWidget>

#include <Coco/Debug.h>

#include "ui/Style.h"
#include "ui/UiConstants.h"

namespace Fernanda::Ui {

namespace Internal {

// Splitter's handle: the style's one-pixel divider, and, under the pointer or
// dragged, a thicker line in the accent.
//
// Only the drawing is thicker. A handle this thin is already a few pixels wide
// to the mouse, lying over the widgets beside it, and QSplitterHandle masks its
// painting to the one pixel. Lit, the mask is opened to the thicker line.
// Unlit, it's Qt's own: a wider one would lie over the text beside it, which
// could then no longer be scrolled by moving pixels.
//
// A handle that can't move, such as the one over a closed Drawer, doesn't light
// up or change the pointer
class SplitterHandle_ : public QSplitterHandle
{
    Q_OBJECT

public:
    SplitterHandle_(Qt::Orientation orientation, QSplitter* parentSplitter)
        : QSplitterHandle(orientation, parentSplitter)
    {
    }

    ~SplitterHandle_() override { TRACER; }

protected:
    bool event(QEvent* event) override
    {
        auto result = QSplitterHandle::event(event);

        if (event->type() == QEvent::HoverEnter) {
            hovered_ = true;
            updateLit_();
        } else if (event->type() == QEvent::HoverLeave) {
            hovered_ = false;
            updateLit_();
        }

        return result;
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        QSplitterHandle::mousePressEvent(event);
        pressed_ = event->buttons().testFlag(Qt::LeftButton);
        updateLit_();
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        QSplitterHandle::mouseReleaseEvent(event);
        pressed_ = event->buttons().testFlag(Qt::LeftButton);
        updateLit_();
    }

    // Qt sets its mask again here
    void resizeEvent(QResizeEvent* event) override
    {
        QSplitterHandle::resizeEvent(event);

        if (lit_) {
            setMask(litRect_());
        }
    }

    void paintEvent(QPaintEvent* event) override
    {
        if (!lit_) {
            QSplitterHandle::paintEvent(event);
            return;
        }

        QRectF area(contentsRect());
        auto center = area.center();

        // A horizontal splitter's handle stands upright
        auto line =
            (orientation() == Qt::Horizontal)
                ? QLineF(center.x(), area.top(), center.x(), area.bottom())
                : QLineF(area.left(), center.y(), area.right(), center.y());

        QPainter painter(this);
        Style::drawHairline(
            &painter,
            line,
            palette().color(SPLITTER_LIT_ROLE),
            SPLITTER_LIT_WIDTH);
    }

private:
    bool hovered_ = false;
    bool pressed_ = false;
    bool lit_ = false;

    // Whether the widgets on either side leave this handle anywhere to go
    [[nodiscard]] bool canMove_()
    {
        auto minimum = 0;
        auto maximum = 0;
        auto index = splitter()->indexOf(this);
        splitter()->getRange(index, &minimum, &maximum);
        return minimum < maximum;
    }

    [[nodiscard]] QRect litRect_() const
    {
        auto beside = (SPLITTER_LIT_WIDTH - 1) / 2;

        return orientation() == Qt::Horizontal
                   ? contentsRect().adjusted(-beside, 0, beside, 0)
                   : contentsRect().adjusted(0, -beside, 0, beside);
    }

    void updateLit_()
    {
        auto can_move = canMove_();
        auto lit = can_move && (hovered_ || pressed_);

        if (can_move) {
            setCursor(
                orientation() == Qt::Horizontal ? Qt::SplitHCursor
                                                : Qt::SplitVCursor);
        } else {
            unsetCursor();
        }

        if (lit == lit_) {
            return;
        }

        lit_ = lit;

        if (lit_) {
            setMask(litRect_());
            update();
            return;
        }

        // Painted now, before the mask narrows, so the widgets beside the line
        // are drawn again where it lay over them. Narrowing the mask first
        // leaves the accent on any that are opaque
        repaint();
        setMask(contentsRect());
    }
};

} // namespace Internal

// A QSplitter whose dividers light up in the accent under the pointer and while
// dragged, as Obsidian's do. Every divider the user can drag is one of these
class Splitter : public QSplitter
{
    Q_OBJECT

public:
    explicit Splitter(Qt::Orientation orientation, QWidget* parent = nullptr)
        : QSplitter(orientation, parent)
    {
    }

    ~Splitter() override { TRACER; }

protected:
    QSplitterHandle* createHandle() override
    {
        return new Internal::SplitterHandle_(orientation(), this);
    }
};

} // namespace Fernanda::Ui
