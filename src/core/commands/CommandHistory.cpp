#include "core/commands/CommandHistory.h"

#include <utility>

namespace netsim {

void CommandHistory::execute(std::unique_ptr<Command> command)
{
    // Run it first and only then store it. If execute() throws, the exception leaves this
    // function before any push: both stacks stay exactly as they were, and the unique_ptr
    // deletes the failed command (strong exception guarantee).
    command->execute();
    undoStack_.push_back(std::move(command));   // unique_ptr can't be copied, only moved
    redoStack_.clear();   // a new edit makes the old "future" meaningless
    notify();
}

void CommandHistory::undo()
{
    if (undoStack_.empty())
        return;
    // Undo while the command is still on the stack; move it across only if that worked.
    undoStack_.back()->undo();
    redoStack_.push_back(std::move(undoStack_.back()));
    undoStack_.pop_back();   // back() is now an empty unique_ptr; pop_back removes it
    notify();
}

void CommandHistory::redo()
{
    if (redoStack_.empty())
        return;
    redoStack_.back()->execute();   // redo is just executing the same command again
    undoStack_.push_back(std::move(redoStack_.back()));
    redoStack_.pop_back();
    notify();
}

void CommandHistory::notify()
{
    if (onChanged)   // an empty std::function throws std::bad_function_call when called
        onChanged();
}

bool CommandHistory::canUndo() const { return !undoStack_.empty(); }
bool CommandHistory::canRedo() const { return !redoStack_.empty(); }

std::string CommandHistory::undoText() const { return canUndo() ? undoStack_.back()->name() : std::string(); }
std::string CommandHistory::redoText() const { return canRedo() ? redoStack_.back()->name() : std::string(); }

void CommandHistory::clear()
{
    undoStack_.clear();
    redoStack_.clear();
    notify();
}

} // namespace netsim
