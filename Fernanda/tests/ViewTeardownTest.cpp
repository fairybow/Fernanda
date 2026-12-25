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
#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QFile>
#include <QLineEdit>
#include <QMenu>
#include <QMovie>
#include <QObject>
#include <QPainter>
#include <QPalette>
#include <QPdfWriter>
#include <QPoint>
#include <QPointer>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

#include <Coco/Path.h>

#include "core/app/Themes.h"
#include "core/files/PathKey.h"
#include "core/spell/SpellChecker.h"
#include "core/spell/WordList.h"
#include "core/vault/VaultConfig.h"
#include "models/ImageFileModel.h"
#include "models/PdfFileModel.h"
#include "models/text/TextFileModel.h"
#include "views/ImageFileView.h"
#include "views/PdfFileView.h"
#include "views/PdfPageView.h"
#include "views/text/FindBar.h"
#include "views/text/TextEditor.h"
#include "views/text/TextFileView.h"

using namespace Qt::StringLiterals;
using Fernanda::ImageFileModel;
using Fernanda::ImageFileView;
using Fernanda::PathKey;
using Fernanda::PdfFileModel;
using Fernanda::PdfFileView;
using Fernanda::TextFileModel;
using Fernanda::TextFileView;

// Each kind of view closing cleanly, with every optional part it has in use.
//
// A view is torn down a child at a time: a widget deletes its children before
// its own connections are dropped. Anything that reports on the way out (a
// document, a timer, a movie) reaches whatever is still connected to it, and a
// handler that reads a part already gone reads freed memory. That rarely
// crashes on the spot, so these tests can pass either way in a plain build.
// The Linux build in CI runs them under AddressSanitizer, which stops on the
// first read of freed memory and names it.
//
// So each test sets a view up as fully as the app can, shows it, lets it
// settle, and deletes it. A new optional part of a view belongs in its test
// here, in use; a new kind of view gets a test of its own. Models outlive
// their views in the app (the store frees only a model with no views), so a
// model is never deleted first here.
//
// Qt Test runs every private slot as a test
class ViewTeardownTest : public QObject
{
    Q_OBJECT

private:
    // A two-frame GIF, 2 by 2 pixels, looping, so the view plays a movie
    static constexpr char ANIMATED_GIF_[] =
        "\x47\x49\x46\x38\x39\x61\x02\x00\x02\x00\x81\x00\x00\x00\x00\x00"
        "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x21\xFF\x0B\x4E\x45\x54\x53"
        "\x43\x41\x50\x45\x32\x2E\x30\x03\x01\x00\x00\x00\x21\xF9\x04\x00"
        "\x02\x00\x00\x00\x2C\x00\x00\x00\x00\x02\x00\x02\x00\x00\x08\x06"
        "\x00\x01\x08\x04\x10\x10\x00\x21\xF9\x04\x01\x02\x00\x01\x00\x2C"
        "\x00\x00\x00\x00\x02\x00\x02\x00\x81\xFF\xFF\xFF\x00\x00\x00\x00"
        "\x00\x00\x00\x00\x00\x08\x06\x00\x01\x08\x04\x10\x10\x00\x3B";

    // A dictionary of a few words, so the editor checks spelling and has
    // misspellings to underline
    QTemporaryDir dictionaryFolder_{};
    Fernanda::SpellChecker* spellChecker_ = nullptr;

    // No custom themes, which a PDF's view asks about
    Fernanda::Themes themes_{ {}, {} };

    // No file is needed: a model only stores its key
    [[nodiscard]] static PathKey key_(const char* name)
    {
        return PathKey::of(Coco::Path::Temp(name));
    }

