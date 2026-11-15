#pragma once

#include <cstdint>
#include <vector>

namespace es2 {

struct ArenaInput {
    bool turnLeft = false;
    bool turnRight = false;
    bool moveForward = false;
    bool moveBackward = false;
    bool fire = false;
};

struct ArenaActor {
    float xMeters = 0.0F;
    float yMeters = 0.0F;
    float headingRadians = 0.0F;
    std::uint8_t health = 0;
};

struct ArenaProjectile {
    float xMeters = 0.0F;
    float yMeters = 0.0F;
    float velocityXMetersPerSecond = 0.0F;
    float velocityYMetersPerSecond = 0.0F;
    std::uint64_t id = 0;
};

enum class ArenaOutcome {
    InProgress,
    Victory,
    Defeat
};

struct ArenaSnapshot {
    ArenaActor player;
    ArenaActor enemy;
    std::vector<ArenaProjectile> projectiles;
    ArenaOutcome outcome = ArenaOutcome::InProgress;
};

class ArenaSimulation {
public:
    ArenaSimulation() noexcept;

    void reset() noexcept;
    void tick(const ArenaInput& input, double dtSeconds);

    const ArenaActor& player() const noexcept;
    const ArenaActor& enemy() const noexcept;
    const std::vector<ArenaProjectile>& projectiles() const noexcept;
    ArenaOutcome outcome() const noexcept;
    ArenaSnapshot snapshot() const;
    ArenaSnapshot interpolatedState(double alpha) const;

private:
    ArenaActor player_;
    ArenaActor enemy_;
    std::vector<ArenaProjectile> projectiles_;
    ArenaSnapshot previous_;
    double fireCooldownSeconds_ = 0.0;
    double enemyDamageCooldownSeconds_ = 0.0;
    std::uint64_t nextProjectileId_ = 1;
    ArenaOutcome outcome_ = ArenaOutcome::InProgress;
};

} // namespace es2
