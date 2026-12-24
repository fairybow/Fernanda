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

#include <QAbstractButton>
#include <QColor>
#include <QPainter>
#include <QPen>
#include <QRectF>
#include <QSize>
#include <QSizePolicy>
#include <QWidget>

#include "ui/UiConstants.h"

namespace Fernanda::Ui {

// A round, color-filled button in the settings: the base of an accent's swatch
// (AccentColorPicker) and of a theme's circle (ThemePicker). It has the size,
// and says where the circle and the ring around it go; a subclass draws them.
//
// Like the toggle switch, it takes the focus from Tab but not from a click
class Swatch : public QAbstractButton
{
    Q_OBJECT

public:
    explicit Swatch(QWidget* parentPicker)
        : QAbstractButton(parentPicker)
    {
        setup_();
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        return { SWATCH_EXTENT, SWATCH_EXTENT };
    }

protected:
    // Inside the widget by enough to leave room for the ring and a gap
    [[nodiscard]] QRectF circle() const
    {
        return QRectF(rect()).adjusted(
            SWATCH_RING_MARGIN,
            SWATCH_RING_MARGIN,
            -SWATCH_RING_MARGIN,
            -SWATCH_RING_MARGIN);
    }

    void drawRing(QPainter* painter, const QColor& color) const
    {
        auto half_pen = SWATCH_RING_WIDTH / 2.0;

        painter->setPen(QPen(color, SWATCH_RING_WIDTH));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(
            QRectF(rect()).adjusted(half_pen, half_pen, -half_pen, -half_pen));
    }

private:
    void setup_()
    {
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
};

} // namespace Fernanda::Ui
