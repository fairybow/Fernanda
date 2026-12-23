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

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QObject>
#include <QPalette>
#include <QWidget>

#if defined(Q_OS_WIN)
#    include <Windows.h>
#    include <dwmapi.h>
#endif

namespace Fernanda::Ui {

// Keeps each window's title bar as light or dark as the window under it, on
// Windows. Qt colors every title bar for the application's own light or dark
// mode, whatever a window's palette is, so a vault whose window theme isn't the
// system's, and its dialogs, would have a title bar of the other kind.
//
// An event filter on the application, since dialogs and message boxes are made
// all over. A window's title bar is set when the window shows and when its
// palette changes. It's set again after the application's palette changes, as
// Qt has just set it itself: the application's filters see an event only after
// the platform's own window has had it.
//
// Does nothing elsewhere: Linux window managers draw their own title bars, and
// macOS colors one by its window's appearance, which would need its own code
class TitleBars : public QObject
{
public:
    explicit TitleBars(QObject* parentApp)
        : QObject(parentApp)
    {
        qApp->installEventFilter(this);
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::PaletteChange:
            if (auto* widget = qobject_cast<QWidget*>(watched)) {
                match_(widget);
            }
            break;

        case QEvent::ApplicationPaletteChange:
            if (watched->isWindowType()) {
                for (auto* widget : QApplication::topLevelWidgets()) {
                    if (widget->windowHandle() == watched) {
                        match_(widget);
                    }
                }
            }
            break;

        default:
            break;
        }

        return QObject::eventFilter(watched, event);
    }

private:
    // Only a window that's been made and has a title bar: not a menu, a
    // tooltip, or a drop-down list
    static void match_(const QWidget* widget)
    {
        if (!widget->isWindow() || !widget->internalWinId() ||
            widget->windowFlags().testFlag(Qt::FramelessWindowHint)) {
            return;
        }

        if (auto type = widget->windowType();
            type != Qt::Window && type != Qt::Dialog) {
            return;
        }

        // A window colored by a style sheet of its own (the debug log's) isn't
        // in a theme, so its title bar is the system's
        const auto& palette = widget->styleSheet().isEmpty()
                                  ? widget->palette()
                                  : QGuiApplication::palette();

        auto dark = palette.color(QPalette::Window).lightness() < 128;
        setDark_(widget->internalWinId(), dark);
    }

    static void
    setDark_([[maybe_unused]] WId window, [[maybe_unused]] bool dark)
    {
#if defined(Q_OS_WIN)
        // DWMWA_USE_IMMERSIVE_DARK_MODE, by number since older SDKs don't name
        // it. Windows before 10 version 2004 refuses it, which leaves the title
        // bar as Qt made it
        constexpr DWORD DARK_MODE_ATTRIBUTE = 20;
        BOOL value = dark ? TRUE : FALSE;

        DwmSetWindowAttribute(
            reinterpret_cast<HWND>(window),
            DARK_MODE_ATTRIBUTE,
            &value,
            sizeof(value));
#endif
    }
};

} // namespace Fernanda::Ui
