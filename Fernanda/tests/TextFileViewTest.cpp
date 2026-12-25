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
#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QIODevice>
#include <QMenu>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextFormat>
#include <QTextLayout>
#include <QWidget>

#include <Coco/Path.h>

#include "core/files/PathKey.h"
#include "core/spell/SpellChecker.h"
#include "core/vault/VaultConfig.h"
#include "models/text/TextFileModel.h"
#include "views/text/TextEditor.h"
#include "views/text/TextFileView.h"
#include "views/text/TextHighlighter.h"

using namespace Qt::StringLiterals;
using Fernanda::PathKey;
using Fernanda::TextEditor;
using Fernanda::TextFileModel;
using Fernanda::TextFileView;
using Fernanda::VaultConfig;

// Whether a text view styles its file as Markdown (views/text/TextFileView.h):
// by the file's extension, weighed again when the file is renamed, so
// converting a file between plain text and Markdown restyles its open views,
// and only while the vault's Style Markdown switch is on. A view styles
// nothing until it has the vault's config, as the window gives it straight
// after making it. Its font is chosen the same way: Markdown's for a Markdown
// file, styled or not, Fountain's for a Fountain file, and the text font
// otherwise. A followed link to a file goes to the window, decoded, and so does
// zoom, as a change to the font size. A spelling suggestion replaces the word
// it was offered for, or nothing.
//
// Qt Test runs every private slot as a test
class TextFileViewTest : public QObject
{
    Q_OBJECT

private:
    // No file is needed: a buffer only stores its key
    [[nodiscard]] static PathKey key_(const char* name)
    {
        return PathKey::of(Coco::Path::Temp(name));
    }

    [[nodiscard]] static bool isStyled_(const TextFileView& view)
    {
        return view.findChild<TextEditor*>()->syntax() ==
               Fernanda::TextHighlighter::Syntax::Markdown;
    }

    [[nodiscard]] static Fernanda::TextHighlighter::Syntax
    syntaxOf_(const TextFileView& view)
    {
        return view.findChild<TextEditor*>()->syntax();
    }

    // Typed into the view's document, through to its buffer
    static void type_(TextFileView& view, const QString& text)
    {
        QTextCursor cursor(view.findChild<TextEditor*>()->document());
        cursor.insertText(text);
    }

    // Whether the first line's character at position has a color of its own
    [[nodiscard]] static bool
    isColoredAt_(const TextFileView& view, int position)
    {
        auto block = view.findChild<TextEditor*>()->document()->firstBlock();

        for (const auto& range : block.layout()->formats()) {
            if (position >= range.start &&
                position < range.start + range.length) {
                return range.format.hasProperty(QTextFormat::ForegroundBrush);
            }
        }

        return false;
    }

    // The first line's color at position, or an invalid one
    [[nodiscard]] static QColor
    foregroundAt_(const TextFileView& view, int position)
    {
        auto block = view.findChild<TextEditor*>()->document()->firstBlock();

        for (const auto& range : block.layout()->formats()) {
            if (position >= range.start &&
                position < range.start + range.length) {
                return range.format.foreground().color();
            }
        }

        return {};
    }

    [[nodiscard]] static QFont font_(const TextFileView& view)
    {
        return view.findChild<TextEditor*>()->font();
    }

    // The vault's config with every setting at its default
    static void applyDefaults_(TextFileView& view)
    {
        view.applyConfig(VaultConfig{});
    }

private slots:
    void aMarkdownFileIsStyled()
    {
        TextFileModel model(key_("a.md"), nullptr);
        TextFileView view(&model);
        applyDefaults_(view);

        QVERIFY(isStyled_(view));
    }

    void aPlainTextFileIsNot()
    {
        TextFileModel model(key_("a.txt"), nullptr);
        TextFileView view(&model);
        applyDefaults_(view);

        QVERIFY(!isStyled_(view));
    }

    // Styled first in the editor's default font, the file would be styled
    // again once the vault's font arrived
    void nothingIsStyledBeforeTheConfig()
    {
        TextFileModel model(key_("a.md"), nullptr);
        TextFileView view(&model);

        QVERIFY(!isStyled_(view));
    }

