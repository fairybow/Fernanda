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

#include <array>

#include <QColor>
#include <QImage>
#include <QRgb>
#include <QtMinMax>

// A rendered PDF page in other colors, dark or light (PdfPageView). Free
// functions, tested without a view.
//
// Each pixel's lightness is moved onto the line from ink (where black was) to
// paper (where white was), and its color kept as its offset from grey: so black
// text becomes the ink color, white the paper's, and red stays red. On a dark
// paper that flips lightness, so what was dark is light. A picture is recolored
// too; nothing in a rendered page says which pixels were a picture
namespace Fernanda::PdfRecolor {

namespace Internal {

// Lightness as HSL has it, (max + min) / 2, on 0–255
[[nodiscard]] inline int lightness_(int r, int g, int b)
{
    return (qMax(r, qMax(g, b)) + qMin(r, qMin(g, b))) / 2;
}

} // namespace Internal

// A copy of page laid over white (PDFium leaves what a page doesn't paint
// transparent), then recolored from ink to paper. Opaque, and the same size
[[nodiscard]] inline QImage
recolored(const QImage& page, const QColor& ink, const QColor& paper)
{
    // Premultiplied, a pixel over white is each channel plus what its alpha
    // leaves uncovered
    auto source = page.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QImage result(source.size(), QImage::Format_RGB32);

    // For each lightness, the grey it becomes, per channel
    std::array<int, 256> red{};
    std::array<int, 256> green{};
    std::array<int, 256> blue{};

    for (auto l = 0; l < 256; ++l) {
        red[l] = ink.red() + (paper.red() - ink.red()) * l / 255;
        green[l] = ink.green() + (paper.green() - ink.green()) * l / 255;
        blue[l] = ink.blue() + (paper.blue() - ink.blue()) * l / 255;
    }

    for (auto y = 0; y < result.height(); ++y) {
        auto* in = reinterpret_cast<const QRgb*>(source.constScanLine(y));
        auto* out = reinterpret_cast<QRgb*>(result.scanLine(y));

        for (auto x = 0; x < result.width(); ++x) {
            auto uncovered = 255 - qAlpha(in[x]);
            auto r = qRed(in[x]) + uncovered;
            auto g = qGreen(in[x]) + uncovered;
            auto b = qBlue(in[x]) + uncovered;
            auto l = Internal::lightness_(r, g, b);

            out[x] = qRgb(
                qBound(0, red[l] + r - l, 255),
                qBound(0, green[l] + g - l, 255),
                qBound(0, blue[l] + b - l, 255));
        }
    }

    return result;
}

} // namespace Fernanda::PdfRecolor
