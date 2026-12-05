#pragma once
#include <variant>
#include <vector>
#include <mutex>

struct AddParticlesCmd {
    uint32_t count;
};

struct RemoveParticlesCmd {
    uint32_t count;
};

struct SetCursorCmd {
    float x, y, z;
};

using Command = std::variant<AddParticlesCmd, RemoveParticlesCmd, SetCursorCmd>;

class CommandQueue {
    std::vector<Command> queue_;
    mutable std::mutex mtx_;

public:
    void push(Command c);
    std::vector<Command> drain();
};