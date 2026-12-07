#include "gui/PacketItem.h"

#include <QBrush>
#include <QPen>

#include "core/Packet.h"

PacketItem::PacketItem(int kind)
{
    setRect(-6, -6, 12, 12);
    switch (static_cast<netsim::PacketKind>(kind)) {
    case netsim::PacketKind::Data:        setBrush(QColor(0xE8, 0x5D, 0x24)); break;   // orange
    case netsim::PacketKind::EchoRequest: setBrush(QColor(0x25, 0x63, 0xEB)); break;   // blue: ping
    case netsim::PacketKind::EchoReply:   setBrush(QColor(0x16, 0xA3, 0x4A)); break;   // green: reply
    }
    setPen(Qt::NoPen);
    setZValue(1);   // above devices and links

    // The animation only produces values between start and end; each new value moves the dot.
    // Capturing `this` is safe: animation_ is a member and dies with the item.
    QObject::connect(&animation_, &QVariantAnimation::valueChanged, [this](const QVariant& value) {
        setPos(value.toPointF());
    });
}

void PacketItem::travel(QPointF from, QPointF to, int ms)
{
    animation_.stop();
    animation_.setStartValue(from);
    animation_.setEndValue(to);
    animation_.setDuration(ms);
    animation_.start();
}
