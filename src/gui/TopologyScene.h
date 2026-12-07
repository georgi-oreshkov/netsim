#pragma once
#include <QGraphicsScene>
#include <QHash>
#include <QPointF>

namespace netsim {
class Network;
class CommandHistory;
}
class DeviceItem;
class LinkItem;
class PacketItem;

// The canvas. Draws the Network and turns mouse actions into commands.
// The model is the source of truth: after any command the scene is rebuilt from it.
class TopologyScene : public QGraphicsScene {
    Q_OBJECT

public:
    enum class Mode { Select, Connect, Ping };   // Connect and Ping: click two devices

    TopologyScene(netsim::Network& network, netsim::CommandHistory& history, QObject* parent = nullptr);

    void setMode(Mode mode);
    void setPacketTravelMs(int ms) { packetTravelMs_ = ms; }   // = the simulator's tick

    void syncFromNetwork();   // delete every item and recreate them from the model
    DeviceItem* deviceItem(int deviceId) const;

    void moveDevice(int deviceId, QPointF from, QPointF to);   // DeviceItem, after a drag
    void requestEdit(int deviceId);                             // DeviceItem, on double click

signals:
    void editDeviceRequested(int deviceId);
    void pingRequested(int fromDeviceId, int toDeviceId);   // Ping mode: first click, second click
    void linkRequested(int deviceA, int deviceB);           // Connect mode: first click, second click

public slots:
    void onPacketMoved(int packetId, int fromDeviceId, int toDeviceId, int kind);
    void onPacketFinished(int packetId);   // delivered or dropped
    void clearPackets();                   // after the simulation stops

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;   // single selection; Connect and Ping modes

private:
    netsim::Network& network_;
    netsim::CommandHistory& history_;
    Mode mode_ = Mode::Select;
    QHash<int, DeviceItem*> deviceItems_;
    QHash<int, LinkItem*> linkItems_;
    QHash<int, PacketItem*> packetItems_;
    DeviceItem* pendingLinkStart_ = nullptr;   // first click in Connect or Ping mode
    int packetTravelMs_ = 400;
};
