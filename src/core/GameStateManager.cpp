#include "core/GameStateManager.hpp"

namespace es2 {
namespace {

bool isKnownState(GameState state) noexcept {
    switch (state) {
    case GameState::Shell:
    case GameState::Simulation:
        return true;
    }
    return false;
}

} // namespace

GameState GameStateManager::currentState() const noexcept {
    return currentState_;
}

bool GameStateManager::transitionTo(GameState nextState) noexcept {
    if (!isKnownState(nextState)) {
        return false;
    }
    currentState_ = nextState;
    return true;
}

GameCommandResult GameStateManager::handleCommand(GameCommand command) noexcept {
    switch (command) {
    case GameCommand::Confirm:
        if (currentState_ == GameState::Shell) {
            currentState_ = GameState::Simulation;
            return GameCommandResult::StateChanged;
        }
        return GameCommandResult::Unhandled;
    case GameCommand::Back:
        if (currentState_ == GameState::Simulation) {
            currentState_ = GameState::Shell;
            return GameCommandResult::StateChanged;
        }
        if (currentState_ == GameState::Shell) {
            return GameCommandResult::ExitRequested;
        }
        return GameCommandResult::Unhandled;
    case GameCommand::None:
        return GameCommandResult::Unhandled;
    }
    return GameCommandResult::Unhandled;
}

} // namespace es2
