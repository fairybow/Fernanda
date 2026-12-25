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

#pragma once

#include <optional>

#include <QAbstractScrollArea>
#include <QClipboard>
#include <QColor>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QEvent>
#include <QFuture>
#include <QGuiApplication>
#include <QHash>
#include <QHelpEvent>
#include <QImage>
#include <QList>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPdfDocument>
#include <QPdfDocumentRenderOptions>
#include <QPdfLink>
#include <QPdfLinkModel>
#include <QPdfPageRenderer>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QSize>
#include <QSizeF>
#include <QToolTip>
#include <QUrl>
#include <QWidget>
#include <QtConcurrentRun>
#include <QtMinMax>
#include <QtTypes>

#include <Coco/Debug.h>

#include "ui/widgets/Colors.h"
#include "views/PdfRecolor.h"
#include "views/ViewConstants.h"
#include "views/WebLinks.h"

namespace Fernanda {

// The pages of a QPdfDocument in one continuous vertical scroll, for
// PdfFileView. It lays the pages out, has them rendered in the background, and
// paints them; it knows nothing of zoom state, workspaces, or failure messages,
// which are the file view's. How it renders and recolors is in
// docs/Architecture.md, "PDF pages".
//
// Layout: pages stacked down the middle, PDF_DOCUMENT_MARGIN around them all
// and PDF_PAGE_SPACING between. 100% is the primary screen's logical DPI, a
// point being 1/72 inch. Fit to width sizes each page to the viewport's width
// less the side margins (see relayout_ for the scroll bar). A zoom holds still
// the spot under the point it's anchored on, a resize the spot at the top of
// the view, and a reload the scroll position.
//
// Colors: what Recoloring asks for, in a light palette or a dark one (its Base
// is dark, Ui::Colors::isDark). Pages with colors have each render recolored as
// it lands (PdfRecolor), and are filled with the paper color rather than white.
//
// Links: a left click follows the link under it. A web link opens in the
// system's browser when WebLinks allows its scheme; a link to a place in the
// document scrolls there. The pointer is a hand over a link that goes
// somewhere, a link's address shows as its tooltip, and right-clicking a link
// offers Open link and Copy link address
class PdfPageView : public QAbstractScrollArea
{
    Q_OBJECT

public:
    // When pages are recolored, and in which colors: the palette's, or the
    // regular dark ones. A light palette has only its own to give, so inLight
    // needs themeColors
    struct Recoloring
    {
        bool inDark = false;
        bool inLight = false;
        bool themeColors = false;
    };

    PdfPageView(QPdfDocument* document, QWidget* parentFileView)
        : QAbstractScrollArea(parentFileView)
        , document_(document)
    {
        setup_();
    }

    ~PdfPageView() override { TRACER; }

    // Each page as wide as the viewport, less the side margins. No
    // horizontal scroll bar. The spot at anchor, a point in the viewport,
    // stays under it
    void setFitToWidth(const QPoint& anchor)
    {
        auto spot = spotAt_(anchor);
        fitToWidth_ = true;
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        relayout_();
        scrollSpotTo_(spot, anchor);
    }

    // Each page at factor of 100%, scrolling both ways as needed. The spot at
    // anchor, a point in the viewport, stays under it
    void setZoomFactor(qreal factor, const QPoint& anchor)
    {
        auto spot = spotAt_(anchor);
        fitToWidth_ = false;
        zoomFactor_ = factor;
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        relayout_();
        scrollSpotTo_(spot, anchor);
    }

    // The zoom factor on screen: the one set, or in fit to width, that of the
    // page nearest the viewport's middle (pages of different widths fit at
    // different factors). 1.0 with no page laid out
    [[nodiscard]] qreal shownFactor() const
    {
        if (!fitToWidth_) {
            return zoomFactor_;
        }

        auto page = pageNearest_(shownRect_().center().y());

        if (page < 0) {
            return 1.0;
        }

        auto points = document_->pagePointSize(page);

        if (points.isEmpty()) {
            return 1.0;
        }

        return pageRects_[page].width() / (points.width() * screenResolution_);
    }

