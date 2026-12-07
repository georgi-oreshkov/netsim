#pragma once
#include <QList>
#include <QString>

#include "core/Network.h"
#include "persistence/Database.h"

namespace netsim {

struct ProjectInfo {
    int id = 0;
    QString name;
};

struct TopologyInfo {
    int id = 0;
    int projectId = 0;
    QString name;
};

// Maps Network <-> SQLite rows. The rest of the app never sees SQL.
// Errors: throw std::runtime_error with lastError().text().
class ProjectRepository {
public:
    explicit ProjectRepository(Database& database);

    int createProject(const QString& name);   // returns the new id
    QList<ProjectInfo> projects() const;

    int createTopology(int projectId, const QString& name);
    QList<TopologyInfo> topologies(int projectId) const;

    // One transaction: delete this topology's devices + links, insert the current ones,
    // update updated_at. Devices before links (the links' foreign keys need them).
    void saveTopology(int topologyId, const Network& network);

    // Reads every row into local objects first (makeDevice per device row, a Link per link
    // row, both ends looked up by device_id); only if all of that works is `network`
    // cleared and filled. On an exception the open topology is unchanged.
    void loadTopology(int topologyId, Network& network) const;

private:
    Database& database_;
};

} // namespace netsim
