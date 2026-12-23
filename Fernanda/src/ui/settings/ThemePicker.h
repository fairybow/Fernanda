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
#include <QButtonGroup>
#include <QColor>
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

#include "core/vault/ThemeChoice.h"
#include "ui/Style.h"
#include "ui/UiConstants.h"

namespace Fernanda::Ui {

namespace Internal {

// One theme's circle: white for light, dark for dark, and split corner to
// corner between them for the system's. The colors are fixed, since they say
// what the choice is and not what's in use. The chosen one has a ring around it
// in the accent, or, with the keyboard focus, in the focus ring's color
class ThemeSwatch_ : public QAbstractButton
{
    Q_OBJECT

public:
    ThemeSwatch_(ThemeChoice theme, const QString& name, QWidget* parentPicker)
        : QAbstractButton(parentPicker)
        , theme_(theme)
    {
        setup_(name);
    }

    ~ThemeSwatch_() override { TRACER; }

    [[nodiscard]] QSize sizeHint() const override
    {
        return { THEME_SWATCH_EXTENT, THEME_SWATCH_EXTENT };
    }

protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        auto inset = THEME_SWATCH_RING_MARGIN;
        auto circle = QRectF(rect()).adjusted(inset, inset, -inset, -inset);

        painter.setPen(Qt::NoPen);
        painter.setBrush(
            theme_ == ThemeChoice::Dark ? THEME_SWATCH_DARK
                                        : THEME_SWATCH_LIGHT);
        painter.drawEllipse(circle);

        // The lower right half, from the lower left corner's direction to the
        // upper right's. QPainter's angles are sixteenths of a degree,
        // counterclockwise from three o'clock
        if (theme_ == ThemeChoice::System) {
            painter.setBrush(THEME_SWATCH_DARK);
            painter.drawChord(circle, 225 * 16, 180 * 16);
        }

        // An outline, so a white circle shows on a light page and a dark one
        // on a dark page
        painter.setPen(QPen(palette().color(THEME_SWATCH_OUTLINE_ROLE), 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(circle.adjusted(0.5, 0.5, -0.5, -0.5));

        if (isChecked()) {
            auto half_pen = THEME_SWATCH_RING_WIDTH / 2.0;
            auto role = hasFocus() ? TOGGLE_FOCUS_RING_ROLE : QPalette::Accent;

            painter.setPen(
                QPen(palette().color(role), THEME_SWATCH_RING_WIDTH));
            painter.drawEllipse(
                QRectF(rect())
                    .adjusted(half_pen, half_pen, -half_pen, -half_pen));
        }
    }

private:
    ThemeChoice theme_;

    void setup_(const QString& name)
    {
        setCheckable(true);
        setToolTip(name);
        setAccessibleName(name);
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
};

} // namespace Internal

// The control for a theme: a circle each for the system's, light, and dark, of
// which one is chosen. The circles are one exclusive group, so Tab reaches the
// chosen one and the arrow keys move the choice, as with radio buttons
class ThemePicker : public QWidget
{
    Q_OBJECT

public:
    ThemePicker(ThemeChoice theme, QWidget* parent)
        : QWidget(parent)
    {
        setup_(theme);
    }

    ~ThemePicker() override { TRACER; }

signals:
    void themeChosen(ThemeChoice theme);

private:
    QButtonGroup* swatches_ = new QButtonGroup(this);

    void setup_(ThemeChoice theme)
    {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(THEME_PICKER_SPACING);

        addSwatch_(ThemeChoice::System, tr("Follow system"));
        addSwatch_(ThemeChoice::Light, tr("Light"));
        addSwatch_(ThemeChoice::Dark, tr("Dark"));

        swatches_->button(static_cast<int>(theme))->setChecked(true);

        connect(
            swatches_,
            &QButtonGroup::idToggled,
            this,
            [this](int id, bool checked) {
                if (checked) {
                    emit themeChosen(static_cast<ThemeChoice>(id));
                }
            });
    }

    void addSwatch_(ThemeChoice theme, const QString& name)
    {
        auto* swatch = new Internal::ThemeSwatch_(theme, name, this);
        swatches_->addButton(swatch, static_cast<int>(theme));
        layout()->addWidget(swatch);
    }
};

} // namespace Fernanda::Ui
