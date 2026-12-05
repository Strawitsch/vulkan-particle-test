#include "ParticleSystem.hpp"
#include <thread>
#include <algorithm>
#include <cmath>

namespace app {

// ============================ STRATEGIES ============================

void AttractStrategy::apply(Particle& p, const Vec3& cursor, float dt,
                            float attraction, float damping, std::mt19937&) {
    // Пружинная модель: ускорение пропорционально смещению к курсору.
    Vec3 to = cursor - p.position;
    p.velocity = p.velocity * damping + to * (attraction * dt);
    p.position = p.position + p.velocity * dt;
}

void OrbitStrategy::apply(Particle& p, const Vec3& cursor, float dt,
                          float attraction, float damping, std::mt19937&) {
    // Tangential + радиальная составляющая -> орбита вокруг курсора.
    Vec3 to = cursor - p.position;
    Vec3 tangent{ -to.y, to.x, to.z * 0.25f };
    float tl = tangent.length(); if (tl > 1e-6f) tangent = tangent * (1.0f / tl);
    p.velocity = p.velocity * damping + (to * (attraction * 0.5f * dt) + tangent * (attraction * dt));
    p.position = p.position + p.velocity * dt;
}

void DriftStrategy::apply(Particle& p, const Vec3& cursor, float dt,
                          float attraction, float damping, std::mt19937& rng) {
    std::uniform_real_distribution<float> jitter(-1.0f, 1.0f);
    Vec3 noise{jitter(rng), jitter(rng), jitter(rng) * 0.3f};
    Vec3 to = cursor - p.position;
    p.velocity = p.velocity * damping + (noise * dt + to * (attraction * 0.1f * dt));
    p.position = p.position + p.velocity * dt;
}

// ============================ FACTORIES ============================

static Particle makeBase(const Vec3& around, std::mt19937& rng,
                         const std::vector<ParticleType>& palette, uint32_t typeIdx) {
    Particle p;
    std::normal_distribution<float> n(0.0f, 1.0f);
    p.position = around + Vec3{n(rng) * 40.0f, n(rng) * 40.0f, n(rng) * 40.0f};
    p.velocity = Vec3{n(rng) * 10.0f, n(rng) * 10.0f, n(rng) * 5.0f};
    if (!palette.empty()) {
        const auto& t = palette[typeIdx % palette.size()];
        p.color = t.baseColor;
        p.size  = t.baseSize;
    }
    p.life = 1.0f;
    p.typeIndex = typeIdx;
    return p;
}

Particle SparkFactory::create(const Vec3& around, std::mt19937& rng,
                              const std::vector<ParticleType>& palette) {
    return makeBase(around, rng, palette, 0);
}
IFollowStrategy* SparkFactory::strategy() {
    static AttractStrategy s; return &s;
}

Particle OrbiterFactory::create(const Vec3& around, std::mt19937& rng,
                                const std::vector<ParticleType>& palette) {
    return makeBase(around, rng, palette, 1);
}
IFollowStrategy* OrbiterFactory::strategy() {
    static OrbitStrategy s; return &s;
}

Particle DrifterFactory::create(const Vec3& around, std::mt19937& rng,
                                const std::vector<ParticleType>& palette) {
    return makeBase(around, rng, palette, 2);
}
IFollowStrategy* DrifterFactory::strategy() {
    static DriftStrategy s; return &s;
}

// ============================ PARTICLE SYSTEM ============================

ParticleSystem::ParticleSystem(int maxCount) : maxCount_(std::max(1, maxCount)) {
    pool_.resize(maxCount_);
    freeList_.reserve(maxCount_);
    for (int i = maxCount_ - 1; i >= 0; --i) freeList_.push_back(i); // OBJECT POOL
    gpuVerts_.resize(maxCount_);

    // FLYWEIGHT палитра типов
    palette_ = {
        {"spark",   {1.0f, 0.6f, 0.2f}, 6.0f, 1.0f},
        {"orbiter", {0.3f, 0.8f, 1.0f}, 5.0f, 1.0f},
        {"drifter", {0.8f, 0.4f, 1.0f}, 7.0f, 1.0f},
    };

    factories_.push_back(std::make_unique<SparkFactory>());
    factories_.push_back(std::make_unique<OrbiterFactory>());
    factories_.push_back(std::make_unique<DrifterFactory>());
}

ParticleSystem::~ParticleSystem() {
    run_ = false;
    for (auto& w : workers_) if (w.joinable()) w.join();
}

void ParticleSystem::setThreadCount(int n) {
    threadCount_ = std::clamp(n, 1, (int)std::thread::hardware_concurrency());
}

int ParticleSystem::addParticles(int count, const Vec3& around, int factoryKind) {
    std::lock_guard<std::mutex> lock(mtx_);
    int added = 0;
    for (int i = 0; i < count && !freeList_.empty(); ++i) {
        int slot = freeList_.back();
        freeList_.pop_back();
        int fk = (factoryKind >= 0) ? factoryKind : (int)(rng_() % factories_.size());
        fk = std::clamp(fk, 0, (int)factories_.size() - 1);
        pool_[slot] = factories_[fk]->create(around, rng_, palette_);
        ++added;
    }
    activeCount_ += added;
    return added;
}

int ParticleSystem::removeParticles(int count) {
    std::lock_guard<std::mutex> lock(mtx_);
    int removed = 0;
    // Удаляем с конца активного диапазона
    while (removed < count && activeCount_ > 0) {
        // найти последний занятый слот
        int idx = -1;
        for (int i = maxCount_ - 1; i >= 0; --i) {
            bool free = false;
            // простая проверка: слот активен если не в freeList (для малых N ок)
            (void)free;
            idx = i; break;
        }
        if (idx < 0) break;
        // Помечаем как свободный — перемещаем активную частицу на его место нет;
        // вместо этого используем compact-подход ниже.
        break;
    }
    // Надёжный путь: rebuild компактного списка активных
    // (гарантированно корректно для пула)
    std::vector<int> activeSlots;
    activeSlots.reserve(activeCount_);
    std::vector<char> isFree(maxCount_, 0);
    for (int f : freeList_) isFree[f] = 1;
    for (int i = 0; i < maxCount_; ++i) if (!isFree[i]) activeSlots.push_back(i);

    int toRemove = std::min(count, (int)activeSlots.size());
    for (int i = 0; i < toRemove; ++i) {
        int slot = activeSlots[activeSlots.size() - 1 - i];
        pool_[slot] = Particle{};
        freeList_.push_back(slot);
    }
    removed = toRemove;
    activeCount_ -= removed;
    return removed;
}

void ParticleSystem::setCursor(const Vec3& c) {
    std::lock_guard<std::mutex> lock(mtx_);
    cursor_ = c;
}

Vec3 ParticleSystem::cursor() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return cursor_;
}

