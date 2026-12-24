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

#include <numbers>

#include <QAbstractButton>
#include <QBrush>
#include <QButtonGroup>
#include <QColor>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizePolicy>
#include <QString>
#include <QWidget>

#include <Coco/Debug.h>

#include "core/app/Themes.h"
#include "core/vault/ThemeChoice.h"
#include "ui/Style.h"
#include "ui/UiConstants.h"

namespace Fernanda::Ui {

namespace Internal {

// One choice's circle: white for light, dark for dark, split corner to corner
// between them for the system's, and the gradient of Fernanda's icon for a
// custom theme. The colors are fixed, since they say what the choice is and not
// what's in use. The chosen one has a ring around it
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
        painter.setBrush(fill_(circle));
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

    [[nodiscard]] QBrush fill_(const QRectF& circle) const
    {
        switch (theme_) {
        case ThemeChoice::System:
        case ThemeChoice::Light:
            return THEME_SWATCH_LIGHT;
        case ThemeChoice::Dark:
            return THEME_SWATCH_DARK;
        case ThemeChoice::Custom:
            break;
        }

        // Between the points where the diagonal meets the circle, as the icon's
        // runs
        auto reach = circle.width() / 2.0 * std::numbers::sqrt2 / 2.0;
        QPointF corner(reach, reach);
        QLinearGradient gradient(
            circle.center() - corner,
            circle.center() + corner);

        for (const auto& [position, color] : THEME_SWATCH_CUSTOM) {
            gradient.setColorAt(position, color);
        }

        return gradient;
    }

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

// The control for one part's theme: a circle each for the system's, light,
// dark, and custom, of which one is chosen, and beside them a list of the
// custom themes, enabled while custom is chosen. The circles are one exclusive
// group, so Tab reaches the chosen one and the arrow keys move the choice, as
// with radio buttons.
//
// The list follows the themes folder. A vault's theme that this computer
// doesn't have is listed first and labeled so, as a missing font is
// (FontFamilyBox)
class ThemePicker : public QWidget
{
    Q_OBJECT

public:
    // themes is App's, borrowed. customTheme is the name of the custom theme
    // picked, chosen or not
    ThemePicker(
        Themes* themes,
        ThemePart part,
        ThemeChoice theme,
        const QString& customTheme,
        QWidget* parent)
        : QWidget(parent)
        , themes_(themes)
        , part_(part)
        , customTheme_(customTheme)
    {
        setup_(theme);
    }

    ~ThemePicker() override { TRACER; }

signals:
    void themeChosen(ThemeChoice theme);
    void customThemeChosen(const QString& name);

private:
    Themes* themes_;
    ThemePart part_;
    QString customTheme_;

    QButtonGroup* swatches_ = new QButtonGroup(this);
    QComboBox* customThemes_ = new QComboBox(this);

    void setup_(ThemeChoice theme)
    {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(THEME_PICKER_SPACING);

        addSwatch_(ThemeChoice::System, tr("Follow system"));
        addSwatch_(ThemeChoice::Light, tr("Light"));
        addSwatch_(ThemeChoice::Dark, tr("Dark"));
        addSwatch_(ThemeChoice::Custom, tr("Custom"));

        // As wide whatever themes there are, so the circles of the two rows
        // stay in line
        customThemes_->setSizeAdjustPolicy(
            QComboBox::AdjustToMinimumContentsLengthWithIcon);
        customThemes_->setMinimumContentsLength(THEME_BOX_MIN_CHARS);
        customThemes_->setEnabled(theme == ThemeChoice::Custom);
        layout->addWidget(customThemes_);
        fillCustomThemes_();

        swatches_->button(static_cast<int>(theme))->setChecked(true);

        connect(
            swatches_,
            &QButtonGroup::idToggled,
            this,
            [this](int id, bool checked) {
                if (checked) {
                    auto chosen = static_cast<ThemeChoice>(id);
                    customThemes_->setEnabled(chosen == ThemeChoice::Custom);
                    emit themeChosen(chosen);
                }
            });

        connect(customThemes_, &QComboBox::activated, this, [this](int index) {
            customTheme_ = customThemes_->itemData(index).toString();
            emit customThemeChosen(customTheme_);
        });

        connect(
            themes_,
            &Themes::changed,
            this,
            &ThemePicker::fillCustomThemes_);
    }

    // Each item's data is the theme's name, which a missing one's label isn't
    void fillCustomThemes_()
    {
        customThemes_->clear();

        auto names = themes_->names(part_);

        if (!names.contains(customTheme_)) {
            customThemes_->addItem(
                tr("%1 (not installed)").arg(customTheme_),
                customTheme_);
        }

        for (const auto& name : names) {
            customThemes_->addItem(name, name);
        }

        customThemes_->setCurrentIndex(customThemes_->findData(customTheme_));
    }

    void addSwatch_(ThemeChoice theme, const QString& name)
    {
        auto* swatch = new Internal::ThemeSwatch_(theme, name, this);
        swatches_->addButton(swatch, static_cast<int>(theme));
        layout()->addWidget(swatch);
    }
};

} // namespace Fernanda::Ui
