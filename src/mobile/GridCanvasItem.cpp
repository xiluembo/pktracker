// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "GridCanvasItem.h"

#include "AppConstants.h"

#include <QtGui/QPainter>

#include <algorithm>
#include <cmath>

namespace {

constexpr qreal kMinScale = 0.2;
constexpr qreal kMaxScale = 4.0;
constexpr qreal kMaxFitScale = 1.6;
constexpr qreal kMinReadableScale = 0.6;

} // namespace

GridCanvasItem::GridCanvasItem(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
    setAcceptedMouseButtons(Qt::NoButton);
    setPerformanceHint(QQuickPaintedItem::FastFBOResizing, true);
}

PlannerSession* GridCanvasItem::session() const
{
    return m_session;
}

void GridCanvasItem::setSession(PlannerSession* session)
{
    if (m_session == session) {
        return;
    }
    if (m_session) {
        disconnect(m_session, nullptr, this, nullptr);
    }
    m_session = session;
    if (m_session) {
        connect(m_session, &PlannerSession::modelChanged, this, &GridCanvasItem::refreshFromSession);
        connect(m_session, &PlannerSession::geometryChanged, this, &GridCanvasItem::refreshFromSession);
        connect(m_session, &PlannerSession::layerChanged, this, &GridCanvasItem::refreshFromSession);
        connect(m_session, &PlannerSession::buildModeChanged, this, [this]() {
            emit rulersChanged();
            if (m_session->isBuildMode()) {
                fitToView(); // the rulers would cover the first cells
            }
            update();
        });
        connect(m_session, &PlannerSession::buildProgressChanged, this, [this]() {
            update();
        });
        connect(m_session, &PlannerSession::cellRevealed, this, &GridCanvasItem::showCell);
        connect(m_session, &PlannerSession::cartMoved, this, [this](int, int, int) {
            followCartIfNeeded();
            update();
        });
        connect(m_session, &PlannerSession::layoutReplaced, this, &GridCanvasItem::fitToView);
        connect(m_session, &PlannerSession::playbackStateChanged, this, [this]() {
            m_playing = m_session && m_session->isPlaying();
            setAntialiasing(!m_playing);
            update();
        });
        connect(m_session, &PlannerSession::selectionChanged, this, [this]() {
            if (!m_playing) {
                update();
            }
        });
        connect(m_session, &PlannerSession::mapNorthChanged, this, [this]() {
            update();
        });
        connect(m_session, &PlannerSession::triggerOverlayChanged, this, [this]() {
            update();
        });
        m_playing = m_session->isPlaying();
    }
    m_origin.reset();
    emit sessionChanged();
    emit rulersChanged();
    refreshFromSession();
}

qreal GridCanvasItem::contentScale() const
{
    return m_scale;
}

qreal GridCanvasItem::contentX() const
{
    return m_contentX;
}

qreal GridCanvasItem::contentY() const
{
    return m_contentY;
}

bool GridCanvasItem::darkMode() const
{
    return m_darkMode;
}

void GridCanvasItem::setDarkMode(bool dark)
{
    if (m_darkMode == dark) {
        return;
    }
    m_darkMode = dark;
    emit darkModeChanged();
    update();
}

qreal GridCanvasItem::topInset() const
{
    return m_session && m_session->isBuildMode() ? MapRenderer::kRulerHeight : 0.0;
}

qreal GridCanvasItem::leftInset() const
{
    return m_session && m_session->isBuildMode() ? MapRenderer::kRulerWidth : 0.0;
}

QPointF GridCanvasItem::boundedOffset(qreal x, qreal y) const
{
    // The center of the view never leaves the map, so it cannot get lost.
    const auto bound = [](qreal offset, qreal view, qreal content) {
        return std::clamp(offset, -view / 2.0, content - view / 2.0);
    };
    return {bound(x, width(), m_contentWidth * m_scale), bound(y, height(), m_contentHeight * m_scale)};
}

void GridCanvasItem::panBy(qreal dx, qreal dy)
{
    const QPointF offset = boundedOffset(m_contentX - dx, m_contentY - dy);
    setContentOffset(offset.x(), offset.y(), true);
}

