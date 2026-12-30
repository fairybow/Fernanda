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

#include <QPalette>
#include <QRect>
#include <QWidget>

namespace Fernanda::Ui {

// Shows where a drag would land: a plain rectangle in one palette color, over
// its parent's content, hidden until showAt. A wash over a drop zone, or a line
// between two rows. The mouse goes through it, so the parent still gets the
// drag
class DropMark : public QWidget
{
public:
    DropMark(QPalette::ColorRole role, QWidget* parentDropTarget)
        : QWidget(parentDropTarget)
    {
        setup_(role);
    }

    // Show it over everything else in the parent, at rect in the parent's
    // coordinates
    void showAt(const QRect& rect)
    {
        setGeometry(rect);
        raise();
        show();
    }

private:
    void setup_(QPalette::ColorRole role)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setBackgroundRole(role);
        setAutoFillBackground(true);
        hide();
    }
};

} // namespace Fernanda::Ui
