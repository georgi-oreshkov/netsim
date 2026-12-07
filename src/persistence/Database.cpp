#include "persistence/Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

#include <stdexcept>
#include <utility>

namespace netsim {

Database::Database(QString filePath) : filePath_(std::move(filePath)) {}

Database::~Database()
{
    if (!QSqlDatabase::contains(connectionName_))
        return;
    {
        QSqlDatabase db = QSqlDatabase::database(connectionName_, false);
        db.close();
    }   // the handle must be gone before removeDatabase()
    QSqlDatabase::removeDatabase(connectionName_);
}

void Database::open()
{
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName_);
    db.setDatabaseName(filePath_);
    if (!db.open())
        throw std::runtime_error("cannot open database: " + db.lastError().text().toStdString());

    QSqlQuery query(db);
    query.exec(QStringLiteral("PRAGMA foreign_keys = ON"));   // SQLite has them off by default
}

void Database::createSchema()
{
    const QStringList statements = {
        QStringLiteral(R"(CREATE TABLE IF NOT EXISTS projects (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            name       TEXT NOT NULL UNIQUE,
            created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP))"),

        QStringLiteral(R"(CREATE TABLE IF NOT EXISTS topologies (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
            name       TEXT NOT NULL,
            updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
            UNIQUE (project_id, name)))"),

        QStringLiteral(R"(CREATE TABLE IF NOT EXISTS devices (
            topology_id INTEGER NOT NULL REFERENCES topologies(id) ON DELETE CASCADE,
            device_id   INTEGER NOT NULL,
            type        TEXT NOT NULL CHECK (type IN ('Router','Switch','Hub','Server','Workstation')),
            name        TEXT NOT NULL,
            ip          TEXT NOT NULL,
            mac         TEXT NOT NULL,
            status      INTEGER NOT NULL DEFAULT 0,
            x           REAL NOT NULL,
            y           REAL NOT NULL,
            PRIMARY KEY (topology_id, device_id)))"),

        QStringLiteral(R"(CREATE TABLE IF NOT EXISTS links (
            topology_id INTEGER NOT NULL REFERENCES topologies(id) ON DELETE CASCADE,
            link_id     INTEGER NOT NULL,
            device1_id  INTEGER NOT NULL,
            device2_id  INTEGER NOT NULL,
            PRIMARY KEY (topology_id, link_id),
            FOREIGN KEY (topology_id, device1_id) REFERENCES devices(topology_id, device_id) ON DELETE CASCADE,
            FOREIGN KEY (topology_id, device2_id) REFERENCES devices(topology_id, device_id) ON DELETE CASCADE,
            CHECK (device1_id <> device2_id)))"),
    };

    QSqlQuery query(handle());
    for (const QString& sql : statements) {
        if (!query.exec(sql))
            throw std::runtime_error("schema error: " + query.lastError().text().toStdString());
    }
}

QSqlDatabase Database::handle() const
{
    return QSqlDatabase::database(connectionName_);
}

} // namespace netsim
