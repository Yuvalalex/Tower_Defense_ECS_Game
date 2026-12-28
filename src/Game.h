#pragma once

// Everything a front end needs: the window in main.cpp, the tests, or a trainer that runs without graphics.
// This header and the grade_core library do not depend on SDL.

#include "GradeDefense.h"

#include <optional>
#include <span>

namespace grade_defense {

struct GameSetup {
    WaveSchedule schedule;
    int hours;
};
GameSetup defaultSetup();

// Clears the world and builds the board, the lanes, the cards and the managers.
void startGame(const GameSetup& setup = defaultSetup());

// Runs every system except rendering once, in the design's update order. Does nothing once the round has ended.
void updateGame();

// Raw player input, in logical pixels. InputSystem turns it into requests on the next update.
struct RawInput {
    enum class Kind { Click, SelectCard, ToggleRemoval, Cancel } kind;
    float x{}, y{};
    UnitKind card{};
};
void queueInput(const RawInput& input);
std::span<const RawInput> queuedInput();
void clearQueuedInput();

struct GameView {
    RoundState state;
    int average;
    int hours;
    std::size_t wave;
    float waveSeconds;
    std::size_t nextEvent;
    std::size_t eventCount;
};
GameView viewGame();

// Events of the last update only.
std::span<const GameEvent> gameEvents();
void emitEvent(const GameEvent& event);

// ---- target selection, shared by ShootingSystem and the performance comparison
struct TargetingStats {
    std::size_t checks{}; // Assignments examined.
};
TargetingStats& targetingStats();

// Full search: the assignment closest to the submission line that is still in front of x.
std::optional<bagel::EntityId> searchTarget(int row, float x);
// Uses the lane leader found by LaneTargetSystem, and searches only when the leader has passed x.
std::optional<bagel::EntityId> sharedTarget(std::optional<bagel::EntityId> leader, int row, float x);

bagel::EntityId spawnUnit(UnitKind kind, GridCell cell);
bagel::EntityId spawnAssignment(AssignmentKind kind, int row);

} // namespace grade_defense
