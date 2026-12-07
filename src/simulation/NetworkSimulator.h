#pragma once
#include <QObject>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/Network.h"
#include "core/Packet.h"

namespace netsim {

// Moves packets through the network on a background std::thread, one hop per tick.
//
// - Topology access: each tick runs inside network_.withLock(...) (Network's mutex).
// - Counters and the stop flag: std::atomic, read by the GUI without a lock.
// - GUI updates: only through the signals below. They are emitted from the worker
//   thread; Qt sees the receiver lives in the GUI thread and queues the call there.
//   Signal arguments are plain ints, so no qRegisterMetaType is needed.
//   Never touch a QGraphicsItem from run().
class NetworkSimulator : public QObject {
    Q_OBJECT

public:
    explicit NetworkSimulator(Network& network, QObject* parent = nullptr);
    ~NetworkSimulator() override;   // stops and joins the thread

    void start();
    void stop();
    bool isRunning() const { return running_; }
    void setTickMs(int ms) { tickMs_ = ms; }
    int tickMs() const { return tickMs_; }

    // Queue one packet from the GUI thread. The worker picks it up at its next tick.
    // Sources: Workstation, Server. Destinations: those plus Router (it answers to its own IP).
    // Hubs and switches have no address of their own, so they only pass packets on.
    // kind = EchoRequest is a ping: the destination answers with an EchoReply to the sender.
    void sendPacket(int fromDeviceId, int toDeviceId, PacketKind kind = PacketKind::Data);
    static bool canSend(DeviceType type);
    static bool canReceive(DeviceType type);

    // Safety limit: flooding around a loop of hubs/switches multiplies packets every tick
    // (a broadcast storm; real networks prevent it with the Spanning Tree Protocol).
    // Copies above this limit are dropped. TTL alone would also end it, but much later.
    static constexpr std::size_t kMaxInFlight = 300;

    std::uint64_t packetsSent() const { return sent_; }
    std::uint64_t packetsDelivered() const { return delivered_; }
    std::uint64_t packetsDropped() const { return dropped_; }

signals:
    void packetMoved(int packetId, int fromDeviceId, int toDeviceId, int kind);   // kind: int(PacketKind)
    void pingReplied(int requesterId, int responderId, int hops);   // the reply reached the pinging device
    void packetDelivered(int packetId, int deviceId);
    void packetDropped(int packetId, int deviceId);
    void statsChanged(qulonglong sent, qulonglong delivered, qulonglong dropped);

private:
    void run();    // the thread's loop
    void tick();   // one step of the simulation

    // What happened in a tick; collected under the lock, emitted as signals after it.
    struct Event {
        enum class Kind { Moved, Delivered, Dropped, PingReplied } kind;
        int packetId;
        int fromDeviceId;
        int toDeviceId;
        int extra = 0;   // Moved: int(PacketKind); PingReplied: hops round trip
    };
    void createPackets(const std::unordered_map<int, std::shared_ptr<NetworkDevice>>& byId);   // from requests_
    void launch(const NetworkDevice& from, const NetworkDevice& to, PacketKind kind,
                int hopsSoFar = 0);   // puts a new packet at `from`

    struct Request {
        int fromDeviceId;
        int toDeviceId;
        PacketKind kind;
    };

    Network& network_;
    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<int> tickMs_{400};
    std::atomic<std::uint64_t> sent_{0};
    std::atomic<std::uint64_t> delivered_{0};
    std::atomic<std::uint64_t> dropped_{0};
    // Written by the GUI thread (sendPacket), drained by the worker: its own small mutex,
    // separate from Network's, so sending never waits for a whole tick.
    std::mutex requestsMutex_;
    std::vector<Request> requests_;

    std::vector<Packet> inFlight_;   // only touched by the worker thread
    int nextPacketId_ = 1;           // only touched by the worker thread
    std::unordered_set<int> deliveredOrigins_;   // worker only: originals already counted as delivered
};

} // namespace netsim