    static void write_(const QString& path, const QByteArray& bytes)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(bytes);
    }

    // A one-page PDF with a line of text
    [[nodiscard]] static QByteArray pdf_()
    {
        QBuffer buffer{};
        buffer.open(QIODevice::WriteOnly);

        {
            QPdfWriter writer(&buffer);
            QPainter painter(&writer);
            painter.drawText(100, 100, u"A page"_s);
        }

        return buffer.data();
    }

    // A one-page PDF that is all one web link. It has no table of where its
    // objects are, which PDFium then finds for itself
    [[nodiscard]] static QByteArray linkedPdf_()
    {
        return "%PDF-1.4\n"
               "1 0 obj <</Type/Catalog/Pages 2 0 R>> endobj\n"
               "2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1>> endobj\n"
               "3 0 obj <</Type/Page/Parent 2 0 R/MediaBox[0 0 400 400]"
               "/Annots[4 0 R]>> endobj\n"
               "4 0 obj <</Type/Annot/Subtype/Link/Rect[0 0 400 400]"
               "/A<</S/URI/URI(https://example.com/)>>>> endobj\n"
               "trailer <</Root 1 0 R>>\n"
               "%%EOF\n";
    }

    // Every editor setting that adds a part to the view, on
    [[nodiscard]] static Fernanda::VaultConfig everyTextOption_()
    {
        Fernanda::VaultConfig config{};
        (void)config.setLineNumbers(true);
        (void)config.setWrapLines(false);
        (void)config.setLeftRightMargin(10);
        (void)config.setCenterOnScroll(true);
        (void)config.setLineHighlight(true);
        (void)config.setSelectionHandles(true);
        return config;
    }

    // Shows a view and lets it settle: first paints, pending layout, a
    // highlighter's first pass, a movie's first frames
    static void showAndSettle_(QWidget* view)
    {
        view->resize(600, 400);
        view->show();
        QCoreApplication::processEvents();
        QTest::qWait(60);
    }

    // A text view as the app sets one up, with everything in use: the vault's
    // settings, spelling, a search with matches, and a selection (which shows
    // the handles)
    [[nodiscard]] TextFileView* fullTextView_(TextFileModel* model)
    {
        auto* view = new TextFileView(model);
        view->applyConfig(everyTextOption_());
        view->setSpellChecker(spellChecker_);
        view->setAcceptedWords(Fernanda::WordList{});

        showAndSettle_(view);

        view->showFind();
        view->findChild<Fernanda::FindBar*>()->findChild<QLineEdit*>()->setText(
            u"word"_s);

        view->findChild<Fernanda::TextEditor*>()->selectAll();
        QCoreApplication::processEvents();

        return view;
    }

    static void fillText_(TextFileModel& model)
    {
        model.setData(QByteArray(
            "# A heading\n"
            "A word, *another word*, and `code`.\n"
            "Mispeled wurds to underline.\n"));
    }

