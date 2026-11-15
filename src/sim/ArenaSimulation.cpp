#include "sim/ArenaSimulation.hpp"

#include "core/ModernClockLoop.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace es2 {
namespace {

constexpr float ArenaMinimumMeters = 2.0F;
constexpr float ArenaMaximumMeters = 98.0F;
constexpr float PlayerTurnRateRadiansPerSecond = 2.4F;
constexpr float PlayerSpeedMetersPerSecond = 18.0F;
constexpr float EnemySpeedMetersPerSecond = 7.0F;
constexpr float ProjectileSpeedMetersPerSecond = 48.0F;
constexpr float HitRadiusSquaredMeters = 16.0F;
constexpr double FireCooldownSeconds = 0.3;
constexpr double EnemyDamageCooldownSeconds = 1.0;

float squaredDistanceMeters(
    float firstXMeters,
    float firstYMeters,
    float secondXMeters,
    float secondYMeters
) {
    const auto deltaX = firstXMeters - secondXMeters;
    const auto deltaY = firstYMeters - secondYMeters;
    return deltaX * deltaX + deltaY * deltaY;
}

void clampToArena(ArenaActor& actor) {
    actor.xMeters = std::clamp(actor.xMeters, ArenaMinimumMeters, ArenaMaximumMeters);
    actor.yMeters = std::clamp(actor.yMeters, ArenaMinimumMeters, ArenaMaximumMeters);
}

double decrementCooldown(double cooldownSeconds, double dtSeconds) {
    const auto tolerance = std::numeric_limits<double>::epsilon() *
                           std::max(cooldownSeconds, dtSeconds) * 8.0;
    return cooldownSeconds <= dtSeconds + tolerance
               ? 0.0
               : cooldownSeconds - dtSeconds;
}

} // namespace

ArenaSimulation::ArenaSimulation() noexcept {
    reset();
}

void ArenaSimulation::reset() noexcept {
    player_ = {25.0F, 50.0F, 0.0F, 5};
    enemy_ = {75.0F, 50.0F, std::numbers::pi_v<float>, 3};
    projectiles_.clear();
    fireCooldownSeconds_ = 0.0;
    enemyDamageCooldownSeconds_ = 0.0;
    nextProjectileId_ = 1;
    outcome_ = ArenaOutcome::InProgress;
    previous_ = snapshot();
}

