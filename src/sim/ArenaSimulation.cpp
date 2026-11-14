#include "sim/ArenaSimulation.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace es2 {
namespace {

constexpr float ArenaMinimum = 2.0F;
constexpr float ArenaMaximum = 98.0F;
constexpr float PlayerTurnRate = 2.4F;
constexpr float PlayerSpeed = 18.0F;
constexpr float EnemySpeed = 7.0F;
constexpr float ProjectileSpeed = 48.0F;
constexpr float HitRadiusSquared = 16.0F;
constexpr std::uint16_t FireCooldown = 9;
constexpr std::uint16_t EnemyDamageCooldown = 30;

float squaredDistance(float firstX, float firstY, float secondX, float secondY) {
    const auto deltaX = firstX - secondX;
    const auto deltaY = firstY - secondY;
    return deltaX * deltaX + deltaY * deltaY;
}

void clampToArena(ArenaActor& actor) {
    actor.x = std::clamp(actor.x, ArenaMinimum, ArenaMaximum);
    actor.y = std::clamp(actor.y, ArenaMinimum, ArenaMaximum);
}

} // namespace

ArenaSimulation::ArenaSimulation() noexcept {
    reset();
}

void ArenaSimulation::reset() noexcept {
    player_ = {25.0F, 50.0F, 0.0F, 5};
    enemy_ = {75.0F, 50.0F, std::numbers::pi_v<float>, 3};
    projectiles_.clear();
    fireCooldownTicks_ = 0;
    enemyDamageCooldownTicks_ = 0;
    outcome_ = ArenaOutcome::InProgress;
}

void ArenaSimulation::tick(const ArenaInput& input) {
    if (outcome_ != ArenaOutcome::InProgress) {
        return;
    }

    if (fireCooldownTicks_ > 0) {
        --fireCooldownTicks_;
    }
    if (enemyDamageCooldownTicks_ > 0) {
        --enemyDamageCooldownTicks_;
    }

    const auto turn = static_cast<float>(input.turnRight) -
                     static_cast<float>(input.turnLeft);
    player_.headingRadians = std::remainder(
        player_.headingRadians + turn * PlayerTurnRate * TickSeconds,
        2.0F * std::numbers::pi_v<float>);

    const auto throttle = static_cast<float>(input.moveForward) -
                          static_cast<float>(input.moveBackward);
    const auto travel = throttle * PlayerSpeed * TickSeconds;
    player_.x += std::cos(player_.headingRadians) * travel;
    player_.y += std::sin(player_.headingRadians) * travel;
    clampToArena(player_);

    if (input.fire && fireCooldownTicks_ == 0) {
        projectiles_.push_back({
            player_.x + std::cos(player_.headingRadians) * 2.0F,
            player_.y + std::sin(player_.headingRadians) * 2.0F,
            std::cos(player_.headingRadians) * ProjectileSpeed,
            std::sin(player_.headingRadians) * ProjectileSpeed
        });
        fireCooldownTicks_ = FireCooldown;
    }

    const auto enemyDeltaX = player_.x - enemy_.x;
    const auto enemyDeltaY = player_.y - enemy_.y;
    const auto enemyDistance = std::hypot(enemyDeltaX, enemyDeltaY);
    if (enemyDistance > 3.0F) {
        enemy_.headingRadians = std::atan2(enemyDeltaY, enemyDeltaX);
        const auto travel = EnemySpeed * TickSeconds;
        enemy_.x += enemyDeltaX / enemyDistance * travel;
        enemy_.y += enemyDeltaY / enemyDistance * travel;
        clampToArena(enemy_);
    } else if (enemyDamageCooldownTicks_ == 0) {
        if (player_.health > 0) {
            --player_.health;
        }
        enemyDamageCooldownTicks_ = EnemyDamageCooldown;
        if (player_.health == 0) {
            outcome_ = ArenaOutcome::Defeat;
        }
    }

    for (auto& projectile : projectiles_) {
        projectile.x += projectile.velocityX * TickSeconds;
        projectile.y += projectile.velocityY * TickSeconds;
    }
    std::erase_if(projectiles_, [this](const ArenaProjectile& projectile) {
        if (enemy_.health > 0 &&
            squaredDistance(projectile.x, projectile.y, enemy_.x, enemy_.y) <=
                HitRadiusSquared) {
            --enemy_.health;
            if (enemy_.health == 0) {
                outcome_ = ArenaOutcome::Victory;
            }
            return true;
        }
        return projectile.x < ArenaMinimum || projectile.x > ArenaMaximum ||
               projectile.y < ArenaMinimum || projectile.y > ArenaMaximum;
    });
}

const ArenaActor& ArenaSimulation::player() const noexcept {
    return player_;
}

const ArenaActor& ArenaSimulation::enemy() const noexcept {
    return enemy_;
}

const std::vector<ArenaProjectile>& ArenaSimulation::projectiles() const noexcept {
    return projectiles_;
}

ArenaOutcome ArenaSimulation::outcome() const noexcept {
    return outcome_;
}

} // namespace es2
