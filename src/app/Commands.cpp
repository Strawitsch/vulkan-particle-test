#include "Commands.hpp"
#include "ParticleSystem.hpp"

namespace app {

// Реализация команд поверх ParticleSystem.

void AddParticlesCommand::execute(ParticleSystem& ps) {
    added_ = ps.addParticles(count_, Vec3{cx_, cy_, cz_});
}

void AddParticlesCommand::undo(ParticleSystem& ps) {
    ps.removeParticles(added_);
    added_ = 0;
}

void RemoveParticlesCommand::execute(ParticleSystem& ps) {
    // Сохраняем удаляемые частицы для undo (Memento-подобное состояние).
    // Простая стратегия: фиксируем текущее количество и уменьшаем.
    savedCount_ = ps.count();
    removedCount_ = ps.removeParticles(count_);
}

void RemoveParticlesCommand::undo(ParticleSystem& ps) {
    // Восстанавливаем, добавляя то же число частиц в центре сцены.
    ps.addParticles(removedCount_, Vec3{0, 0, 0});
}

void CommandProcessor::submit(std::unique_ptr<ICommand> cmd) {
    if (!system_) return;
    cmd->execute(*system_);
    history_.push_back(std::move(cmd));
    redoStack_.clear();
}

bool CommandProcessor::undo() {
    if (history_.empty() || !system_) return false;
    auto cmd = std::move(history_.back());
    history_.pop_back();
    cmd->undo(*system_);
    redoStack_.push_back(std::move(cmd));
    return true;
}

bool CommandProcessor::redo() {
    if (redoStack_.empty() || !system_) return false;
    auto cmd = std::move(redoStack_.back());
    redoStack_.pop_back();
    cmd->execute(*system_);
    history_.push_back(std::move(cmd));
    return true;
}

} // namespace app
