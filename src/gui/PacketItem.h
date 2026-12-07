#pragma once
#include <QGraphicsEllipseItem>
#include <QPointF>
#include <QVariantAnimation>

// A dot that travels along a link while the simulation runs.
class PacketItem : public QGraphicsEllipseItem {
public:
    explicit PacketItem(int kind);   // kind: int(netsim::PacketKind), picks the colour

    // Slide from `from` to `to` over `ms` milliseconds (one simulator tick).
    void travel(QPointF from, QPointF to, int ms);

private:
    QVariantAnimation animation_;   // a member, so it is destroyed (and stopped) with the item
};
