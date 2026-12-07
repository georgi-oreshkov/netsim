#pragma once
#include <memory>

#include "core/Network.h"
#include "core/commands/Command.h"

namespace netsim {

class AddLinkCommand final : public Command {
public:
    AddLinkCommand(Network& network, std::shared_ptr<Link> link);
    void execute() override;
    void undo() override;
    std::string name() const override;

private:
    Network& network_;
    std::shared_ptr<Link> link_;
};

class RemoveLinkCommand final : public Command {
public:
    RemoveLinkCommand(Network& network, int linkId);
    void execute() override;   // keep the removed shared_ptr<Link> for undo
    void undo() override;
    std::string name() const override;

private:
    Network& network_;
    int linkId_;
    std::shared_ptr<Link> removed_;
};

} // namespace netsim
