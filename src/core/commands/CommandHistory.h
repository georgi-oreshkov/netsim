#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/commands/Command.h"

namespace netsim {

// Two stacks: undo and redo. A new command clears the redo stack.
class CommandHistory {
public:
    void execute(std::unique_ptr<Command> command);   // run it, push on undo, clear redo
    void undo();                                      // pop undo -> undo() -> push on redo
    void redo();                                      // pop redo -> execute() -> push on undo
    bool canUndo() const;
    bool canRedo() const;
    std::string undoText() const;   // name() of the next command to undo, "" if none
    std::string redoText() const;
    void clear();                   // e.g. after opening another topology

    // Called after every execute/undo/redo/clear. The GUI uses it to redraw the scene
    // and enable/disable the Undo/Redo buttons. (std::function keeps core free of Qt.)
    std::function<void()> onChanged;

private:
    void notify();   // calls onChanged if it is set

    // unique_ptr: the history is the only owner of its commands.
    std::vector<std::unique_ptr<Command>> undoStack_;
    std::vector<std::unique_ptr<Command>> redoStack_;
};

} // namespace netsim
