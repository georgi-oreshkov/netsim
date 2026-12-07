#include "gui/DevicePropertiesDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>

#include <stdexcept>

#include "core/Validation.h"

DevicePropertiesDialog::DevicePropertiesDialog(const netsim::NetworkDevice& device, QWidget* parent)
    : QDialog(parent),
      name_(new QLineEdit(QString::fromStdString(device.name()), this)),
      ip_(new QLineEdit(QString::fromStdString(device.ip()), this)),
      mac_(new QLineEdit(QString::fromStdString(device.mac()), this)),
      status_(new QComboBox(this))
{
    setWindowTitle(tr("%1 properties").arg(QString::fromStdString(netsim::toString(device.type()))));

    status_->addItem(tr("Up"));
    status_->addItem(tr("Down"));
    status_->setCurrentIndex(device.status() == netsim::DeviceStatus::Up ? 0 : 1);

    auto* form = new QFormLayout(this);
    form->addRow(tr("Name"), name_);
    form->addRow(tr("IP address"), ip_);
    form->addRow(tr("MAC address"), mac_);
    form->addRow(tr("Status"), status_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &DevicePropertiesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &DevicePropertiesDialog::reject);
}

QString DevicePropertiesDialog::name() const { return name_->text().trimmed(); }
QString DevicePropertiesDialog::ip() const { return ip_->text().trimmed(); }
QString DevicePropertiesDialog::mac() const { return mac_->text().trimmed(); }

netsim::DeviceStatus DevicePropertiesDialog::status() const
{
    return status_->currentIndex() == 0 ? netsim::DeviceStatus::Up : netsim::DeviceStatus::Down;
}

void DevicePropertiesDialog::accept()
{
    try {
        netsim::requireValidIp(ip().toStdString());
        netsim::requireValidMac(mac().toStdString());
        QDialog::accept();
    } catch (const std::invalid_argument& e) {
        QMessageBox::warning(this, tr("Invalid value"), QString::fromUtf8(e.what()));
    }
}
