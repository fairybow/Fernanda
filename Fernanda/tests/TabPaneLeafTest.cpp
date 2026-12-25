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

#include <QAction>
#include <QMenu>
#include <QObject>
#include <QPointer>
#include <QSignalSpy>
#include <QTabBar>
#include <QTest>
#include <QWidget>

#include "ui/tabs/TabPaneLeaf.h"

using namespace Qt::StringLiterals;
using Fernanda::Ui::TabPaneLeaf;

// A leaf and the lifetimes of its pages (ui/tabs/TabPaneLeaf.h): a page that
// dies on its own takes its tab with it, and a leaf that dies takes its pages
// with it, quietly.
//
// The second is also a check for a sanitizer build (-fsanitize=undefined): a
// page's handler running on a leaf already partly destroyed is undefined
// behavior, reported there, though it may well pass here.
//
// A tab's menu is about its page, and goes with it, since a file deleted
// outside Fernanda can take pages away while the menu is open.
//
// Qt Test runs every private slot as a test
class TabPaneLeafTest : public QObject
{
    Q_OBJECT

private:
    // The open menu of the tab at index, as a right-click opens it. The leaf
    // must be shown, so its tabs are laid out
    [[nodiscard]] static QMenu* openTabMenu_(TabPaneLeaf& leaf, int index)
    {
        auto* bar = leaf.findChild<QTabBar*>();
        emit bar->customContextMenuRequested(bar->tabRect(index).center());
        return leaf.findChild<QMenu*>();
    }

private slots:
    void aPageDeletedOnItsOwnTakesItsTab()
    {
        TabPaneLeaf leaf{};
        auto* first = new QWidget;
        auto* second = new QWidget;
        leaf.addPage(first, u"First"_s);
        leaf.addPage(second, u"Second"_s);

        QSignalSpy count_changed(&leaf, &TabPaneLeaf::pageCountChanged);
        delete first;

        QCOMPARE(leaf.count(), 1);
        QCOMPARE(leaf.pageAt(0), second);
        QCOMPARE(count_changed.count(), 1);
    }

    void aLeafDestroyedWithPagesTakesThemQuietly()
    {
        auto* leaf = new TabPaneLeaf;
        QPointer<QWidget> first = new QWidget;
        QPointer<QWidget> second = new QWidget;
        leaf->addPage(first, u"First"_s);
        leaf->addPage(second, u"Second"_s);

        auto count_changes = 0;
        connect(leaf, &TabPaneLeaf::pageCountChanged, this, [&count_changes] {
            ++count_changes;
        });

        delete leaf;

        QVERIFY(first.isNull());
        QVERIFY(second.isNull());
        QCOMPARE(count_changes, 0);
    }

    void aTabsMenuClosesItsOwnPageAfterAnotherGoes()
    {
        TabPaneLeaf leaf{};
        auto* first = new QWidget;
        QPointer<QWidget> second = new QWidget;
        QPointer<QWidget> third = new QWidget;
        leaf.addPage(first, u"First"_s);
        leaf.addPage(second, u"Second"_s);
        leaf.addPage(third, u"Third"_s);
        leaf.show();

        auto* menu = openTabMenu_(leaf, 1);
        QVERIFY(menu);

        delete first;
        menu->actions().first()->trigger();

        QTRY_VERIFY(second.isNull());
        QVERIFY(!third.isNull());
        QCOMPARE(leaf.count(), 1);
    }

    void aTabsMenuGoesWithItsPage()
    {
        TabPaneLeaf leaf{};
        auto* page = new QWidget;
        leaf.addPage(page, u"Page"_s);
        leaf.show();

        QPointer<QMenu> menu = openTabMenu_(leaf, 0);
        QVERIFY(menu);

        delete page;
        QTRY_VERIFY(menu.isNull());
    }

    // As when the pane's only file goes and the split closes up
    void aLeafCanGoWhileATabsMenuIsOpen()
    {
        auto* leaf = new TabPaneLeaf;
        leaf->addPage(new QWidget, u"Page"_s);
        leaf->show();

        QPointer<QMenu> menu = openTabMenu_(*leaf, 0);
        QVERIFY(menu);

        delete leaf;
        QVERIFY(menu.isNull());
    }
};

QTEST_MAIN(TabPaneLeafTest)

#include "TabPaneLeafTest.moc"