    void setRecoloring(const Recoloring& recoloring)
    {
        recoloring_ = recoloring;
        updateColors_();
    }

protected:
    // The viewport's paint (QAbstractScrollArea hands it here). Each page in
    // view is filled with the page color and drawn from its kept render,
    // scaled if the render is the wrong size, and asked for again unless its
    // render was asked for at the size on screen and is in the colors now. A
    // render is judged by the size asked for, not the image's own, so a page
    // PDFium can't render (a null image) isn't asked for again on every paint
    void paintEvent(QPaintEvent* event) override
    {
        QPainter painter(viewport());
        painter.fillRect(event->rect(), palette().brush(PDF_SURROUND_ROLE));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

        auto shown = shownRect_();
        auto page_color = pageColor_();
        painter.translate(-shown.topLeft());

        for (auto page = 0; page < pageRects_.size(); ++page) {
            auto rect = pageRects_[page];

            if (!rect.intersects(shown)) {
                continue;
            }

            // Under the render too: PDFium leaves what a page doesn't paint
            // transparent
            painter.fillRect(rect, page_color);

            auto wanted = (QSizeF(rect.size()) * devicePixelRatioF()).toSize();
            auto kept = renders_.constFind(page);

            if (kept == renders_.cend()) {
                requestRender_(page, wanted);
                continue;
            }

            painter.drawImage(rect, kept->image);

            if (kept->size != wanted || kept->colorsVersion != colorsVersion_) {
                requestRender_(page, wanted);
            }
        }

        dropDistantRenders_(shown);
    }

    // A new palette may be a switch between light and dark, or new colors for
    // a recolored page
    void changeEvent(QEvent* event) override
    {
        QAbstractScrollArea::changeEvent(event);

        if (event->type() == QEvent::PaletteChange) {
            updateColors_();
        }
    }

    // The viewport's resize. In fit to width, the pages' size follows it; at a
    // fixed zoom, only their centering does. The spot at the top of the view
    // stays there, so a resize at fit to width, which resizes every page above
    // it, doesn't carry the view to another page
    void resizeEvent(QResizeEvent* event) override
    {
        QAbstractScrollArea::resizeEvent(event);

        auto spot = spotAt_({ 0, 0 });
        relayout_();
        scrollSpotTo_(spot, { 0, 0 });
    }

    // The content moves under a still pointer, which may now be over a link
    // or off one
    void scrollContentsBy(int dx, int dy) override
    {
        QAbstractScrollArea::scrollContentsBy(dx, dy);

        if (viewport()->underMouse()) {
            updatePointer_(viewport()->mapFromGlobal(QCursor::pos()));
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        updatePointer_(event->position().toPoint());
        QAbstractScrollArea::mouseMoveEvent(event);
    }

    // A left click on a link follows it
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) {
            auto link = linkAt_(event->position().toPoint());

            if (isFollowable_(link)) {
                event->accept();
                follow_(link);
                return;
            }
        }

        QAbstractScrollArea::mousePressEvent(event);
    }

    // Open link and Copy link address over a link; no menu anywhere else. A
    // reload while the menu is open can lay the pages out anew, perhaps fewer
    // of them, so Open link checks the link again.
    //
    // A file deleted outside Fernanda takes this view away while the menu is
    // open. So the menu deletes itself when it's closed or the view goes, and
    // never runs an event loop here
    void contextMenuEvent(QContextMenuEvent* event) override
    {
        auto link = linkAt_(event->pos());
        auto followable = isFollowable_(link);
        auto has_address = !link.url().isEmpty();

        if (!followable && !has_address) {
            event->ignore();
            return;
        }

        // The window's, not the page's: a menu takes its parent's palette
        // (Style::polish), and this one isn't in the editor's colors
        auto* menu = new QMenu(window());
        menu->setAttribute(Qt::WA_DeleteOnClose);
        connect(this, &QObject::destroyed, menu, &QObject::deleteLater);

        if (followable) {
            menu->addAction(tr("Open link"), this, [this, link] {
                if (isFollowable_(link)) {
                    follow_(link);
                }
            });
        }

        if (has_address) {
            menu->addAction(tr("Copy link address"), this, [link] {
                QGuiApplication::clipboard()->setText(link.url().toString());
            });
        }

        menu->popup(event->globalPos());
    }

