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

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QByteArray>
#include <QComboBox>
#include <QFile>
#include <QIODevice>
#include <QList>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <Coco/Path.h>

#include "core/app/Themes.h"
#include "core/vault/BufferStore.h"
#include "core/vault/ThemeChoice.h"
#include "core/vault/Vault.h"
#include "core/vault/VaultConfig.h"
#include "ui/settings/SettingsAppearancePage.h"
#include "ui/settings/ThemePicker.h"

using namespace Qt::StringLiterals;
using Fernanda::BufferStore;
using Fernanda::ThemeChoice;
using Fernanda::Themes;
using Fernanda::Vault;
using Fernanda::VaultConfig;
using Fernanda::Ui::SettingsAppearancePage;
using Fernanda::Ui::ThemePicker;

// How choosing the window's or the editor's theme chooses the other's
// (ui/settings/SettingsAppearancePage.h), worked through the page's own
// controls: what the vault is given, and what the controls then show.
//
// Qt Test runs every private slot as a test
class SettingsAppearancePageTest : public QObject
{
    Q_OBJECT

private:
    // The page over a vault of its own. Paper and Night color both parts, and
    // Shell the window alone
    struct Fixture_
    {
        QTemporaryDir themesFolder{};
        QTemporaryDir vaultFolder{};
        QTemporaryDir rescueFolder{};
        QTemporaryDir snapshotsFolder{};
        QTemporaryDir backupsFolder{};

        BufferStore store{ Coco::Path(rescueFolder.path()),
                           Coco::Path(rescueFolder.path()) / "recovery",
                           nullptr };
        Vault vault{ Coco::Path(vaultFolder.path()),
                     &store,
                     Coco::Path(snapshotsFolder.path()),
                     Coco::Path(backupsFolder.path()),
                     nullptr };
        Themes themes{ Coco::Path(themesFolder.path()), {} };

        Fixture_()
        {
            QByteArray colors =
                R"({ "background": "#202020", "text": "#f0f0f0" })";
            auto both =
                R"({ "window": )" + colors + R"(, "editor": )" + colors + " }";

            write_(u"Paper.json"_s, both);
            write_(u"Night.json"_s, both);
            write_(u"Shell.json"_s, R"({ "window": )" + colors + " }");
            themes.load();
        }

        const VaultConfig& config() const { return vault.config(); }

    private:
        void write_(const QString& name, const QByteArray& json)
        {
            QFile file(themesFolder.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(json);
        }
    };

    // The page's two pickers, in the order they're made
    static ThemePicker* windowPicker_(const SettingsAppearancePage& page)
    {
        return page.findChildren<ThemePicker*>().at(0);
    }

    static ThemePicker* editorPicker_(const SettingsAppearancePage& page)
    {
        return page.findChildren<ThemePicker*>().at(1);
    }

    static QString chosenCircle_(const ThemePicker* picker)
    {
        for (auto* circle : picker->findChildren<QAbstractButton*>()) {
            if (circle->isChecked()) {
                return circle->accessibleName();
            }
        }

        return {};
    }

    static QComboBox* list_(const ThemePicker* picker)
    {
        return picker->findChild<QComboBox*>();
    }

    static void chooseCircle_(const ThemePicker* picker, const QString& name)
    {
        for (auto* circle : picker->findChildren<QAbstractButton*>()) {
            if (circle->accessibleName() == name) {
                circle->click();
                return;
            }
        }

        QFAIL("No such circle");
    }

    // From the open list, as a click does. The arrow keys on a closed one
    // choose every theme they pass
    static void chooseCustom_(const ThemePicker* picker, const QString& name)
    {
        chooseCircle_(picker, u"Custom"_s);

        auto* list = list_(picker);
        auto row = list->findData(name);
        QVERIFY(row >= 0);

        list->showPopup();
        list->view()->setCurrentIndex(list->model()->index(row, 0));
        QTest::keyClick(list->view(), Qt::Key_Return);
    }

private slots:
    void aThemeChosenForEitherPartIsChosenForBoth()
    {
        Fixture_ fixture{};
        SettingsAppearancePage page(&fixture.vault, &fixture.themes, nullptr);
        auto* window = windowPicker_(page);
        auto* editor = editorPicker_(page);

        chooseCircle_(window, u"Dark"_s);
        QCOMPARE(fixture.config().editorTheme(), ThemeChoice::Dark);
        QCOMPARE(chosenCircle_(editor), u"Dark"_s);

        chooseCircle_(editor, u"Light"_s);
        QCOMPARE(fixture.config().windowTheme(), ThemeChoice::Light);
        QCOMPARE(chosenCircle_(window), u"Light"_s);

        chooseCustom_(window, u"Night"_s);
        QCOMPARE(fixture.config().editorTheme(), ThemeChoice::Custom);
        QCOMPARE(fixture.config().customEditorTheme(), u"Night"_s);
        QCOMPARE(chosenCircle_(editor), u"Custom"_s);
        QCOMPARE(list_(editor)->currentData().toString(), u"Night"_s);
        QVERIFY(list_(editor)->isEnabled());

        chooseCustom_(editor, u"Paper"_s);
        QCOMPARE(fixture.config().windowTheme(), ThemeChoice::Custom);
        QCOMPARE(fixture.config().customWindowTheme(), u"Paper"_s);
        QCOMPARE(list_(window)->currentData().toString(), u"Paper"_s);

        chooseCircle_(editor, u"System"_s);
        QCOMPARE(fixture.config().windowTheme(), ThemeChoice::System);
        QVERIFY(!list_(window)->isEnabled());
    }

    // As a shell goes around a screen
    void aThemeForTheWindowAloneLeavesTheEditorAsItIs()
    {
        Fixture_ fixture{};
        SettingsAppearancePage page(&fixture.vault, &fixture.themes, nullptr);
        auto* window = windowPicker_(page);
        auto* editor = editorPicker_(page);

        chooseCustom_(editor, u"Night"_s);
        chooseCustom_(window, u"Shell"_s);
        QCOMPARE(fixture.config().customWindowTheme(), u"Shell"_s);
        QCOMPARE(fixture.config().editorTheme(), ThemeChoice::Custom);
        QCOMPARE(fixture.config().customEditorTheme(), u"Night"_s);
        QCOMPARE(list_(editor)->currentData().toString(), u"Night"_s);
    }

    void theSwitchItselfChangesNeitherTheme()
    {
        Fixture_ fixture{};
        fixture.vault.setConfig(&VaultConfig::setMatchThemes, false);
        SettingsAppearancePage page(&fixture.vault, &fixture.themes, nullptr);

        // Off, each part's theme is its own
        chooseCircle_(windowPicker_(page), u"Dark"_s);
        QCOMPARE(fixture.config().windowTheme(), ThemeChoice::Dark);
        QCOMPARE(fixture.config().editorTheme(), ThemeChoice::System);

        fixture.vault.setConfig(&VaultConfig::setMatchThemes, true);
        QCOMPARE(fixture.config().windowTheme(), ThemeChoice::Dark);
        QCOMPARE(fixture.config().editorTheme(), ThemeChoice::System);
    }
};

QTEST_MAIN(SettingsAppearancePageTest)

#include "SettingsAppearancePageTest.moc"
