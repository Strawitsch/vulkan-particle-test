#include "Command.h"

void CommandQueue::push(Command c) {
    std::lock_guard lk(mtx_);
    queue_.push_back(std::move(c));
}

std::vector<Command> CommandQueue::drain() {
    std::lock_guard lk(mtx_);
    auto out = std::move(queue_);
    queue_.clear();
    return out;
}