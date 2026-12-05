#pragma once

// =====================================================================
// Паттерн SINGLETON (Кринг, thread-safe, Meyer's singleton)
// Базовый шаблон для глобальных служб приложения: логгер, конфигурация.
// Запрещает копирование и перемещение, создаёт экземпляр один раз.
// =====================================================================

#include <mutex>
#include <memory>
#include <utility>

namespace core {

template <typename T>
class Singleton {
public:
    Singleton(const Singleton&) = delete;
    Singleton& operator=(const Singleton&) = delete;
    Singleton(Singleton&&) = delete;
    Singleton& operator=(Singleton&&) = delete;

    // Потокобезопасный доступ к единственному экземпляру (C++11 magic statics).
    static T& instance() {
        static T inst;
        return inst;
    }

protected:
    Singleton() = default;
    virtual ~Singleton() = default;
};

} // namespace core
