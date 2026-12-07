#pragma once
#include <QGraphicsItem>
#include <QList>
#include <QPointF>

#include <memory>

#include "core/NetworkDevice.h"

class LinkItem;

// One device on the canvas. It only displays the model: weak_ptr, never an owner.
class DeviceItem : public QGraphicsItem {
public:
    explicit DeviceItem(const std::shared_ptr<netsim::NetworkDevice>& device);

    int deviceId() const { return deviceId_; }
    void addLink(LinkItem* link);   // LinkItem registers itself so it can follow drags

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;   // -> MoveDeviceCommand
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override; // -> properties dialog

private:
    std::weak_ptr<netsim::NetworkDevice> device_;
    int deviceId_;
    QList<LinkItem*> links_;
    QPointF pressPos_;   // where a drag started
};
