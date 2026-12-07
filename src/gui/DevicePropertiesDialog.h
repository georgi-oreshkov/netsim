#pragma once
#include <QDialog>

#include "core/NetworkDevice.h"

class QComboBox;
class QLineEdit;

// Edit name / IP / MAC / status. OK is refused (with the exception's message) while
// the IP or MAC is invalid.
class DevicePropertiesDialog : public QDialog {
    Q_OBJECT

public:
    explicit DevicePropertiesDialog(const netsim::NetworkDevice& device, QWidget* parent = nullptr);

    QString name() const;
    QString ip() const;
    QString mac() const;
    netsim::DeviceStatus status() const;

    void accept() override;

private:
    QLineEdit* name_;
    QLineEdit* ip_;
    QLineEdit* mac_;
    QComboBox* status_;
};
