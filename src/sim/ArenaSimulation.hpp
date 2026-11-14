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
    float x = 0.0F;
    float y = 0.0F;
    float headingRadians = 0.0F;
    std::uint8_t health = 0;
};

struct ArenaProjectile {
    float x = 0.0F;
    float y = 0.0F;
    float velocityX = 0.0F;
    float velocityY = 0.0F;
};

enum class ArenaOutcome {
    InProgress,
    Victory,
    Defeat
};

class ArenaSimulation {
public:
    static constexpr float TickSeconds = 1.0F / 30.0F;

    ArenaSimulation() noexcept;

    void reset() noexcept;
    void tick(const ArenaInput& input);

    const ArenaActor& player() const noexcept;
    const ArenaActor& enemy() const noexcept;
    const std::vector<ArenaProjectile>& projectiles() const noexcept;
    ArenaOutcome outcome() const noexcept;

private:
    ArenaActor player_;
    ArenaActor enemy_;
    std::vector<ArenaProjectile> projectiles_;
    std::uint16_t fireCooldownTicks_ = 0;
    std::uint16_t enemyDamageCooldownTicks_ = 0;
    ArenaOutcome outcome_ = ArenaOutcome::InProgress;
};

} // namespace es2
