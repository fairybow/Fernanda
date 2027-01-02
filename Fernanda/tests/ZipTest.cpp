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

#include <optional>

#include <QByteArray>
#include <QDir>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <Qt>
#include <QtTypes>

#include <Coco/Path.h>

#include "core/files/Io.h"
#include "core/files/Zip.h"

using namespace Qt::StringLiterals;

// Zip archives (core/files/Zip.h): what's written reads back, names match
// exactly or without letter case as asked, no entry name can point outside an
// archive's folder, a failed or stopped write leaves the old archive alone, an
// entry over the reader's limit isn't decompressed, folders are kept, an
// archive lists what it holds, and a file's CRC-32 is the one its entry keeps.
// Each test works in its own temporary folder.
//
// Qt Test runs every private slot as a test
class ZipTest : public QObject
{
    Q_OBJECT

private:
    // A limit no entry in these tests comes near
    static constexpr qint64 ANY_SIZE_ = 1024 * 1024;

    struct Fixture_
    {
        QTemporaryDir folder{};

        [[nodiscard]] Coco::Path absolute(const QString& relative) const
        {
            return Coco::Path(folder.filePath(relative));
        }

        void write(const QString& relative, const QByteArray& bytes) const
        {
            QVERIFY(
                Fernanda::Io::write(
                    bytes,
                    absolute(relative),
                    Fernanda::Io::CreateDirs::Yes));
        }

        [[nodiscard]] QByteArray read(const QString& relative) const
        {
            return Fernanda::Io::tryRead(absolute(relative))
                .value_or(QByteArray{});
        }

        void makeFolder(const QString& relative) const
        {
            QVERIFY(QDir(folder.path()).mkpath(relative));
        }

        [[nodiscard]] Fernanda::Zip::Entry
        entry(const QString& relative, const QString& name) const
        {
            return { absolute(relative), name };
        }

        [[nodiscard]] Fernanda::Zip::Entry
        folderEntry(const QString& relative, const QString& name) const
        {
            return { absolute(relative), name, true };
        }

        // The folder's top-level entries, sorted
        [[nodiscard]] QStringList names() const
        {
            auto names =
                QDir(folder.path())
                    .entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
            names.sort();
            return names;
        }
    };

    // Each listed entry as "name size" or "name/ size", for comparing
    [[nodiscard]] static QStringList
    describe_(const std::optional<QList<Fernanda::Zip::EntryInfo>>& infos)
    {
        QStringList described{};

        for (const auto& info :
             infos.value_or(QList<Fernanda::Zip::EntryInfo>{})) {
            described << info.name + (info.isFolder ? u"/"_s : QString{}) +
                             u' ' + QString::number(info.size);
        }

        return described;
    }

