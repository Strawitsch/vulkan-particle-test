#pragma once

// =====================================================================
// Паттерны: OBJECT POOL + FLYWEIGHT + STRATEGY
// Particle        — структура данных (позиция, скорость, цвет, размер).
//                   Цвет/размер частично общие (flyweight) через палитру.
// ParticleFactory — ABSTRACT FACTORY / FACTORY для создания частиц разных
//                   "пород" (Spark, Orbiter, Drifter) с разным поведением.
// FollowStrategy  — STRATEGY: как частица следует за курсором.
// ParticleSystem  — контейнер с пулом, многопоточное обновление (task graph).
// =====================================================================

#include <vector>
#include <array>
#include <random>
#include <mutex>
#include <atomic>
#include <memory>
#include <functional>
#include "../core/Math.hpp"

#include <thread>

namespace app {

using math::Vec3;

// --- Данные частицы ---
struct Particle {
    Vec3  position{};
    Vec3  velocity{};
    Vec3  color{1,1,1};     // может ссылаться на flyweight-палитру
    float size = 1.0f;
    float life = 1.0f;      // 0..1
    uint32_t typeIndex = 0; // индекс в палитре типов (FLYWEIGHT общий state)
};

// --- Общие (intrinsic) данные типа частицы — FLYWEIGHT ---
struct ParticleType {
    const char* name = "default";
    Vec3  baseColor{1,1,1};
    float baseSize = 6.0f;
    float attractionScale = 1.0f;
};

// --- Стратегия движения (STRATEGY) ---
class IFollowStrategy {
public:
    virtual ~IFollowStrategy() = default;
    virtual void apply(Particle& p, const Vec3& cursor, float dt,
                       float attraction, float damping, std::mt19937& rng) = 0;
    virtual const char* name() const = 0;
};

// Плотное притяжение к курсору (классическое "следуй за мышью")
class AttractStrategy : public IFollowStrategy {
public:
    void apply(Particle& p, const Vec3& cursor, float dt, float attraction,
               float damping, std::mt19937& rng) override;
    const char* name() const override { return "Attract"; }
};

// Орбитальное движение вокруг курсора
class OrbitStrategy : public IFollowStrategy {
public:
    void apply(Particle& p, const Vec3& cursor, float dt, float attraction,
               float damping, std::mt19937& rng) override;
    const char* name() const override { return "Orbit"; }
};

// Свободный дрейф со слабым смещением к курсору
class DriftStrategy : public IFollowStrategy {
public:
    void apply(Particle& p, const Vec3& cursor, float dt, float attraction,
               float damping, std::mt19937& rng) override;
    const char* name() const override { return "Drift"; }
};

// --- ABSTRACT FACTORY: семейство фабрик пород частиц ---
class IParticleFactory {
public:
    virtual ~IParticleFactory() = default;
    virtual Particle create(const Vec3& around, std::mt19937& rng,
                            const std::vector<ParticleType>& palette) = 0;
    virtual IFollowStrategy* strategy() = 0;
    virtual uint32_t typeIndex() const = 0;
};

class SparkFactory : public IParticleFactory {
public:
    Particle create(const Vec3& around, std::mt19937& rng,
                    const std::vector<ParticleType>& palette) override;
    IFollowStrategy* strategy() override;
    uint32_t typeIndex() const override { return 0; }
};

class OrbiterFactory : public IParticleFactory {
public:
    Particle create(const Vec3& around, std::mt19937& rng,
                    const std::vector<ParticleType>& palette) override;
    IFollowStrategy* strategy() override;
    uint32_t typeIndex() const override { return 1; }
};

class DrifterFactory : public IParticleFactory {
public:
    Particle create(const Vec3& around, std::mt19937& rng,
                    const std::vector<ParticleType>& palette) override;
    IFollowStrategy* strategy() override;
    uint32_t typeIndex() const override { return 2; }
};

// --- Система частиц с пулом объектов и многопоточным апдейтом ---
class ParticleSystem {
public:
    explicit ParticleSystem(int maxCount);
    ~ParticleSystem();

    // Управление количеством (через команды или напрямую)
    int  addParticles(int count, const Vec3& around, int factoryKind = -1); // -1 = любая
    int  removeParticles(int count);
    int  count() const { return activeCount_; }
    int  capacity() const { return maxCount_; }

    void setCursor(const Vec3& c);
    Vec3 cursor() const;

    void update(float dt);            // многопоточный шаг симуляции
    void setThreadCount(int n);       // параллелизм (Observer уведомляет UI)

    // Доступ к вершинному буферу GPU (pos+color+size)
    struct GpuVertex { float x,y,z, r,g,b,a, size; };
    const std::vector<GpuVertex>& gpuVertices() const { return gpuVerts_; }
    size_t gpuVertexCount() const { return activeCount_; }

    // Пул: переиспользование освобождённых индексов (OBJECT POOL)
    bool recycleEnabled() const { return recycle_; }
    void setRecycle(bool on) { recycle_ = on; }

    // Настройки физики
    float attraction = 4.0f;
    float damping    = 0.92f;
    float spread     = 120.0f;
    float baseSize   = 6.0f;

private:
    void rebuildGpuBuffer();

    int maxCount_;
    int activeCount_ = 0;
    std::vector<Particle> pool_;          // все слоты (пул)
    std::vector<int> freeList_;           // индексы свободных слотов (pool)
    std::vector<GpuVertex> gpuVerts_;

    std::vector<std::unique_ptr<IParticleFactory>> factories_;
    std::vector<ParticleType> palette_;   // FLYWEIGHT общие данные типов

    std::atomic<int> threadCount_{4};
    std::vector<std::thread> workers_;
    std::atomic<bool> run_{false};

    mutable std::mutex mtx_;
    Vec3 cursor_{0,0,0};
    std::mt19937 rng_{0x12345678u};
    bool recycle_ = true;
};

} // namespace app
