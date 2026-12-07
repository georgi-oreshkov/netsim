// Tests for the persistence layer: a real SQLite file in a temporary directory.
// Run: ctest --test-dir build --output-on-failure
#include <QCoreApplication>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QVariant>

#include <cassert>
#include <iostream>
#include <stdexcept>

#include "core/DeviceFactory.h"
#include "core/Network.h"
#include "persistence/Database.h"
#include "persistence/ProjectRepository.h"

using namespace netsim;

template <typename F>
static bool throws(F f)
{
    try {
        f();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

static int rowCount(Database& db, const QString& table)
{
    QSqlQuery q(db.handle());
    q.exec(QStringLiteral("SELECT COUNT(*) FROM ") + table);
    q.next();
    return q.value(0).toInt();
}

static void fill(Network& net)
{
    std::shared_ptr<NetworkDevice> r = makeDevice(DeviceType::Router, 1, "R1", "10.0.0.1", "02:00:00:00:00:01", 10, 20);
    std::shared_ptr<NetworkDevice> s = makeDevice(DeviceType::Switch, 2, "SW", "10.0.0.2", "02:00:00:00:00:02", 30, 40);
    std::shared_ptr<NetworkDevice> pc = makeDevice(DeviceType::Workstation, 5, "PC", "10.0.0.5", "02:00:00:00:00:05", 50, 60);
    pc->setStatus(DeviceStatus::Down);
    net.addDevice(r);
    net.addDevice(s);
    net.addDevice(pc);
    net.addLink(std::make_shared<Link>(1, r, s));
    net.addLink(std::make_shared<Link>(7, s, pc));
}

static void projectsAndTopologies(ProjectRepository& repo)
{
    const int p = repo.createProject("Lab");
    assert(p > 0);
    assert(throws([&] { repo.createProject("Lab"); }));   // UNIQUE name
    assert(repo.projects().size() == 1);

    const int t = repo.createTopology(p, "Main");
    assert(t > 0 && repo.topologies(p).size() == 1);
    assert(throws([&] { repo.createTopology(p, "Main"); }));   // UNIQUE (project, name)
}

static void roundTrip(Database& db, ProjectRepository& repo)
{
    const int p = repo.createProject("RoundTrip");
    const int t = repo.createTopology(p, "T");

    Network original;
    fill(original);
    repo.saveTopology(t, original);
    repo.saveTopology(t, original);   // saving again replaces, doesn't duplicate
    assert(rowCount(db, "devices") == 3 && rowCount(db, "links") == 2);

    Network loaded;
    loaded.addDevice(makeDevice(DeviceType::Hub, 99, "old", "10.9.9.9", "02:00:00:00:00:99"));
    repo.loadTopology(t, loaded);
    assert(loaded.devices().size() == 3);   // the old content was replaced
    assert(loaded.links().size() == 2);

    auto pc = loaded.findById(5);
    assert(pc && pc->type() == DeviceType::Workstation && pc->name() == "PC");
    assert(pc->ip() == "10.0.0.5" && pc->status() == DeviceStatus::Down);
    assert(loaded.hasLinkBetween(2, 5));
    // new ids continue after the loaded ones
    assert(loaded.nextDeviceId() == 6);
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);   // Qt needs it to find the SQLite driver plugin
    QTemporaryDir dir;
    assert(dir.isValid());
    {
        Database db(dir.filePath("test.sqlite"));
        db.open();
        db.createSchema();
        ProjectRepository repo(db);

        projectsAndTopologies(repo);
        roundTrip(db, repo);
    }
    std::cout << "persistence tests passed\n";
    return 0;
}