    // A conversion is a rename to the other extension
    void aRenameRestylesTheView()
    {
        TextFileModel model(key_("a.txt"), nullptr);
        model.setData(QByteArray("# Title\n"));
        TextFileView view(&model);
        applyDefaults_(view);

        model.renameTo(key_("a.md"));
        QVERIFY(isStyled_(view));

        model.renameTo(key_("a.txt"));
        QVERIFY(!isStyled_(view));

        QVERIFY(!model.isModified());
    }

    // With the switch off, a Markdown file is plain, through a rename too
    void theVaultsSwitchOverridesTheExtension()
    {
        TextFileModel model(key_("a.txt"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setStyleMarkdown(false));
        view.applyConfig(config);

        model.renameTo(key_("a.md"));
        QVERIFY(!isStyled_(view));

        QVERIFY(config.setStyleMarkdown(true));
        view.applyConfig(config);
        QVERIFY(isStyled_(view));
    }

    // Markdown's family, with the text font's size, bold, and italic, and the
    // text font back after a rename to plain text
    void aMarkdownFileHasItsOwnFont()
    {
        TextFileModel model(key_("a.md"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setTextFontSize(20));
        QVERIFY(config.setTextFontItalic(true));
        view.applyConfig(config);

        QCOMPARE(font_(view).family(), config.markdownFontFamily());
        QCOMPARE(font_(view).pointSize(), 20);
        QVERIFY(font_(view).italic());

        model.renameTo(key_("a.txt"));
        QCOMPARE(font_(view).family(), config.textFontFamily());
    }

    // With the switch on, or Markdown styling off, the choice of font holds
    void markdownCanUseTheTextFont()
    {
        TextFileModel model(key_("a.md"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setStyleMarkdown(false));
        view.applyConfig(config);
        QCOMPARE(font_(view).family(), config.markdownFontFamily());

        QVERIFY(config.setMarkdownUsesTextFont(true));
        view.applyConfig(config);
        QCOMPARE(font_(view).family(), config.textFontFamily());
    }

    // Fountain's family, with the text font's size, bold, and italic, through
    // a rename to and from the extension
    void aFountainFileHasItsOwnFont()
    {
        TextFileModel model(key_("a.txt"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setTextFontSize(20));
        QVERIFY(config.setTextFontBold(true));
        view.applyConfig(config);
        QCOMPARE(font_(view).family(), config.textFontFamily());

        model.renameTo(key_("a.fountain"));
        QCOMPARE(font_(view).family(), config.fountainFontFamily());
        QCOMPARE(font_(view).pointSize(), 20);
        QVERIFY(font_(view).bold());
        QVERIFY(!isStyled_(view));

        model.renameTo(key_("a.txt"));
        QCOMPARE(font_(view).family(), config.textFontFamily());
    }

    void fountainCanUseTheTextFont()
    {
        TextFileModel model(key_("a.fountain"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setFountainUsesTextFont(true));
        view.applyConfig(config);

        QCOMPARE(font_(view).family(), config.textFontFamily());
    }

    // Styled as Fountain while the vault's switch is on, and through renames
    // to and from Markdown
    void aFountainFileIsStyledWhileItsSwitchIsOn()
    {
        using Syntax = Fernanda::TextHighlighter::Syntax;

        TextFileModel model(key_("a.fountain"), nullptr);
        TextFileView view(&model);
        applyDefaults_(view);
        QCOMPARE(syntaxOf_(view), Syntax::Fountain);

        model.renameTo(key_("a.md"));
        QCOMPARE(syntaxOf_(view), Syntax::Markdown);

        model.renameTo(key_("a.fountain"));
        QCOMPARE(syntaxOf_(view), Syntax::Fountain);

        VaultConfig config{};
        QVERIFY(config.setStyleFountain(false));
        view.applyConfig(config);
        QCOMPARE(syntaxOf_(view), Syntax::Plain);
    }

    // Each syntax takes its own Accent color switch, through a rename
    void eachSyntaxTakesItsOwnAccentColor()
    {
        TextFileModel model(key_("a.fountain"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setMarkdownAccentColor(false));
        view.applyConfig(config);
        type_(view, u"# A heading"_s);
        QVERIFY(isColoredAt_(view, 3));

        model.renameTo(key_("a.md"));
        QVERIFY(!isColoredAt_(view, 3));

        QVERIFY(config.setMarkdownAccentColor(true));
        QVERIFY(config.setFountainAccentColor(false));
        view.applyConfig(config);
        QVERIFY(isColoredAt_(view, 3));

        model.renameTo(key_("a.fountain"));
        QVERIFY(!isColoredAt_(view, 3));
    }

    // The vault's markup opacity fades the marks
    void theMarkupOpacityReachesTheMarks()
    {
        TextFileModel model(key_("a.md"), nullptr);
        TextFileView view(&model);

        VaultConfig config{};
        QVERIFY(config.setMarkupOpacity(50));
        view.applyConfig(config);
        type_(view, u"# A heading"_s);

        QCOMPARE(qRound(foregroundAt_(view, 0).alphaF() * 100), 50);
        QCOMPARE(qRound(foregroundAt_(view, 3).alphaF() * 100), 100);
    }

    // The path freed of its title and percent-encoding, with whether a new
    // tab was asked for. A heading link stays in the view
    void aFileLinkGoesToTheWindow()
    {
        TextFileModel model(key_("a.md"), nullptr);
        TextFileView view(&model);
        applyDefaults_(view);

        QSignalSpy spy(&view, &TextFileView::fileLinkActivated);
        auto* editor = view.findChild<TextEditor*>();

        emit editor->linkActivated(u"sub/My%20Notes.md \"t\""_s, true);
        emit editor->linkActivated(u"#heading"_s, false);

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), u"sub/My Notes.md"_s);
        QCOMPARE(spy.at(0).at(1).toBool(), true);
    }

    // The window's zoom actions ask for the vault's font size to change
    void zoomAsksForTheFontSize()
    {
        TextFileModel model(key_("a.txt"), nullptr);
        TextFileView view(&model);
        QSignalSpy steps(&view, &TextFileView::fontSizeStepRequested);
        QSignalSpy resets(&view, &TextFileView::fontSizeResetRequested);

        view.zoomIn();
        view.zoomOut();
        view.zoomReset();

        QCOMPARE(steps.count(), 2);
        QCOMPARE(steps.at(0).at(0).toInt(), 1);
        QCOMPARE(steps.at(1).at(0).toInt(), -1);
        QCOMPARE(resets.count(), 1);
    }

    void aSuggestionReplacesItsWordUnlessAReloadTookIt_data()
    {
        QTest::addColumn<QByteArray>("reloaded");
        QTest::addColumn<QString>("expected");

        QTest::newRow("no reload") << QByteArray{} << u"a word here"_s;
        QTest::newRow("a reload")
            << QByteArray("quite another text") << u"quite another text"_s;
    }

    void aSuggestionReplacesItsWordUnlessAReloadTookIt()
    {
        QFETCH(QByteArray, reloaded);
        QFETCH(QString, expected);

        QTemporaryDir folder{};
        auto write = [&folder](const QString& name, const QByteArray& bytes) {
            QFile file(folder.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(bytes);
        };
        write(u"test.aff"_s, "SET UTF-8\n");
        write(u"test.dic"_s, "3\na\nword\nhere\n");
        Fernanda::SpellChecker checker(
            Coco::Path(folder.filePath(u"test.aff"_s)),
            Coco::Path(folder.filePath(u"test.dic"_s)));

        TextFileModel model(key_("a.txt"), nullptr);
        model.setData(QByteArray("a wrod here"));

        QWidget window{};
        auto* view = new TextFileView(&model);
        view->setParent(&window);
        view->resize(600, 400);
        applyDefaults_(*view);
        view->setSpellChecker(&checker);
        window.show();
        QCoreApplication::processEvents();

        auto* editor = view->findChild<TextEditor*>();
        QTextCursor in_word(editor->document());
        in_word.setPosition(4);
        emit editor->customContextMenuRequested(
            editor->cursorRect(in_word).center());

        auto* menu = window.findChild<QMenu*>();
        QVERIFY(menu);
        auto* suggestion = menu->actions().first();
        QCOMPARE(suggestion->text(), u"word"_s);

        if (!reloaded.isEmpty()) {
            model.reloadContent(reloaded);
        }

        suggestion->trigger();
        QCOMPARE(editor->document()->toPlainText(), expected);
    }
};

QTEST_MAIN(TextFileViewTest)
#include "TextFileViewTest.moc"