    // A link's address as its tooltip, so where it goes can be seen before
    // it's clicked, whether or not it's followed. A link to a place in the
    // document, or none, shows nothing
    bool viewportEvent(QEvent* event) override
    {
        if (event->type() == QEvent::ToolTip) {
            auto* help = static_cast<QHelpEvent*>(event);
            auto url = linkAt_(help->pos()).url();

            if (url.isEmpty()) {
                QToolTip::hideText();
                event->ignore();
            } else {
                QToolTip::showText(
                    help->globalPos(),
                    url.toString(),
                    viewport());
            }

            return true;
        }

        return QAbstractScrollArea::viewportEvent(event);
    }

private:
    static constexpr auto PLAIN_PAGE_COLOR_ = QColor(255, 255, 255);

    // What a recolored page's black and white become
    struct PageColors_
    {
        QColor ink{};
        QColor paper{};

        bool operator==(const PageColors_&) const = default;
    };

    // A finished render: the image, the size it was asked for at (device
    // pixels), and the colorsVersion_ it was colored for
    struct Render_
    {
        QImage image{};
        QSize size{};
        quint64 colorsVersion = 0;
    };

    // A request out to the renderer: the renderer's id for it, one of this
    // view's own, never reused, which a recolor carries back, and the size
    // asked for
    struct Request_
    {
        quint64 rendererId = 0;
        quint64 serial = 0;
        QSize size{};
    };

    // A place in the document as a page and where on it, as fractions of its
    // width and height, so it can be found again at another zoom. page is -1
    // when there's none
    struct Spot_
    {
        int page = -1;
        QPointF within{};
    };

    QPdfDocument* document_;
    QPdfPageRenderer* renderer_ = nullptr;
    QPdfLinkModel* linkModel_ = nullptr;

    bool fitToWidth_ = true;
    qreal zoomFactor_ = 1.0;
    Recoloring recoloring_{};

    // Logical pixels per point at 100%
    qreal screenResolution_ = 1.0;

    // Each page's place in the whole document, in logical pixels, by page
    // number; empty unless the document is ready
    QList<QRect> pageRects_{};
    QSize documentSize_{};

    // Finished renders, by page number
    QHash<int, Render_> renders_{};

    // The colors pages are in now, or nothing when they're left as they are
    std::optional<PageColors_> colors_{};

    // Counts changes of colors_, so a render colored before the latest is known
    // as stale
    quint64 colorsVersion_ = 0;

    // The one request out for each page that has one, by page number: a
    // render, or a recolor, that lands for any other is dropped
    QHash<int, Request_> requests_{};
    quint64 nextSerial_ = 0;

    // The scroll position when a loaded document began to reload, put back
    // once the new one is ready
    std::optional<QPoint> reloadScroll_{};

    void setup_()
    {
        screenResolution_ =
            QGuiApplication::primaryScreen()->logicalDotsPerInch() / 72.0;

        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        verticalScrollBar()->setSingleStep(PDF_SCROLL_STEP);
        horizontalScrollBar()->setSingleStep(PDF_SCROLL_STEP);
        viewport()->setMouseTracking(true);
        updateColors_();

        linkModel_ = new QPdfLinkModel(this);
        linkModel_->setDocument(document_);

        rebuildRenderer_();

        connect(
            document_,
            &QPdfDocument::statusChanged,
            this,
            &PdfPageView::onDocumentStatusChanged_);

        relayout_();
    }

    // A new renderer, replacing any old one. Deleting the old one stops its
    // thread and drops whatever it had yet to deliver
    void rebuildRenderer_()
    {
        delete renderer_;

        renderer_ = new QPdfPageRenderer(this);
        renderer_->setRenderMode(QPdfPageRenderer::RenderMode::MultiThreaded);
        renderer_->setDocument(document_);

        connect(
            renderer_,
            &QPdfPageRenderer::pageRendered,
            this,
            &PdfPageView::onPageRendered_);

        requests_.clear();
    }

