#include "core/commands/LinkCommands.h"

#include <stdexcept>
#include <utility>

namespace netsim {

AddLinkCommand::AddLinkCommand(Network& network, std::shared_ptr<Link> link)
    : network_(network), link_(std::move(link))
{
}
void AddLinkCommand::execute()
{
    // Network rules, checked here in the core so no caller can skip them. Throwing means
    // CommandHistory doesn't record the command.
    const auto a = link_->deviceA();
    const auto b = link_->deviceB();
    if (a && b && network_.hasLinkBetween(a->id(), b->id()))
        throw std::invalid_argument("these devices are already linked");
    // A workstation or server has one network card, so one cable. Hubs, switches and
    // routers have as many ports as needed.
    for (const auto& end : {a, b}) {
        const bool host = end && (end->type() == DeviceType::Workstation || end->type() == DeviceType::Server);
        if (host && !network_.linksOf(end->id()).empty())
            throw std::invalid_argument(end->name() + " already has a link: a workstation or server has one network card");
    }
    network_.addLink(link_);
}
void AddLinkCommand::undo() { network_.removeLink(link_->id()); }
std::string AddLinkCommand::name() const { return "Connect devices"; }

RemoveLinkCommand::RemoveLinkCommand(Network& network, int linkId)
    : network_(network), linkId_(linkId)
{
}
void RemoveLinkCommand::execute() { removed_ = network_.removeLink(linkId_); }   // nullptr if the id was not found
void RemoveLinkCommand::undo()
{
    if (removed_)
        network_.addLink(removed_);
    removed_.reset();
}
std::string RemoveLinkCommand::name() const { return "Delete link"; }

} // namespace netsim
