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

#include <QApplication>
#include <QComboBox>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QSlider>
#include <QString>
#include <QTest>
#include <QWheelEvent>
#include <QWidget>

#include "ui/settings/SettingsPage.h"
#include "ui/widgets/DisplaySlider.h"

using namespace Qt::StringLiterals;
using Fernanda::Ui::DisplaySlider;
using Fernanda::Ui::SettingsPage;

// What a settings page does with every row it's given
// (ui/settings/SettingsPage.h): the mouse wheel over a control is left to the
// page, and never changes the control.
//
// Qt Test runs every private slot as a test
class SettingsPageTest : public QObject
{
    Q_OBJECT

private:
    // A page with a row for each kind of control the wheel would change: one
    // that is the row's control itself, and one inside the row's control. It
    // has no Vault, which only the real pages' settings need
    class Page_ : public SettingsPage
    {
    public:
        QComboBox* comboBox = new QComboBox(content());
        DisplaySlider* slider = new DisplaySlider(0, 100, 50, content());

        Page_()
            : SettingsPage(nullptr, nullptr)
        {
            comboBox->addItems({ u"One"_s, u"Two"_s, u"Three"_s });
            comboBox->setCurrentIndex(1);

            addRow(u"A list"_s, u"The control itself"_s, comboBox);
            addRow(u"A slider"_s, u"Inside the control"_s, slider);
        }

        QSlider* innerSlider() const { return slider->findChild<QSlider*>(); }
    };

    // One notch toward the user, over the middle of widget. Returns whether the
    // widget kept it: Qt passes one that's ignored to the parent
    static bool keepsWheel_(QWidget* widget)
    {
        QPointF middle(widget->rect().center());
        QWheelEvent event(
            middle,
            widget->mapToGlobal(middle),
            QPoint{},
            QPoint(0, -120),
            Qt::NoButton,
            Qt::NoModifier,
            Qt::NoScrollPhase,
            false);
        QApplication::sendEvent(widget, &event);

        return event.isAccepted();
    }

private slots:
    void theWheelIsLeftToThePage()
    {
        Page_ page{};
        page.show();
        QVERIFY(QTest::qWaitForWindowActive(&page));

        // Focused or not
        for (QWidget* focused : { static_cast<QWidget*>(&page),
                                  static_cast<QWidget*>(page.comboBox),
                                  static_cast<QWidget*>(page.innerSlider()) }) {
            focused->setFocus();

            QVERIFY(!keepsWheel_(page.comboBox));
            QVERIFY(!keepsWheel_(page.innerSlider()));
            QCOMPARE(page.comboBox->currentIndex(), 1);
            QCOMPARE(page.slider->value(), 50);
        }
    }

    // Qt gives a widget with this policy the focus before it sends the wheel
    void theWheelGivesNoControlTheFocus()
    {
        Page_ page{};

        QVERIFY(page.comboBox->focusPolicy() != Qt::WheelFocus);
        QVERIFY(page.innerSlider()->focusPolicy() != Qt::WheelFocus);
    }

    // The keys still change what the wheel doesn't
    void theArrowKeysStillChangeAControl()
    {
        Page_ page{};
        page.show();
        QVERIFY(QTest::qWaitForWindowActive(&page));

        QTest::keyClick(page.comboBox, Qt::Key_Down);
        QCOMPARE(page.comboBox->currentIndex(), 2);

        QTest::keyClick(page.innerSlider(), Qt::Key_Right);
        QCOMPARE(page.slider->value(), 51);
    }
};

QTEST_MAIN(SettingsPageTest)

#include "SettingsPageTest.moc"
