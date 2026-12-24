#include "GridCanvasItem.h"

#include "AppConstants.h"

#include <QtGui/QPainter>

#include <algorithm>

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
        connect(m_session, &PlannerSession::cartMoved, this, [this](int, int, int) {
            followCartIfNeeded();
            update();
        });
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
    emit sessionChanged();
    refreshFromSession();
}

qreal GridCanvasItem::contentScale() const
{
    return m_scale;
}

void GridCanvasItem::setContentScale(qreal scale)
{
    scale = std::clamp(scale, 0.35, 4.0);
    if (qFuzzyCompare(m_scale, scale)) {
        return;
    }
    m_scale = scale;
    emit contentScaleChanged();
    update();
}

qreal GridCanvasItem::contentX() const
{
    return m_contentX;
}

void GridCanvasItem::setContentX(qreal x)
{
    setContentOffset(x, m_contentY, true);
}

qreal GridCanvasItem::contentY() const
{
    return m_contentY;
}

void GridCanvasItem::setContentY(qreal y)
{
    setContentOffset(m_contentX, y, true);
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
    const QPointF content = mapToContent(x, y);
    return m_session->cellAtPixel(static_cast<int>(content.x()), static_cast<int>(content.y()));
}

void GridCanvasItem::tapAt(qreal x, qreal y, int modifiers)
{
    if (!m_session) {
        return;
    }
    const QPoint cell = cellAtViewPos(x, y);
    m_session->handleCellClicked(cell.x(), cell.y(), modifiers);
}

bool GridCanvasItem::beginDragAt(qreal x, qreal y)
{
    if (!m_session || m_session->selectedTool().has_value()) {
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
    m_session->model().setPinnedBounds(m_session->visibleBounds());
    return true;
}

void GridCanvasItem::dragTo(qreal x, qreal y)
{
    if (!m_session || m_dragItemId == 0) {
        return;
    }
    // The map does not grow during a drag, so the item stops at its edge.
    const QRect bounds = m_session->visibleBounds();
    QPoint cell = cellAtViewPos(x, y);
    cell.setX(std::clamp(cell.x(), bounds.left(), bounds.right()));
    cell.setY(std::clamp(cell.y(), bounds.top(), bounds.bottom()));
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
    if (!m_session || m_dragItemId == 0) {
        m_dragItemId = 0;
        return;
    }
    m_dragItemId = 0;
    const QPoint pinnedOrigin = m_session->visibleBounds().topLeft();
    m_session->model().setPinnedBounds({});
    const QPoint shift = pinnedOrigin - m_session->visibleBounds().topLeft();
    // Keep the dropped item where the finger left it.
    setContentOffset(m_contentX + shift.x() * kCellSize * m_scale,
                     m_contentY + shift.y() * kCellSize * m_scale, true);
    refreshFromSession();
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
    update();
}

void GridCanvasItem::paint(QPainter* painter)
{
    if (!m_session || !painter) {
        return;
    }

    painter->setRenderHint(QPainter::Antialiasing, !m_playing);
    painter->fillRect(boundingRect(), QColor("#f7f7f2"));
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

    MapRenderOptions options;
    options.showTriggerCounts = state.showTriggerCountOverlay && !m_playing;
    options.showLaserHighlights = !m_playing;
    options.showSelection = !m_playing;
    options.showSelectionRectangle = !m_playing;
    // The warning panel is expensive and of little use during mobile playback.
    options.showWarnings = !m_playing;
    options.showMapNorth = !m_playing;

    const qreal invScale = m_scale > 0.0 ? (1.0 / m_scale) : 1.0;
    const QRect clipPixels(
        static_cast<int>(std::floor(m_contentX * invScale)) - kCellSize,
        static_cast<int>(std::floor(m_contentY * invScale)) - kCellSize,
        static_cast<int>(std::ceil(width() * invScale)) + 2 * kCellSize,
        static_cast<int>(std::ceil(height() * invScale)) + 2 * kCellSize);

    renderer.paintMap(*painter, m_session->currentLayer(), state, options, &clipPixels);
    painter->restore();
}
