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

#include <optional>

#include <QAbstractScrollArea>
#include <QJsonObject>
#include <QPoint>
#include <QScrollBar>
#include <QtMinMax>

#include <Coco/Time.h>

#include "core/WorkspaceKeys.h"

namespace Fernanda {

// A view's scroll position, both axes, as it goes into workspace.json and comes
// back. The view holds one, beside its ZoomState, and passes its scroll area to
// it. It can't be copied, since a scroll waiting to be applied points back to
// it (applyOnShow).
//
// A position read back waits for the view's first show, since a scroll bar has
// no range until the view is laid out. Until then it's also what's written, so
// a tab restored and never looked at keeps its place through the next save
class ScrollState
{
public:
    ScrollState() = default;

    ScrollState(const ScrollState&) = delete;
    ScrollState& operator=(const ScrollState&) = delete;

    void write(QJsonObject& state, const QAbstractScrollArea* area) const
    {
        auto position = pending_.value_or(
            QPoint{ area->horizontalScrollBar()->value(),
                    area->verticalScrollBar()->value() });

        state[WorkspaceKeys::VIEW_SCROLL_X] = position.x();
        state[WorkspaceKeys::VIEW_SCROLL_Y] = position.y();
    }

    // With neither axis saved, the view stays where it opened
    void read(const QJsonObject& state)
    {
        if (!state.contains(WorkspaceKeys::VIEW_SCROLL_X) &&
            !state.contains(WorkspaceKeys::VIEW_SCROLL_Y)) {
            return;
        }

        pending_ = QPoint{ state.value(WorkspaceKeys::VIEW_SCROLL_X).toInt(0),
                           state.value(WorkspaceKeys::VIEW_SCROLL_Y).toInt(0) };
    }

    // For the view's showEvent. Scrolls to a position read back, a tick later,
    // when the layout is done, and only once, so showing the tab again doesn't
    // move the reader. A position past the end lands at the end.
    //
    // area must be a child of the view that holds this: the tick is dropped
    // when area is destroyed, which a view does along with this
    void applyOnShow(QAbstractScrollArea* area)
    {
        if (!pending_) {
            return;
        }

        Coco::Time::onNextTick(area, [this, area] {
            if (!pending_) {
                return;
            }

            auto* h = area->horizontalScrollBar();
            auto* v = area->verticalScrollBar();
            h->setValue(qMin(pending_->x(), h->maximum()));
            v->setValue(qMin(pending_->y(), v->maximum()));

            pending_.reset();
        });
    }

private:
    // Read back, and not yet applied
    std::optional<QPoint> pending_{};
};

} // namespace Fernanda
