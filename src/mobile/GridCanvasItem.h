// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "MapRenderer.h"
#include "PlannerSession.h"

#include <QtQuick/QQuickPaintedItem>

#include <optional>

class GridCanvasItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(PlannerSession* session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(qreal contentScale READ contentScale NOTIFY contentScaleChanged)
    Q_PROPERTY(qreal contentX READ contentX NOTIFY contentOffsetChanged)
    Q_PROPERTY(qreal contentY READ contentY NOTIFY contentOffsetChanged)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged)
    // Space covered by controls floating over the map, kept clear by fitToView().
    Q_PROPERTY(qreal rightInset MEMBER m_rightInset NOTIFY insetsChanged)
    Q_PROPERTY(qreal bottomInset MEMBER m_bottomInset NOTIFY insetsChanged)
    // Space covered by the rulers of build mode, drawn by the map itself.
    Q_PROPERTY(qreal topInset READ topInset NOTIFY rulersChanged)
    Q_PROPERTY(qreal leftInset READ leftInset NOTIFY rulersChanged)
    Q_PROPERTY(qreal contentWidth READ contentWidth NOTIFY contentSizeChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentSizeChanged)

public:
    explicit GridCanvasItem(QQuickItem* parent = nullptr);

    PlannerSession* session() const;
    void setSession(PlannerSession* session);

    qreal contentScale() const;
    qreal contentX() const;
    qreal contentY() const;
    bool darkMode() const;
    void setDarkMode(bool dark);
    qreal topInset() const;
    qreal leftInset() const;
    qreal contentWidth() const;
    qreal contentHeight() const;

    Q_INVOKABLE void tapAt(qreal x, qreal y, int modifiers = 0);
    Q_INVOKABLE bool beginDragAt(qreal x, qreal y);
    Q_INVOKABLE void dragTo(qreal x, qreal y);
    Q_INVOKABLE void endDrag();
    Q_INVOKABLE void beginRectSelectionAt(qreal x, qreal y);
    Q_INVOKABLE void updateRectSelectionTo(qreal x, qreal y);
    Q_INVOKABLE void endRectSelection();
    Q_INVOKABLE void panBy(qreal dx, qreal dy);
    // Zooms keeping the map point under (x, y) in place.
    Q_INVOKABLE void zoomAt(qreal x, qreal y, qreal scale);
    // Shows the whole track of the current layer, as large as fits.
    Q_INVOKABLE void fitToView();
    Q_INVOKABLE void centerOnCart();
    // Brings a cell of the current layer into view, large enough to be recognized.
    void showCell(const QPoint& cell);
    Q_INVOKABLE QPointF mapToContent(qreal x, qreal y) const;

    void paint(QPainter* painter) override;

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

signals:
    void sessionChanged();
    void contentScaleChanged();
    void contentOffsetChanged();
    void contentSizeChanged();
    void darkModeChanged();
    void insetsChanged();
    void rulersChanged();

private:
    QPoint cellAtViewPos(qreal x, qreal y) const;
    void refreshFromSession();
    void updateContentSize();
    void followCartIfNeeded();
    QPointF boundedOffset(qreal x, qreal y) const;
    void setContentOffset(qreal x, qreal y, bool emitSignal);

    PlannerSession* m_session = nullptr;
    qreal m_scale = 1.0;
    qreal m_contentX = 0.0;
    qreal m_contentY = 0.0;
    qreal m_contentWidth = 1.0;
    qreal m_contentHeight = 1.0;
    int m_dragItemId = 0;
    QPoint m_dragLastCell;
    QPoint m_dragAnchorOffset;
    bool m_rectSelecting = false;
    QPoint m_rectStart;
    QPoint m_rectEnd;
    bool m_playing = false;
    bool m_darkMode = false;
    bool m_viewReady = false;
    qreal m_rightInset = 0.0;
    qreal m_bottomInset = 0.0;
    std::optional<QPoint> m_origin; // cell drawn at the content origin
};
