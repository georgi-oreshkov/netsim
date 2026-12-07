#include "gui/MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QGraphicsView>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStringListModel>
#include <QTimer>
#include <QToolBar>

#include <algorithm>
#include <format>
#include <unordered_set>

#include "core/DeviceFactory.h"
#include "core/commands/DeviceCommands.h"
#include "core/commands/LinkCommands.h"
#include "gui/DeviceItem.h"
#include "gui/DevicePropertiesDialog.h"
#include "gui/LinkItem.h"
#include "gui/TopologyScene.h"

namespace {

constexpr netsim::DeviceType kAllTypes[] = {netsim::DeviceType::Router, netsim::DeviceType::Switch,
                                            netsim::DeviceType::Hub, netsim::DeviceType::Server,
                                            netsim::DeviceType::Workstation};

QString databasePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/netsim.sqlite");
}

// Defaults for a new device; editable in the properties dialog.
std::string ipFor(int n) { return std::format("10.0.{}.{}", n / 254, n % 254 + 1); }
std::string macFor(int n) { return std::format("02:00:00:00:{:02X}:{:02X}", (n >> 8) & 0xFF, n & 0xFF); }

// The id's own address, unless another device was edited onto it: then the next free one,
// so adding a device never breaks the unique-address rule.
std::string freeIp(const netsim::Network& network, int id)
{
    while (network.findByIp(ipFor(id)))
        ++id;
    return ipFor(id);
}
std::string freeMac(const netsim::Network& network, int id)
{
    while (network.findByMac(macFor(id)))
        ++id;
    return macFor(id);
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      database_(databasePath()),
      repository_(database_),
      simulator_(std::make_unique<netsim::NetworkSimulator>(network_))
{
    setWindowTitle(tr("NetSim: network topology editor"));

    scene_ = new TopologyScene(network_, history_, this);
    scene_->setSceneRect(-2000, -2000, 4000, 4000);
    view_ = new QGraphicsView(scene_, this);
    view_->setRenderHint(QPainter::Antialiasing);
    setCentralWidget(view_);

    statsLabel_ = new QLabel(tr("Packets: sent 0, delivered 0, dropped 0"), this);
    statusBar()->addPermanentWidget(statsLabel_);

    createActions();

    // Rebuild the canvas after every command. Deferred to the event loop because a command
    // can start inside an item's mouse handler, and rebuilding deletes that item.
    history_.onChanged = [this] {
        QTimer::singleShot(0, scene_, [this] {
            scene_->syncFromNetwork();
            applyTypeFilter();
            updateSearchCompletions();
        });
        updateActions();
    };

    connect(scene_, &TopologyScene::editDeviceRequested, this, &MainWindow::editDevice);
    connect(scene_, &TopologyScene::pingRequested, this, &MainWindow::ping);
    connect(scene_, &TopologyScene::linkRequested, this, &MainWindow::connectDevices);

    // Emitted from the simulator thread; Qt queues them into the GUI thread.
    scene_->setPacketTravelMs(simulator_->tickMs());   // a dot crosses a link in exactly one tick
    connect(simulator_.get(), &netsim::NetworkSimulator::packetMoved, scene_, &TopologyScene::onPacketMoved);
    connect(simulator_.get(), &netsim::NetworkSimulator::packetDelivered, scene_, &TopologyScene::onPacketFinished);
    connect(simulator_.get(), &netsim::NetworkSimulator::packetDropped, scene_, &TopologyScene::onPacketFinished);
    connect(simulator_.get(), &netsim::NetworkSimulator::pingReplied, this,
            [this](int requesterId, int responderId, int hops) {
                const auto requester = network_.findById(requesterId);
                const auto responder = network_.findById(responderId);
                if (!requester || !responder)
                    return;
                statusBar()->showMessage(tr("Reply from %1 (%2) to %3: %4 hops round trip")
                                             .arg(QString::fromStdString(responder->name()),
                                                  QString::fromStdString(responder->ip()),
                                                  QString::fromStdString(requester->name()))
                                             .arg(hops),
                                         6000);
            });
    connect(simulator_.get(), &netsim::NetworkSimulator::statsChanged, this,
            [this](qulonglong sent, qulonglong delivered, qulonglong dropped) {
                statsLabel_->setText(tr("Packets: sent %1, delivered %2, dropped %3")
                                         .arg(sent).arg(delivered).arg(dropped));
            });

    openDatabase();
    updateActions();
}

MainWindow::~MainWindow() = default;

void MainWindow::createActions()
{
    // Every command is one QAction on the toolbar (no menus). Shortcuts work because the
    // actions are in a toolbar of this window.
    const auto makeAction = [this](const QString& text, const QKeySequence& shortcut = {}) {
        auto* action = new QAction(text, this);
        action->setShortcut(shortcut);
        return action;
    };

    QAction* openAction = makeAction(tr("&Open..."), QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::openTopology);
    QAction* saveAction = makeAction(tr("&Save"), QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, &MainWindow::saveTopology);

    undoAction_ = makeAction(tr("&Undo"), QKeySequence::Undo);
    connect(undoAction_, &QAction::triggered, this, [this] { history_.undo(); });
    redoAction_ = makeAction(tr("&Redo"), QKeySequence::Redo);
    connect(redoAction_, &QAction::triggered, this, [this] { history_.redo(); });
    QAction* copyAction = makeAction(tr("&Copy"), QKeySequence::Copy);
    connect(copyAction, &QAction::triggered, this, &MainWindow::copySelected);
    QAction* pasteAction = makeAction(tr("&Paste"), QKeySequence::Paste);
    connect(pasteAction, &QAction::triggered, this, &MainWindow::paste);
    QAction* deleteAction = makeAction(tr("&Delete"), QKeySequence::Delete);
    connect(deleteAction, &QAction::triggered, this, &MainWindow::deleteSelected);

    startAction_ = makeAction(tr("&Start"));
    connect(startAction_, &QAction::triggered, this, [this] {
        simulator_->start();
        statusBar()->showMessage(tr("Simulation running: use the Ping tool to send a packet."), 5000);
        updateActions();
    });
    stopAction_ = makeAction(tr("S&top"));
    connect(stopAction_, &QAction::triggered, this, [this] {
        simulator_->stop();
        clearPacketsLater();
        updateActions();
    });

    // Connect and Ping are tools: at most one is on (ExclusiveOptional allows none = Select).
    QAction* connectAction = makeAction(tr("&Connect"));
    connectAction->setCheckable(true);
    connectAction->setToolTip(tr("Click two devices to link them"));
    QAction* pingAction = makeAction(tr("&Ping"));
    pingAction->setCheckable(true);
    pingAction->setToolTip(tr("Click the sender, then the receiver: it answers with a reply"));
    auto* tools = new QActionGroup(this);
    tools->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    tools->addAction(connectAction);
    tools->addAction(pingAction);
    // Both toggles go to one handler that reads the final state, so the order in which
    // Qt unchecks the old tool and checks the new one doesn't matter.
    const auto updateMode = [this, connectAction, pingAction] {
        const auto mode = connectAction->isChecked() ? TopologyScene::Mode::Connect
                        : pingAction->isChecked()    ? TopologyScene::Mode::Ping
                                                     : TopologyScene::Mode::Select;
        scene_->setMode(mode);
        if (mode == TopologyScene::Mode::Ping)
            statusBar()->showMessage(tr("Ping: click the sender, then the receiver."), 5000);
    };
    connect(connectAction, &QAction::toggled, this, updateMode);
    connect(pingAction, &QAction::toggled, this, updateMode);

    // Toolbar: open/save | device palette | tools | edit | undo/redo | start/stop | search and filter.
    QToolBar* bar = addToolBar(tr("Main"));
    bar->setMovable(false);
    bar->addActions({openAction, saveAction});
    bar->addSeparator();
    for (netsim::DeviceType type : kAllTypes) {
        QAction* action = bar->addAction(QString::fromStdString(netsim::toString(type)));
        action->setToolTip(tr("Add a %1").arg(action->text()));
        connect(action, &QAction::triggered, this, [this, type] { addDevice(type); });
    }
    bar->addSeparator();
    bar->addActions({connectAction, pingAction});
    bar->addSeparator();
    bar->addActions({copyAction, pasteAction, deleteAction});
    bar->addSeparator();
    bar->addActions({undoAction_, redoAction_});
    bar->addSeparator();
    bar->addActions({startAction_, stopAction_});
    bar->addSeparator();

    searchBox_ = new QLineEdit(bar);
    searchBox_->setPlaceholderText(tr("Find by IP or MAC"));
    searchBox_->setClearButtonEnabled(true);
    searchBox_->setMaximumWidth(220);
    bar->addWidget(searchBox_);
    connect(searchBox_, &QLineEdit::returnPressed, this, &MainWindow::search);

    // Suggestions while typing, filled by updateSearchCompletions() after every change.
    searchModel_ = new QStringListModel(this);
    auto* completer = new QCompleter(searchModel_, searchBox_);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    searchBox_->setCompleter(completer);
    connect(completer, qOverload<const QString&>(&QCompleter::activated), this, [this](const QString& text) {
        searchBox_->setText(text);
        search();
    });

    typeFilter_ = new QComboBox(bar);
    typeFilter_->addItem(tr("All types"));
    for (netsim::DeviceType type : kAllTypes)
        typeFilter_->addItem(QString::fromStdString(netsim::toString(type)));
    bar->addWidget(typeFilter_);
    connect(typeFilter_, &QComboBox::currentIndexChanged, this, &MainWindow::applyTypeFilter);
}

void MainWindow::updateSearchCompletions()
{
    // sortedByName() is std::sort with a lambda: the suggestions come grouped per device,
    // in name order, IP first, then MAC.
    QStringList entries;
    for (const auto& device : network_.sortedByName())
        entries << QString::fromStdString(device->ip()) << QString::fromStdString(device->mac());
    searchModel_->setStringList(entries);
}

void MainWindow::openDatabase()
{
    try {
        database_.open();
        database_.createSchema();
        statusBar()->showMessage(tr("Database: %1").arg(database_.filePath()), 5000);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Database"), QString::fromUtf8(e.what()));
    }
}

void MainWindow::updateActions()
{
    undoAction_->setEnabled(history_.canUndo());
    undoAction_->setText(history_.canUndo() ? tr("Undo %1").arg(QString::fromStdString(history_.undoText())) : tr("Undo"));
    redoAction_->setEnabled(history_.canRedo());
    redoAction_->setText(history_.canRedo() ? tr("Redo %1").arg(QString::fromStdString(history_.redoText())) : tr("Redo"));
    startAction_->setEnabled(!simulator_->isRunning());
    stopAction_->setEnabled(simulator_->isRunning());
}

QPointF MainWindow::viewCenter() const
{
    return view_->mapToScene(view_->viewport()->rect().center());
}

void MainWindow::addDevice(netsim::DeviceType type)
{
    const int id = network_.nextDeviceId();
    const QPointF pos = viewCenter();
    execute(std::make_unique<netsim::AddDeviceCommand>(
        network_, netsim::makeDevice(type, id, netsim::toString(type) + std::to_string(id),
                                     freeIp(network_, id), freeMac(network_, id), pos.x(), pos.y())));
}

void MainWindow::execute(std::unique_ptr<netsim::Command> command)
{
    try {
        history_.execute(std::move(command));
    } catch (const std::exception& e) {
        statusBar()->showMessage(QString::fromUtf8(e.what()), 6000);
    }
}

void MainWindow::connectDevices(int deviceA, int deviceB)
{
    const auto a = network_.findById(deviceA);
    const auto b = network_.findById(deviceB);
    if (a && b)   // AddLinkCommand refuses a duplicate link and a second link on a host
        execute(std::make_unique<netsim::AddLinkCommand>(network_, std::make_shared<netsim::Link>(network_.nextLinkId(), a, b)));
}

void MainWindow::deleteSelected()
{
    // At most one item is selected. Removing a device also removes its links.
    const auto selected = scene_->selectedItems();
    if (selected.isEmpty())
        return;
    if (auto* link = dynamic_cast<LinkItem*>(selected.first()))
        execute(std::make_unique<netsim::RemoveLinkCommand>(network_, link->linkId()));
    else if (auto* device = dynamic_cast<DeviceItem*>(selected.first()))
        execute(std::make_unique<netsim::RemoveDeviceCommand>(network_, device->deviceId()));
}

void MainWindow::copySelected()
{
    const auto selected = scene_->selectedItems();
    if (auto* device = selected.isEmpty() ? nullptr : dynamic_cast<DeviceItem*>(selected.first()))
        copiedDeviceId_ = device->deviceId();
}

void MainWindow::paste()
{
    // Prototype: clone() builds the right derived type. Done inside Network's lock because
    // the simulator thread may be changing the original's tables at the same moment.
    std::shared_ptr<netsim::NetworkDevice> copy = network_.cloneOf(copiedDeviceId_);
    if (!copy)
        return;
    // The copy starts with the original's values; change what must be unique.
    const int id = network_.nextDeviceId();
    copy->setId(id);
    copy->setName(copy->name() + " copy");
    copy->setIp(freeIp(network_, id));     // the unique-address rule: the copy needs its own IP
    copy->setMac(freeMac(network_, id));   // and MAC (operator== would say it's the original)
    copy->setPosition(copy->x() + 40, copy->y() + 40);
    execute(std::make_unique<netsim::AddDeviceCommand>(network_, std::move(copy)));
}

void MainWindow::search()
{
    const std::string text = searchBox_->text().trimmed().toStdString();
    if (text.empty())
        return;

    auto device = network_.findByIp(text);
    if (!device)
        device = network_.findByMac(text);
    if (!device) {
        statusBar()->showMessage(tr("No device with IP or MAC %1").arg(searchBox_->text()), 3000);
        return;
    }
    if (DeviceItem* item = scene_->deviceItem(device->id())) {
        scene_->clearSelection();
        item->setSelected(true);
        view_->centerOn(item);
    }
}

void MainWindow::applyTypeFilter()
{
    const int index = typeFilter_->currentIndex();
    std::unordered_set<int> visible;
    if (index == 0) {
        for (const auto& device : network_.devices())
            visible.insert(device->id());
    } else {
        for (const auto& device : network_.filterByType(kAllTypes[index - 1]))
            visible.insert(device->id());
    }

    for (QGraphicsItem* item : scene_->items()) {
        if (auto* device = dynamic_cast<DeviceItem*>(item))
            device->setVisible(visible.contains(device->deviceId()));
        else if (auto* link = dynamic_cast<LinkItem*>(item))
            link->setVisible(link->deviceA()->isVisible() && link->deviceB()->isVisible());
    }
}

void MainWindow::editDevice(int deviceId)
{
    const auto device = network_.findById(deviceId);
    if (!device)
        return;

    DevicePropertiesDialog dialog(*device, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const netsim::DeviceProperties before{device->name(), device->ip(), device->mac(), device->status()};
    const netsim::DeviceProperties after{dialog.name().toStdString(), dialog.ip().toStdString(),
                                         dialog.mac().toStdString(), dialog.status()};

    // Through a command, so it can be undone and it refuses an IP or MAC another device
    // has; and through Network, which holds the lock while the simulator may read the device.
    execute(std::make_unique<netsim::EditDeviceCommand>(network_, deviceId, before, after));
}

void MainWindow::saveTopology()
{
    try {
        // First save: ask where to put it. Later saves go straight to the same topology.
        if (currentTopologyId_ == 0 && !chooseSaveTarget())
            return;   // cancelled
        repository_.saveTopology(currentTopologyId_, network_);
        updateTitle();
        statusBar()->showMessage(tr("Saved %1").arg(currentTopologyName_), 3000);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Save"), QString::fromUtf8(e.what()));
    }
}

bool MainWindow::chooseSaveTarget()
{
    // Project: pick an existing one from the list, or type a new name (editable combo box).
    const QList<netsim::ProjectInfo> projects = repository_.projects();
    QStringList projectNames;
    for (const auto& p : projects)
        projectNames << p.name;

    bool ok = false;
    const QString projectName = QInputDialog::getItem(this, tr("Save topology"),
                                                      tr("Project (pick one or type a new name):"),
                                                      projectNames, 0, true, &ok).trimmed();
    if (!ok || projectName.isEmpty())
        return false;

    const auto existingProject = std::find_if(projects.begin(), projects.end(),
                                              [&](const netsim::ProjectInfo& p) { return p.name == projectName; });
    const QString topologyName = QInputDialog::getText(this, tr("Save topology"), tr("Topology name:"),
                                                       QLineEdit::Normal, tr("Main"), &ok).trimmed();
    if (!ok || topologyName.isEmpty())
        return false;

    const int projectId = existingProject != projects.end() ? existingProject->id
                                                            : repository_.createProject(projectName);

    // Same name in the same project: ask before overwriting it.
    const QList<netsim::TopologyInfo> topologies = repository_.topologies(projectId);
    const auto existingTopology = std::find_if(topologies.begin(), topologies.end(),
                                               [&](const netsim::TopologyInfo& t) { return t.name == topologyName; });
    if (existingTopology != topologies.end()) {
        if (QMessageBox::question(this, tr("Save topology"),
                                  tr("'%1' already exists in '%2'. Overwrite it?").arg(topologyName, projectName))
            != QMessageBox::Yes)
            return false;
        currentTopologyId_ = existingTopology->id;
    } else {
        currentTopologyId_ = repository_.createTopology(projectId, topologyName);
    }
    currentTopologyName_ = projectName + QStringLiteral(" / ") + topologyName;
    return true;
}

void MainWindow::openTopology()
{
    try {
        // One flat list "project / topology", remembering the id behind each entry.
        QStringList labels;
        QList<int> ids;
        for (const auto& project : repository_.projects()) {
            for (const auto& topology : repository_.topologies(project.id)) {
                labels << project.name + QStringLiteral(" / ") + topology.name;
                ids << topology.id;
            }
        }
        if (labels.isEmpty()) {
            QMessageBox::information(this, tr("Open"), tr("Nothing has been saved yet."));
            return;
        }

        bool ok = false;
        const QString choice = QInputDialog::getItem(this, tr("Open topology"), tr("Topology:"),
                                                     labels, 0, false, &ok);
        if (!ok)
            return;
        const int topologyId = ids.at(labels.indexOf(choice));

        // The simulator thread reads the model; stop it before the model is replaced.
        simulator_->stop();
        clearPacketsLater();
        repository_.loadTopology(topologyId, network_);   // on error the old topology stays

        currentTopologyId_ = topologyId;
        currentTopologyName_ = choice;
        history_.clear();   // old commands refer to devices of the previous topology
        updateTitle();
        updateActions();
        statusBar()->showMessage(tr("Opened %1").arg(choice), 3000);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Open"), QString::fromUtf8(e.what()));
    }
}

void MainWindow::clearPacketsLater()
{
    // Signals the worker emitted just before stop() may still be waiting in the event queue.
    // A queued call is placed behind them, so the dots are cleared after the last of them.
    QMetaObject::invokeMethod(scene_, &TopologyScene::clearPackets, Qt::QueuedConnection);
}

void MainWindow::ping(int fromDeviceId, int toDeviceId)
{
    const auto from = network_.findById(fromDeviceId);
    const auto to = network_.findById(toDeviceId);
    if (!from || !to)
        return;
    const QString fromName = QString::fromStdString(from->name());
    const QString toName = QString::fromStdString(to->name());
    if (!netsim::NetworkSimulator::canSend(from->type())) {
        statusBar()->showMessage(tr("%1 can't ping: only Workstations and Servers send packets.").arg(fromName), 6000);
        return;
    }
    if (!netsim::NetworkSimulator::canReceive(to->type())) {
        statusBar()->showMessage(tr("%1 can't answer: hubs and switches have no IP of their own.").arg(toName), 6000);
        return;
    }

    simulator_->sendPacket(fromDeviceId, toDeviceId, netsim::PacketKind::EchoRequest);
    if (!simulator_->isRunning()) {   // a packet needs the worker thread to move
        simulator_->start();
        updateActions();
    }
    statusBar()->showMessage(tr("Pinging %1 (%2) from %3...")
                                 .arg(toName, QString::fromStdString(to->ip()), fromName), 6000);
}

void MainWindow::updateTitle()
{
    const QString base = tr("NetSim: network topology editor");
    setWindowTitle(currentTopologyId_ == 0 ? base : currentTopologyName_ + QStringLiteral(" - ") + base);
}
