#include "gui/DeviceItem.h"

#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionGraphicsItem>

#include <sstream>
#include <utility>

#include "gui/LinkItem.h"
#include "gui/TopologyScene.h"

namespace {

constexpr qreal kWidth = 120;
constexpr qreal kHeight = 56;

QColor colorFor(netsim::DeviceType type)
{
    switch (type) {
    case netsim::DeviceType::Router:      return QColor(0xF4, 0xB4, 0x6A);
    case netsim::DeviceType::Switch:      return QColor(0x8E, 0xC5, 0xF0);
    case netsim::DeviceType::Hub:         return QColor(0xC9, 0xB6, 0xE8);
    case netsim::DeviceType::Server:      return QColor(0x9F, 0xD8, 0x9C);
    case netsim::DeviceType::Workstation: return QColor(0xEE, 0xEE, 0xEE);
    }
    return Qt::white;
}

} // namespace

DeviceItem::DeviceItem(const std::shared_ptr<netsim::NetworkDevice>& device)
    : device_(device), deviceId_(device->id())
{
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setPos(device->x(), device->y());
    // operator<< gives the one-line summary: "Router 'R1' 10.0.0.1 02:00:... Up (120, 80)".
    // The scene rebuilds every item after each command, so the tooltip stays current.
    std::ostringstream text;
    text << *device;
    setToolTip(QString::fromStdString(text.str()));
}

void DeviceItem::addLink(LinkItem* link)
{
    links_.append(link);
}

QRectF DeviceItem::boundingRect() const
{
    return {-kWidth / 2, -kHeight / 2, kWidth, kHeight};
}

void DeviceItem::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*)
{
    const auto device = device_.lock();
    if (!device)
        return;

    const bool selected = option->state & QStyle::State_Selected;
    const bool down = device->status() == netsim::DeviceStatus::Down;

    painter->setRenderHint(QPainter::Antialiasing);
    painter->setBrush(down ? QColor(Qt::lightGray) : colorFor(device->type()));
    painter->setPen(QPen(selected ? Qt::black : Qt::darkGray, selected ? 2.5 : 1.0));
    painter->drawRoundedRect(boundingRect().adjusted(1, 1, -1, -1), 8, 8);

    painter->setPen(Qt::black);
    const QString text = QString::fromStdString(device->name()) + QLatin1Char('\n')
                       + QString::fromStdString(device->ip());
    painter->drawText(boundingRect(), Qt::AlignCenter, text);
}

QVariant DeviceItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged) {
        for (LinkItem* link : std::as_const(links_))
            link->updatePosition();
    }
    return QGraphicsItem::itemChange(change, value);
}

void DeviceItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsItem::mousePressEvent(event);
    pressPos_ = pos();
}

void DeviceItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsItem::mouseReleaseEvent(event);
    auto* topology = dynamic_cast<TopologyScene*>(scene());
    if (topology && pos() != pressPos_)   // a click without a drag records nothing
        topology->moveDevice(deviceId_, pressPos_, pos());
}

void DeviceItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    if (auto* topology = dynamic_cast<TopologyScene*>(scene()))
        topology->requestEdit(deviceId_);
    QGraphicsItem::mouseDoubleClickEvent(event);
}
