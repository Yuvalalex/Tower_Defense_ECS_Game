#include "Game.h"

#include "Engine.h"
#include "GameConfig.h"
#include "Lecturer.h"

#include <vector>

namespace grade_defense {
namespace {

using EntityId = bagel::id_type;
using engine::each;
using engine::get;

template <class... Components>
bagel::Mask maskOf()
{
    bagel::MaskBuilder builder;
    (builder.template set<Components>(), ...);
    return builder.build();
}

// The operating system's side of the input. It is not game state: InputSystem empties it on every update.
std::vector<RawInput>& inputBuffer()
{
    static std::vector<RawInput> buffer;
    return buffer;
}

template <class Component>
void destroyAllWith()
{
    each(maskOf<Component>(), [](EntityId id) { engine::destroy(id); });
}

void clearWorld()
{
    // Every entity in the design has at least one of these.
    destroyAllWith<Position>();
    destroyAllWith<TileTag>();
    destroyAllWith<LaneTarget>();
    destroyAllWith<ResourceBank>();
    destroyAllWith<PlayerInput>();
    destroyAllWith<WaveSpawner>();
    destroyAllWith<GameStatus>();
    destroyAllWith<EventQueue>();
}

} // namespace

GameSetup defaultSetup()
{
    return {{config::Semester.data(), config::Semester.size()}, config::StartHours};
}

void startGame(const GameSetup& setup)
{
    clearWorld();
    clearQueuedInput();
    resetLecturer();
    for (int row = 0; row < config::Rows; ++row) {
        createLane(row);
        for (int column = 0; column < config::Columns; ++column)
            createBoardTile({row, column}, Renderable{-1, 0, config::ColumnWidth, config::LaneHeight});
    }
    for (std::size_t i = 0; i < config::UnitSpecs.size(); ++i) {
        const auto kind = static_cast<UnitKind>(i);
        createUnitCard({kind}, {config::UnitSpecs[i].cost}, config::cardPosition(kind),
                       {config::CardWidth, config::CardHeight}, Renderable{static_cast<int>(i), 0, 46.f, 46.f});
    }
    createResourceBank(config::BaseClock, {setup.hours});
    createPlayerController();
    createWaveManager(setup.schedule);
    createGameState();
    createEventQueue();
}

void updateGame()
{
    each(maskOf<EventQueue>(), [](EntityId id) { get<EventQueue>(id).count = 0; });
    if (viewGame().state != RoundState::Running) {
        clearQueuedInput();
        return;
    }
    // 1. Player actions. During a call the lecturer plays instead of the player.
    updateLecturer();
    InputSystem::update();
    ResourceCollectionSystem::update();
    UnitPlacementSystem::update();
    UnitRemovalSystem::update();
    // 2. Creation and movement.
    ResourceGenerationSystem::update();
    WaveSpawnSystem::update();
    AssignmentAISystem::update();
    MovementSystem::update();
    // 3. Targets, hits and grades.
    CoffeeSystem::update();
    LaneTargetSystem::update();
    ShootingSystem::update();
    ProjectileCollisionSystem::update();
    AssignmentAttackSystem::update();
    GradeSystem::update();
    // 4. Cleanup and result. The front end calls RenderingSystem::update() once per displayed frame.
    CleanupSystem::update();
    GameStateSystem::update();
}

void queueInput(const RawInput& input) { inputBuffer().push_back(input); }
std::span<const RawInput> queuedInput() { return inputBuffer(); }
void clearQueuedInput() { inputBuffer().clear(); }

GameView viewGame()
{
    GameView view{};
    each(maskOf<Average, GameStatus>(), [&](EntityId id) {
        view.state = get<GameStatus>(id).state;
        view.average = get<Average>(id).current;
    });
    each(maskOf<ResourceBank>(), [&](EntityId id) { view.hours = get<ResourceBank>(id).hours; });
    each(maskOf<WaveSchedule, WaveProgress>(), [&](EntityId id) {
        const auto& progress = get<WaveProgress>(id);
        view.wave = progress.currentWave;
        view.waveSeconds = progress.elapsedSeconds;
        view.nextEvent = progress.nextEvent;
        view.eventCount = get<WaveSchedule>(id).count;
    });
    return view;
}

std::span<const GameEvent> gameEvents()
{
    std::span<const GameEvent> result;
    each(maskOf<EventQueue>(), [&](EntityId id) {
        const auto& queue = get<EventQueue>(id);
        result = {queue.events, queue.count};
    });
    return result;
}

void emitEvent(const GameEvent& event)
{
    each(maskOf<EventQueue>(), [&](EntityId id) {
        auto& queue = get<EventQueue>(id);
        if (queue.count < EventQueueCapacity) queue.events[queue.count++] = event;
    });
}

TargetingStats& targetingStats()
{
    static TargetingStats stats;
    return stats;
}

EntityId spawnUnit(UnitKind kind, GridCell cell)
{
    const auto& unit = config::spec(kind);
    const Position position{config::columnX(cell.column), config::laneY(cell.row)};
    const Health health{unit.health, unit.health};
    const Renderable visual{static_cast<int>(kind), 0, config::UnitSize, config::UnitSize};
    switch (kind) {
    case UnitKind::NoteTaker:
        return createNoteTaker(position, cell, health, config::UnitCollider, config::NoteTakerProducer, visual);
    case UnitKind::CoffeeMachine:
        return createCoffeeMachine(position, cell, health, config::UnitCollider, config::CoffeeMachineAura, visual);
    case UnitKind::Tutor:
        break;
    }
    return createTutor(position, cell, health, config::UnitCollider, config::TutorShooter, visual);
}

EntityId spawnAssignment(AssignmentKind kind, int row)
{
    const auto& assignment = config::spec(kind);
    return createAssignment({config::SpawnX, config::laneY(row)}, {-assignment.speed, 0.f},
                            {assignment.health, assignment.health}, assignment.collider, assignment.attack,
                            {assignment.penalty},
                            Renderable{config::HomeworkSprite + static_cast<int>(kind), 0, assignment.size, assignment.size});
}

} // namespace grade_defense
