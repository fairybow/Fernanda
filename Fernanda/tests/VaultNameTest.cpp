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

#include <QDir>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <Coco/Path.h>

#include "core/vault/VaultName.h"

using namespace Qt::StringLiterals;

// The name a vault goes by (core/vault/VaultName.h): its folder's name, or for
// a drive's root, the drive's label, its letter, or "Vault". A drive's root
// can't be made in a test, so the root's name is checked through
// Internal::rootName_, given the label and path vaultName would find
class VaultNameTest : public QObject
{
    Q_OBJECT

private slots:
    void folderNameIsTheName()
    {
        QTemporaryDir folder{};
        QVERIFY(QDir(folder.path()).mkdir(u"Novel"_s));

        auto root = Coco::Path(folder.path()) / u"Novel"_s;
        QCOMPARE(Fernanda::vaultName(root), u"Novel"_s);
    }

    void labelComesFirst()
    {
        QCOMPARE(
            Fernanda::Internal::rootName_(u"MY STICK"_s, u"E:/"_s),
            u"MY STICK"_s);
        QCOMPARE(
            Fernanda::Internal::rootName_(u"Macintosh HD"_s, u"/"_s),
            u"Macintosh HD"_s);
    }

    void letterWithoutLabel()
    {
        QCOMPARE(Fernanda::Internal::rootName_({}, u"E:/"_s), u"E"_s);
        QCOMPARE(Fernanda::Internal::rootName_({}, u"e:"_s), u"E"_s);
    }

    // A label that can't be one part of a path isn't used
    void unusableLabelIsSkipped()
    {
        QCOMPARE(Fernanda::Internal::rootName_(u"a/b"_s, u"E:/"_s), u"E"_s);
        QCOMPARE(Fernanda::Internal::rootName_(u"a\\b"_s, u"E:/"_s), u"E"_s);
        QCOMPARE(Fernanda::Internal::rootName_(u"a:b"_s, u"E:/"_s), u"E"_s);
        QCOMPARE(Fernanda::Internal::rootName_(u".."_s, u"E:/"_s), u"E"_s);
        QCOMPARE(Fernanda::Internal::rootName_(u"a\tb"_s, u"E:/"_s), u"E"_s);
    }

    void vaultWithoutLabelOrLetter()
    {
        QCOMPARE(Fernanda::Internal::rootName_({}, u"/"_s), u"Vault"_s);
        QCOMPARE(
            Fernanda::Internal::rootName_({}, u"//server/share"_s),
            u"Vault"_s);
        QCOMPARE(Fernanda::Internal::rootName_({}, u"1:/"_s), u"Vault"_s);
        QCOMPARE(Fernanda::Internal::rootName_({}, {}), u"Vault"_s);
    }

    // Whatever this computer's root is called, it's one usable path part
    void systemRootHasAName()
    {
        auto name = Fernanda::vaultName(Coco::Path(QDir::rootPath()));
        QVERIFY(Fernanda::Internal::isNamePart_(name));
    }
};

QTEST_GUILESS_MAIN(VaultNameTest)

#include "VaultNameTest.moc"
