#include "gui/LinkItem.h"

#include <QPen>

#include "gui/DeviceItem.h"

LinkItem::LinkItem(int linkId, DeviceItem* a, DeviceItem* b)
    : linkId_(linkId), a_(a), b_(b)
{
    setPen(QPen(Qt::darkGray, 3));
    setZValue(-1);   // under the devices
    setFlag(ItemIsSelectable);
    a_->addLink(this);
    b_->addLink(this);
    updatePosition();
}

void LinkItem::updatePosition()
{
    setLine(QLineF(a_->pos(), b_->pos()));
}
