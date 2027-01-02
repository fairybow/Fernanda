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

#include <QComboBox>
#include <QFontDatabase>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QWidget>

#include <Coco/Debug.h>

#include "core/app/BundledFonts.h"
#include "core/vault/VaultConfig.h"
#include "ui/UiConstants.h"

namespace Fernanda::Ui {

// A font family picker. The list runs, separated into groups:
//
//   [missing]  the current family, when this machine doesn't have it
//   default    each file type's default font (VaultConfig), all bundled
//   bundled    the other fonts Fernanda ships (BundledFonts)
//   system     every other family the font database knows
//
// Each family is listed once. The database lists the bundled families too, so
// they're dropped from the system group, as are the bundled files' style
// variants, such as "OpenDyslexic Italic", which Bold and Italic cover, and
// private families, which aren't meant to be picked.
//
// None is dropped by the look of its name: leaving out those ending in Black
// would lose Arial Black. A missing current family is listed, labeled as such,
// since a vault can come from a machine that has it, and showing the default
// would misstate the setting.
//
// The owner reads family() on currentIndexChanged, never currentText(), which
// is the label
class FontFamilyBox : public QComboBox
{
    Q_OBJECT

public:
    FontFamilyBox(const QString& currentFamily, QWidget* parent)
        : QComboBox(parent)
    {
        setup_(currentFamily);
    }

    ~FontFamilyBox() override { TRACER; }

    // The selected family, from the item's data (not its label)
    [[nodiscard]] QString family() const { return currentData().toString(); }

private:
    // A database family name without its "[Foundry]" suffix. On Linux, a family
    // installed from two foundries is listed twice, with the foundry added to
    // tell them apart
    [[nodiscard]] static QString familyOf_(const QString& family)
    {
        auto foundry = family.lastIndexOf(u" ["_s);
        return family.endsWith(u']') && foundry > 0 ? family.left(foundry)
                                                    : family;
    }

    void setup_(const QString& currentFamily)
    {
        QStringList defaults{
            QString::fromLatin1(VaultConfig::DEFAULT_TEXT_FONT_FAMILY),
            QString::fromLatin1(VaultConfig::DEFAULT_MARKDOWN_FONT_FAMILY),
            QString::fromLatin1(VaultConfig::DEFAULT_FOUNTAIN_FONT_FAMILY)
        };

        auto bundled = BundledFonts::families();
        QSet<QString> listed_bundled(bundled.cbegin(), bundled.cend());

        for (const auto& family : defaults) {
            bundled.removeAll(family);
            listed_bundled << family;
        }

        // A listed bundled family is checked for apart from the registered
        // ones: if its file failed to load, a system font of the same name
        // would otherwise be listed again under system
        QStringList system{};
        for (const auto& family : QFontDatabase::families()) {
            auto name = familyOf_(family);

            if (listed_bundled.contains(name) ||
                BundledFonts::registeredFamilies().contains(name) ||
                QFontDatabase::isPrivateFamily(family)) {
                continue;
            }

            system << family;
        }

        auto known = listed_bundled.contains(currentFamily) ||
                     system.contains(currentFamily);

        if (!known) {
            addItem(tr("%1 (not installed)").arg(currentFamily), currentFamily);
            insertSeparator(count());
        }

        for (const auto& family : defaults) {
            addFamily_(family);
        }

        insertSeparator(count());

        for (const auto& family : bundled) {
            addFamily_(family);
        }

        insertSeparator(count());

        for (const auto& family : system) {
            addFamily_(family);
        }

        setCurrentIndex(findData(currentFamily));

        // Sized to a fixed number of characters rather than the longest family
        // installed, which can be very long and would push the row wide
        setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        setMinimumContentsLength(FONT_FAMILY_BOX_MIN_CHARS);

        // Qt counts the separators as items
        auto separators = known ? 2 : 3;
        setMaxVisibleItems(COMBO_MAX_VISIBLE_ITEMS + separators);
    }

    void addFamily_(const QString& family) { addItem(family, family); }
};

} // namespace Fernanda::Ui
