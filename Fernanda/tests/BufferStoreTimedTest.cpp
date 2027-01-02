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

#include <QBuffer>
#include <QByteArray>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QImage>
#include <QList>
#include <QObject>
#include <QPlainTextDocumentLayout>
#include <QSaveFile>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>

#include <Coco/Path.h>

#include "core/files/PathKey.h"
#include "core/vault/BufferStore.h"
#include "core/vault/Rescue.h"
#include "models/AbstractFileModel.h"
#include "models/text/TextFileModel.h"

using namespace Qt::StringLiterals;
using Fernanda::AbstractFileModel;
using Fernanda::BufferStore;
using Fernanda::PathKey;
using Fernanda::Rescue;
using Fernanda::TextFileModel;

// What the buffer store does a moment later (core/vault/BufferStore.h): saving
// after typing, and taking in changes made to its open files by other programs.
// Both run on real timers and the real file watcher, so these tests take real
// time.
//
// Something expected to happen is waited for with QTRY_COMPARE and
// QTRY_VERIFY, which return as soon as it does and fail after five seconds.
// Something expected NOT to happen is given SETTLE_MS_, and then checked. A
// slow machine can only make the second kind pass when it shouldn't, never
// fail when it shouldn't.
//
// Each test gets its own store, and its files in a temporary folder.
//
// Qt Test runs every private slot as a test. A slot named <test>_data fills a
// table, and <test> then runs once per row, reported under the row's name
class BufferStoreTimedTest : public QObject
{
    Q_OBJECT

private:
    // Longer than the store's wait before it handles file changes, with room
    // for the watcher to report them
    static constexpr int SETTLE_MS_ = 700;

    // Far enough off that the timer it is given to can't fire during a test
    static constexpr int NEVER_MS_ = 60 * 60 * 1000;

    // A store, a temporary folder, and the file work a test does around them.
    // Paths given to these functions are relative to the folder.
    //
    // The store is declared after the folders so it is destroyed first. Its
    // rescue copies and its recovery copies each go in a folder of their own
    struct Fixture_
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };
        QTemporaryDir rescueFolder{};
        QTemporaryDir appData{};
        Coco::Path recoveryRoot = Coco::Path(appData.path()) / "recovery";
        BufferStore store{ Coco::Path(rescueFolder.path()),
                           recoveryRoot,
                           nullptr };

        // Written the way most editors and sync tools save: to a temporary
        // file that then replaces the original
        void replace(const QString& relative, const QByteArray& bytes) const
        {
            QFileInfo info(folder.filePath(relative));
            QDir().mkpath(info.path());

            QSaveFile file(info.filePath());
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(bytes);
            QVERIFY(file.commit());
        }

        // Written into the existing file, which stays the same file
        void overwrite(const QString& relative, const QByteArray& bytes) const
        {
            QFile file(folder.filePath(relative));
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(bytes);
        }

        [[nodiscard]] QByteArray read(const QString& relative) const
        {
            QFile file(folder.filePath(relative));

            if (!file.open(QIODevice::ReadOnly)) {
                return {};
            }

            return file.readAll();
        }

        // Rename a file or folder as a Vault does. A rename the disk refuses
        // gives the watches back
        bool rename(const QString& from, const QString& to)
        {
            auto old_key = PathKey::of(root / Coco::Path(from));
            auto new_key = PathKey::of(root / Coco::Path(to));
            store.unwatchAtOrUnder(old_key);

            if (!QFile::rename(folder.filePath(from), folder.filePath(to))) {
                store.rewatchAtOrUnder(old_key);
                return false;
            }

            store.applyRelocation(old_key, new_key);
            return true;
        }

        [[nodiscard]] bool exists(const QString& relative) const
        {
            return QFileInfo::exists(folder.filePath(relative));
        }

        [[nodiscard]] AbstractFileModel* open(const QString& relative)
        {
            return store.openModel(
                PathKey::of(root / Coco::Path(relative)),
                [](const PathKey&, const QByteArray&) { return false; });
        }
    };

    // Types at the end of a text buffer, as a view's editor would
    static void type_(AbstractFileModel* model, const QString& text)
    {
        auto* text_model = qobject_cast<TextFileModel*>(model);
        QVERIFY(text_model);

        QTextDocument document{};
        document.setDocumentLayout(new QPlainTextDocumentLayout(&document));
        text_model->registerView(&document);

        QTextCursor cursor(&document);
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(text);
    }

    // Make a file refuse to be read or saved, as one another program has locked
    // would, on any platform and for any user: a folder with something in it
    // takes its place
    static void lock_(const Fixture_& f, const QString& relative)
    {
        QVERIFY(QFile::remove(f.folder.filePath(relative)));
        QVERIFY(QDir(f.folder.path()).mkpath(relative + u"/in the way"_s));
    }

    static void
    unlock_(const Fixture_& f, const QString& relative, const QByteArray& bytes)
    {
        QVERIFY(QDir(f.folder.filePath(relative)).removeRecursively());
        f.replace(relative, bytes);
    }

    // What every copy in the recovery folder holds
    [[nodiscard]] static QList<QByteArray> recovered_(const Fixture_& f)
    {
        QList<QByteArray> contents{};
        QDirIterator it(
            f.recoveryRoot.toQString(),
            QDir::Files,
            QDirIterator::Subdirectories);

        while (it.hasNext()) {
            QFile file(it.next());

            if (file.open(QIODevice::ReadOnly)) {
                contents << file.readAll();
            }
        }

        return contents;
    }

    [[nodiscard]] static QByteArray pngBytes_(Qt::GlobalColor color)
    {
        QImage image(2, 2, QImage::Format_RGB32);
        image.fill(color);

        QByteArray bytes{};
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");

        return bytes;
    }