void GridCanvasItem::zoomAt(qreal x, qreal y, qreal scale)
{
    scale = std::clamp(scale, kMinScale, kMaxScale);
    if (qFuzzyCompare(m_scale, scale)) {
        return;
    }
    const QPointF anchor = mapToContent(x, y);
    m_scale = scale;
    const QPointF offset = boundedOffset(anchor.x() * scale - x, anchor.y() * scale - y);
    setContentOffset(offset.x(), offset.y(), true);
    emit contentScaleChanged();
    update();
}

void GridCanvasItem::fitToView()
{
    if (!m_session || width() <= 1.0 || height() <= 1.0) {
        return;
    }
    updateContentSize();
    const QRect bounds = m_session->visibleBounds();
    m_origin = bounds.topLeft();
    const QRect cells = m_session->model().contentBounds(m_session->currentLayer());
    // One cell of breathing room on each side.
    const QRectF target(
        (cells.left() - bounds.left() - 1) * kCellSize,
        (cells.top() - bounds.top() - 1) * kCellSize,
        (cells.width() + 2) * kCellSize,
        (cells.height() + 2) * kCellSize);
    const qreal viewW = std::max(1.0, width() - leftInset() - m_rightInset);
    const qreal viewH = std::max(1.0, height() - topInset() - m_bottomInset);
    const qreal wanted = std::min(viewW / target.width(), viewH / target.height());
    m_scale = m_session->isEmpty() ? 1.0 : std::clamp(wanted, kMinScale, kMaxFitScale);
    emit contentScaleChanged();

    QPointF focus = target.center();
    const auto start = m_session->model().firstHandcarCell();
    if (wanted < kMinScale && start.has_value() && start->layer == m_session->currentLayer()) {
        // Too long to fit: better the start of the track than its middle.
        focus = QPointF(start->cell - bounds.topLeft()) * kCellSize + QPointF(kCellSize, kCellSize) / 2.0;
    }
    const QPointF offset = boundedOffset(focus.x() * m_scale - leftInset() - viewW / 2.0,
                                         focus.y() * m_scale - topInset() - viewH / 2.0);
    setContentOffset(offset.x(), offset.y(), true);
    update();
}

void GridCanvasItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.width() <= 1.0 || newGeometry.height() <= 1.0) {
        return;
    }
    if (!m_viewReady) {
        m_viewReady = true;
        fitToView();
    } else if (newGeometry.size() != oldGeometry.size()) {
        // Keep the same map point in the center.
        setContentOffset(m_contentX + (oldGeometry.width() - newGeometry.width()) / 2.0,
                         m_contentY + (oldGeometry.height() - newGeometry.height()) / 2.0, true);
    }
}

void GridCanvasItem::setContentOffset(qreal x, qreal y, bool emitSignal)
{
    const bool xChanged = !qFuzzyCompare(m_contentX, x);
    const bool yChanged = !qFuzzyCompare(m_contentY, y);
    if (!xChanged && !yChanged) {
        return;
    }
    m_contentX = x;
    m_contentY = y;
    if (emitSignal) {
        emit contentOffsetChanged();
    }
    update();
}

qreal GridCanvasItem::contentWidth() const
{
    return m_contentWidth;
}

qreal GridCanvasItem::contentHeight() const
{
    return m_contentHeight;
}

QPointF GridCanvasItem::mapToContent(qreal x, qreal y) const
{
    return {(x + m_contentX) / m_scale, (y + m_contentY) / m_scale};
}

QPoint GridCanvasItem::cellAtViewPos(qreal x, qreal y) const
{
    if (!m_session) {
        return {};
    }
    // Rounds down, so that cells left of and above the bounds work as well.
    const QPointF content = mapToContent(x, y) / kCellSize;
    return m_session->visibleBounds().topLeft()
        + QPoint(static_cast<int>(std::floor(content.x())), static_cast<int>(std::floor(content.y())));
}

void GridCanvasItem::tapAt(qreal x, qreal y, int modifiers)
{
    if (!m_session) {
        return;
    }
    if (m_session->isBuildMode() && (x < leftInset() || y < topInset())) {
        return; // on a ruler: the cell under it cannot be seen
    }
    const QPoint cell = cellAtViewPos(x, y);
    m_session->handleCellClicked(cell.x(), cell.y(), modifiers);
}