    // Bytes that don't repeat in a short cycle, so a piece read twice or
    // skipped would show
    [[nodiscard]] static QByteArray patterned_(qsizetype size)
    {
        QByteArray bytes(size, Qt::Uninitialized);

        for (qsizetype i = 0; i < size; ++i) {
            bytes[i] = char((i * 7 + i / 251) % 256);
        }

        return bytes;
    }

private slots:
    void writtenEntriesReadBack()
    {
        Fixture_ f{};
        auto accented = u"caf\u00E9"_s;
        f.write(u"one.txt"_s, "one");
        f.write(u"notes/"_s + accented + u".txt"_s, "\xC3\xA9t\xC3\xA9");

        auto archive = f.absolute(accented + u".zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"one.txt"_s, u"one.txt"_s),
                  f.entry(
                      u"notes/"_s + accented + u".txt"_s,
                      u"notes/"_s + accented + u".txt"_s) },
                {}));

        QCOMPARE(
            Fernanda::Zip::readEntry(
                archive,
                u"one.txt"_s,
                Qt::CaseSensitive,
                ANY_SIZE_)
                .value_or(QByteArray{}),
            QByteArray("one"));
        QCOMPARE(
            Fernanda::Zip::readEntry(
                archive,
                u"notes/"_s + accented + u".txt"_s,
                Qt::CaseSensitive,
                ANY_SIZE_)
                .value_or(QByteArray{}),
            QByteArray("\xC3\xA9t\xC3\xA9"));
    }

    // An empty entry reads as empty bytes, not as a missing entry
    void anEmptyFileReadsBackEmpty()
    {
        Fixture_ f{};
        f.write(u"empty.txt"_s, {});

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"empty.txt"_s, u"empty.txt"_s) },
                {}));

        auto data = Fernanda::Zip::readEntry(
            archive,
            u"empty.txt"_s,
            Qt::CaseSensitive,
            ANY_SIZE_);

        QVERIFY(data.has_value());
        QVERIFY(data->isEmpty());
    }

    void aMissingEntryReadsAsNothing()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"a.txt"_s, u"a.txt"_s) },
                {}));

        QVERIFY(!Fernanda::Zip::readEntry(
                     archive,
                     u"b.txt"_s,
                     Qt::CaseSensitive,
                     ANY_SIZE_)
                     .has_value());
    }

    void entryNamesMatchLetterCase()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"a.txt"_s, u"a.txt"_s) },
                {}));

        QVERIFY(!Fernanda::Zip::readEntry(
                     archive,
                     u"A.txt"_s,
                     Qt::CaseSensitive,
                     ANY_SIZE_)
                     .has_value());
    }

    // Without letter case, a name finds its entry however either is spelled
    void namesCanBeMatchedWithoutLetterCase()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"a.txt"_s, u"Word/Document.xml"_s) },
                {}));

        QCOMPARE(
            Fernanda::Zip::readEntry(
                archive,
                u"word/document.XML"_s,
                Qt::CaseInsensitive,
                ANY_SIZE_)
                .value_or(QByteArray{}),
            QByteArray("a"));
    }

    void entryNamesStayInsideTheFolder_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("allowed");

        QTest::newRow("file") << u"a.txt"_s << true;
        QTest::newRow("file in a folder") << u"notes/a.txt"_s << true;
        QTest::newRow("colon inside a name") << u"Act 1: End.txt"_s << true;
        QTest::newRow("drive-like part after the first")
            << u"notes/C:x.txt"_s << true;
        QTest::newRow("digit before a colon") << u"1:x.txt"_s << true;

        QTest::newRow("empty") << QString{} << false;
        QTest::newRow("leading slash") << u"/a.txt"_s << false;
        QTest::newRow("backslash") << u"notes\\a.txt"_s << false;
        QTest::newRow("empty part") << u"notes//a.txt"_s << false;
        QTest::newRow("trailing slash") << u"notes/"_s << false;
        QTest::newRow("dot part") << u"./a.txt"_s << false;
        QTest::newRow("leading dot-dot") << u"../a.txt"_s << false;
        QTest::newRow("inner dot-dot") << u"notes/../a.txt"_s << false;
        QTest::newRow("drive-relative") << u"C:x.txt"_s << false;
        QTest::newRow("drive-absolute") << u"C:/x.txt"_s << false;
        QTest::newRow("lowercase drive") << u"c:x.txt"_s << false;
        QTest::newRow("bare drive") << u"C:"_s << false;
    }

    void entryNamesStayInsideTheFolder()
    {
        QFETCH(QString, name);
        QFETCH(bool, allowed);

        QCOMPARE(Fernanda::Zip::isEntryName(name), allowed);
    }

    void aFileThatIsntAZipReadsAsNothing()
    {
        Fixture_ f{};
        f.write(u"fake.zip"_s, "not a zip");

        QVERIFY(!Fernanda::Zip::readEntry(
                     f.absolute(u"fake.zip"_s),
                     u"a.txt"_s,
                     Qt::CaseSensitive,
                     ANY_SIZE_)
                     .has_value());
    }

    // An entry whose source can't be read fails the whole write. The archive
    // already at the path is untouched, and no temporary file is left beside
    // it
    void aFailedWriteKeepsTheOldArchive()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "first");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"a.txt"_s, u"a.txt"_s) },
                {}));

        auto before = f.read(u"a.zip"_s);
        f.write(u"a.txt"_s, "second");

        QVERIFY(!Fernanda::Zip::write(
            archive,
            { f.entry(u"a.txt"_s, u"a.txt"_s),
              f.entry(u"missing.txt"_s, u"missing.txt"_s) },
            {}));

        QCOMPARE(f.read(u"a.zip"_s), before);
        QCOMPARE(
            Fernanda::Zip::readEntry(
                archive,
                u"a.txt"_s,
                Qt::CaseSensitive,
                ANY_SIZE_)
                .value_or(QByteArray{}),
            QByteArray("first"));
        QCOMPARE(f.names(), QStringList({ u"a.txt"_s, u"a.zip"_s }));
    }

    // The limit is checked against the size the archive declares: an entry of
    // exactly the limit reads, and one byte over doesn't
    void anEntryOverTheLimitIsRefused()
    {
        Fixture_ f{};
        f.write(u"ten.txt"_s, "0123456789");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"ten.txt"_s, u"ten.txt"_s) },
                {}));

        QCOMPARE(
            Fernanda::Zip::readEntry(
                archive,
                u"ten.txt"_s,
                Qt::CaseSensitive,
                10)
                .value_or(QByteArray{}),
            QByteArray("0123456789"));
        QVERIFY(!Fernanda::Zip::readEntry(
                     archive,
                     u"ten.txt"_s,
                     Qt::CaseSensitive,
                     9)
                     .has_value());
    }

    // Larger than the piece miniz reads at a time, so the file goes in over
    // several reads
    void aLargeFileIsWrittenWhole()
    {
        Fixture_ f{};
        auto bytes = patterned_(300 * 1024);
        f.write(u"large.bin"_s, bytes);

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"large.bin"_s, u"large.bin"_s) },
                {}));

        QCOMPARE(
            Fernanda::Zip::readEntry(
                archive,
                u"large.bin"_s,
                Qt::CaseSensitive,
                ANY_SIZE_)
                .value_or(QByteArray{}),
            bytes);
    }

    // A folder entry lists as a folder, empty or not, and has no bytes to read
    void foldersAreKept()
    {
        Fixture_ f{};
        f.makeFolder(u"empty"_s);
        f.write(u"notes/a.txt"_s, "a");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.folderEntry(u"empty"_s, u"Vault/empty"_s),
                  f.folderEntry(u"notes"_s, u"Vault/notes"_s),
                  f.entry(u"notes/a.txt"_s, u"Vault/notes/a.txt"_s) },
                {}));

        QCOMPARE(
            describe_(Fernanda::Zip::listEntries(archive)),
            QStringList(
                { u"Vault/empty/ 0"_s,
                  u"Vault/notes/ 0"_s,
                  u"Vault/notes/a.txt 1"_s }));
        QVERIFY(!Fernanda::Zip::readEntry(
                     archive,
                     u"Vault/empty"_s,
                     Qt::CaseSensitive,
                     ANY_SIZE_)
                     .has_value());
    }

    // A folder entry's source must be a folder: a file there, or nothing,
    // fails the write
    void aFolderEntryNeedsAFolder()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");

        QVERIFY(!Fernanda::Zip::write(
            f.absolute(u"a.zip"_s),
            { f.folderEntry(u"a.txt"_s, u"a"_s) },
            {}));
        QVERIFY(!Fernanda::Zip::write(
            f.absolute(u"b.zip"_s),
            { f.folderEntry(u"missing"_s, u"missing"_s) },
            {}));
        QCOMPARE(f.names(), QStringList({ u"a.txt"_s }));
    }

    // A listed size is what the entry unpacks to, not what it takes in the
    // archive, and names outside ASCII list as they were written
    void listedSizesAreUnpackedSizes()
    {
        Fixture_ f{};
        auto accented = u"caf\u00E9.txt"_s;
        f.write(u"repeated.txt"_s, QByteArray(10000, 'a'));
        f.write(accented, "\xC3\xA9");

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"repeated.txt"_s, u"repeated.txt"_s),
                  f.entry(accented, accented) },
                {}));

        QCOMPARE(
            describe_(Fernanda::Zip::listEntries(archive)),
            QStringList({ u"repeated.txt 10000"_s, accented + u" 2"_s }));
    }

    // Read in more than one piece, and from an empty file, the CRC-32 is the
    // one the archive keeps for the file's entry
    void aFileGivesTheCrc32ItsEntryKeeps()
    {
        Fixture_ f{};
        f.write(u"large.bin"_s, patterned_(300 * 1024));
        f.write(u"empty.txt"_s, {});

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"empty.txt"_s, u"empty.txt"_s),
                  f.entry(u"large.bin"_s, u"large.bin"_s) },
                {}));

        auto listed = Fernanda::Zip::listEntries(archive);
        QVERIFY(listed && listed->size() == 2);

        auto empty_crc =
            Fernanda::Zip::fileCrc32(f.absolute(u"empty.txt"_s), {});
        auto large_crc =
            Fernanda::Zip::fileCrc32(f.absolute(u"large.bin"_s), {});

        QVERIFY(empty_crc && large_crc);
        QCOMPARE(*empty_crc, listed->at(0).crc32);
        QCOMPARE(*large_crc, listed->at(1).crc32);
        QCOMPARE(*empty_crc, quint32(0));
    }

    // A file that isn't there, or a stop asked for, gives no CRC-32
    void aCrc32CanFailOrStop()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");

        QVERIFY(!Fernanda::Zip::fileCrc32(f.absolute(u"gone.txt"_s), {}));
        QVERIFY(!Fernanda::Zip::fileCrc32(f.absolute(u"a.txt"_s), [] {
            return true;
        }));
    }

    void listingAFileThatIsntAZipGivesNothing()
    {
        Fixture_ f{};
        f.write(u"fake.zip"_s, "not a zip");

        QVERIFY(
            !Fernanda::Zip::listEntries(f.absolute(u"fake.zip"_s)).has_value());
    }

    // A write asked to stop fails, whether before its first entry or partway
    // through a file's bytes, and leaves the old archive as it was, with no
    // temporary file beside it
    void aStoppedWriteKeepsTheOldArchive_data()
    {
        QTest::addColumn<int>("asksBeforeStopping");

        // The first ask comes before the first entry; the rest come as the
        // large file's pieces are read
        QTest::newRow("before the first entry") << 0;
        QTest::newRow("partway through a file") << 2;
    }

    void aStoppedWriteKeepsTheOldArchive()
    {
        QFETCH(int, asksBeforeStopping);

        Fixture_ f{};
        f.write(u"large.bin"_s, patterned_(300 * 1024));

        auto archive = f.absolute(u"a.zip"_s);

        QVERIFY(
            Fernanda::Zip::write(
                archive,
                { f.entry(u"large.bin"_s, u"large.bin"_s) },
                {}));

        auto before = f.read(u"a.zip"_s);
        auto asks = 0;

        QVERIFY(!Fernanda::Zip::write(
            archive,
            { f.entry(u"large.bin"_s, u"renamed.bin"_s) },
            [&asks, asksBeforeStopping] {
                return asks++ >= asksBeforeStopping;
            }));

        QCOMPARE(f.read(u"a.zip"_s), before);
        QCOMPARE(f.names(), QStringList({ u"a.zip"_s, u"large.bin"_s }));
    }
};

QTEST_GUILESS_MAIN(ZipTest)

#include "ZipTest.moc"
