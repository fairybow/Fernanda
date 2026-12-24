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

#include <QContextMenuEvent>
#include <QFont>
#include <QFrame>
#include <QMetaObject>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QString>

#include <Coco/Debug.h>

#include "ui/ThemePalettes.h"
#include "ui/widgets/ReadOnlyTextMenu.h"

namespace Fernanda {

class LogView : public QPlainTextEdit
{
    Q_OBJECT

public:
    LogView()
        : QPlainTextEdit(nullptr)
    {
        setReadOnly(true);
        setFont(QFont("Consolas", 9));
        setStyleSheet(R"(
                QPlainTextEdit {
                    background-color: #1a1a1a;
                    color: #e0e0e0;
                    selection-background-color: #e0e0e0;
                    selection-color: #1a1a1a;
                }
        )");

        // The log is dark whatever the system is, so its scroll bar is the one
        // a dark window has
        verticalScrollBar()->setPalette(Ui::ThemePalettes::dark());

        // The log fills its window, so it needs no frame, which the style would
        // draw in the accent while it has the focus
        setFrameShape(QFrame::NoFrame);
        setLineWrapMode(QPlainTextEdit::WidgetWidth);
        resize(800, 500);

        setAttribute(Qt::WA_DeleteOnClose);
        setWindowFlag(Qt::Window);

        Coco::Debug::setLogSink([this](const QString& msg) {
            QMetaObject::invokeMethod(
                this,
                [this, msg] { appendPlainText(msg); },
                Qt::QueuedConnection);
        });
    }

    ~LogView() override
    {
        TRACER;
        Coco::Debug::setLogSink(nullptr);
    }

protected:
    void contextMenuEvent(QContextMenuEvent* event) override
    {
        Ui::ReadOnlyTextMenu::open(this, event->globalPos());
    }
};

} // namespace Fernanda