bool GridCanvasItem::beginDragAt(qreal x, qreal y)
{
    if (!m_session || m_session->isBuildMode() || m_session->selectedTool().has_value()) {
        m_dragItemId = 0;
        return false;
    }
    const QPoint cell = cellAtViewPos(x, y);
    const Item* item = m_session->model().topItemAt(cell, m_session->currentLayer());
    if (!item) {
        m_dragItemId = 0;
        return false;
    }
    m_dragItemId = item->id;
    m_dragLastCell = cell;
    m_dragAnchorOffset = cell - item->anchor;
    m_session->beginEditGroup();
    return true;
}

void GridCanvasItem::dragTo(qreal x, qreal y)
{
    if (!m_session || m_dragItemId == 0) {
        return;
    }
    const QPoint cell = cellAtViewPos(x, y);
    if (cell == m_dragLastCell) {
        return;
    }
    const QPoint targetAnchor = cell - m_dragAnchorOffset;
    if (m_session->handleItemDragged(m_dragItemId, targetAnchor)) {
        m_dragLastCell = cell;
    }
}

void GridCanvasItem::endDrag()
{
    if (m_session && m_dragItemId != 0) {
        m_session->endEditGroup();
    }
    m_dragItemId = 0;
}

void GridCanvasItem::beginRectSelectionAt(qreal x, qreal y)
{
    if (!m_session || m_session->selectedTool().has_value()) {
        return;
    }
    m_rectSelecting = true;
    m_rectStart = cellAtViewPos(x, y);
    m_rectEnd = m_rectStart;
    update();
}

void GridCanvasItem::updateRectSelectionTo(qreal x, qreal y)
{
    if (!m_rectSelecting) {
        return;
    }
    const QPoint cell = cellAtViewPos(x, y);
    if (cell != m_rectEnd) {
        m_rectEnd = cell;
        update();
    }
}

void GridCanvasItem::endRectSelection()
{
    if (!m_rectSelecting || !m_session) {
        m_rectSelecting = false;
        return;
    }
    m_session->handleRectSelection(
        std::min(m_rectStart.x(), m_rectEnd.x()),
        std::min(m_rectStart.y(), m_rectEnd.y()),
        std::max(m_rectStart.x(), m_rectEnd.x()),
        std::max(m_rectStart.y(), m_rectEnd.y()));
    m_rectSelecting = false;
    update();
}

void GridCanvasItem::centerOnCart()
{
    if (!m_session) {
        return;
    }
    const auto cart = m_session->simulationCart();
    if (!cart.has_value() || cart->layer != m_session->currentLayer()) {
        return;
    }
    const QRect bounds = m_session->visibleBounds();
    const qreal cartX = (cart->cell.x() - bounds.left() + 0.5) * kCellSize * m_scale;
    const qreal cartY = (cart->cell.y() - bounds.top() + 0.5) * kCellSize * m_scale;
    setContentOffset(cartX - width() / 2.0, cartY - height() / 2.0, true);
}

void GridCanvasItem::showCell(const QPoint& cell)
{
    if (!m_session) {
        return;
    }
    if (m_scale < kMinReadableScale) {
        zoomAt(width() / 2.0, height() / 2.0, 1.0);
    }
    const QPointF center = (QPointF(cell - m_session->visibleBounds().topLeft()) + QPointF(0.5, 0.5)) * kCellSize * m_scale;
    const QPointF offset = boundedOffset(center.x() - (width() + leftInset()) / 2.0, center.y() - (height() + topInset()) / 2.0);
    setContentOffset(offset.x(), offset.y(), true);
}

void GridCanvasItem::followCartIfNeeded()
{
    if (!m_session) {
        return;
    }
    const auto cart = m_session->simulationCart();
    if (!cart.has_value() || cart->layer != m_session->currentLayer()) {
        return;
    }

    const QRect bounds = m_session->visibleBounds();
    const qreal cartX = (cart->cell.x() - bounds.left() + 0.5) * kCellSize * m_scale;
    const qreal cartY = (cart->cell.y() - bounds.top() + 0.5) * kCellSize * m_scale;
    const qreal viewW = width();
    const qreal viewH = height();
    if (viewW <= 1.0 || viewH <= 1.0) {
        return;
    }

    const qreal marginX = viewW * 0.28;
    const qreal marginY = viewH * 0.28;
    qreal nextX = m_contentX;
    qreal nextY = m_contentY;

    if (cartX < m_contentX + marginX) {
        nextX = cartX - marginX;
    } else if (cartX > m_contentX + viewW - marginX) {
        nextX = cartX - (viewW - marginX);
    }
    if (cartY < m_contentY + marginY) {
        nextY = cartY - marginY;
    } else if (cartY > m_contentY + viewH - marginY) {
        nextY = cartY - (viewH - marginY);
    }

    // No emit per tile: the update() from cartMoved already redraws.
    setContentOffset(nextX, nextY, false);
}

