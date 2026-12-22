#pragma once

#include "MapRenderer.h"
#include "PlannerSession.h"

#include <QtQuick/QQuickPaintedItem>

class GridCanvasItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(PlannerSession* session READ session WRITE setSession NOTIFY sessionChanged)
    Q_PROPERTY(qreal contentScale READ contentScale WRITE setContentScale NOTIFY contentScaleChanged)
    Q_PROPERTY(qreal contentX READ contentX WRITE setContentX NOTIFY contentOffsetChanged)
    Q_PROPERTY(qreal contentY READ contentY WRITE setContentY NOTIFY contentOffsetChanged)
    Q_PROPERTY(qreal contentWidth READ contentWidth NOTIFY contentSizeChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentSizeChanged)

public:
    explicit GridCanvasItem(QQuickItem* parent = nullptr);

    PlannerSession* session() const;
    void setSession(PlannerSession* session);

    qreal contentScale() const;
    void setContentScale(qreal scale);
    qreal contentX() const;
    void setContentX(qreal x);
    qreal contentY() const;
    void setContentY(qreal y);
    qreal contentWidth() const;
    qreal contentHeight() const;

    Q_INVOKABLE void tapAt(qreal x, qreal y, int modifiers = 0);
    Q_INVOKABLE bool beginDragAt(qreal x, qreal y);
    Q_INVOKABLE void dragTo(qreal x, qreal y);
    Q_INVOKABLE void endDrag();
    Q_INVOKABLE void beginRectSelectionAt(qreal x, qreal y);
    Q_INVOKABLE void updateRectSelectionTo(qreal x, qreal y);
    Q_INVOKABLE void endRectSelection();
    Q_INVOKABLE void centerOnCart();
    Q_INVOKABLE QPointF mapToContent(qreal x, qreal y) const;

    void paint(QPainter* painter) override;

signals:
    void sessionChanged();
    void contentScaleChanged();
    void contentOffsetChanged();
    void contentSizeChanged();

private:
    QPoint cellAtViewPos(qreal x, qreal y) const;
    void refreshFromSession();
    void updateContentSize();
    void followCartIfNeeded();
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
};
