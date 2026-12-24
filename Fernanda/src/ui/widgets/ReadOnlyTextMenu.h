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

#include <QAction>
#include <QCoreApplication>
#include <QKeySequence>
#include <QMenu>
#include <QObject>
#include <QPlainTextEdit>
#include <QPoint>
#include <QTextCursor>
#include <QTextDocument>

#include "ui/widgets/MenuText.h"

// The context menu of text that can be read but not edited: a diff, a license,
// the log. It's the text editor's menu (TextFileView) with only the items that
// apply, Copy and Select All
namespace Fernanda::Ui::ReadOnlyTextMenu {

// Open the menu for view at a point on the screen. It deletes itself when
// closed.
//
// The menu belongs to the view's window, not the view: a menu takes its
// parent's font and palette (Style::polish), and these views have fonts of
// their own. Each shortcut is a display-only hint (MenuText::withKey), since
// the view answers both keys itself
inline void open(QPlainTextEdit* view, const QPoint& globalPos)
{
    auto* menu = new QMenu(view->window());
    menu->setAttribute(Qt::WA_DeleteOnClose);

    auto* copy = menu->addAction(
        MenuText::withKey(
            QCoreApplication::translate("ReadOnlyTextMenu", "Copy"),
            QKeySequence::Copy));
    copy->setEnabled(view->textCursor().hasSelection());
    QObject::connect(copy, &QAction::triggered, view, &QPlainTextEdit::copy);

    menu->addSeparator();

    auto* select_all = menu->addAction(
        MenuText::withKey(
            QCoreApplication::translate("ReadOnlyTextMenu", "Select All"),
            QKeySequence::SelectAll));
    select_all->setEnabled(!view->document()->isEmpty());
    QObject::connect(
        select_all,
        &QAction::triggered,
        view,
        &QPlainTextEdit::selectAll);

    menu->popup(globalPos);
}

} // namespace Fernanda::Ui::ReadOnlyTextMenu