void ArenaSimulation::tick(const ArenaInput& input, double dtSeconds) {
    if (!std::isfinite(dtSeconds) || dtSeconds <= 0.0) {
        throw std::invalid_argument("Arena update delta must be finite and positive.");
    }
    previous_ = snapshot();
    if (outcome_ != ArenaOutcome::InProgress) {
        return;
    }

    fireCooldownSeconds_ = decrementCooldown(fireCooldownSeconds_, dtSeconds);
    enemyDamageCooldownSeconds_ =
        decrementCooldown(enemyDamageCooldownSeconds_, dtSeconds);

    const auto dt = static_cast<float>(dtSeconds);
    const auto turn = static_cast<float>(input.turnRight) -
                     static_cast<float>(input.turnLeft);
    player_.headingRadians = std::remainder(
        player_.headingRadians + turn * PlayerTurnRateRadiansPerSecond * dt,
        2.0F * std::numbers::pi_v<float>);

    const auto throttle = static_cast<float>(input.moveForward) -
                          static_cast<float>(input.moveBackward);
    const auto travelMeters = throttle * PlayerSpeedMetersPerSecond * dt;
    player_.xMeters += std::cos(player_.headingRadians) * travelMeters;
    player_.yMeters += std::sin(player_.headingRadians) * travelMeters;
    clampToArena(player_);

    if (input.fire && fireCooldownSeconds_ == 0.0) {
        projectiles_.push_back({
            player_.xMeters + std::cos(player_.headingRadians) * 2.0F,
            player_.yMeters + std::sin(player_.headingRadians) * 2.0F,
            std::cos(player_.headingRadians) * ProjectileSpeedMetersPerSecond,
            std::sin(player_.headingRadians) * ProjectileSpeedMetersPerSecond,
            nextProjectileId_++
        });
        fireCooldownSeconds_ = FireCooldownSeconds;
    }

    const auto enemyDeltaX = player_.xMeters - enemy_.xMeters;
    const auto enemyDeltaY = player_.yMeters - enemy_.yMeters;
    const auto enemyDistanceMeters = std::hypot(enemyDeltaX, enemyDeltaY);
    if (enemyDistanceMeters > 3.0F) {
        enemy_.headingRadians = std::atan2(enemyDeltaY, enemyDeltaX);
        const auto travelMeters = EnemySpeedMetersPerSecond * dt;
        enemy_.xMeters += enemyDeltaX / enemyDistanceMeters * travelMeters;
        enemy_.yMeters += enemyDeltaY / enemyDistanceMeters * travelMeters;
        clampToArena(enemy_);
    } else if (enemyDamageCooldownSeconds_ == 0.0) {
        if (player_.health > 0) {
            --player_.health;
        }
        enemyDamageCooldownSeconds_ = EnemyDamageCooldownSeconds;
        if (player_.health == 0) {
            outcome_ = ArenaOutcome::Defeat;
        }
    }

    for (auto& projectile : projectiles_) {
        projectile.xMeters += projectile.velocityXMetersPerSecond * dt;
        projectile.yMeters += projectile.velocityYMetersPerSecond * dt;
    }
    std::erase_if(projectiles_, [this](const ArenaProjectile& projectile) {
        if (enemy_.health > 0 &&
            squaredDistanceMeters(
                projectile.xMeters, projectile.yMeters, enemy_.xMeters, enemy_.yMeters) <=
                HitRadiusSquaredMeters) {
            --enemy_.health;
            if (enemy_.health == 0) {
                outcome_ = ArenaOutcome::Victory;
            }
            return true;
        }
        return projectile.xMeters < ArenaMinimumMeters ||
               projectile.xMeters > ArenaMaximumMeters ||
               projectile.yMeters < ArenaMinimumMeters ||
               projectile.yMeters > ArenaMaximumMeters;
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

ArenaSnapshot ArenaSimulation::snapshot() const {
    return {player_, enemy_, projectiles_, outcome_};
}

ArenaSnapshot ArenaSimulation::interpolatedState(double alpha) const {
    if (!std::isfinite(alpha) || alpha < 0.0 || alpha > 1.0) {
        throw std::invalid_argument("Interpolation alpha must be between zero and one.");
    }

    auto result = snapshot();
    const auto interpolation = static_cast<float>(alpha);
    result.player.xMeters = std::lerp(previous_.player.xMeters, player_.xMeters, interpolation);
    result.player.yMeters = std::lerp(previous_.player.yMeters, player_.yMeters, interpolation);
    result.player.headingRadians = ModernClockLoop::interpolateAngleRadians(
        previous_.player.headingRadians, player_.headingRadians, interpolation);
    result.enemy.xMeters = std::lerp(previous_.enemy.xMeters, enemy_.xMeters, interpolation);
    result.enemy.yMeters = std::lerp(previous_.enemy.yMeters, enemy_.yMeters, interpolation);
    result.enemy.headingRadians = ModernClockLoop::interpolateAngleRadians(
        previous_.enemy.headingRadians, enemy_.headingRadians, interpolation);

    for (auto& projectile : result.projectiles) {
        const auto previous = std::find_if(
            previous_.projectiles.begin(), previous_.projectiles.end(),
            [&projectile](const ArenaProjectile& candidate) {
                return candidate.id == projectile.id;
            });
        if (previous != previous_.projectiles.end()) {
            projectile.xMeters =
                std::lerp(previous->xMeters, projectile.xMeters, interpolation);
            projectile.yMeters =
                std::lerp(previous->yMeters, projectile.yMeters, interpolation);
        }
    }
    return result;
}

} // namespace es2