    // Loading, reloading, or failing: every render is of a document that's
    // gone, and the layout of one too. The scroll position the loaded
    // document had is kept for the next one, since clearing the layout
    // empties the scroll bars' ranges
    void onDocumentStatusChanged_(QPdfDocument::Status status)
    {
        auto ready = status == QPdfDocument::Status::Ready;

        if (!ready && !reloadScroll_ && !pageRects_.isEmpty()) {
            reloadScroll_ = shownRect_().topLeft();
        }

        if (ready) {
            rebuildRenderer_();
        }

        renders_.clear();
        requests_.clear();
        relayout_();

        if (ready && reloadScroll_) {
            horizontalScrollBar()->setValue(reloadScroll_->x());
            verticalScrollBar()->setValue(reloadScroll_->y());
            reloadScroll_.reset();
        }
    }

    // Kept only if it answers the request still out for its page. Recolored
    // first when pages are, with the colors now, so a render asked for before
    // a palette change still lands current
    void onPageRendered_(
        int page,
        [[maybe_unused]] QSize size,
        const QImage& image,
        [[maybe_unused]] QPdfDocumentRenderOptions options,
        quint64 requestId)
    {
        auto request = requests_.constFind(page);

        if (request == requests_.cend() || request->rendererId != requestId) {
            return;
        }

        if (!colors_) {
            keepRender_(page, request->serial, image, colorsVersion_);
            return;
        }

        startRecolor_(page, request->serial, image);
    }

    // Recolors a render on a pool thread, then keeps it back on this one. The
    // continuation is this view's, so it's dropped if the view is gone
    void startRecolor_(int page, quint64 serial, const QImage& image)
    {
        auto version = colorsVersion_;

        QtConcurrent::run(
            PdfRecolor::recolored,
            image,
            colors_->ink,
            colors_->paper)
            .then(this, [this, page, serial, version](const QImage& colored) {
                keepRender_(page, serial, colored, version);
            });
    }

    // A finished render, kept if its request is still the one out for its
    // page, with the size that request asked for, colored for version
    void
    keepRender_(int page, quint64 serial, const QImage& image, quint64 version)
    {
        auto request = requests_.constFind(page);

        if (request == requests_.cend() || request->serial != serial) {
            return;
        }

        renders_.insert(page, { image, request->size, version });
        requests_.erase(request);
        viewport()->update();
    }

    // A render of page at size (device pixels), unless one is already out
    // for it. The next paint after it lands asks again if the size has moved
    // on
    void requestRender_(int page, const QSize& size)
    {
        if (requests_.contains(page) || size.isEmpty()) {
            return;
        }

        requests_.insert(
            page,
            { renderer_->requestPage(page, size), nextSerial_++, size });
    }

    // Renders of pages more than a viewport's height above or below what's
    // shown, which would otherwise pile up over a long document
    void dropDistantRenders_(const QRect& shown)
    {
        auto nearby = shown.adjusted(0, -shown.height(), 0, shown.height());

        for (auto it = renders_.begin(); it != renders_.end();) {
            auto page = it.key();

            if (page >= pageRects_.size() ||
                !pageRects_[page].intersects(nearby)) {
                it = renders_.erase(it);
            } else {
                ++it;
            }
        }
    }

    // Lays the pages out for the zoom and viewport now, sets the scroll bars'
    // ranges, and repaints. A range that shows or hides a bar resizes the
    // viewport afterwards (QAbstractScrollArea queues it), and that resize
    // lays out again.
    //
    // In fit to width, the pages are laid out for the viewport's full width,
    // and again a vertical bar narrower if they're then too tall for it. The
    // choice turns only on the full-width layout, never on whether the bar is
    // shown now, so the bar showing or hiding can't change it, and the layout
    // and the bar can't set each other off in turn
    void relayout_()
    {
        if (document_->status() != QPdfDocument::Status::Ready) {
            pageRects_.clear();
            documentSize_ = {};
        } else if (fitToWidth_) {
            auto available = maximumViewportSize();
            layOut_(available.width());

            if (documentSize_.height() > available.height()) {
                layOut_(
                    available.width() -
                    verticalScrollBar()->sizeHint().width());
            }
        } else {
            layOut_(viewport()->width());
        }

        updateScrollBars_();
        viewport()->update();
    }

