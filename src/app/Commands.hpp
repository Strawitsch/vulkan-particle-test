#pragma once

// =====================================================================
// Паттерн COMMAND + UNDO (Memento-подобный)
// Каждая команда добавления/удаления частиц инкапсулируется как объект,
// что позволяет ставить команды в очередь (CommandProcessor / INVOKER),
// выполнять их и отменять.
// =====================================================================

#include <vector>
#include <cstdint>
#include <memory>

namespace app {

struct Particle; // forward

class ParticleSystem; // forward

// --- Интерфейс команды ---
class ICommand {
public:
    virtual ~ICommand() = default;
    virtual void execute(ParticleSystem& ps) = 0;
    virtual void undo(ParticleSystem& ps) = 0;
    virtual const char* name() const = 0;
};

// --- Конкретная команда: добавить N частиц вокруг точки ---
class AddParticlesCommand : public ICommand {
public:
    AddParticlesCommand(int count, float cx, float cy, float cz)
        : count_(count), cx_(cx), cy_(cy), cz_(cz) {}
    void execute(ParticleSystem& ps) override;
    void undo(ParticleSystem& ps) override;   // удаляет последние добавленные
    const char* name() const override { return "AddParticles"; }
private:
    int count_;
    float cx_, cy_, cz_;
    int added_ = 0;
};

// --- Конкретная команда: удалить N частиц ---
class RemoveParticlesCommand : public ICommand {
public:
    explicit RemoveParticlesCommand(int count) : count_(count) {}
    void execute(ParticleSystem& ps) override;
    void undo(ParticleSystem& ps) override;   // восстанавливает удалённые
    const char* name() const override { return "RemoveParticles"; }
private:
    int count_;
    std::vector<Particle> removed_;
    int savedCount_ = 0;
    int removedCount_ = 0;
};

// --- Invoker: процессор команд с историей для Undo/Redo ---
class CommandProcessor {
public:
    void submit(std::unique_ptr<ICommand> cmd);
    bool undo();
    bool redo();
    size_t historySize() const { return history_.size(); }
private:
    std::vector<std::unique_ptr<ICommand>> history_;
    std::vector<std::unique_ptr<ICommand>> redoStack_;
    class ParticleSystem* system_ = nullptr;
public:
    void bindSystem(class ParticleSystem* ps) { system_ = ps; }
};

} // namespace app