void GridCanvasItem::updateContentSize()
{
    if (!m_session) {
        m_contentWidth = 1;
        m_contentHeight = 1;
        emit contentSizeChanged();
        return;
    }
    const QSize size = m_session->canvasSize();
    if (qFuzzyCompare(m_contentWidth, size.width()) && qFuzzyCompare(m_contentHeight, size.height())) {
        return;
    }
    m_contentWidth = size.width();
    m_contentHeight = size.height();
    emit contentSizeChanged();
}

void GridCanvasItem::refreshFromSession()
{
    updateContentSize();
    if (m_session) {
        // The bounds follow the items. Compensate, or the map would jump under
        // the finger whenever an edit moves its top left corner.
        const QPoint origin = m_session->visibleBounds().topLeft();
        if (m_origin.has_value() && *m_origin != origin) {
            const QPointF shift = QPointF(*m_origin - origin) * kCellSize * m_scale;
            setContentOffset(m_contentX + shift.x(), m_contentY + shift.y(), true);
        }
        m_origin = origin;
    }
    update();
}

void GridCanvasItem::paint(QPainter* painter)
{
    if (!m_session || !painter) {
        return;
    }

    painter->setRenderHint(QPainter::Antialiasing, !m_playing);
    MapRenderOptions options;
    if (m_darkMode) {
        options.colors = MapColors::dark();
    }
    options.boundedGrid = false;
    painter->fillRect(boundingRect(), options.colors.background);
    painter->save();
    painter->translate(-m_contentX, -m_contentY);
    painter->scale(m_scale, m_scale);

    MapRenderer renderer(&m_session->model());
    MapRenderState state = m_session->renderState();
    if (m_rectSelecting) {
        state.rectSelectionActive = true;
        state.rectSelectionStart = m_rectStart;
        state.rectSelectionEnd = m_rectEnd;
    }

    options.showTriggerCounts = state.showTriggerCountOverlay && !m_playing;
    options.showLaserHighlights = !m_playing;
    options.showSelection = !m_playing;
    options.showSelectionRectangle = !m_playing;
    // Warnings are expensive and of little use during mobile playback.
    options.showWarnings = !m_playing && !state.build.has_value();
    // Shown by the interface, where they do not scroll away with the map.
    options.showWarningPanel = false;
    options.showMapNorth = false;

    const qreal invScale = m_scale > 0.0 ? (1.0 / m_scale) : 1.0;
    const QRect clipPixels(
        static_cast<int>(std::floor(m_contentX * invScale)) - kCellSize,
        static_cast<int>(std::floor(m_contentY * invScale)) - kCellSize,
        static_cast<int>(std::ceil(width() * invScale)) + 2 * kCellSize,
        static_cast<int>(std::ceil(height() * invScale)) + 2 * kCellSize);

    renderer.paintMap(*painter, m_session->currentLayer(), state, options, &clipPixels);
    painter->restore();

    if (state.build.has_value()) {
        const QPointF first = QPointF(state.build->bounds.topLeft() - m_session->visibleBounds().topLeft()) * kCellSize * m_scale
            - QPointF(m_contentX, m_contentY);
        const qreal cell = kCellSize * m_scale;
        MapRenderer::paintRuler(*painter, Qt::Horizontal, QRectF(0, 0, width(), topInset()), first.x(), cell, *state.build, options.colors);
        MapRenderer::paintRuler(*painter, Qt::Vertical, QRectF(0, 0, leftInset(), height()), first.y(), cell, *state.build, options.colors);
        painter->fillRect(QRectF(0, 0, leftInset(), topInset()), options.colors.ruler);
    }
}