private slots:
    void initTestCase()
    {
        auto affix = dictionaryFolder_.filePath(u"test.aff"_s);
        auto words = dictionaryFolder_.filePath(u"test.dic"_s);

        write_(affix, "SET UTF-8\n");
        write_(words, "4\na\nword\nanother\nheading\n");

        spellChecker_ =
            new Fernanda::SpellChecker(Coco::Path(affix), Coco::Path(words));

        QVERIFY(spellChecker_->isValid());
    }

    void cleanupTestCase() { delete spellChecker_; }

    // --- Text ---------------------------------------------------------------

    void plainText()
    {
        TextFileModel model(key_("a.txt"), nullptr);
        fillText_(model);

        delete fullTextView_(&model);

        QVERIFY(!model.isModified());
    }

    void markdown()
    {
        TextFileModel model(key_("a.md"), nullptr);
        fillText_(model);

        auto* view = fullTextView_(&model);
        QVERIFY(
            view->findChild<Fernanda::TextEditor*>()->syntax() ==
            Fernanda::TextHighlighter::Syntax::Markdown);

        delete view;

        QVERIFY(!model.isModified());
    }

    // One of two views of a file closes, as when a split pane does, and the
    // other carries on
    void oneOfTwoViews()
    {
        TextFileModel model(key_("a.md"), nullptr);
        fillText_(model);

        auto* first = fullTextView_(&model);
        auto* second = fullTextView_(&model);

        delete first;

        QTest::keyClicks(
            second->findChild<Fernanda::TextEditor*>(),
            u"typed"_s);
        QCoreApplication::processEvents();

        QVERIFY(model.isModified());

        delete second;
    }

    // The view goes while its context menu is open, as when its file is deleted
    // outside Fernanda. The menu is the window's, so it's still there for a
    // moment, and choosing from it then does nothing
    void textWithItsMenuOpen()
    {
        TextFileModel model(key_("a.md"), nullptr);
        fillText_(model);

        QWidget window{};
        auto* view = fullTextView_(&model);
        view->setParent(&window);
        showAndSettle_(&window);

        auto* editor = view->findChild<Fernanda::TextEditor*>();
        emit editor->customContextMenuRequested(QPoint(5, 5));

        QPointer<QMenu> menu = window.findChild<QMenu*>();
        QVERIFY(menu);

        delete view;

        for (auto* action : menu->actions()) {
            action->trigger();
        }

        QTRY_VERIFY(menu.isNull());
        QVERIFY(!model.isModified());
    }

    // --- PDF ----------------------------------------------------------------

    void pdf()
    {
        PdfFileModel model(key_("a.pdf"), nullptr);
        model.setData(pdf_());

        auto* view = new PdfFileView(&model, &themes_);
        showAndSettle_(view);
        view->zoomIn();
        QCoreApplication::processEvents();

        delete view;
    }

    // In a dark palette, so each render is recolored on a pool thread.
    // Deleted straight after a zoom, while renders and recolors may still be
    // out
    void pdfInADarkPalette()
    {
        PdfFileModel model(key_("a.pdf"), nullptr);
        model.setData(pdf_());

        auto* view = new PdfFileView(&model, &themes_);

        QPalette dark = view->palette();
        dark.setColor(QPalette::Base, QColor(30, 30, 30));
        dark.setColor(QPalette::Text, QColor(230, 230, 230));
        view->setPalette(dark);
        view->applyConfig(Fernanda::VaultConfig{});

        showAndSettle_(view);
        view->zoomIn();
        QCoreApplication::processEvents();

        delete view;
    }

    // As textWithItsMenuOpen
    void pdfWithItsMenuOpen()
    {
        PdfFileModel model(key_("a.pdf"), nullptr);
        model.setData(linkedPdf_());

        QWidget window{};
        auto* view = new PdfFileView(&model, &themes_);
        view->setParent(&window);
        view->resize(600, 400);
        showAndSettle_(&window);

        auto* viewport = view->findChild<Fernanda::PdfPageView*>()->viewport();
        QPoint middle(300, 200);
        QContextMenuEvent request(
            QContextMenuEvent::Mouse,
            middle,
            viewport->mapToGlobal(middle));
        QCoreApplication::sendEvent(viewport, &request);

        QPointer<QMenu> menu = window.findChild<QMenu*>();
        QVERIFY(menu);

        delete view;

        for (auto* action : menu->actions()) {
            action->trigger();
        }

        QTRY_VERIFY(menu.isNull());
    }

    void pdfThatFailedToLoad()
    {
        PdfFileModel model(key_("a.pdf"), nullptr);
        model.setData(QByteArray("not a PDF"));

        auto* view = new PdfFileView(&model, &themes_);
        showAndSettle_(view);

        delete view;
    }

    // --- Images -------------------------------------------------------------

    void animatedImage()
    {
        ImageFileModel model(key_("a.gif"), nullptr);
        model.setData(QByteArray(ANIMATED_GIF_, sizeof(ANIMATED_GIF_) - 1));
        QVERIFY(model.isAnimated());

        auto* view = new ImageFileView(&model);
        showAndSettle_(view);
        view->zoomIn();

        auto* movie = view->findChild<QMovie*>();
        QVERIFY(movie);
        QCOMPARE(movie->state(), QMovie::Running);

        delete view;
    }

    void imageThatFailedToLoad()
    {
        ImageFileModel model(key_("a.png"), nullptr);
        model.setData(QByteArray("not an image"));

        auto* view = new ImageFileView(&model);
        showAndSettle_(view);

        delete view;
    }
};

QTEST_MAIN(ViewTeardownTest)
#include "ViewTeardownTest.moc"
