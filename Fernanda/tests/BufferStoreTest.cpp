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

#include <memory>

#include <QBuffer>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QImage>
#include <QList>
#include <QObject>
#include <QPlainTextDocumentLayout>
#include <QSet>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>

#include <Coco/Path.h>

#include "core/CoreConstants.h"
#include "core/files/PathKey.h"
#include "core/vault/BufferStore.h"
#include "core/vault/Rescue.h"
#include "core/vault/VaultTreeModel.h"
#include "models/AbstractFileModel.h"
#include "models/ImageFileModel.h"
#include "models/PdfFileModel.h"
#include "models/text/TextFileModel.h"

using namespace Qt::StringLiterals;
using Fernanda::AbstractFileModel;
using Fernanda::BufferStore;
using Fernanda::KEPT_CLOSED_BUFFERS;
using Fernanda::PathKey;
using Fernanda::Rescue;
using Fernanda::TextFileModel;
using Fernanda::VaultTreeModel;

// What the buffer store does with open files (core/vault/BufferStore.h), for
// everything that happens at once: opening, flushing, freeing, following a
// vault's file operations, and copying unsaved text to the rescue folder. What
// waits on a timer or the file watcher (autosave, external changes) is
// BufferStoreTimedTest's. Renames, moves, and trashes are driven through a
// Vault in VaultTest, which checks that buffers follow.
//
// Each test gets its own store, and its files in a temporary folder.
//
// Qt Test runs every private slot as a test
class BufferStoreTest : public QObject
{
    Q_OBJECT

private:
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
        Coco::Path rescueRoot{ rescueFolder.path() };
        QTemporaryDir appData{};
        Coco::Path recoveryRoot = Coco::Path(appData.path()) / "recovery";
        BufferStore store{ rescueRoot, recoveryRoot, nullptr };

        // Every file open has opened, for a test that rescues them all
        QList<PathKey> opened{};

        [[nodiscard]] Coco::Path absolute(const QString& relative) const
        {
            return root / Coco::Path(relative);
        }

        [[nodiscard]] PathKey key(const QString& relative) const
        {
            return PathKey::of(absolute(relative));
        }

        void makeFolder(const QString& relative) const
        {
            QDir(folder.path()).mkpath(relative);
        }

        // Creates the folders above the file too
        void write(const QString& relative, const QByteArray& bytes) const
        {
            QFileInfo info(folder.filePath(relative));
            QDir().mkpath(info.path());

            QFile file(info.filePath());
            QVERIFY(file.open(QIODevice::WriteOnly));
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

        [[nodiscard]] bool exists(const QString& relative) const
        {
            return QFileInfo::exists(folder.filePath(relative));
        }

        // Opens a file that needs no question asked. The test fails if the
        // store asks one
        [[nodiscard]] AbstractFileModel* open(const PathKey& key)
        {
            auto asked = false;

            auto* model = store.openModel(
                key,
                [&asked](const PathKey&, const QByteArray&) {
                    asked = true;
                    return false;
                });

            if (asked) {
                QTest::qFail(
                    "The store asked about a lossy open",
                    __FILE__,
                    __LINE__);
            }

            if (model) {
                opened << key;
            }

            return model;
        }

        [[nodiscard]] AbstractFileModel* open(const QString& relative)
        {
            return open(key(relative));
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

    // Deletes the last character of a text buffer, as Backspace at its end
    // would
    static void backspace_(AbstractFileModel* model)
    {
        auto* text_model = qobject_cast<TextFileModel*>(model);
        QVERIFY(text_model);

        QTextDocument document{};
        document.setDocumentLayout(new QPlainTextDocumentLayout(&document));
        text_model->registerView(&document);

        QTextCursor cursor(&document);
        cursor.movePosition(QTextCursor::End);
        cursor.deletePreviousChar();
    }

    // A plain QObject stands in for a view: the buffer only counts its views
    // and watches for each one's destruction. Shows the buffer in a view and
    // closes the view again, as a tab would
    static void showAndClose_(AbstractFileModel* model)
    {
        QObject view{};
        model->addView(&view);
    }

    // Opens a text file for each of count new names, and returns their
    // buffers
    [[nodiscard]] static QList<AbstractFileModel*>
    openTextFiles_(Fixture_& f, const QString& prefix, qsizetype count)
    {
        QList<AbstractFileModel*> models{};

        for (qsizetype i = 0; i < count; ++i) {
            auto name = u"%1%2.txt"_s.arg(prefix).arg(i);
            f.write(name, "text");
            models << f.open(name);
        }

        return models;
    }

    // Runs the deletes deleteLater has queued, so a test can tell at once
    // whether a buffer was freed
    static void runQueuedDeletes_()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    // Runs what was put off to the next turn of the event loop
    static void runNextTick_() { QCoreApplication::processEvents(); }

    // Whether the buffer is among the kept closed ones: closing
    // KEPT_CLOSED_BUFFERS other files after it pushes it out, which frees it.
    // A buffer that isn't kept is left alone
    [[nodiscard]] static bool isKept_(Fixture_& f, AbstractFileModel* model)
    {
        QSignalSpy destroyed(model, &QObject::destroyed);

        auto others = openTextFiles_(f, u"kept"_s, KEPT_CLOSED_BUFFERS);
        for (auto* other : others) {
            showAndClose_(other);
        }

        runQueuedDeletes_();
        return destroyed.count() == 1;
    }

    [[nodiscard]] static QByteArray readFile_(const Coco::Path& path)
    {
        QFile file(path.toQString());

        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }

        return file.readAll();
    }

    // Whether anything was written in the rescue folder
    [[nodiscard]] static bool rescueFolderIsEmpty_(const Fixture_& f)
    {
        return QDir(f.rescueFolder.path()).isEmpty();
    }

    [[nodiscard]] static QByteArray pngBytes_()
    {
        QImage image(2, 2, QImage::Format_RGB32);
        image.fill(Qt::red);

        QByteArray bytes{};
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");

        return bytes;
    }

    // Put a file where a folder belongs, so nothing can be written under it: a
    // folder that refuses every write, on any platform and for any user
    static void block_(const Coco::Path& path)
    {
        QDir().rmdir(path.toQString());
        QFile file(path.toQString());
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

    static void unblock_(const Coco::Path& path)
    {
        QVERIFY(QFile::remove(path.toQString()));
    }

    // Every rescue the store announces from now on
    [[nodiscard]] static std::shared_ptr<QList<Rescue>>
    heardFrom_(BufferStore& store)
    {
        auto heard = std::make_shared<QList<Rescue>>();

        QObject::connect(
            &store,
            &BufferStore::rescued,
            &store,
            [heard](const Rescue& rescue) { *heard << rescue; });

        return heard;
    }

    // Says yes to opening a file that isn't UTF-8
    [[nodiscard]] static bool acceptLossy_(const PathKey&, const QByteArray&)
    {
        return true;
    }

    // What every file at or under a folder holds
    [[nodiscard]] static QList<QByteArray> contentsUnder_(const Coco::Path& dir)
    {
        QList<QByteArray> contents{};
        QDirIterator it(
            dir.toQString(),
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

private slots:
    // --- Opening ------------------------------------------------------------

    void openGivesABufferHoldingTheFile()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello\n");

        auto* model = f.open(u"one/a.txt"_s);

        QVERIFY(model);
        QCOMPARE(model->data(), QByteArray("hello\n"));
        QCOMPARE(model->key(), f.key(u"one/a.txt"_s));
        QCOMPARE(model->title(), u"a"_s);
        QVERIFY(!model->isModified());
    }

    void openTheSameFileTwiceGivesOneBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello\n");

        auto* first = f.open(u"a.txt"_s);
        auto* second = f.open(u"a.txt"_s);

        QVERIFY(first);
        QCOMPARE(first, second);
    }

    void anotherSpellingOpensTheSameBuffer()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");

        auto* model = f.open(u"one/a.txt"_s);

        QVERIFY(model);
        QCOMPARE(f.open(u"one/../one/a.txt"_s), model);
        QCOMPARE(f.open(u"./one/a.txt"_s), model);
        QCOMPARE(f.open(u"one//a.txt"_s), model);
    }

    void openGivesEachTypeItsOwnKindOfBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "text");
        f.write(u"a.md"_s, "text");
        f.write(u"a.fountain"_s, "text");
        f.write(u"a.png"_s, pngBytes_());
        f.write(u"a.pdf"_s, "%PDF-1.4\n");

