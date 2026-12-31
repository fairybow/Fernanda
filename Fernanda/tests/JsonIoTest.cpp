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

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <Coco/Path.h>

#include "core/files/JsonIo.h"

using namespace Qt::StringLiterals;
namespace JsonIo = Fernanda::JsonIo;

// Reading a JSON file that may be missing, damaged, or locked, and moving a
// damaged one out of the way (core/files/JsonIo.h), on files in a temporary
// folder. A folder in a file's place stands in for a locked file: it's there,
// and can't be opened.
//
// Qt Test runs every private slot as a test. A slot named <test>_data fills a
// table, and <test> then runs once per row, reported under the row's name
class JsonIoTest : public QObject
{
    Q_OBJECT

private:
    static void write_(const Coco::Path& path, const QByteArray& bytes)
    {
        QFile file(path.toQString());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(bytes);
    }

    [[nodiscard]] static QByteArray read_(const Coco::Path& path)
    {
        QFile file(path.toQString());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

private slots:
    void tryReadSaysWhatCameOfIt_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<JsonIo::Status>("status");

        QTest::newRow("an object")
            << QByteArray(R"({"a":1})") << JsonIo::Status::Read;
        QTest::newRow("an empty file") << QByteArray{} << JsonIo::Status::Read;
        QTest::newRow("cut short")
            << QByteArray(R"({"a":)") << JsonIo::Status::Damaged;
        QTest::newRow("not an object")
            << QByteArray("[1]") << JsonIo::Status::Damaged;
        QTest::newRow("zeros, as a power cut can leave")
            << QByteArray(64, '\0') << JsonIo::Status::Damaged;
    }

    void tryReadSaysWhatCameOfIt()
    {
        QFETCH(QByteArray, bytes);
        QFETCH(JsonIo::Status, status);

        QTemporaryDir folder{};
        Coco::Path path(folder.filePath(u"a.json"_s));
        write_(path, bytes);

        auto result = JsonIo::tryRead(path);
        QCOMPARE(result.status, status);
        QCOMPARE(result.object.isEmpty(), bytes != R"({"a":1})");
    }

    void aMissingFileIsNotAnUnreadableOne()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.path());

        QCOMPARE(
            JsonIo::tryRead(path / u"a.json"_s).status,
            JsonIo::Status::Missing);
        QCOMPARE(JsonIo::tryRead(path).status, JsonIo::Status::Unreadable);
    }

    // Each keeps its name and its bytes, and none replaces an earlier one
    void aDamagedFileIsMovedOutOfTheWay()
    {
        QTemporaryDir folder{};
        Coco::Path root(folder.path());
        auto path = root / u"a.json"_s;

        write_(path, "first");
        auto first = JsonIo::readOrSetAside(path);
        QVERIFY(first.canWrite);
        QVERIFY(first.object.isEmpty());
        QVERIFY(!path.exists());

        write_(path, "second");
        auto second = JsonIo::readOrSetAside(path);
        QVERIFY(second.canWrite);

        QCOMPARE(first.damagedFile, root / u"damaged"_s / u"a.json"_s);
        QCOMPARE(second.damagedFile, root / u"damaged 1"_s / u"a.json"_s);
        QCOMPARE(read_(first.damagedFile), QByteArray("first"));
        QCOMPARE(read_(second.damagedFile), QByteArray("second"));
    }

    void aFileThatIsFineOrMissingStaysPut()
    {
        QTemporaryDir folder{};
        Coco::Path root(folder.path());
        auto path = root / u"a.json"_s;

        auto missing = JsonIo::readOrSetAside(path);
        QVERIFY(missing.canWrite);
        QVERIFY(missing.damagedFile.isEmpty());

        write_(path, R"({"a":1})");
        auto fine = JsonIo::readOrSetAside(path);
        QVERIFY(fine.canWrite);
        QVERIFY(fine.damagedFile.isEmpty());
        QCOMPARE(fine.object.value(u"a"_s).toInt(), 1);
        QVERIFY(path.exists());
    }

    void aFileThatCannotBeOpenedIsLeftAlone()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.path());

        auto result = JsonIo::readOrSetAside(path);
        QVERIFY(!result.canWrite);
        QVERIFY(result.damagedFile.isEmpty());
        QVERIFY(path.isDir());
    }
};

QTEST_GUILESS_MAIN(JsonIoTest)

#include "JsonIoTest.moc"