private slots:
    // --- Recovery -----------------------------------------------------------

    // Typing in a file that can't be saved is on disk all the same, in one copy
    // that keeps up with it. The save is tried again with no more typing, and
    // the copy goes once it's done
    void typingIsKeptInRecoveryWhileItsFileCantBeSaved()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one");
        f.store.setAutosaveTiming(100, NEVER_MS_, 300);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        lock_(f, u"a.txt"_s);

        type_(model, u"!"_s);
        QTRY_COMPARE(recovered_(f), QList<QByteArray>{ "one!" });

        type_(model, u"?"_s);
        QTRY_COMPARE(recovered_(f), QList<QByteArray>{ "one!?" });
        QVERIFY(model->isModified());

        unlock_(f, u"a.txt"_s, "one");
        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("one!?"));
        QVERIFY(!model->isModified());
        QVERIFY(!f.recoveryRoot.exists());
    }

    // The same for typing while Git has the file, until the release saves it
    void typingIsKeptInRecoveryWhileHeld()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        auto folder = PathKey::of(f.root);
        f.store.holdAtOrUnder(folder);
        type_(model, u"!"_s);
        QTRY_COMPARE(recovered_(f), QList<QByteArray>{ "one!" });
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("one"));

        f.store.releaseAtOrUnder(folder);
        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("one!"));
        QVERIFY(!f.recoveryRoot.exists());
    }

    // Undone back to what the file holds, there's nothing left to recover
    void undoneTypingLeavesRecovery()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        lock_(f, u"a.txt"_s);
        type_(model, u"!"_s);
        QTRY_COMPARE(recovered_(f), QList<QByteArray>{ "one!" });

        model->undo(nullptr);
        QVERIFY(!model->isModified());
        QVERIFY(!f.recoveryRoot.exists());
    }

    // Copied to the rescue folder, the text needs no second copy in recovery,
    // then or at a later retry. More typing does
    void rescuedTextLeavesRecovery()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one");
        f.store.setAutosaveTiming(100, NEVER_MS_, 100);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        lock_(f, u"a.txt"_s);
        type_(model, u"!"_s);
        QTRY_COMPARE(recovered_(f), QList<QByteArray>{ "one!" });

        QCOMPARE(f.store.rescue({ model->key() }).copies.size(), 1);
        QVERIFY(!f.recoveryRoot.exists());
        QTest::qWait(SETTLE_MS_);
        QVERIFY(!f.recoveryRoot.exists());

        type_(model, u"?"_s);
        QTRY_COMPARE(recovered_(f), QList<QByteArray>{ "one!?" });
    }

    // --- Saving after typing ------------------------------------------------

    // The debounce: a save follows a pause in typing
    void typingIsSavedAfterAPause()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "hello");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u"!"_s);

        // Not at once
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("hello"));

        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("hello!"));
        QVERIFY(!model->isModified());
    }

    // The ceiling: a save comes anyway when the pause never does. The
    // debounce is set out of reach, so only the ceiling can have saved
    void typingIsSavedWithoutAPause()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "hello");
        f.store.setAutosaveTiming(NEVER_MS_, 300, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u"!"_s);

        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("hello!"));
        QVERIFY(!model->isModified());
    }

    // The ceiling starts again with the next burst of typing
    void theNextBurstOfTypingIsSavedToo()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "hello");
        f.store.setAutosaveTiming(NEVER_MS_, 200, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u"!"_s);
        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("hello!"));

        type_(model, u"?"_s);
        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("hello!?"));
    }

    // One pair of timers serves the whole store: one save pass writes every
    // modified buffer
    void oneSaveWritesEveryModifiedBuffer()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "a");
        f.replace(u"one/b.txt"_s, "b");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* a = f.open(u"a.txt"_s);
        auto* b = f.open(u"one/b.txt"_s);
        QVERIFY(a && b);

        type_(a, u"!"_s);
        type_(b, u"?"_s);

        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("a!"));
        QTRY_COMPARE(f.read(u"one/b.txt"_s), QByteArray("b?"));
    }

    // --- A change made by another program -----------------------------------

    void anOutsideChangeIsTakenIn_data()
    {
        QTest::addColumn<bool>("byReplacing");

        QTest::newRow("file replaced") << true;
        QTest::newRow("file overwritten in place") << false;
    }

    void anOutsideChangeIsTakenIn()
    {
        QFETCH(bool, byReplacing);

        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy reloaded(model, &AbstractFileModel::reloaded);

        if (byReplacing) {
            f.replace(u"a.txt"_s, "two\n");
        } else {
            f.overwrite(u"a.txt"_s, "two\n");
        }

        QTRY_COMPARE(model->data(), QByteArray("two\n"));
        QTRY_COMPARE(reloaded.count(), 1);

        // The buffer matches disk, so there is nothing to save
        QVERIFY(!model->isModified());

        // And the change can be undone
        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("one\n"));
    }

    // Replacing a file drops it from the watcher. If the store didn't watch
    // it again, the first outside change would be the last one seen
    void aSecondOutsideChangeIsTakenInToo()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        f.replace(u"a.txt"_s, "two\n");
        QTRY_COMPARE(model->data(), QByteArray("two\n"));

        f.replace(u"a.txt"_s, "three\n");
        QTRY_COMPARE(model->data(), QByteArray("three\n"));

        f.replace(u"a.txt"_s, "four\n");
        QTRY_COMPARE(model->data(), QByteArray("four\n"));
    }

    // The outside change wins, and the typing it replaced is one undo away
    void anOutsideChangeOverUnsavedTypingCanBeUndone()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"unsaved"_s);

        f.replace(u"a.txt"_s, "two\n");
        QTRY_COMPARE(model->data(), QByteArray("two\n"));

        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("one\nunsaved"));
    }

    // While writes are held, autosave leaves a file another program rewrites
    // alone, and doesn't take the change in before the release. Released, the
    // buffer holds the other program's text, one undo from the typing
    void heldWritesLeaveAnOutsideChangeInPlace()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        auto folder = PathKey::of(f.root);
        f.store.holdAtOrUnder(folder);
        type_(model, u"typed"_s);
        f.overwrite(u"a.txt"_s, "two\n");

        QTest::qWait(SETTLE_MS_);
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("two\n"));
        QCOMPARE(model->data(), QByteArray("one\ntyped"));

        f.store.releaseAtOrUnder(folder);
        QCOMPARE(model->data(), QByteArray("two\n"));
        QTest::qWait(SETTLE_MS_);
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("two\n"));

        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("one\ntyped"));
    }

    // Typing made while writes are held, with nothing changing the file, is
    // saved once they're released
    void typingWhileHeldIsSavedOnRelease()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        auto folder = PathKey::of(f.root);
        f.store.holdAtOrUnder(folder);
        type_(model, u"typed"_s);

        QTest::qWait(SETTLE_MS_);
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("one\n"));

        f.store.releaseAtOrUnder(folder);
        QTRY_COMPARE(f.read(u"a.txt"_s), QByteArray("one\ntyped"));
    }

    // A file removed and put back while held, as a Git discard trashes a
    // file and then restores it, keeps its buffer. Unheld, the watcher's pass
    // between the two would close it. Released, the buffer holds the file's
    // new text, one undo from the typing
    void aFileRemovedAndBackWhileHeldStaysOpen()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);

        auto folder = PathKey::of(f.root);
        f.store.holdAtOrUnder(folder);
        type_(model, u"typed"_s);
        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTest::qWait(SETTLE_MS_);
        QCOMPARE(removed.count(), 0);

        f.replace(u"a.txt"_s, "two\n");
        f.store.releaseAtOrUnder(folder);

        QCOMPARE(removed.count(), 0);
        QCOMPARE(model->data(), QByteArray("two\n"));

        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("one\ntyped"));
    }

    // A file removed while held, and still gone when the hold ends, closes
    // its buffer then
    void aFileGoneWhenAHoldEndsClosesItsBuffer()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);

        auto folder = PathKey::of(f.root);
        f.store.holdAtOrUnder(folder);
        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTest::qWait(SETTLE_MS_);
        QCOMPARE(removed.count(), 0);

        f.store.releaseAtOrUnder(folder);
        QCOMPARE(removed.count(), 1);
        QVERIFY(!f.exists(u"a.txt"_s));
    }

    // A file reported while two holds cover it waits for both: releasing one
    // leaves it for the other
    void aReportUnderTwoHoldsWaitsForBoth()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);

        auto folder = PathKey::of(f.root);
        f.store.holdAtOrUnder(folder);
        f.store.holdAtOrUnder(folder);
        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTest::qWait(SETTLE_MS_);
        f.store.releaseAtOrUnder(folder);

        QTest::qWait(SETTLE_MS_);
        QCOMPARE(removed.count(), 0);

        f.store.releaseAtOrUnder(folder);
        QCOMPARE(removed.count(), 1);
    }

    // A change that leaves the file holding what the buffer already holds is
    // not a reload
    void anOutsideChangeToTheSameBytesIsIgnored()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy reloaded(model, &AbstractFileModel::reloaded);

        f.replace(u"a.txt"_s, "one\n");
        QTest::qWait(SETTLE_MS_);

        QCOMPARE(reloaded.count(), 0);
        QVERIFY(!model->isUndoAvailable());
    }

    // Another program writes the file again with the bytes it had when it was
    // opened. Nothing in it changed, so typing made since stays
    void theBytesOpenedAreNeverTakenIn()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"unsaved"_s);

        f.replace(u"a.txt"_s, "one\n");
        QTest::qWait(SETTLE_MS_);

        QCOMPARE(model->data(), QByteArray("one\nunsaved"));
        QVERIFY(model->isModified());
    }

    // The watcher's report comes too late to find the file at its old path.
    // The file's own rename, its folder's, and one the disk refuses
    void anOutsideChangeJustBeforeARenameIsTakenIn_data()
    {
        QTest::addColumn<QString>("from");
        QTest::addColumn<QString>("to");
        QTest::addColumn<bool>("succeeds");

        QTest::newRow("file") << u"box/a.txt"_s << u"box/b.txt"_s << true;
        QTest::newRow("folder") << u"box"_s << u"crate"_s << true;
        QTest::newRow("refused") << u"box"_s << u"taken"_s << false;
    }

    void anOutsideChangeJustBeforeARenameIsTakenIn()
    {
        QFETCH(QString, from);
        QFETCH(QString, to);
        QFETCH(bool, succeeds);

        Fixture_ f{};
        f.replace(u"box/a.txt"_s, "one\n");
        f.replace(u"taken/c.txt"_s, "");
        auto* model = f.open(u"box/a.txt"_s);
        QVERIFY(model);

        f.replace(u"box/a.txt"_s, "two\n");
        QCOMPARE(f.rename(from, to), succeeds);

        QTRY_COMPARE(model->data(), QByteArray("two\n"));
        QVERIFY(!model->isModified());

        // The buffer is watched where the file is now
        f.replace(
            QDir(f.folder.path())
                .relativeFilePath(model->key().path().toQString()),
            "three\n");
        QTRY_COMPARE(model->data(), QByteArray("three\n"));
    }

    // A rename checks the file against disk. With nothing changed there, it
    // leaves typing not yet saved as it is
    void aRenameLeavesUnsavedTypingAlone()
    {
        Fixture_ f{};
        f.replace(u"box/a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"box/a.txt"_s);
        QVERIFY(model);
        type_(model, u"unsaved"_s);

        QVERIFY(f.rename(u"box"_s, u"crate"_s));
        QTest::qWait(SETTLE_MS_);

        QCOMPARE(model->data(), QByteArray("one\nunsaved"));
        QVERIFY(model->isModified());
    }

    void anOutsideChangeToAnImageIsTakenIn()
    {
        Fixture_ f{};
        f.replace(u"a.png"_s, pngBytes_(Qt::red));
        auto* model = f.open(u"a.png"_s);
        QVERIFY(model);

        QSignalSpy reloaded(model, &AbstractFileModel::reloaded);

        f.replace(u"a.png"_s, pngBytes_(Qt::blue));

        QTRY_COMPARE(model->data(), pngBytes_(Qt::blue));
        QTRY_COMPARE(reloaded.count(), 1);
    }

    // --- The store's own saves ----------------------------------------------

    // A save is a change to a watched file, and must not come back as an
    // outside change. The danger is typing done after the save: a reload
    // would put the saved text back over it
    void ownSaveIsNotTakenForAnOutsideChange()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy reloaded(model, &AbstractFileModel::reloaded);

        type_(model, u"two"_s);
        QVERIFY(f.store.flush().isEmpty());

        // The buffer moves on before the watcher has reported the save
        type_(model, u" three"_s);

        QTest::qWait(SETTLE_MS_);

        QCOMPARE(reloaded.count(), 0);
        QCOMPARE(model->data(), QByteArray("one\ntwo three"));
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("one\ntwo"));
        QVERIFY(model->isModified());
    }

    // The same, with the report forced: whether a save of the store's own is
    // reported at all depends on the platform, so here another program
    // writes the file again with the very bytes the store last saved. The
    // store knows those bytes as its own and leaves the buffer alone. Judged
    // against the buffer instead, they would look like an outside change,
    // and the later typing would be lost
    void bytesTheStoreLastSavedAreNeverTakenIn()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy reloaded(model, &AbstractFileModel::reloaded);

        type_(model, u"two"_s);
        QVERIFY(f.store.flush().isEmpty());
        type_(model, u" three"_s);

        f.replace(u"a.txt"_s, "one\ntwo");
        QTest::qWait(SETTLE_MS_);

        QCOMPARE(reloaded.count(), 0);
        QCOMPARE(model->data(), QByteArray("one\ntwo three"));
        QVERIFY(model->isModified());
    }

    // After its own save the store still sees a real outside change
    void anOutsideChangeAfterOwnSaveIsTakenIn()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u"two"_s);
        QVERIFY(f.store.flush().isEmpty());
        QTest::qWait(SETTLE_MS_);

        f.replace(u"a.txt"_s, "outside\n");

        QTRY_COMPARE(model->data(), QByteArray("outside\n"));
    }

    // --- A file deleted by another program ----------------------------------

    void anOutsideDeleteClosesTheBuffer()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);
        QSignalSpy destroyed(model, &QObject::destroyed);

        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTRY_COMPARE(removed.count(), 1);
        QTRY_COMPARE(destroyed.count(), 1);

        QVERIFY(!f.open(u"a.txt"_s));
        QVERIFY(!f.exists(u"a.txt"_s));
    }

    // The watcher's report comes too late here too
    void anOutsideDeleteJustBeforeAFolderRenameClosesTheBuffer()
    {
        Fixture_ f{};
        f.replace(u"box/a.txt"_s, "one\n");
        auto* model = f.open(u"box/a.txt"_s);
        QVERIFY(model);

        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);

        QVERIFY(QFile::remove(f.folder.filePath(u"box/a.txt"_s)));
        QVERIFY(f.rename(u"box"_s, u"crate"_s));

        QTRY_COMPARE(removed.count(), 1);
        QVERIFY(!f.exists(u"crate/a.txt"_s));
    }

    // Unsaved typing doesn't bring the file back
    void anOutsideDeleteIsNotUndoneByUnsavedTyping()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(100, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);

        type_(model, u"unsaved"_s);
        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTRY_COMPARE(removed.count(), 1);

        // Past when the autosave would have run
        QTest::qWait(SETTLE_MS_);
        QVERIFY(!f.exists(u"a.txt"_s));
    }

    // Deleting a folder may send no change for the files inside it. The next
    // save notices the file is gone, and closes the buffer the same way
    void anOutsideFolderDeleteClosesTheBuffersInside()
    {
        Fixture_ f{};
        f.replace(u"one/two/a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"one/two/a.txt"_s);
        QVERIFY(model);

        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);

        type_(model, u"unsaved"_s);
        QVERIFY(QDir(f.folder.filePath(u"one"_s)).removeRecursively());

        QVERIFY(f.store.flush().isEmpty());

        QTRY_COMPARE(removed.count(), 1);
        QVERIFY(!f.exists(u"one"_s));
    }

    // Typing the deletion beat to disk is copied to the rescue folder before
    // the buffer goes, and the copy is announced
    void anOutsideDeleteOverUnsavedTypingIsRescued()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QList<Rescue> heard{};

        QObject::connect(
            &f.store,
            &BufferStore::rescued,
            &f.store,
            [&heard](const Rescue& rescue) { heard << rescue; });

        type_(model, u"two"_s);
        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTRY_COMPARE(heard.size(), 1);
        QCOMPARE(heard[0].copies.size(), 1);
        QVERIFY(heard[0].reason == Rescue::Reason::NotSaved);

        QFile copy(heard[0].copies[0].path.toQString());
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("one\ntwo"));
    }

    // An outside change over typing not yet saved is still taken in, and the
    // typing is copied first, so it outlives the undo history, and the copy is
    // announced
    void anOutsideChangeOverUnsavedTypingIsRescued()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        f.store.setAutosaveTiming(NEVER_MS_, NEVER_MS_, NEVER_MS_);

        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QList<Rescue> heard{};

        QObject::connect(
            &f.store,
            &BufferStore::rescued,
            &f.store,
            [&heard](const Rescue& rescue) { heard << rescue; });

        type_(model, u"unsaved"_s);
        f.replace(u"a.txt"_s, "two\n");

        QTRY_COMPARE(model->data(), QByteArray("two\n"));
        QCOMPARE(heard.size(), 1);
        QVERIFY(heard[0].reason == Rescue::Reason::ChangedOutside);
        QCOMPARE(heard[0].copies.size(), 1);

        QFile copy(heard[0].copies[0].path.toQString());
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), QByteArray("one\nunsaved"));
    }

    // With everything saved, an outside change replaces nothing unsaved, so
    // nothing is copied
    void anOutsideChangeOfSavedTextRescuesNothing()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy reloaded(model, &AbstractFileModel::reloaded);
        auto heard = 0;

        QObject::connect(&f.store, &BufferStore::rescued, &f.store, [&heard] {
            ++heard;
        });

        f.replace(u"a.txt"_s, "two\n");

        QTRY_COMPARE(reloaded.count(), 1);
        QCOMPARE(heard, 0);
        QVERIFY(QDir(f.rescueFolder.path()).isEmpty());
    }

    // With everything saved, there is nothing to copy
    void anOutsideDeleteOfSavedTextRescuesNothing()
    {
        Fixture_ f{};
        f.replace(u"a.txt"_s, "one\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);
        auto heard = 0;

        QObject::connect(&f.store, &BufferStore::rescued, &f.store, [&heard] {
            ++heard;
        });

        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTRY_COMPARE(removed.count(), 1);
        QTest::qWait(SETTLE_MS_);

        QCOMPARE(heard, 0);
        QVERIFY(QDir(f.rescueFolder.path()).isEmpty());
    }
};

QTEST_MAIN(BufferStoreTimedTest)

#include "BufferStoreTimedTest.moc"