    // The pages laid out for a viewport viewportWidth wide: their sizes at the
    // zoom, then their places, centered across whichever is wider, the
    // viewport or the widest page with its margins
    void layOut_(int viewportWidth)
    {
        auto count = document_->pageCount();
        QList<QRect> rects{};
        rects.reserve(count);
        auto widest = 0;

        for (auto page = 0; page < count; ++page) {
            auto size = pageSize_(page, viewportWidth);
            widest = qMax(widest, size.width());
            rects.append(QRect(QPoint(0, 0), size));
        }

        auto total_width = widest + 2 * PDF_DOCUMENT_MARGIN;
        auto y = PDF_DOCUMENT_MARGIN;

        for (auto& rect : rects) {
            rect.moveTopLeft(
                { (qMax(total_width, viewportWidth) - rect.width()) / 2, y });
            y += rect.height() + PDF_PAGE_SPACING;
        }

        pageRects_ = rects;
        documentSize_ = { total_width, y + PDF_DOCUMENT_MARGIN };
    }

    // A page's size in logical pixels: its size in points at 100%, rounded,
    // then scaled to the zoom factor or, in fit to width, to the viewport's
    // width less the side margins
    [[nodiscard]] QSize pageSize_(int page, int viewportWidth) const
    {
        auto points = document_->pagePointSize(page);

        if (!fitToWidth_) {
            return (points * screenResolution_ * zoomFactor_).toSize();
        }

        auto size = (points * screenResolution_).toSize();

        if (size.isEmpty()) {
            return size;
        }

        auto scale = qreal(viewportWidth - 2 * PDF_DOCUMENT_MARGIN) /
                     qreal(size.width());
        return size * scale;
    }

    void updateScrollBars_()
    {
        auto view = viewport()->size();

        horizontalScrollBar()->setRange(
            0,
            qMax(0, documentSize_.width() - view.width()));
        horizontalScrollBar()->setPageStep(view.width());

        verticalScrollBar()->setRange(
            0,
            qMax(0, documentSize_.height() - view.height()));
        verticalScrollBar()->setPageStep(view.height());
    }

    // The part of the document in view, in the document's logical pixels
    [[nodiscard]] QRect shownRect_() const
    {
        return { QPoint(
                     horizontalScrollBar()->value(),
                     verticalScrollBar()->value()),
                 viewport()->size() };
    }

    // The page under a point in the viewport, or -1
    [[nodiscard]] int pageAt_(const QPoint& viewportPosition) const
    {
        auto position = viewportPosition + shownRect_().topLeft();

        for (auto page = 0; page < pageRects_.size(); ++page) {
            if (pageRects_[page].contains(position)) {
                return page;
            }
        }

        return -1;
    }

    // The link under a point in the viewport, or a default one, with no address
    // and no page. The point is taken into the page's points, which is how the
    // link model measures. Not const: it points the link model at the page
    [[nodiscard]] QPdfLink linkAt_(const QPoint& viewportPosition)
    {
        auto page = pageAt_(viewportPosition);

        if (page < 0) {
            return {};
        }

        auto rect = pageRects_[page];
        auto points = document_->pagePointSize(page);

        if (points.isEmpty()) {
            return {};
        }

        auto on_page =
            viewportPosition + shownRect_().topLeft() - rect.topLeft();
        auto in_points = QPointF(
            on_page.x() * points.width() / rect.width(),
            on_page.y() * points.height() / rect.height());

        linkModel_->setPage(page);
        return linkModel_->linkAt(in_points);
    }

