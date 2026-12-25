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

#include <cmath>

#include <QColor>
#include <QLineF>
#include <QPaintDevice>
#include <QPainter>
#include <QRectF>
#include <QtMinMax>
#include <QtNumeric>

namespace Fernanda::Ui::Hairline {

// A one-pixel line, horizontal or vertical, centered on line and running its
// length. Shared by the style and every widget that draws a line of its own, so
// they all match.
//
// It's a whole number of device pixels thick: the scale rounded down, and at
// least one, as browsers draw a 1px border. A band one logical pixel thick is
// 1.25 device pixels at 125%, and Qt fills it as one row or two depending on
// where it lands, so lines meant to match come out in two thicknesses. A band a
// whole number of rows thick always covers that many.
//
// width is for a line meant to be thicker than one pixel (Splitter), and is
// rounded down the same way
inline void
draw(QPainter* painter, const QLineF& line, const QColor& color, int width = 1)
{
    auto ratio = painter->device()->devicePixelRatio();
    auto device_pixels = qMax(1.0, std::floor(ratio * width));
    auto thickness = device_pixels / ratio;

    QRectF band{};

    if (qFuzzyIsNull(line.dy())) {
        band = QRectF(
            qMin(line.x1(), line.x2()),
            line.y1() - thickness / 2,
            qAbs(line.dx()),
            thickness);
    } else {
        band = QRectF(
            line.x1() - thickness / 2,
            qMin(line.y1(), line.y2()),
            thickness,
            qAbs(line.dy()));
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillRect(band, color);
    painter->restore();
}

} // namespace Fernanda::Ui::Hairline
