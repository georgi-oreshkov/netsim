#pragma once
#include <QGraphicsLineItem>

class DeviceItem;

// The line drawn between two DeviceItems. Follows them when they move.
class LinkItem : public QGraphicsLineItem {
public:
    LinkItem(int linkId, DeviceItem* a, DeviceItem* b);

    int linkId() const { return linkId_; }
    DeviceItem* deviceA() const { return a_; }
    DeviceItem* deviceB() const { return b_; }
    void updatePosition();

private:
    int linkId_;
    DeviceItem* a_;
    DeviceItem* b_;
};
