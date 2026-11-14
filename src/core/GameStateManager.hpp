#pragma once

namespace es2 {

enum class GameState {
    Shell,
    Simulation
};

enum class GameCommand {
    Confirm,
    Back,
    None
};

enum class GameCommandResult {
    Unhandled,
    StateChanged,
    ExitRequested
};

class GameStateManager {
public:
    GameState currentState() const noexcept;
    bool transitionTo(GameState nextState) noexcept;
    GameCommandResult handleCommand(GameCommand command) noexcept;

private:
    GameState currentState_ = GameState::Shell;
};

} // namespace es2
