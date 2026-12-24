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
#include <QEasingCurve>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizePolicy>
#include <QVariant>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMinMax>

#include <Coco/Debug.h>

#include "ui/UiConstants.h"
#include "ui/widgets/Colors.h"

namespace Fernanda::Ui {

// A pill-shaped on/off switch, the control for every yes/no setting, as in
// Obsidian's settings. A checkable QAbstractButton, so checked(), toggled,
// Space, tab order, and accessibility are inherited; it only paints.
//
// The look is Obsidian's: a white thumb on the right of a track in the accent
// when on, and on the left of a grey one when off. The track's colors come from
// the palette, so a theme change restyles it. The thumb stays white, on a light
// accent too, since its place says as much as its color.
//
// One progress value, 0 to 1, animates a flip, and every part (the thumb's
// position, the track's color) is drawn from it. A change while hidden jumps to
// its end, so a page never opens mid-slide.
//
// A click doesn't take focus, as in Obsidian, so the focus ring, drawn in a
// margin around the pill, shows only for the keyboard
class ToggleSwitch : public QAbstractButton
{
    Q_OBJECT

public:
    explicit ToggleSwitch(QWidget* parent)
        : QAbstractButton(parent)
    {
        setup_();
    }

    ~ToggleSwitch() override { TRACER; }

    // The pill plus the focus ring's margin on every side, so the ring is
    // drawn inside the widget rather than clipped at its edge
    [[nodiscard]] QSize sizeHint() const override
    {
        return { TOGGLE_WIDTH + 2 * TOGGLE_FOCUS_MARGIN,
                 TOGGLE_HEIGHT + 2 * TOGGLE_FOCUS_MARGIN };
    }

    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        // Disabled: the same switch, faded. Its on/off state stays readable,
        // which the palette's Disabled colors don't promise for every role
        if (!isEnabled()) {
            painter.setOpacity(TOGGLE_DISABLED_OPACITY);
        }

        auto p = progress_;
        auto track = trackRect_();
        auto radius = track.height() / 2.0;
        auto colors = palette();

        painter.setPen(Qt::NoPen);
        painter.setBrush(
            Colors::blend(
                Colors::blend(
                    colors.color(QPalette::Window),
                    colors.color(QPalette::WindowText),
                    TOGGLE_OFF_TRACK_STRENGTH),
                colors.color(TOGGLE_ON_TRACK_ROLE),
                p));
        painter.drawRoundedRect(track, radius, radius);

        // The thumb slides along the track's centerline, between the centers
        // of the track's two round ends
        auto left_x = track.left() + radius;
        auto right_x = track.right() - radius;
        QPointF center(left_x + (right_x - left_x) * p, track.center().y());
        auto thumb_radius = TOGGLE_THUMB_DIAMETER / 2.0;

        painter.setBrush(TOGGLE_THUMB_COLOR);
        painter.drawEllipse(center, thumb_radius, thumb_radius);

        // Our own focus ring, a pill outline in the margin around the track.
        // Not the style's PE_FrameFocusRect: the Windows 11 style draws that as
        // a filled box over the whole widget, which buries the switch
        if (hasFocus()) {
            auto ring_inset = TOGGLE_FOCUS_RING_WIDTH / 2.0;
            auto ring = QRectF(rect()).adjusted(
                ring_inset,
                ring_inset,
                -ring_inset,
                -ring_inset);
            auto ring_radius = ring.height() / 2.0;

            painter.setPen(QPen(
                colors.color(TOGGLE_FOCUS_RING_ROLE),
                TOGGLE_FOCUS_RING_WIDTH));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(ring, ring_radius, ring_radius);
        }
    }

private:
    // 0 = off, 1 = on; between the two only while animating
    qreal progress_ = 0.0;
    QVariantAnimation* animation_ = new QVariantAnimation(this);

    void setup_()
    {
        setCheckable(true);
        setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        animation_->setDuration(TOGGLE_ANIMATION_MS);
        animation_->setEasingCurve(QEasingCurve::InOutCubic);

        connect(
            animation_,
            &QVariantAnimation::valueChanged,
            this,
            [this](const QVariant& value) {
                progress_ = value.toReal();
                update();
            });

        connect(this, &QAbstractButton::toggled, this, [this](bool checked) {
            auto target = checked ? 1.0 : 0.0;
            animation_->stop();

            if (!isVisible()) {
                progress_ = target;
                update();
                return;
            }

            // From wherever the thumb is now, so flipping mid-slide reverses
            // smoothly instead of snapping to an end first
            animation_->setStartValue(progress_);
            animation_->setEndValue(target);
            animation_->start();
        });
    }

    // Centered in the widget at the pill's own size, inside the focus ring's
    // margin, so a layout that stretches the widget doesn't stretch the pill
    [[nodiscard]] QRectF trackRect_() const
    {
        auto w = qMin(TOGGLE_WIDTH, width());
        auto h = qMin(TOGGLE_HEIGHT, height());
        return QRectF((width() - w) / 2.0, (height() - h) / 2.0, w, h);
    }
};

} // namespace Fernanda::Ui
