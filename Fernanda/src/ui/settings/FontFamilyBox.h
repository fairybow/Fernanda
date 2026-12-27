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
// Bundled families are registered with the application's font database, so
// they're in its family list too; they're dropped from the system group so none
// appears twice. So is any other family the bundled files registered
// (BundledFonts::registeredFamilies), such as "OpenDyslexic Italic": they
// aren't installed on the system, and Bold and Italic already cover the style
// changes a vault makes. On Linux, a family the database has from more than one
// foundry is listed once per foundry, as "Family [Foundry]", so names are
// compared without that suffix (familyOf_). Private families (macOS's
// dot-prefixed system fonts, which aren't meant to be picked) are dropped as
// well.
//
// Families aren't filtered by name: dropping those that end in Bold, Light,
// Black, and the like would also drop real families ("Arial Black"). And a
// family that isn't installed here is shown rather than hidden. A vault can
// arrive from another machine naming a font this one lacks: Qt falls back to
// another font to draw it, but the setting still names the original, and a box
// showing the default instead would misstate it. The missing entry is labeled
// as such and stays in the list, so the user can switch away and back.
//
// Each item's data is the family name, and the label may differ (the missing
// entry's does). The owner reads family() — never currentText() — on
// currentIndexChanged. Items are drawn in the UI font; a preview of each
// family in its own face is a possible later addition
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
    // A database family name without a "[Foundry]" suffix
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
