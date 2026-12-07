#pragma once
#include <QMainWindow>
#include <QPointF>

#include <memory>

#include "core/Network.h"
#include "core/commands/CommandHistory.h"
#include "persistence/Database.h"
#include "persistence/ProjectRepository.h"
#include "simulation/NetworkSimulator.h"

class QAction;
class QComboBox;
class QGraphicsView;
class QLabel;
class QLineEdit;
class QStringListModel;
class TopologyScene;

// Owns the model, the history, the database and the simulator, and wires them to the canvas.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void createActions();        // toolbar (no menus)
    void updateSearchCompletions();   // search box suggestions, sorted by device name
    void openDatabase();
    void updateActions();
    QPointF viewCenter() const;

    void addDevice(netsim::DeviceType type);
    void deleteSelected();
    void copySelected();
    void paste();
    void search();               // find_if by IP, then by MAC
    void applyTypeFilter();      // filterByType: hide the other device types
    void editDevice(int deviceId);
    void saveTopology();
    bool chooseSaveTarget();     // first save: ask project + topology name; false if cancelled
    void openTopology();
    void updateTitle();          // "project / topology - NetSim"
    void ping(int fromDeviceId, int toDeviceId);   // from the Ping tool's two clicks
    void connectDevices(int deviceA, int deviceB); // from the Connect tool's two clicks
    // Every edit goes through here: a command that breaks a network rule throws, isn't
    // recorded, and its reason is shown in the status bar.
    void execute(std::unique_ptr<netsim::Command> command);
    void clearPacketsLater();    // remove packet dots once the queued simulator signals are handled

    // Order matters: members are destroyed bottom-up, so simulator_ (declared after
    // network_) stops and joins its thread before the Network it reads is destroyed.
    netsim::Network network_;
    netsim::CommandHistory history_;
    netsim::Database database_;
    netsim::ProjectRepository repository_;
    std::unique_ptr<netsim::NetworkSimulator> simulator_;

    TopologyScene* scene_ = nullptr;   // Qt child of this window
    QGraphicsView* view_ = nullptr;
    QLineEdit* searchBox_ = nullptr;
    QStringListModel* searchModel_ = nullptr;
    QComboBox* typeFilter_ = nullptr;
    QLabel* statsLabel_ = nullptr;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QAction* startAction_ = nullptr;
    QAction* stopAction_ = nullptr;

    int copiedDeviceId_ = -1;
    int currentTopologyId_ = 0;   // 0 = not saved yet
    QString currentTopologyName_;
};
