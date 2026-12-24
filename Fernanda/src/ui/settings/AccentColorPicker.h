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
#include <QColorDialog>
#include <QHBoxLayout>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRectF>
#include <QSize>
#include <QSizePolicy>
#include <QString>
#include <QWidget>

#include <Coco/Debug.h>
#include <Coco/Path.h>

#include "ui/UiConstants.h"
#include "ui/widgets/GlyphButton.h"

namespace Fernanda::Ui {

using namespace Qt::StringLiterals;

namespace Internal {

// The round swatch, filled with the accent in its palette, which the picker
// sets (setColorInUse)
class AccentSwatch_ : public QAbstractButton
{
    Q_OBJECT

public:
    explicit AccentSwatch_(QWidget* parentPicker)
        : QAbstractButton(parentPicker)
    {
        setup_();
    }

    ~AccentSwatch_() override { TRACER; }

    [[nodiscard]] QSize sizeHint() const override
    {
        return { ACCENT_SWATCH_EXTENT, ACCENT_SWATCH_EXTENT };
    }

protected:
    // The keyboard-focus ring is a gap away from the color, inside the
    // widget, as the toggle switch's is
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        auto inset = ACCENT_SWATCH_FOCUS_MARGIN;
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().color(QPalette::Accent));
        painter.drawEllipse(
            QRectF(rect()).adjusted(inset, inset, -inset, -inset));

        if (hasFocus()) {
            auto half_pen = TOGGLE_FOCUS_RING_WIDTH / 2.0;

            painter.setPen(QPen(
                palette().color(TOGGLE_FOCUS_RING_ROLE),
                TOGGLE_FOCUS_RING_WIDTH));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(
                QRectF(rect())
                    .adjusted(half_pen, half_pen, -half_pen, -half_pen));
        }
    }

private:
    void setup_()
    {
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
};

// The arrow that goes back to the theme's accent. Reached by Tab, unlike most
// glyph buttons, since nothing else in the window does what it does
class AccentResetButton_ : public GlyphButton
{
    Q_OBJECT

public:
    explicit AccentResetButton_(QWidget* parentPicker)
        : GlyphButton(
              ACCENT_RESET_BUTTON_EXTENT,
              ACCENT_RESET_BUTTON_ICON_EXTENT,
              parentPicker)
    {
        setFocusPolicy(Qt::TabFocus);
    }

    ~AccentResetButton_() override { TRACER; }

protected:
    [[nodiscard]] Coco::Path glyphPath() const override
    {
        return u":/lucide/RotateCcw.svg"_s;
    }

    [[nodiscard]] QPalette::ColorRole glyphRole() const override
    {
        return ACCENT_RESET_BUTTON_ICON_ROLE;
    }
};

} // namespace Internal

// The control for an accent color, Obsidian's: a swatch that opens a color
// dialog, and a reset button before it that goes back to the theme's accent,
// greyed while that's what is used.
//
// The dialog is Qt's own on every platform, so it's drawn as the rest of
// Fernanda is. It's opened with open(), never exec() (see "Dialogs and event
// loops" in docs/Architecture.md), and a color applies on OK
class AccentColorPicker : public QWidget
{
    Q_OBJECT

public:
    // color is the chosen accent as "#rrggbb", or empty for the theme's
    AccentColorPicker(const QString& color, QWidget* parent)
        : QWidget(parent)
    {
        setup_(color);
    }

    ~AccentColorPicker() override { TRACER; }

    // The accent to show, chosen or not. It isn't read from the window, since
    // it may be the editor's
    void setColorInUse(const QColor& color)
    {
        QPalette palette{};
        palette.setColor(QPalette::Accent, color);
        swatch_->setPalette(palette);
    }

signals:
    // The user chose a color, given as "#rrggbb", or reset it, given as empty
    void colorChosen(const QString& color);

private:
    Internal::AccentResetButton_* reset_ =
        new Internal::AccentResetButton_(this);
    Internal::AccentSwatch_* swatch_ = new Internal::AccentSwatch_(this);

    void setup_(const QString& color)
    {
        reset_->setToolTip(tr("Use the theme's accent color"));
        reset_->setAccessibleName(reset_->toolTip());
        reset_->setEnabled(!color.isEmpty());

        swatch_->setToolTip(tr("Choose a color"));
        swatch_->setAccessibleName(swatch_->toolTip());

        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(ACCENT_PICKER_SPACING);
        layout->addWidget(reset_);
        layout->addWidget(swatch_);

        connect(reset_, &QAbstractButton::clicked, this, [this] {
            choose_(QString{});
        });
        connect(
            swatch_,
            &QAbstractButton::clicked,
            this,
            &AccentColorPicker::openColorDialog_);
    }

    void choose_(const QString& color)
    {
        reset_->setEnabled(!color.isEmpty());
        emit colorChosen(color);
    }

    void openColorDialog_()
    {
        auto* dialog = new QColorDialog(
            swatch_->palette().color(QPalette::Accent),
            window());
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setOption(QColorDialog::DontUseNativeDialog);
        dialog->setWindowTitle(tr("Accent color"));

        connect(
            dialog,
            &QColorDialog::colorSelected,
            this,
            [this](const QColor& color) { choose_(color.name()); });

        dialog->open();
    }
};

} // namespace Fernanda::Ui
