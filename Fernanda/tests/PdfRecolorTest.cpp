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

#include <QColor>
#include <QImage>
#include <QObject>
#include <QRgb>
#include <QTest>

#include "views/PdfRecolor.h"

namespace PdfRecolor = Fernanda::PdfRecolor;

// A rendered page in other colors, a dark palette's in most of these: black to
// the ink color, white and anything left transparent to the paper color, greys
// between, and a color kept as a color.
//
// Qt Test runs every private slot as a test
class PdfRecolorTest : public QObject
{
    Q_OBJECT

private:
    static constexpr auto INK_ = QColor(230, 230, 230);
    static constexpr auto PAPER_ = QColor(30, 30, 30);

    // The one pixel of a 1×1 page of color, recolored
    [[nodiscard]] static QColor recolored_(const QColor& color)
    {
        QImage page(1, 1, QImage::Format_ARGB32_Premultiplied);
        page.fill(color);
        return PdfRecolor::recolored(page, INK_, PAPER_).pixelColor(0, 0);
    }

private slots:
    void blackBecomesInk() { QCOMPARE(recolored_(Qt::black), INK_); }

    void whiteBecomesPaper() { QCOMPARE(recolored_(Qt::white), PAPER_); }

    // PDFium leaves what a page doesn't paint transparent
    void transparentBecomesPaper()
    {
        QCOMPARE(recolored_(Qt::transparent), PAPER_);
    }

    // Lightness flips: a dark grey lands nearer the ink, a light one nearer
    // the paper, and both stay grey
    void greysFlipBetweenInkAndPaper()
    {
        auto dark = recolored_(QColor(64, 64, 64));
        auto light = recolored_(QColor(192, 192, 192));

        QVERIFY(dark.lightness() > light.lightness());
        QCOMPARE(dark.red(), dark.blue());
        QCOMPARE(light.red(), light.blue());
    }

    // Red ink stays red, and dark blue becomes a lighter blue
    void colorsKeepTheirHue()
    {
        auto red = recolored_(QColor(255, 0, 0));
        QVERIFY(red.red() > red.green() && red.red() > red.blue());

        auto blue = recolored_(QColor(0, 0, 128));
        QVERIFY(blue.blue() > blue.red() && blue.blue() > blue.green());
        QVERIFY(blue.lightness() > QColor(0, 0, 128).lightness());
    }

    // On a light paper nothing flips: a dark grey stays darker than a light one
    void aLightPaperKeepsDarkDark()
    {
        QColor ink(26, 53, 80);
        QColor paper(242, 235, 219);

        QImage page(4, 1, QImage::Format_ARGB32_Premultiplied);
        page.setPixelColor(0, 0, Qt::black);
        page.setPixelColor(1, 0, QColor(64, 64, 64));
        page.setPixelColor(2, 0, QColor(192, 192, 192));
        page.setPixelColor(3, 0, Qt::white);

        auto result = PdfRecolor::recolored(page, ink, paper);

        QCOMPARE(result.pixelColor(0, 0), ink);
        QCOMPARE(result.pixelColor(3, 0), paper);
        QVERIFY(
            result.pixelColor(1, 0).lightness() <
            result.pixelColor(2, 0).lightness());
    }

    void theResultIsOpaqueAndTheSameSize()
    {
        QImage page(7, 3, QImage::Format_ARGB32_Premultiplied);
        page.fill(Qt::transparent);

        auto result = PdfRecolor::recolored(page, INK_, PAPER_);

        QCOMPARE(result.size(), page.size());
        QVERIFY(!result.hasAlphaChannel());
    }
};

QTEST_MAIN(PdfRecolorTest)
#include "PdfRecolorTest.moc"
