#pragma once
#include <string>

namespace netsim {

// Command pattern: every change to the topology is an object that can do and undo itself.
class Command {
public:
    virtual ~Command() = default;
    virtual void execute() = 0;   // also used for redo
    virtual void undo() = 0;
    virtual std::string name() const = 0;   // for the Undo/Redo buttons: "Undo Add Router"
};

} // namespace netsim