        QVERIFY(qobject_cast<TextFileModel*>(f.open(u"a.txt"_s)));
        QVERIFY(qobject_cast<TextFileModel*>(f.open(u"a.md"_s)));
        QVERIFY(qobject_cast<TextFileModel*>(f.open(u"a.fountain"_s)));

        auto* image = f.open(u"a.png"_s);
        QVERIFY(qobject_cast<Fernanda::ImageFileModel*>(image));
        QVERIFY(!image->isUserEditable());
        QCOMPARE(image->data(), pngBytes_());

        auto* pdf = f.open(u"a.pdf"_s);
        QVERIFY(qobject_cast<Fernanda::PdfFileModel*>(pdf));
        QVERIFY(!pdf->isUserEditable());
        QCOMPARE(pdf->data(), QByteArray("%PDF-1.4\n"));
    }

    void openRefusesAnUnsupportedType()
    {
        Fixture_ f{};
        f.write(u"a.docx"_s, "text");
        f.write(u"Makefile"_s, "text");

        QVERIFY(!f.open(u"a.docx"_s));
        QVERIFY(!f.open(u"Makefile"_s));
    }

    // A buffer over nothing would be written into existence by the first
    // keystroke
    void openRefusesAMissingFile()
    {
        Fixture_ f{};

        QVERIFY(!f.open(u"gone.txt"_s));
        QVERIFY(!f.exists(u"gone.txt"_s));
    }

    // Which files a window may open is the window's to decide; the store
    // refuses only what isn't a readable file
    void openRefusesWhatIsNotAFile()
    {
        Fixture_ f{};
        f.makeFolder(u"one"_s);

        QVERIFY(!f.open(PathKey{}));
        QVERIFY(!f.open(u"one"_s));
        QVERIFY(!f.open(u"gone.txt"_s));
    }

    void openAnEmptyFile()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "");

        auto* model = f.open(u"a.txt"_s);

        QVERIFY(model);
        QCOMPARE(model->data(), QByteArray(""));
    }

    // --- Opening text that isn't valid UTF-8 --------------------------------

    void openAsksAboutInvalidUtf8AndRefusesOnNo()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "caf\xE9");

        auto asked = 0;
        PathKey asked_about{};
        QByteArray asked_with{};

        auto* model = f.store.openModel(
            f.key(u"a.txt"_s),
            [&](const PathKey& key, const QByteArray& data) {
                ++asked;
                asked_about = key;
                asked_with = data;
                return false;
            });

        QVERIFY(!model);
        QCOMPARE(asked, 1);
        QCOMPARE(asked_about, f.key(u"a.txt"_s));
        QCOMPARE(asked_with, QByteArray("caf\xE9"));

        // Declined, so the file is as it was
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("caf\xE9"));
    }

    // An accepted file is written back as valid UTF-8 straight away, so it
    // never needs asking about again
    void openRewritesInvalidUtf8OnYes()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "caf\xE9");

        auto asked = 0;
        auto accept = [&asked](const PathKey&, const QByteArray&) {
            ++asked;
            return true;
        };

        auto* model = f.store.openModel(f.key(u"a.txt"_s), accept);

        QVERIFY(model);
        QCOMPARE(model->data(), QByteArray("caf\xEF\xBF\xBD"));
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("caf\xEF\xBF\xBD"));
        QVERIFY(!model->isModified());

        // The open buffer answers a second open, and nothing is asked
        QCOMPARE(f.store.openModel(f.key(u"a.txt"_s), accept), model);
        QCOMPARE(asked, 1);
    }

    // The characters Fernanda can't read are gone from the file once it's
    // written back, so the file is copied as it was, and the copy announced
    void openKeepsACopyOfInvalidUtf8()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "caf\xE9");
        auto heard = heardFrom_(f.store);

        QVERIFY(f.store.openModel(f.key(u"a.txt"_s), &acceptLossy_));

        QCOMPARE(heard->size(), 1);
        QVERIFY(heard->at(0).reason == Rescue::Reason::NotUtf8);
        QCOMPARE(heard->at(0).copies.size(), 1);

        auto copy = heard->at(0).copies[0];
        QVERIFY(copy.key == f.key(u"a.txt"_s));
        QCOMPARE(copy.path.nameQString(), u"a (original).txt"_s);
        QCOMPARE(readFile_(copy.path), QByteArray("caf\xE9"));
    }

    // With nowhere to put that copy, the file isn't opened, and is left alone
    void openRefusesInvalidUtf8ItCantCopy()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "caf\xE9");
        block_(f.rescueRoot);
        block_(f.recoveryRoot);
        auto heard = heardFrom_(f.store);

        QVERIFY(!f.store.openModel(f.key(u"a.txt"_s), &acceptLossy_));

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("caf\xE9"));
        QCOMPARE(heard->size(), 1);
        QCOMPARE(heard->at(0).failed.size(), 1);
    }

    // Only text is asked about: other types are never decoded
    void openNeverAsksAboutAnImage()
    {
        Fixture_ f{};
        f.write(u"a.png"_s, "\xFF\xFE not an image");

        QVERIFY(f.open(u"a.png"_s));
    }

    // --- Flushing -----------------------------------------------------------

    void flushWritesAnEdit()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u" world"_s);
        QVERIFY(model->isModified());
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("hello"));

        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("hello world"));
        QVERIFY(!model->isModified());
    }

    void flushKeepsTheFilesLineEndingAndMark()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "\xEF\xBB\xBFone\r\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u"two\nthree"_s);
        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(
            f.read(u"a.txt"_s),
            QByteArray("\xEF\xBB\xBFone\r\ntwo\r\nthree"));
    }

    // Shown by changing the file behind an unmodified buffer: a flush that
    // wrote would put the buffer's text back
    void flushWritesNothingForAnUnmodifiedBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        f.write(u"a.txt"_s, "changed outside");

        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("changed outside"));
    }

    void flushWritesOnlyTheModifiedBuffers()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");
        f.write(u"b.txt"_s, "b");
        auto* a = f.open(u"a.txt"_s);
        auto* b = f.open(u"b.txt"_s);
        QVERIFY(a && b);

        type_(a, u"!"_s);
        f.write(u"b.txt"_s, "changed outside");

        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("a!"));
        QCOMPARE(f.read(u"b.txt"_s), QByteArray("changed outside"));
    }

    // A closing window flushes only the files it shows
    void flushOfSomeFilesWritesOnlyThose()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");
        f.write(u"b.txt"_s, "b");
        auto* a = f.open(u"a.txt"_s);
        auto* b = f.open(u"b.txt"_s);
        QVERIFY(a && b);

        type_(a, u"!"_s);
        type_(b, u"!"_s);

        QVERIFY(f.store.flush(QList<PathKey>{ f.key(u"a.txt"_s) }).isEmpty());

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("a!"));
        QCOMPARE(f.read(u"b.txt"_s), QByteArray("b"));
        QVERIFY(b->isModified());
    }

    // A file no buffer holds, or one named twice, is passed over
    void flushOfSomeFilesPassesOverWhatIsNotOpen()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");
        auto* a = f.open(u"a.txt"_s);
        QVERIFY(a);
        type_(a, u"!"_s);

        auto failed = f.store.flush(
            QList<PathKey>{ f.key(u"a.txt"_s),
                            f.key(u"a.txt"_s),
                            f.key(u"never-opened.txt"_s) });

        QVERIFY(failed.isEmpty());
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("a!"));
        QVERIFY(!f.exists(u"never-opened.txt"_s));
    }

    // A save only ever overwrites. A file deleted outside is not written
    // back, and that isn't reported as a failed save
    void flushDoesNotRecreateADeletedFile()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QVERIFY(f.store.flush().isEmpty());
        QVERIFY(!f.exists(u"a.txt"_s));
    }

    // Nor is a deleted folder rebuilt around it
    void flushDoesNotRecreateADeletedFolder()
    {
        Fixture_ f{};
        f.write(u"one/two/a.txt"_s, "hello");
        auto* model = f.open(u"one/two/a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QVERIFY(QDir(f.folder.filePath(u"one"_s)).removeRecursively());

        QVERIFY(f.store.flush().isEmpty());
        QVERIFY(!f.exists(u"one"_s));
    }

    // --- Closing a buffer's last view ---------------------------------------

    // Reopening the file finds the same buffer, so undo still works
    void closingTheLastViewSavesAndKeepsATextBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QSignalSpy destroyed(model, &QObject::destroyed);

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);
        }

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("hello!"));
        QVERIFY(!model->isModified());

        runQueuedDeletes_();
        QCOMPARE(destroyed.count(), 0);

        QCOMPARE(f.open(u"a.txt"_s), model);
        QVERIFY(model->isUndoAvailable());

        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("hello"));
    }

    // Undo is the only reason to keep a buffer
    void closingTheLastViewFreesAnImageBuffer()
    {
        Fixture_ f{};
        f.write(u"a.png"_s, pngBytes_());
        auto* model = f.open(u"a.png"_s);
        QVERIFY(model);

        QSignalSpy destroyed(model, &QObject::destroyed);

        showAndClose_(model);
        runQueuedDeletes_();

        QCOMPARE(destroyed.count(), 1);
    }

    void closingPastTheLimitFreesTheOldestKeptBuffer()
    {
        Fixture_ f{};
        auto models = openTextFiles_(f, u"a"_s, KEPT_CLOSED_BUFFERS + 1);
        QVERIFY(!models.contains(nullptr));

        QSignalSpy oldest_destroyed(models[0], &QObject::destroyed);
        QSignalSpy next_destroyed(models[1], &QObject::destroyed);

        for (auto* model : models) {
            showAndClose_(model);
        }

        runQueuedDeletes_();

        QCOMPARE(oldest_destroyed.count(), 1);
        QCOMPARE(next_destroyed.count(), 0);

        // A later open of the freed file reads it again, into a new buffer
        auto* reopened = f.open(u"a0.txt"_s);
        QVERIFY(reopened);
        QVERIFY(!reopened->isUndoAvailable());
    }

    // A reopened buffer leaves the kept list, so closing other files can't
    // free it from under its view
    void aReopenedBufferIsNotFreedByLaterCloses()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        showAndClose_(model);
        QCOMPARE(f.open(u"a.txt"_s), model);

        QObject view{};
        model->addView(&view);

        auto others = openTextFiles_(f, u"b"_s, KEPT_CLOSED_BUFFERS + 1);
        QVERIFY(!others.contains(nullptr));

        QSignalSpy destroyed(model, &QObject::destroyed);
        QSignalSpy oldest_other_destroyed(others[0], &QObject::destroyed);

        for (auto* other : others) {
            showAndClose_(other);
        }

        runQueuedDeletes_();

        QCOMPARE(oldest_other_destroyed.count(), 1);
        QCOMPARE(destroyed.count(), 0);
    }

    // A kept buffer whose file goes leaves the kept list with it, so a later
    // close never reaches the freed buffer
    void aKeptBufferWhoseFileIsTrashedLeavesTheKeptList()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);

        showAndClose_(model);

        QSignalSpy destroyed(model, &QObject::destroyed);

        QCOMPARE(f.store.applyRemoval(f.key(u"one"_s)), 1);
        runQueuedDeletes_();
        QCOMPARE(destroyed.count(), 1);

        auto others = openTextFiles_(f, u"b"_s, KEPT_CLOSED_BUFFERS + 1);
        QVERIFY(!others.contains(nullptr));

        QSignalSpy oldest_other_destroyed(others[0], &QObject::destroyed);

        for (auto* other : others) {
            showAndClose_(other);
        }

        runQueuedDeletes_();

        QCOMPARE(oldest_other_destroyed.count(), 1);
    }

    // A vault going away frees its kept buffers, but not those inside a vault
    // still open, nor a buffer some view still shows
    void freeKeptAtOrUnderFreesOnlyThoseOutsideTheKeptRoots()
    {
        Fixture_ f{};
        f.write(u"outer/a.txt"_s, "a");
        f.write(u"outer/inner/b.txt"_s, "b");
        f.write(u"other/c.txt"_s, "c");
        f.write(u"outer/d.txt"_s, "d");

        auto* a = f.open(u"outer/a.txt"_s);
        auto* b = f.open(u"outer/inner/b.txt"_s);
        auto* c = f.open(u"other/c.txt"_s);
        auto* d = f.open(u"outer/d.txt"_s);
        QVERIFY(a && b && c && d);

        showAndClose_(a);
        showAndClose_(b);
        showAndClose_(c);

        QObject d_view{};
        d->addView(&d_view);

        QSignalSpy a_destroyed(a, &QObject::destroyed);
        QSignalSpy b_destroyed(b, &QObject::destroyed);
        QSignalSpy c_destroyed(c, &QObject::destroyed);
        QSignalSpy d_destroyed(d, &QObject::destroyed);

        f.store.freeKeptAtOrUnder(
            f.key(u"outer"_s),
            { f.key(u"outer/inner"_s) });
        runQueuedDeletes_();

        QCOMPARE(a_destroyed.count(), 1);
        QCOMPARE(b_destroyed.count(), 0);
        QCOMPARE(c_destroyed.count(), 0);
        QCOMPARE(d_destroyed.count(), 0);
    }

    void closingOneOfTwoViewsKeepsTheBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        QObject first{};
        model->addView(&first);

        {
            QObject second{};
            model->addView(&second);
            type_(model, u"!"_s);
        }

        // Nothing is saved or freed while a view remains
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("hello"));
        QVERIFY(model->isModified());
        QCOMPARE(f.open(u"a.txt"_s), model);
    }

    // The file was deleted outside, so there is nowhere to save: the last
    // view closing writes nothing
    void closingTheLastViewDoesNotRecreateADeletedFile()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "hello");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);

            QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));
        }

        QVERIFY(!f.exists(u"a.txt"_s));
    }

    // While Git rewrites files, closing one's last view writes nothing, so
    // the old text can't land over Git's. The buffer stays until the release,
    // and is written then if Git left the file alone
    void closingTheLastViewWhileHeldWritesNothing()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);

        f.store.holdAtOrUnder(f.key(u"one"_s));

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);
        }

        QCOMPARE(f.read(u"one/a.txt"_s), QByteArray("hello"));
        QCOMPARE(f.open(u"one/a.txt"_s), model);
        QVERIFY(model->isModified());

        f.store.releaseAtOrUnder(f.key(u"one"_s));
        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(f.read(u"one/a.txt"_s), QByteArray("hello!"));
    }

    // What Git wrote stays on disk, and the buffer takes it in at the release
    // as one undoable change, so undo brings the typing back
    void closingTheLastViewWhileHeldKeepsWhatGitWrote()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);

        f.store.holdAtOrUnder(f.key(u"one"_s));

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);

            f.write(u"one/a.txt"_s, "from git");
        }

        f.store.releaseAtOrUnder(f.key(u"one"_s));

        QCOMPARE(f.read(u"one/a.txt"_s), QByteArray("from git"));
        QCOMPARE(model->data(), QByteArray("from git"));

        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("hello!"));
    }

    // A buffer its close left unsaved, because Git held its file, is closed
    // as usual once a later save writes it: it joins the kept closed buffers
    void aHeldBufferIsKeptOnceWritten()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);

        f.store.holdAtOrUnder(f.key(u"one"_s));

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);
        }

        f.store.releaseAtOrUnder(f.key(u"one"_s));
        QVERIFY(f.store.flush().isEmpty());
        QCOMPARE(f.read(u"one/a.txt"_s), QByteArray("hello!"));

        runNextTick_();
        QVERIFY(isKept_(f, model));
    }

    // The same when the release takes in Git's version instead, which saves
    // the buffer by reloading it rather than writing it
    void aHeldBufferIsKeptOnceGitsVersionIsTakenIn()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);

        f.store.holdAtOrUnder(f.key(u"one"_s));

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);

            f.write(u"one/a.txt"_s, "from git");
        }

        f.store.releaseAtOrUnder(f.key(u"one"_s));
        QVERIFY(!model->isModified());

        runNextTick_();
        QVERIFY(isKept_(f, model));
    }

    // Saved after the file was opened again, it has a view, so it stays
    void aHeldBufferReopenedBeforeItsSaveStaysOpen()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "hello");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);

        f.store.holdAtOrUnder(f.key(u"one"_s));

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);
        }

        QCOMPARE(f.open(u"one/a.txt"_s), model);
        QObject view{};
        model->addView(&view);

        f.store.releaseAtOrUnder(f.key(u"one"_s));
        QVERIFY(f.store.flush().isEmpty());

        runNextTick_();
        QVERIFY(!isKept_(f, model));
    }

    // --- Following a vault's file operations --------------------------------

    void applyRelocationRekeysEveryBufferAtOrUnder()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        f.write(u"one/two/b.txt"_s, "b");
        f.write(u"other.txt"_s, "c");
        auto* a = f.open(u"one/a.txt"_s);
        auto* b = f.open(u"one/two/b.txt"_s);
        auto* other = f.open(u"other.txt"_s);
        QVERIFY(a && b && other);

        QSignalSpy renamed(a, &AbstractFileModel::renamed);

        f.store.applyRelocation(f.key(u"one"_s), f.key(u"uno"_s));

        QCOMPARE(renamed.count(), 1);
        QCOMPARE(a->key(), f.key(u"uno/a.txt"_s));
        QCOMPARE(b->key(), f.key(u"uno/two/b.txt"_s));
        QCOMPARE(other->key(), f.key(u"other.txt"_s));
    }

    // The relocation is announced once, after every buffer under the entry
    // took its new key, so whoever hears it sees the store as it now is
    void applyRelocationIsAnnouncedAfterTheBuffersFollow()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        auto* a = f.open(u"one/a.txt"_s);
        QVERIFY(a);

        QList<PathKey> heard{};

        QObject::connect(
            &f.store,
            &BufferStore::entryRelocated,
            &f.store,
            [&heard, a](const PathKey& oldEntry, const PathKey& newEntry) {
                heard << oldEntry << newEntry << a->key();
            });

        f.store.applyRelocation(f.key(u"one"_s), f.key(u"uno"_s));

        QCOMPARE(heard.size(), 3);
        QVERIFY(heard[0] == f.key(u"one"_s));
        QVERIFY(heard[1] == f.key(u"uno"_s));
        QVERIFY(heard[2] == f.key(u"uno/a.txt"_s));
    }

    // Only the modified buffers under the entry are written
    void flushAtOrUnderWritesOnlyThatEntry()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        f.write(u"other.txt"_s, "c");
        auto* a = f.open(u"one/a.txt"_s);
        auto* other = f.open(u"other.txt"_s);
        QVERIFY(a && other);
        type_(a, u"!"_s);
        type_(other, u"!"_s);

        QVERIFY(f.store.flushAtOrUnder(f.key(u"one"_s)));

        QCOMPARE(f.read(u"one/a.txt"_s), QByteArray("a!"));
        QCOMPARE(f.read(u"other.txt"_s), QByteArray("c"));
    }

    // A write that fails doesn't stop the rest: every other buffer under the
    // entry is written, and the failure is reported. Buffers are visited in no
    // set order, so the failing one is among sixteen, to be passed early
    void flushAtOrUnderKeepsGoingPastAFailure()
    {
        Fixture_ f{};
        f.write(u"one/broken.txt"_s, "b");
        auto* broken = f.open(u"one/broken.txt"_s);
        QVERIFY(broken);
        type_(broken, u"!"_s);

        for (auto i = 0; i < 15; ++i) {
            auto name = u"one/%1.txt"_s.arg(i);
            f.write(name, "x");
            auto* model = f.open(name);
            QVERIFY(model);
            type_(model, u"!"_s);
        }

        // A folder where the file was: still there, but can't be written
        QVERIFY(QFile::remove(f.absolute(u"one/broken.txt"_s).toQString()));
        f.makeFolder(u"one/broken.txt"_s);

        QVERIFY(!f.store.flushAtOrUnder(f.key(u"one"_s)));

        for (auto i = 0; i < 15; ++i) {
            QCOMPARE(f.read(u"one/%1.txt"_s.arg(i)), QByteArray("x!"));
        }

        QVERIFY(broken->isModified());
    }

    // A hold is found from the entry it covers, anything in it, or a folder
    // holding it, and not from a folder beside it. Each is announced as it
    // begins and ends
    void holdsAreFoundByOverlapAndAnnounced()
    {
        Fixture_ f{};
        f.makeFolder(u"one/inner"_s);
        f.makeFolder(u"two"_s);

        QList<PathKey> started{};
        QList<PathKey> released{};

        QObject::connect(
            &f.store,
            &BufferStore::holdStarted,
            &f.store,
            [&started](const PathKey& entry) { started << entry; });
        QObject::connect(
            &f.store,
            &BufferStore::holdReleased,
            &f.store,
            [&released](const PathKey& entry) { released << entry; });

        QVERIFY(!f.store.overlapsHold(f.key(u"one"_s)));

        f.store.holdAtOrUnder(f.key(u"one"_s));

        QCOMPARE(started.size(), 1);
        QVERIFY(started.first() == f.key(u"one"_s));
        QVERIFY(f.store.overlapsHold(f.key(u"one"_s)));
        QVERIFY(f.store.overlapsHold(f.key(u"one/inner"_s)));
        QVERIFY(f.store.overlapsHold(PathKey::of(f.root)));
        QVERIFY(!f.store.overlapsHold(f.key(u"two"_s)));

        f.store.releaseAtOrUnder(f.key(u"one"_s));

        QCOMPARE(released.size(), 1);
        QVERIFY(released.first() == f.key(u"one"_s));
        QVERIFY(!f.store.overlapsHold(f.key(u"one"_s)));
    }

    // Every view on a discarded buffer is told, and the buffer is freed
    void applyRemovalFreesThoseBuffers()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        f.write(u"other.txt"_s, "c");
        auto* a = f.open(u"one/a.txt"_s);
        auto* other = f.open(u"other.txt"_s);
        QVERIFY(a && other);

        QSignalSpy removed(a, &AbstractFileModel::removedFromDisk);
        QSignalSpy destroyed(a, &QObject::destroyed);

        QCOMPARE(f.store.applyRemoval(f.key(u"one"_s)), 1);

        QCOMPARE(removed.count(), 1);
        QTRY_COMPARE(destroyed.count(), 1);
        QCOMPARE(f.open(u"other.txt"_s), other);
    }

    // The removal is announced once, after every buffer under the entry was
    // let go
    void applyRemovalIsAnnouncedAfterTheBuffersGo()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        auto* a = f.open(u"one/a.txt"_s);
        QVERIFY(a);

        auto a_removed = false;
        auto a_removed_when_heard = false;
        QList<PathKey> heard{};

        QObject::connect(
            a,
            &AbstractFileModel::removedFromDisk,
            &f.store,
            [&a_removed] { a_removed = true; });

        QObject::connect(
            &f.store,
            &BufferStore::entryRemoved,
            &f.store,
            [&heard, &a_removed, &a_removed_when_heard](const PathKey& entry) {
                a_removed_when_heard = a_removed;
                heard << entry;
            });

        f.store.applyRemoval(f.key(u"one"_s));

        QCOMPARE(heard.size(), 1);
        QVERIFY(heard[0] == f.key(u"one"_s));
        QVERIFY(a_removed_when_heard);
    }

    // --- Rescue copies ------------------------------------------------------

    // A copy holds what a save would write, the file's line ending included.
    // The buffer keeps its unsaved text, and its own file is left alone
    void rescueCopiesAModifiedBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one\r\n");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"two"_s);

        auto rescue = f.store.rescue({ f.key(u"a.txt"_s) });

        QCOMPARE(rescue.copies.size(), 1);
        QVERIFY(rescue.failed.isEmpty());
        QVERIFY(rescue.copies[0].key == f.key(u"a.txt"_s));
        QVERIFY(rescue.copies[0].path.isUnder(rescue.folder));
        QCOMPARE(rescue.copies[0].path.nameQString(), u"a.txt"_s);
        QCOMPARE(
            rescue.folder.parent().prettyQString(),
            f.rescueRoot.prettyQString());
        QCOMPARE(readFile_(rescue.copies[0].path), QByteArray("one\r\ntwo"));

        QVERIFY(model->isModified());
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("one\r\n"));
    }

    // Nothing unsaved, nothing copied, and no folder made
    void rescuePassesOverAnUnmodifiedBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        QVERIFY(f.open(u"a.txt"_s));

        auto rescue = f.store.rescue({ f.key(u"a.txt"_s) });

        QVERIFY(rescue.isEmpty());
        QVERIFY(rescue.folder.isEmpty());
        QVERIFY(rescueFolderIsEmpty_(f));
    }

    void rescuePassesOverAFileWithNoBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");

        QVERIFY(f.store.rescue({ f.key(u"a.txt"_s) }).isEmpty());
        QVERIFY(rescueFolderIsEmpty_(f));
    }

    // A window's close and its views closing each ask for a copy of the same
    // text, and only the first makes one
    void rescueCopiesTheSameTextOnce()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QCOMPARE(f.store.rescue({ f.key(u"a.txt"_s) }).copies.size(), 1);
        QVERIFY(f.store.rescue({ f.key(u"a.txt"_s) }).isEmpty());
        QVERIFY(f.store.rescue(f.opened).isEmpty());
    }

    void rescueCopiesAgainAfterMoreTyping()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        type_(model, u"!"_s);
        QCOMPARE(f.store.rescue({ f.key(u"a.txt"_s) }).copies.size(), 1);

        type_(model, u"?"_s);
        auto rescue = f.store.rescue({ f.key(u"a.txt"_s) });

        QCOMPARE(rescue.copies.size(), 1);
        QCOMPARE(readFile_(rescue.copies[0].path), QByteArray("one!?"));
    }

    // A copy deleted from the rescue folder is made again, so the text is
    // never left in the buffer alone
    void rescueCopiesAgainWhenTheCopyIsGone()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        auto first = f.store.rescue({ f.key(u"a.txt"_s) });
        QCOMPARE(first.copies.size(), 1);
        QVERIFY(QFile::remove(first.copies[0].path.toQString()));

        auto again = f.store.rescue(f.opened);

        QCOMPARE(again.copies.size(), 1);
        QCOMPARE(readFile_(again.copies[0].path), QByteArray("one!"));
    }

    // A save puts the text on disk, so the buffer's last copy no longer
    // counts: the same text unsaved again is copied again
    void rescueCopiesAgainAfterASave()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QCOMPARE(f.store.rescue({ f.key(u"a.txt"_s) }).copies.size(), 1);
        QVERIFY(f.store.flush().isEmpty());
        QVERIFY(!model->isModified());

        type_(model, u"?"_s);
        backspace_(model);
        QVERIFY(model->isModified());

        auto rescue = f.store.rescue({ f.key(u"a.txt"_s) });

        QCOMPARE(rescue.copies.size(), 1);
        QCOMPARE(readFile_(rescue.copies[0].path), QByteArray("one!"));
    }

    // A buffer's last copy follows it to its new name, so its text, still
    // unsaved, isn't copied again under that name
    void rescueCopiesTheSameTextOnceAcrossARename()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QCOMPARE(f.store.rescue({ f.key(u"a.txt"_s) }).copies.size(), 1);

        QVERIFY(
            QFile::rename(
                f.absolute(u"a.txt"_s).toQString(),
                f.absolute(u"b.txt"_s).toQString()));
        f.store.applyRelocation(f.key(u"a.txt"_s), f.key(u"b.txt"_s));

        QCOMPARE(model->key(), f.key(u"b.txt"_s));
        QVERIFY(model->isModified());
        QVERIFY(f.store.rescue({ f.key(u"b.txt"_s) }).isEmpty());
    }

    // Two vaults whose folders share a name, each with a file at the same
    // place: the second copy is numbered
    void rescueNumbersATakenName()
    {
        Fixture_ f{};
        f.write(u"one/Novel/ch/a.txt"_s, "one");
        f.write(u"two/Novel/ch/a.txt"_s, "two");

        VaultTreeModel one_tree(f.absolute(u"one/Novel"_s), nullptr);
        VaultTreeModel two_tree(f.absolute(u"two/Novel"_s), nullptr);
        f.store.addTree(&one_tree);
        f.store.addTree(&two_tree);

        auto* one = f.open(u"one/Novel/ch/a.txt"_s);
        auto* two = f.open(u"two/Novel/ch/a.txt"_s);
        QVERIFY(one && two);
        type_(one, u"!"_s);
        type_(two, u"!"_s);

        auto rescue = f.store.rescue(f.opened);

        QCOMPARE(rescue.copies.size(), 2);

        QSet<QString> paths{};
        QSet<QByteArray> contents{};

        for (const auto& copy : rescue.copies) {
            paths << copy.path.prettyQString();
            contents << readFile_(copy.path);
        }

        QVERIFY(
            paths ==
            (QSet<QString>{
                (rescue.folder / u"Novel/ch/a.txt"_s).prettyQString(),
                (rescue.folder / u"Novel/ch/a 1.txt"_s).prettyQString() }));
        QVERIFY(contents == (QSet<QByteArray>{ "one!", "two!" }));
    }

    // A file no open vault holds (its window closed before its text was
    // copied) goes at its full path, its root a folder, so two files of one
    // name keep their own folders and neither is numbered
    void rescuePlacesAFileInNoVaultAtItsFullPath()
    {
        Fixture_ f{};
        f.write(u"Novel/ch1/notes.md"_s, "one");
        f.write(u"Novel/ch2/notes.md"_s, "two");

        auto* tree = new VaultTreeModel(f.absolute(u"Novel"_s), nullptr);
        f.store.addTree(tree);

        auto* one = f.open(u"Novel/ch1/notes.md"_s);
        auto* two = f.open(u"Novel/ch2/notes.md"_s);
        QVERIFY(one && two);
        type_(one, u"!"_s);
        type_(two, u"!"_s);

        delete tree;

        auto rescue = f.store.rescue(f.opened);
        QCOMPARE(rescue.copies.size(), 2);

        auto folder_name = QDir(f.folder.path()).dirName();
        auto folder_prefix = rescue.folder.prettyQString() + u"/"_s;

        for (const auto& copy : rescue.copies) {
            auto path = copy.path.prettyQString();
            QVERIFY(path.startsWith(folder_prefix));

            auto inside = path.mid(folder_prefix.size());
            QVERIFY(!inside.startsWith(u'/'));
            QVERIFY(!inside.contains(u':'));

            auto expected_end = copy.key == f.key(u"Novel/ch1/notes.md"_s)
                                    ? u"/Novel/ch1/notes.md"_s
                                    : u"/Novel/ch2/notes.md"_s;

            QVERIFY(inside.endsWith(folder_name + expected_end));
        }
    }

    // A copy is filed under its vault folder's name, at its path inside the
    // vault. In nested vaults, the innermost vault is the one
    void rescuePlacesACopyUnderItsVaultsFolder()
    {
        Fixture_ f{};
        f.write(u"Outer/b.txt"_s, "b");
        f.write(u"Outer/Inner/chapters/a.txt"_s, "a");

        VaultTreeModel outer(f.absolute(u"Outer"_s), nullptr);
        VaultTreeModel inner(f.absolute(u"Outer/Inner"_s), nullptr);
        f.store.addTree(&outer);
        f.store.addTree(&inner);

        auto* a = f.open(u"Outer/Inner/chapters/a.txt"_s);
        auto* b = f.open(u"Outer/b.txt"_s);
        QVERIFY(a && b);
        type_(a, u"!"_s);
        type_(b, u"!"_s);

        auto rescue = f.store.rescue(f.opened);
        QCOMPARE(rescue.copies.size(), 2);

        for (const auto& copy : rescue.copies) {
            auto expected = copy.key == f.key(u"Outer/b.txt"_s)
                                ? rescue.folder / u"Outer/b.txt"_s
                                : rescue.folder / u"Inner/chapters/a.txt"_s;

            QCOMPARE(copy.path.prettyQString(), expected.prettyQString());
        }
    }

    void rescueCopiesEveryModifiedBuffer()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");
        f.write(u"b.txt"_s, "b");
        f.write(u"c.txt"_s, "c");
        auto* a = f.open(u"a.txt"_s);
        auto* b = f.open(u"b.txt"_s);
        QVERIFY(a && b && f.open(u"c.txt"_s));
        type_(a, u"!"_s);
        type_(b, u"!"_s);

        auto rescue = f.store.rescue(f.opened);

        QCOMPARE(rescue.copies.size(), 2);
        QVERIFY(rescue.failed.isEmpty());
    }

    // A file deleted outside, with typing not yet saved: the flush finds it
    // gone before the watcher says so, which isn't a failed save, and a rescue
    // still copies it
    void rescueCopiesAFileFoundGone()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));
        QVERIFY(f.store.flush().isEmpty());

        auto rescue = f.store.rescue(f.opened);

        QCOMPARE(rescue.copies.size(), 1);
        QCOMPARE(readFile_(rescue.copies[0].path), QByteArray("one!"));
        QVERIFY(!f.exists(u"a.txt"_s));
    }

    // Another program changed the file, and the save comes before the watcher's
    // report. The change stays on disk and is taken in, the typing it replaced
    // is copied and one undo away, and undoing saves over it as usual
    void aSaveTakesInAnOutsideChangeInsteadOfWritingOverIt()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QList<Rescue> heard{};

        QObject::connect(
            &f.store,
            &BufferStore::rescued,
            &f.store,
            [&heard](const Rescue& rescue) { heard << rescue; });

        f.write(u"a.txt"_s, "from outside");
        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("from outside"));
        QCOMPARE(model->data(), QByteArray("from outside"));
        QVERIFY(!model->isModified());

        QCOMPARE(heard.size(), 1);
        QVERIFY(heard[0].reason == Rescue::Reason::ChangedOutside);
        QCOMPARE(heard[0].copies.size(), 1);
        QCOMPARE(readFile_(heard[0].copies[0].path), QByteArray("one!"));

        model->undo(nullptr);
        QVERIFY(f.store.flush().isEmpty());
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("one!"));
        QCOMPARE(heard.size(), 1);
    }

    // The same when the save is the last view closing: the buffer holds the
    // change, and is kept as any closed text buffer is
    void closingTheLastViewTakesInAnOutsideChange()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);
            f.write(u"a.txt"_s, "from outside");
        }

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("from outside"));
        QCOMPARE(model->data(), QByteArray("from outside"));

        runNextTick_();
        QVERIFY(isKept_(f, model));
    }

    // Another program wrote just what the buffer holds. That's no conflict, so
    // the save goes through and nothing is copied
    void aSaveOverTheSameTextCopiesNothing()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        f.write(u"a.txt"_s, "one!");
        QVERIFY(f.store.flush().isEmpty());

        QCOMPARE(f.read(u"a.txt"_s), QByteArray("one!"));
        QVERIFY(!model->isModified());
        QVERIFY(QDir(f.rescueFolder.path()).isEmpty());
    }

    // No buffer with unsaved text is dropped without a copy. The copy is the
    // store's own doing, so it's announced
    void aBufferDroppedWithUnsavedTextIsRescued()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        QList<Rescue> heard{};

        QObject::connect(
            &f.store,
            &BufferStore::rescued,
            &f.store,
            [&heard](const Rescue& rescue) { heard << rescue; });

        f.store.applyRemoval(f.key(u"one"_s));

        QCOMPARE(heard.size(), 1);
        QCOMPARE(heard[0].copies.size(), 1);
        QCOMPARE(readFile_(heard[0].copies[0].path), QByteArray("a!"));
    }

    // Asked for outright, a rescue is the caller's to announce
    void rescueAskedForIsNotAnnounced()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "a");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        auto heard = 0;

        QObject::connect(&f.store, &BufferStore::rescued, &f.store, [&heard] {
            ++heard;
        });

        QCOMPARE(f.store.rescue({ f.key(u"a.txt"_s) }).copies.size(), 1);
        QCOMPARE(heard, 0);
    }

    // --- When copies can't be written ---------------------------------------

    // The rescue folder refuses, so the copy is left in the recovery folder,
    // and announced, since a caller can't have said so beforehand
    void aCopyTheRescueFolderRefusesGoesToRecovery()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        block_(f.rescueRoot);
        auto heard = heardFrom_(f.store);

        auto rescue = f.store.rescue({ f.key(u"a.txt"_s) });

        QVERIFY(rescue.copies.isEmpty());
        QVERIFY(rescue.failed.isEmpty());
        QCOMPARE(rescue.recovered.size(), 1);
        QVERIFY(rescue.recovered[0].path.isUnder(f.recoveryRoot));
        QCOMPARE(readFile_(rescue.recovered[0].path), QByteArray("one!"));
        QCOMPARE(heard->size(), 1);
        QCOMPARE(heard->at(0).recovered.size(), 1);
    }

    // A copy left there is there to stay: later typing in the same file, and
    // that file's save, leave it alone
    void aCopyLeftInRecoveryIsNeverWrittenOver()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        block_(f.rescueRoot);

        type_(model, u"!"_s);
        QCOMPARE(f.store.rescue(f.opened).recovered.size(), 1);
        type_(model, u"?"_s);
        QCOMPARE(f.store.rescue(f.opened).recovered.size(), 1);
        QVERIFY(f.store.flush().isEmpty());

        auto contents = contentsUnder_(f.recoveryRoot);
        QCOMPARE(contents.size(), 2);
        QVERIFY(contents.contains("one!"));
        QVERIFY(contents.contains("one!?"));
    }

    // With nowhere to copy the typing it would replace, an outside change isn't
    // taken in, and isn't written over. Both are still there, and the save says
    // it failed. Once a copy can be made, the change comes in, one undo from
    // the typing
    void anOutsideChangeWaitsUntilTypingCanBeCopied()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        f.write(u"a.txt"_s, "from outside");
        block_(f.rescueRoot);
        block_(f.recoveryRoot);
        auto heard = heardFrom_(f.store);

        QCOMPARE(f.store.flush().size(), 1);
        QCOMPARE(model->data(), QByteArray("one!"));
        QVERIFY(model->isModified());
        QCOMPARE(f.read(u"a.txt"_s), QByteArray("from outside"));
        QVERIFY(heard->isEmpty());

        unblock_(f.rescueRoot);

        QVERIFY(f.store.flush().isEmpty());
        QCOMPARE(model->data(), QByteArray("from outside"));
        QCOMPARE(heard->size(), 1);
        QCOMPARE(readFile_(heard->at(0).copies[0].path), QByteArray("one!"));

        model->undo(nullptr);
        QCOMPARE(model->data(), QByteArray("one!"));
    }

    // A file whose outside change isn't UTF-8 is copied as it is before the
    // next save replaces the characters Fernanda can't read
    void anOutsideChangeThatIsNotUtf8IsCopied()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        f.write(u"a.txt"_s, "caf\xE9");

        QVERIFY(f.store.flush().isEmpty());
        QCOMPARE(model->data(), QByteArray("caf\xEF\xBF\xBD"));

        auto contents = contentsUnder_(f.rescueRoot);
        QCOMPARE(contents.size(), 2);
        QVERIFY(contents.contains("one!"));
        QVERIFY(contents.contains("caf\xE9"));
    }

    // A buffer whose file went stays, its views with it, while its unsaved text
    // can't be copied
    void aBufferIsKeptWhenItsTextCantBeCopied()
    {
        Fixture_ f{};
        f.write(u"one/a.txt"_s, "a");
        auto* model = f.open(u"one/a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        QSignalSpy removed(model, &AbstractFileModel::removedFromDisk);
        block_(f.rescueRoot);
        block_(f.recoveryRoot);

        QCOMPARE(f.store.applyRemoval(f.key(u"one"_s)), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(model->data(), QByteArray("a!"));

        unblock_(f.recoveryRoot);

        QCOMPARE(f.store.applyRemoval(f.key(u"one"_s)), 1);
        QCOMPARE(removed.count(), 1);
        QCOMPARE(contentsUnder_(f.recoveryRoot), QList<QByteArray>{ "a!" });
    }

    // A move onto the place of such a buffer must wait for it, so the two never
    // share a key. A buffer whose file is there isn't touched
    void discardGoneRefusesTextItCantCopy()
    {
        Fixture_ f{};
        f.write(u"gone.txt"_s, "gone");
        f.write(u"here.txt"_s, "here");
        auto* gone = f.open(u"gone.txt"_s);
        auto* here = f.open(u"here.txt"_s);
        QVERIFY(gone && here);
        type_(gone, u"!"_s);
        QVERIFY(QFile::remove(f.folder.filePath(u"gone.txt"_s)));
        block_(f.rescueRoot);
        block_(f.recoveryRoot);

        QVERIFY(!f.store.discardGoneAtOrUnder(f.key(u"gone.txt"_s)));
        QCOMPARE(gone->data(), QByteArray("gone!"));

        unblock_(f.rescueRoot);

        QVERIFY(f.store.discardGoneAtOrUnder(PathKey::of(f.root)));
        QCOMPARE(contentsUnder_(f.rescueRoot), QList<QByteArray>{ "gone!" });
        QCOMPARE(f.open(u"here.txt"_s), here);
    }

    // The last view closes over text that can be neither saved nor copied. It
    // stays in the store, which says so, and a reopened tab shows it
    void closingTheLastViewKeepsTextThatCantBeCopied()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        block_(f.rescueRoot);
        block_(f.recoveryRoot);
        auto heard = heardFrom_(f.store);

        {
            QObject view{};
            model->addView(&view);
            type_(model, u"!"_s);
            f.write(u"a.txt"_s, "from outside");
        }

        QCOMPARE(heard->size(), 1);
        QCOMPARE(heard->at(0).failed.size(), 1);
        QCOMPARE(f.open(u"a.txt"_s), model);
        QCOMPARE(model->data(), QByteArray("one!"));
    }

    // --- Text on disk nowhere ------------------------------------------------

    // Text that can be kept anywhere isn't stranded, whatever its own file does
    void onlyTextOnDiskNowhereIsStranded()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto key = f.key(u"a.txt"_s);
        auto* model = f.open(key);
        QVERIFY(model);
        QVERIFY(f.store.stranded({ key }).isEmpty());

        type_(model, u"!"_s);
        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));
        block_(f.rescueRoot);
        QVERIFY(f.store.stranded({ key }).isEmpty());
        QCOMPARE(contentsUnder_(f.recoveryRoot), QList<QByteArray>{ "one!" });

        QVERIFY(QDir(f.recoveryRoot.toQString()).removeRecursively());
        block_(f.recoveryRoot);
        QCOMPARE(f.store.stranded({ key }), QList<PathKey>{ key });
        QCOMPARE(f.store.stranded(), QList<PathKey>{ key });
    }

    // A closing window asks about its own files and those no window shows. One
    // another window shows is that window's to ask about
    void aFileShownElsewhereIsNotThisWindowsToAskAbout()
    {
        Fixture_ f{};
        f.write(u"mine.txt"_s, "mine");
        f.write(u"theirs.txt"_s, "theirs");
        f.write(u"closed.txt"_s, "closed");
        auto* mine = f.open(u"mine.txt"_s);
        auto* theirs = f.open(u"theirs.txt"_s);
        auto* closed = f.open(u"closed.txt"_s);
        QVERIFY(mine && theirs && closed);
        QObject my_view{};
        QObject their_view{};
        mine->addView(&my_view);
        theirs->addView(&their_view);
        block_(f.rescueRoot);
        block_(f.recoveryRoot);

        for (auto* model : { mine, theirs, closed }) {
            type_(model, u"!"_s);
        }

        auto stranded = f.store.stranded({ mine->key() });
        QCOMPARE(stranded.size(), 2);
        QVERIFY(stranded.contains(mine->key()));
        QVERIFY(stranded.contains(closed->key()));
        QCOMPARE(f.store.stranded().size(), 3);
    }

    // Copied to a place the user picks, the text is stranded no more
    void aCopyElsewhereIsACopy()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        block_(f.rescueRoot);
        block_(f.recoveryRoot);
        QCOMPARE(f.store.stranded(f.opened).size(), 1);

        QTemporaryDir elsewhere{};
        Coco::Path dir(elsewhere.path());
        auto rescue = f.store.rescueTo(dir, f.opened);

        QCOMPARE(rescue.copies.size(), 1);
        QVERIFY(rescue.folder.nameQString().startsWith(u"Fernanda "_s));
        QCOMPARE(contentsUnder_(dir), QList<QByteArray>{ "one!" });
        QVERIFY(f.store.stranded(f.opened).isEmpty());
    }

    // The user is asked about the same text once. The buffer keeps it, and more
    // typing is asked about again
    void textLetGoIsNotAskedAboutAgain()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        block_(f.rescueRoot);
        block_(f.recoveryRoot);

        f.store.letGo(f.store.stranded(f.opened));
        QVERIFY(f.store.stranded(f.opened).isEmpty());
        QVERIFY(model->isModified());
        QCOMPARE(model->data(), QByteArray("one!"));

        type_(model, u"?"_s);
        QCOMPARE(f.store.stranded(f.opened).size(), 1);
    }

    // --- From one session to the next ----------------------------------------

    // Text unsaved as Fernanda closes is in recovery, and the next launch moves
    // it to the rescue folder, under its vault's name, and leaves nothing
    // behind
    void unsavedTextIsRescuedAtTheNextLaunch()
    {
        Fixture_ f{};
        f.write(u"Outer/Novel/ch1/a.txt"_s, "one");
        auto* model = f.open(u"Outer/Novel/ch1/a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);

        f.store.leaveForNextLaunch({});
        QVERIFY(rescueFolderIsEmpty_(f));
        QCOMPARE(contentsUnder_(f.recoveryRoot), QList<QByteArray>{ "one!" });

        BufferStore next(f.rescueRoot, f.recoveryRoot, nullptr);
        auto rescue = next.rescueLastSession(
            { f.key(u"Outer"_s), f.key(u"Outer/Novel"_s) });

        QCOMPARE(rescue.copies.size(), 1);
        QVERIFY(rescue.recovered.isEmpty());
        QVERIFY(rescue.copies[0].key == model->key());
        QCOMPARE(
            rescue.copies[0].path.prettyQString(),
            (rescue.folder / u"Novel/ch1/a.txt"_s).prettyQString());
        QCOMPARE(readFile_(rescue.copies[0].path), QByteArray("one!"));
        QVERIFY(!f.recoveryRoot.exists());

        // Told once
        QVERIFY(next.rescueLastSession({}).isEmpty());
    }

    // A file in no vault Fernanda knows goes at its full path
    void aFileInNoKnownVaultIsRescuedAtItsFullPath()
    {
        Fixture_ f{};
        f.write(u"Novel/a.txt"_s, "one");
        auto* model = f.open(u"Novel/a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        f.store.leaveForNextLaunch({});

        BufferStore next(f.rescueRoot, f.recoveryRoot, nullptr);
        auto rescue = next.rescueLastSession({});

        QCOMPARE(rescue.copies.size(), 1);
        QVERIFY(rescue.copies[0].path.prettyQString().endsWith(
            QDir(f.folder.path()).dirName() + u"/Novel/a.txt"_s));
    }

    // A copy that was made too late to be shown waits for the next launch too,
    // once, though its buffer still has the text
    void copiesNeverToldOfWaitForTheNextLaunch()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        f.write(u"b.txt"_s, "two");
        auto* a = f.open(u"a.txt"_s);
        auto* b = f.open(u"b.txt"_s);
        QVERIFY(a && b);
        type_(a, u"!"_s);
        type_(b, u"!"_s);
        auto heard = heardFrom_(f.store);

        // b's typing gives way to an outside change, and a's is never saved
        f.write(u"b.txt"_s, "from outside");
        QVERIFY(f.store.flush({ b->key() }).isEmpty());
        QCOMPARE(heard->size(), 1);
        auto untold = *heard;
        untold << f.store.rescue({ a->key() });

        f.store.leaveForNextLaunch(untold);

        QVERIFY(rescueFolderIsEmpty_(f));
        auto contents = contentsUnder_(f.recoveryRoot);
        QCOMPARE(contents.size(), 2);
        QVERIFY(contents.contains("one!"));
        QVERIFY(contents.contains("two!"));
    }

    // Saved after all (a crash came between the save and the copy's delete):
    // there's nothing to tell
    void aCopyOfWhatItsFileHoldsIsOnlyDeleted()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        f.store.leaveForNextLaunch({});
        f.write(u"a.txt"_s, "one!");

        BufferStore next(f.rescueRoot, f.recoveryRoot, nullptr);

        QVERIFY(next.rescueLastSession({}).isEmpty());
        QVERIFY(!f.recoveryRoot.exists());
        QVERIFY(rescueFolderIsEmpty_(f));
    }

    // While the rescue folder can't be written, the copies stay in recovery,
    // and every launch says so and tries again
    void aCopyThatCantBeMovedStaysInRecovery()
    {
        Fixture_ f{};
        f.write(u"a.txt"_s, "one");
        auto* model = f.open(u"a.txt"_s);
        QVERIFY(model);
        type_(model, u"!"_s);
        f.store.leaveForNextLaunch({});
        block_(f.rescueRoot);

        BufferStore next(f.rescueRoot, f.recoveryRoot, nullptr);

        for (auto i = 0; i < 2; ++i) {
            auto rescue = next.rescueLastSession({});
            QVERIFY(rescue.copies.isEmpty());
            QCOMPARE(rescue.recovered.size(), 1);
        }

        QCOMPARE(contentsUnder_(f.recoveryRoot), QList<QByteArray>{ "one!" });

        unblock_(f.rescueRoot);
        QCOMPARE(next.rescueLastSession({}).copies.size(), 1);
        QVERIFY(!f.recoveryRoot.exists());
    }
};

QTEST_MAIN(BufferStoreTest)

#include "BufferStoreTest.moc"
