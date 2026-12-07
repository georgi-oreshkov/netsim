#include "persistence/ProjectRepository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <memory>
#include <utility>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "core/DeviceFactory.h"

namespace netsim {

namespace {

// Every query goes through here, so a failure always becomes an exception with the
// driver's message instead of a bool someone forgets to check.
void exec(QSqlQuery& query)
{
    if (!query.exec())
        throw std::runtime_error("database error: " + query.lastError().text().toStdString());
}

void prepare(QSqlQuery& query, const QString& sql)
{
    if (!query.prepare(sql))
        throw std::runtime_error("database error: " + query.lastError().text().toStdString());
}

// RAII guard for a transaction: if the scope is left by an exception before commit(),
// the destructor rolls back. Same idea as std::scoped_lock for a mutex.
class Transaction {
public:
    explicit Transaction(QSqlDatabase db) : db_(std::move(db))
    {
        if (!db_.transaction())
            throw std::runtime_error("cannot start transaction: " + db_.lastError().text().toStdString());
    }
    ~Transaction()
    {
        if (!committed_)
            db_.rollback();
    }
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit()
    {
        if (!db_.commit())
            throw std::runtime_error("commit failed: " + db_.lastError().text().toStdString());
        committed_ = true;
    }

private:
    QSqlDatabase db_;
    bool committed_ = false;
};

} // namespace

ProjectRepository::ProjectRepository(Database& database) : database_(database) {}

int ProjectRepository::createProject(const QString& name)
{
    QSqlQuery query(database_.handle());
    // Placeholders (?) + addBindValue, never string concatenation: the driver passes the
    // value separately, so a name like  x'); DROP TABLE projects; --  is just a name.
    prepare(query, QStringLiteral("INSERT INTO projects(name) VALUES(?)"));
    query.addBindValue(name);
    exec(query);   // a duplicate name fails here (UNIQUE) and throws
    return query.lastInsertId().toInt();
}

QList<ProjectInfo> ProjectRepository::projects() const
{
    QSqlQuery query(database_.handle());
    prepare(query, QStringLiteral("SELECT id, name FROM projects ORDER BY name"));
    exec(query);
    QList<ProjectInfo> result;
    while (query.next())   // starts before the first row; next() moves to it
        result.append({query.value(0).toInt(), query.value(1).toString()});
    return result;
}

int ProjectRepository::createTopology(int projectId, const QString& name)
{
    QSqlQuery query(database_.handle());
    prepare(query, QStringLiteral("INSERT INTO topologies(project_id, name) VALUES(?, ?)"));
    query.addBindValue(projectId);
    query.addBindValue(name);
    exec(query);
    return query.lastInsertId().toInt();
}

QList<TopologyInfo> ProjectRepository::topologies(int projectId) const
{
    QSqlQuery query(database_.handle());
    prepare(query, QStringLiteral("SELECT id, project_id, name FROM topologies WHERE project_id = ? ORDER BY name"));
    query.addBindValue(projectId);
    exec(query);
    QList<TopologyInfo> result;
    while (query.next())
        result.append({query.value(0).toInt(), query.value(1).toInt(), query.value(2).toString()});
    return result;
}

void ProjectRepository::saveTopology(int topologyId, const Network& network)
{
    // Copies of the shared_ptrs, taken under Network's lock. The rest of the save works
    // on these copies, so the lock isn't held during the (slow) disk writes.
    const auto devices = network.devices();
    const auto links = network.links();

    QSqlDatabase db = database_.handle();
    Transaction transaction(db);   // all or nothing: a crash mid-save leaves the old version

    // 1. Remove the old version. Deleting the devices also deletes their links (cascade).
    QSqlQuery query(db);
    prepare(query, QStringLiteral("DELETE FROM devices WHERE topology_id = ?"));
    query.addBindValue(topologyId);
    exec(query);

    // 2. Devices first: the links' foreign keys point at these rows.
    //    One prepared statement, re-bound per row: parsed once, executed many times.
    prepare(query, QStringLiteral(
        "INSERT INTO devices(topology_id, device_id, type, name, ip, mac, status, x, y) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const auto& d : devices) {
        query.addBindValue(topologyId);
        query.addBindValue(d->id());
        query.addBindValue(QString::fromStdString(toString(d->type())));
        query.addBindValue(QString::fromStdString(d->name()));
        query.addBindValue(QString::fromStdString(d->ip()));
        query.addBindValue(QString::fromStdString(d->mac()));
        query.addBindValue(d->status() == DeviceStatus::Up ? 0 : 1);
        query.addBindValue(d->x());
        query.addBindValue(d->y());
        exec(query);
    }

    // 3. Links, stored as the ids of their two devices (device1_id, device2_id).
    prepare(query, QStringLiteral(
        "INSERT INTO links(topology_id, link_id, device1_id, device2_id) VALUES(?, ?, ?, ?)"));
    for (const auto& link : links) {
        const auto a = link->deviceA();
        const auto b = link->deviceB();
        if (!a || !b)
            continue;   // a dangling link (shouldn't happen) is not saved
        query.addBindValue(topologyId);
        query.addBindValue(link->id());
        query.addBindValue(a->id());
        query.addBindValue(b->id());
        exec(query);
    }

    prepare(query, QStringLiteral("UPDATE topologies SET updated_at = CURRENT_TIMESTAMP WHERE id = ?"));
    query.addBindValue(topologyId);
    exec(query);

    transaction.commit();
}

void ProjectRepository::loadTopology(int topologyId, Network& network) const
{
    // Build everything in local variables first, and touch `network` only at the end.
    // If a row is bad (makeDevice throws on an invalid IP, say), the open topology is
    // left exactly as it was.
    std::vector<std::shared_ptr<NetworkDevice>> devices;
    std::unordered_map<int, std::shared_ptr<NetworkDevice>> byId;   // device_id -> device, for the links
    std::vector<std::shared_ptr<Link>> links;

    QSqlQuery query(database_.handle());
    prepare(query, QStringLiteral(
        "SELECT device_id, type, name, ip, mac, status, x, y FROM devices "
        "WHERE topology_id = ? ORDER BY device_id"));
    query.addBindValue(topologyId);
    exec(query);
    while (query.next()) {
        // The factory picks the right subclass from the type text (Router, Switch, ...).
        std::shared_ptr<NetworkDevice> device = makeDevice(
            deviceTypeFromString(query.value(1).toString().toStdString()),
            query.value(0).toInt(),
            query.value(2).toString().toStdString(),
            query.value(3).toString().toStdString(),
            query.value(4).toString().toStdString(),
            query.value(6).toDouble(),
            query.value(7).toDouble());
        device->setStatus(query.value(5).toInt() == 0 ? DeviceStatus::Up : DeviceStatus::Down);
        byId[device->id()] = device;
        devices.push_back(std::move(device));
    }

    prepare(query, QStringLiteral(
        "SELECT link_id, device1_id, device2_id FROM links WHERE topology_id = ? ORDER BY link_id"));
    query.addBindValue(topologyId);
    exec(query);
    while (query.next()) {
        const auto a = byId.find(query.value(1).toInt());
        const auto b = byId.find(query.value(2).toInt());
        if (a == byId.end() || b == byId.end())
            throw std::runtime_error("link refers to a missing device");   // the FKs should prevent this
        links.push_back(std::make_shared<Link>(query.value(0).toInt(), a->second, b->second));
    }

    // Everything was read and is valid: now replace the model's contents.
    // addDevice/addLink also move the next-id counters past the loaded ids.
    network.clear();
    for (auto& d : devices)
        network.addDevice(std::move(d));
    for (auto& l : links)
        network.addLink(std::move(l));
}

} // namespace netsim