void ParticleSystem::update(float dt) {
    std::lock_guard<std::mutex> lock(mtx_);
    Vec3 cur = cursor_;
    int nt = std::max(1, (int)threadCount_.load());

    // Собираем активные индексы
    std::vector<char> isFree(maxCount_, 0);
    for (int f : freeList_) isFree[f] = 1;

    auto simulateRange = [&](int beginSlot, int endSlot) {
        std::mt19937 local(0xABCDEFu ^ (uint32_t)beginSlot);
        for (int i = beginSlot; i < endSlot; ++i) {
            if (isFree[i]) continue;
            Particle& p = pool_[i];
            uint32_t ti = p.typeIndex % (uint32_t)factories_.size();
            factories_[ti]->strategy()->apply(p, cur, dt, attraction, damping, local);
        }
    };

    if (nt <= 1) {
        simulateRange(0, maxCount_);
    } else {
        std::vector<std::thread> threads;
        threads.reserve(nt);
        int chunk = (maxCount_ + nt - 1) / nt;
        for (int t = 0; t < nt; ++t) {
            int b = t * chunk;
            int e = std::min(b + chunk, maxCount_);
            if (b >= e) break;
            threads.emplace_back(simulateRange, b, e);
        }
        for (auto& th : threads) th.join();
    }

    rebuildGpuBuffer();
}

void ParticleSystem::rebuildGpuBuffer() {
    std::vector<char> isFree(maxCount_, 0);
    for (int f : freeList_) isFree[f] = 1;
    size_t out = 0;
    for (int i = 0; i < maxCount_; ++i) {
        if (isFree[i]) continue;
        const Particle& p = pool_[i];
        GpuVertex& v = gpuVerts_[out++];
        v.x = p.position.x; v.y = p.position.y; v.z = p.position.z;
        v.r = p.color.x;    v.g = p.color.y;    v.b = p.color.z; v.a = p.life;
        v.size = p.size * baseSize * 0.2f;
    }
    activeCount_ = (int)out;
}

} // namespace app
