#include "gui/TopologyScene.h"

#include <QGraphicsSceneMouseEvent>
#include <QSet>
#include <QTransform>

#include <memory>
#include <utility>

#include "core/Network.h"
#include "core/commands/CommandHistory.h"
#include "core/commands/DeviceCommands.h"
#include "gui/DeviceItem.h"
#include "gui/LinkItem.h"
#include "gui/PacketItem.h"

TopologyScene::TopologyScene(netsim::Network& network, netsim::CommandHistory& history, QObject* parent)
    : QGraphicsScene(parent), network_(network), history_(history)
{
}

void TopologyScene::setMode(Mode mode)
{
    mode_ = mode;
    pendingLinkStart_ = nullptr;
}

void TopologyScene::syncFromNetwork()
{
    // Keep the selection across the rebuild: clear() deletes the items, but the ids survive.
    QSet<int> selectedDevices;
    QSet<int> selectedLinks;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* device = dynamic_cast<DeviceItem*>(item))
            selectedDevices.insert(device->deviceId());
        else if (auto* link = dynamic_cast<LinkItem*>(item))
            selectedLinks.insert(link->linkId());
    }

    clear();   // deletes all items
    deviceItems_.clear();
    linkItems_.clear();
    packetItems_.clear();
    pendingLinkStart_ = nullptr;

    for (const auto& device : network_.devices()) {
        auto* item = new DeviceItem(device);
        addItem(item);
        item->setSelected(selectedDevices.contains(device->id()));
        deviceItems_.insert(device->id(), item);
    }
    for (const auto& link : network_.links()) {
        const auto a = link->deviceA();
        const auto b = link->deviceB();
        if (!a || !b || !deviceItems_.contains(a->id()) || !deviceItems_.contains(b->id()))
            continue;
        auto* item = new LinkItem(link->id(), deviceItems_.value(a->id()), deviceItems_.value(b->id()));
        addItem(item);
        item->setSelected(selectedLinks.contains(link->id()));
        linkItems_.insert(link->id(), item);
    }
}

DeviceItem* TopologyScene::deviceItem(int deviceId) const
{
    return deviceItems_.value(deviceId, nullptr);
}

void TopologyScene::moveDevice(int deviceId, QPointF from, QPointF to)
{
    // Called from the item's own mouse handler; the scene rebuild this triggers is deferred
    // to the event loop, so that item is still alive when the handler returns.
    history_.execute(std::make_unique<netsim::MoveDeviceCommand>(network_, deviceId, from.x(), from.y(), to.x(), to.y()));
}

void TopologyScene::requestEdit(int deviceId)
{
    emit editDeviceRequested(deviceId);
}

void TopologyScene::onPacketMoved(int packetId, int fromDeviceId, int toDeviceId, int kind)
{
    DeviceItem* from = deviceItem(fromDeviceId);
    DeviceItem* to = deviceItem(toDeviceId);
    if (!from || !to)
        return;

    PacketItem* packet = packetItems_.value(packetId, nullptr);
    if (!packet) {
        packet = new PacketItem(kind);
        addItem(packet);
        packetItems_.insert(packetId, packet);
    }
    packet->travel(from->pos(), to->pos(), packetTravelMs_);
}

void TopologyScene::clearPackets()
{
    for (PacketItem* packet : std::as_const(packetItems_)) {
        removeItem(packet);
        delete packet;
    }
    packetItems_.clear();
}

void TopologyScene::onPacketFinished(int packetId)
{
    if (PacketItem* packet = packetItems_.take(packetId)) {
        removeItem(packet);
        delete packet;
    }
}

void TopologyScene::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (mode_ == Mode::Select) {
        // One item at a time: without Ctrl, Qt's click selects only the clicked item.
        event->setModifiers(event->modifiers() & ~Qt::ControlModifier);
        QGraphicsScene::mousePressEvent(event);
        return;
    }

    auto* clicked = dynamic_cast<DeviceItem*>(itemAt(event->scenePos(), QTransform()));
    if (!clicked) {
        pendingLinkStart_ = nullptr;
        clearSelection();
        return;
    }
    if (!pendingLinkStart_) {   // first click: remember it
        pendingLinkStart_ = clicked;
        clearSelection();
        clicked->setSelected(true);
        return;
    }

    DeviceItem* start = pendingLinkStart_;
    pendingLinkStart_ = nullptr;
    if (clicked == start)
        return;

    // MainWindow does the rest: the ping goes to the simulator, the link to AddLinkCommand
    // (which applies the network rules and reports a refusal in the status bar).
    clearSelection();
    if (mode_ == Mode::Ping)
        emit pingRequested(start->deviceId(), clicked->deviceId());
    else
        emit linkRequested(start->deviceId(), clicked->deviceId());
}
