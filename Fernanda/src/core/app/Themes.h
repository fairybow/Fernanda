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

#include <QColor>
#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <Coco/Debug.h>
#include <Coco/Path.h>

#include "core/files/JsonIo.h"

namespace Fernanda {

using namespace Qt::StringLiterals;

// The two parts of a window a theme can color, each chosen on its own: the
// editor is the current tab and the page under it, the window everything else
enum class ThemePart
{
    Window,
    Editor
};

// One part's colors, as a theme's file gives them. background and text are
// always there; any other may be invalid, which leaves it to be worked out from
// those two (Ui::ThemePalettes). Without an accent, it has the system's.
//
// fields (boxes to type in, menus, lists) is the window's alone, and selection,
// selectedText, and lineHighlight the editor's
struct ThemeColors
{
    QColor background{};
    QColor text{};
    QColor mutedText{};
    QColor accent{};

    QColor fields{};

    QColor selection{};
    QColor selectedText{};
    QColor lineHighlight{};

    bool operator==(const ThemeColors&) const = default;
};

// The custom themes: the ones Fernanda ships, compiled in from
// resources/Themes.qrc, and the user's, in a folder of theirs.
//
// A theme is a JSON file, and its name is the file's. It has a "window"
// section, an "editor" section, or both, and is offered for the parts it has.
// Each color is "#rrggbb". A section without a background and a text color is
// left out, as is any color that isn't one. A theme of the user's stands in for
// a shipped one of the same name.
//
// The folder is watched, so an edit shows as soon as it's saved. A file caught
// half-written, or left with a mistake in it, keeps the colors it last had
// here. One App-owned object serves every window
class Themes : public QObject
{
    Q_OBJECT

public:
    Themes(const Coco::Path& shippedFolder, const Coco::Path& userFolder)
        : QObject(nullptr)
        , userFolder_(userFolder)
        , shipped_(read_(shippedFolder, {}))
    {
        setup_();
    }

    ~Themes() override { TRACER; }

    [[nodiscard]] const Coco::Path& userFolder() const { return userFolder_; }

    // The themes that color part, in alphabetical order
    [[nodiscard]] QStringList names(ThemePart part) const
    {
        QStringList names{};

        for (const auto& name : themes_.keys()) {
            if (colors(part, name)) {
                names << name;
            }
        }

        names.sort(Qt::CaseInsensitive);
        return names;
    }

    // What the named theme gives part, or nothing when there's no such theme
    // here or it doesn't color that part
    [[nodiscard]] std::optional<ThemeColors>
    colors(ThemePart part, const QString& name) const
    {
        auto theme = themes_.value(name);
        return part == ThemePart::Window ? theme.window : theme.editor;
    }

    // Make the user's folder if it isn't there, and read and watch it from then
    // on. It's made when it's asked for, not at startup, as the folders beside
    // it are. The user may have made it by hand, with themes already in it
    void ensureUserFolder()
    {
        if (!userFolder_.isDir() && !Coco::mkpath(userFolder_)) {
            WARN("Can't make the themes folder {}", userFolder_);
            return;
        }

        readUsers_();
    }

signals:
    // A theme was added, removed, or edited
    void changed();

private:
    struct Theme_
    {
        std::optional<ThemeColors> window{};
        std::optional<ThemeColors> editor{};

        bool operator==(const Theme_&) const = default;
    };

    using ThemeMap_ = QMap<QString, Theme_>;

    // How long the folder must be quiet before it's read again: saving one file
    // can report several changes
    static constexpr int SETTLE_MS_ = 150;

    Coco::Path userFolder_;
    ThemeMap_ shipped_;
    ThemeMap_ users_{};

    // The two together, the user's over the shipped
    ThemeMap_ themes_{};

    QFileSystemWatcher* watcher_ = new QFileSystemWatcher(this);
    QTimer* settle_ = new QTimer(this);

    void setup_()
    {
        settle_->setSingleShot(true);
        settle_->setInterval(SETTLE_MS_);

        connect(settle_, &QTimer::timeout, this, &Themes::readUsers_);

        for (auto change : { &QFileSystemWatcher::directoryChanged,
                             &QFileSystemWatcher::fileChanged }) {
            connect(watcher_, change, settle_, qOverload<>(&QTimer::start));
        }

        readUsers_();
    }

    void readUsers_()
    {
        users_ = read_(userFolder_, users_);
        watch_();

        auto themes = shipped_;
        for (auto it = users_.cbegin(); it != users_.cend(); ++it) {
            themes.insert(it.key(), it.value());
        }

        if (themes != themes_) {
            themes_ = themes;
            emit changed();
        }
    }

    // Watch the folder, for files coming and going, and each file, for edits.
    // An editor that saves by replacing the file ends the watch on it, so this
    // is done again after every read
    void watch_()
    {
        if (!userFolder_.isDir()) {
            return;
        }

        QStringList paths{ userFolder_.toQString() };
        for (const auto& path : files_(userFolder_)) {
            paths << path.toQString();
        }

        auto watched = watcher_->files() + watcher_->directories();
        paths.removeIf(
            [&watched](const auto& path) { return watched.contains(path); });

        if (!paths.isEmpty()) {
            watcher_->addPaths(paths);
        }
    }

    [[nodiscard]] static QList<Coco::Path> files_(const Coco::Path& folder)
    {
        return folder.isDir() ? Coco::filePaths(folder, { u"*.json"_s })
                              : QList<Coco::Path>{};
    }

    // The themes in folder. A file that gives neither part keeps what before
    // has for it
    [[nodiscard]] static ThemeMap_
    read_(const Coco::Path& folder, const ThemeMap_& before)
    {
        ThemeMap_ themes{};

        for (const auto& path : files_(folder)) {
            auto name = path.stemQString();
            auto json = JsonIo::read(path);
            Theme_ theme{ section_(json.value(u"window"_s).toObject()),
                          section_(json.value(u"editor"_s).toObject()) };

            if (!theme.window && !theme.editor) {
                WARN("No usable colors in the theme {}", path);
                theme = before.value(name);
            }

            if (theme.window || theme.editor) {
                themes.insert(name, theme);
            }
        }

        return themes;
    }

    [[nodiscard]] static std::optional<ThemeColors>
    section_(const QJsonObject& json)
    {
        ThemeColors colors{ .background = color_(json, u"background"_s),
                            .text = color_(json, u"text"_s),
                            .mutedText = color_(json, u"mutedText"_s),
                            .accent = color_(json, u"accent"_s),
                            .fields = color_(json, u"fields"_s),
                            .selection = color_(json, u"selection"_s),
                            .selectedText = color_(json, u"selectedText"_s),
                            .lineHighlight = color_(json, u"lineHighlight"_s) };

        if (!colors.background.isValid() || !colors.text.isValid()) {
            return {};
        }

        return colors;
    }

    // Only "#rrggbb": Qt also takes color names, and reads eight digits with
    // the alpha first, where the web has it last
    [[nodiscard]] static QColor
    color_(const QJsonObject& json, const QString& key)
    {
        auto text = json.value(key).toString();
        return text.size() == 7 && text.startsWith(u'#') ? QColor(text)
                                                         : QColor{};
    }
};

} // namespace Fernanda
