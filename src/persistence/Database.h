#pragma once
#include <QSqlDatabase>
#include <QString>

namespace netsim {

// Opens the SQLite file and creates the tables. The schema is described in the vault
// index note. Only the persistence layer includes Qt SQL headers.
class Database {
public:
    explicit Database(QString filePath);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void open();           // throws std::runtime_error with the driver's message
    void createSchema();   // CREATE TABLE IF NOT EXISTS ...
    QSqlDatabase handle() const;
    const QString& filePath() const { return filePath_; }

private:
    QString filePath_;
    QString connectionName_ = QStringLiteral("netsim");
};

} // namespace netsim