    // A web link whose scheme WebLinks allows, or a link to a page in this
    // document. Not QPdfLink::isValid, which only a link to a page passes
    [[nodiscard]] bool isFollowable_(const QPdfLink& link) const
    {
        if (!link.url().isEmpty()) {
            return WebLinks::opensInBrowser(link.url().scheme());
        }

        return link.page() >= 0 && link.page() < pageRects_.size();
    }

    // A web link to the browser; a link into the document scrolls its target
    // to the top of the view: the top of its page, or the place on the page it
    // names
    void follow_(const QPdfLink& link)
    {
        if (!link.url().isEmpty()) {
            QDesktopServices::openUrl(link.url());
            return;
        }

        auto page = link.page();
        auto rect = pageRects_[page];
        auto points = document_->pagePointSize(page);
        auto y = rect.top();

        if (!points.isEmpty()) {
            y += qRound(link.location().y() * rect.height() / points.height());
        }

        verticalScrollBar()->setValue(y);
    }

    // The colors pages take in the palette now, or nothing to leave them
    [[nodiscard]] std::optional<PageColors_> colorsNow_() const
    {
        auto dark = Ui::Colors::isDark(palette().color(QPalette::Base));

        if (dark ? !recoloring_.inDark : !recoloring_.inLight) {
            return {};
        }

        if (!recoloring_.themeColors) {
            return PageColors_{ PDF_PLAIN_DARK_INK, PDF_PLAIN_DARK_PAPER };
        }

        return PageColors_{ palette().color(PDF_INK_ROLE),
                            palette().color(PDF_PAPER_ROLE) };
    }

    // After a change of palette or of recoloring_. Kept renders go stale only
    // if the pages' own colors changed
    void updateColors_()
    {
        if (auto colors = colorsNow_(); colors != colors_) {
            colors_ = colors;
            ++colorsVersion_;
        }

        viewport()->update();
    }

    // What a page shows where nothing is drawn, and before its render lands
    [[nodiscard]] QColor pageColor_() const
    {
        return colors_ ? colors_->paper : PLAIN_PAGE_COLOR_;
    }

    // The page nearest a height in the document: the one it falls on, or, in
    // a margin or a gap, the first below it, or the last. -1 when there are
    // no pages
    [[nodiscard]] int pageNearest_(int documentY) const
    {
        for (auto page = 0; page < pageRects_.size(); ++page) {
            if (documentY <= pageRects_[page].bottom()) {
                return page;
            }
        }

        return pageRects_.size() - 1;
    }

    // The spot in the document under a point in the viewport
    [[nodiscard]] Spot_ spotAt_(const QPoint& viewportPosition) const
    {
        auto position = viewportPosition + shownRect_().topLeft();
        auto page = pageNearest_(position.y());

        if (page < 0) {
            return {};
        }

        auto rect = pageRects_[page];

        if (rect.isEmpty()) {
            return {};
        }

        return { page,
                 QPointF(
                     qreal(position.x() - rect.x()) / rect.width(),
                     qreal(position.y() - rect.y()) / rect.height()) };
    }

    // Scrolls so spot is under a point in the viewport, as far as the scroll
    // bars go
    void scrollSpotTo_(const Spot_& spot, const QPoint& viewportPosition)
    {
        if (spot.page < 0 || spot.page >= pageRects_.size()) {
            return;
        }

        auto rect = pageRects_[spot.page];
        auto x = rect.x() + spot.within.x() * rect.width();
        auto y = rect.y() + spot.within.y() * rect.height();

        horizontalScrollBar()->setValue(qRound(x) - viewportPosition.x());
        verticalScrollBar()->setValue(qRound(y) - viewportPosition.y());
    }

    // A hand over a link that goes somewhere, the viewport's own arrow
    // elsewhere
    void updatePointer_(const QPoint& viewportPosition)
    {
        auto over_link = isFollowable_(linkAt_(viewportPosition));
        auto shape = over_link ? Qt::PointingHandCursor : Qt::ArrowCursor;

        if (viewport()->cursor().shape() != shape) {
            viewport()->setCursor(shape);
        }
    }
};

} // namespace Fernanda
