#pragma once

#include "bagel.h"

#include <cstddef>
#include <optional>

namespace grade_defense {

enum class UnitKind { Tutor, NoteTaker, CoffeeMachine };
enum class AssignmentKind { Homework, PopQuiz, FinalProject };
enum class InputMode { Placement, Removal };
enum class InputAction { Place, CollectHours, RemoveUnit };
enum class AssignmentState { Moving, Attacking };
enum class RoundState { Running, Won, Lost };

inline constexpr std::size_t InputQueueCapacity = 32;

struct InputRequest {
    InputAction action;
    bagel::EntityId targetId; // Tile or collectible.
    std::optional<bagel::EntityId> cardId{}; // Selection at the time of placement.
};

struct WaveSpawn {
    std::size_t wave;
    float timeSeconds; // Relative to the start of this wave.
    AssignmentKind kind;
    int row;
};

// Preferred storage: Dense; most visible entities have world coordinates.
struct Position {
    float x{};
    float y{};
};

// Preferred storage: Tag; identifies board tiles even when defenders also have a GridCell.
struct TileTag {};

// Preferred storage: Sparse; only tiles and placed defenders use board coordinates.
struct GridCell {
    int row;
    int column;
};

// Preferred storage: Dense; most entities on the board are drawn.
struct Renderable {
    int spriteId{-1}; // Placeholder until a sprite is assigned.
    int frame{};
    float width{};
    float height{};
};

// Preferred storage: Dense; moving assignments and solutions are updated every frame.
struct Velocity {
    float xPerSecond;
    float yPerSecond;
};

// Preferred storage: Dense; all defenders and assignments take damage.
struct Health {
    int current;
    int maximum;
};

// Preferred storage: Dense; most interactive entities need hit testing.
struct Collider {
    float width;
    float height;
};

// Preferred storage: Sparse; only solutions and study hours expire.
struct Lifetime {
    float remainingSeconds;
};

// Preferred storage: Tag; identifies placed defenses without storing data.
struct DefenderTag {};

// Preferred storage: Tag; identifies incoming assignments without storing data.
struct AssignmentTag {};

// Preferred storage: Sparse; only tutors shoot solutions.
struct Shooter {
    float intervalSeconds;
    float projectileSpeed;
    int damage;
    float remainingSeconds{};
};

// Preferred storage: Sparse; only flying solutions carry impact damage.
struct Projectile {
    int damage;
};

// Preferred storage: Sparse; only note takers generate study hours.
struct StudyProducer {
    int hoursPerCycle;
    float intervalSeconds;
    float remainingSeconds{intervalSeconds};
};

// Preferred storage: Sparse; only coffee machines affect nearby tutors.
struct CoffeeAura {
    int radiusInCells;
    float rateMultiplier;
};

// Preferred storage: Sparse; only tutors in range have this temporary bonus.
struct CoffeeBoost {
    float rateMultiplier;
};

// Preferred storage: Sparse; only assignments remember a blocker.
struct AssignmentAI {
    AssignmentState state{AssignmentState::Moving};
    std::optional<bagel::EntityId> blockerId{};
};

// Preferred storage: Sparse; only assignments attack at close range.
struct MeleeAttack {
    int damage;
    float intervalSeconds;
    float remainingSeconds{};
};

// Preferred storage: Sparse; only assignments can lower the average.
struct GradePenalty {
    int points;
};

// Preferred storage: Sparse; only study hour pickups carry a reward.
struct Collectible {
    int hours;
};

// Preferred storage: Sparse; one entity holds the shared balance.
struct ResourceBank {
    int hours{};
};

// Preferred storage: Sparse; only the bank times free study hours.
struct StudyClock {
    float intervalSeconds;
    float remainingSeconds{intervalSeconds};
};

// Preferred storage: Sparse; only selection cards display a price.
struct UnitCost {
    int hours;
};

// Preferred storage: Sparse; only cards specify which unit to place.
struct UnitType {
    UnitKind kind;
};

// Preferred storage: Sparse; one controller holds the input queue.
struct PlayerInput {
    std::optional<bagel::EntityId> selectedCardId{};
    InputMode mode{InputMode::Placement};
    InputRequest pending[InputQueueCapacity]{};
    std::size_t pendingCount{};
};

// Preferred storage: Sparse; only occupied tiles reference a defender.
struct Occupied {
    bagel::EntityId defenderId;
};

// Preferred storage: Sparse; one target per lane is cached.
struct LaneTarget {
    int row;
    std::optional<bagel::EntityId> assignmentId{};
};

// Preferred storage: Tag; identifies the wave manager without storing data.
struct WaveSpawner {};

// Preferred storage: Sparse; only the manager references the ordered spawn list.
struct WaveSchedule {
    const WaveSpawn* entries{}; // The caller keeps this array alive for the game.
    std::size_t count{};
};

// Preferred storage: Sparse; only the manager tracks the current wave.
struct WaveProgress {
    std::size_t currentWave{};
    float elapsedSeconds{};
    std::size_t nextEvent{};
};

// Preferred storage: Sparse; one entity holds the semester average.
struct Average {
    int current{100};
    int passingGrade{60};
};

// Preferred storage: Sparse; one entity tracks the result.
struct GameStatus {
    RoundState state{RoundState::Running};
};

enum class GameEventType {
    Placed, Removed, Denied, Collected, Fired, Hit, Solved, UnitHit, UnitLost, Submitted, WaveStarted, Won, Lost
};
enum class DenyReason { NotEnoughHours, TileTaken, NothingToRemove };

struct GameEvent {
    GameEventType type;
    float x;
    float y;
    int value; // Hours, points, wave, or the numeric value of a kind or a DenyReason, depending on the type.
};

inline constexpr std::size_t EventQueueCapacity = 128;

// Preferred storage: Sparse; one entity reports what happened in the last update.
// Not part of the design document: only sound and visual effects read it, no rule depends on it.
struct EventQueue {
    GameEvent events[EventQueueCapacity]{};
    std::size_t count{};
};

// Each mask describes one role. Check the more specific optional masks first.
struct InputSystem {
    static bagel::Mask ControllerMask();
    static bagel::Mask GameMask();
    static bagel::Mask CardMask();
    static bagel::Mask CollectibleMask();
    static bagel::Mask TileMask();
    static void update();
};

struct ResourceCollectionSystem {
    static bagel::Mask ControllerMask();
    static bagel::Mask CollectibleMask();
    static bagel::Mask BankMask();
    static void update();
};

struct UnitPlacementSystem {
    static bagel::Mask ControllerMask();
    static bagel::Mask CardMask();
    static bagel::Mask TileMask();
    static bagel::Mask OccupiedTileMask();
    static bagel::Mask BankMask();
    static void update();
};

struct UnitRemovalSystem {
    static bagel::Mask ControllerMask();
    static bagel::Mask OccupiedTileMask();
    static bagel::Mask DefenderMask();
    static void update();
};

struct ResourceGenerationSystem {
    static bagel::Mask ClockMask();
    static bagel::Mask ProducerMask();
    static void update();
};

struct WaveSpawnSystem {
    static bagel::Mask SpawnerMask();
    static bagel::Mask AssignmentMask();
    static void update();
};

struct AssignmentAISystem {
    static bagel::Mask AssignmentMask();
    static bagel::Mask DefenderMask();
    static void update();
};

struct MovementSystem {
    static bagel::Mask ProjectileMask();
    static bagel::Mask AssignmentMask();
    static void update();
};

struct CoffeeSystem {
    static bagel::Mask MachineMask();
    static bagel::Mask TutorMask();
    static bagel::Mask BoostedTutorMask();
    static void update();
};

struct LaneTargetSystem {
    static bagel::Mask LaneMask();
    static bagel::Mask AssignmentMask();
    static void update();
};

struct ShootingSystem {
    static bagel::Mask TutorMask();
    static bagel::Mask BoostedTutorMask();
    static bagel::Mask LaneMask();
    static bagel::Mask AssignmentMask();
    static void update();
};

struct ProjectileCollisionSystem {
    static bagel::Mask ProjectileMask();
    static bagel::Mask AssignmentMask();
    static void update();
};

struct AssignmentAttackSystem {
    static bagel::Mask AssignmentMask();
    static bagel::Mask DefenderMask();
    static void update();
};

struct GradeSystem {
    static bagel::Mask AssignmentMask();
    static bagel::Mask GameMask();
    static void update();
};

struct CleanupSystem {
    static bagel::Mask DamageableMask();
    static bagel::Mask ExpiringMask();
    static bagel::Mask PlacedDefenderMask();
    static bagel::Mask OccupiedTileMask();
    static void update();
};

struct GameStateSystem {
    static bagel::Mask GameMask();
    static bagel::Mask SpawnerMask();
    static bagel::Mask AssignmentMask();
    static void update();
};

struct RenderingSystem {
    static bagel::Mask WorldPositionMask();
    static bagel::Mask TileMask();
    static bagel::Mask CardMask();
    static bagel::Mask BankMask();
    static bagel::Mask GameMask();
    static bagel::Mask SpawnerMask();
    static void update();
};

bagel::EntityId createTutor(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    Shooter shooter,
    Renderable visual = {},
    std::optional<CoffeeBoost> boost = {}
);

bagel::EntityId createNoteTaker(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    StudyProducer producer,
    Renderable visual = {}
);

bagel::EntityId createCoffeeMachine(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    CoffeeAura aura,
    Renderable visual = {}
);

bagel::EntityId createAssignment(
    Position position,
    Velocity velocity,
    Health health,
    Collider collider,
    MeleeAttack attack,
    GradePenalty penalty,
    Renderable visual = {}
);

bagel::EntityId createProjectile(
    Position position,
    Velocity velocity,
    Collider collider,
    Projectile projectile,
    Lifetime lifetime,
    Renderable visual = {}
);

bagel::EntityId createStudyHours(
    Position position,
    Collider collider,
    Collectible reward,
    Lifetime lifetime,
    Renderable visual = {}
);

bagel::EntityId createBoardTile(
    GridCell cell,
    Renderable visual = {},
    std::optional<Occupied> occupied = {}
);

bagel::EntityId createLane(int row);

bagel::EntityId createResourceBank(StudyClock clock, ResourceBank bank = {});

bagel::EntityId createUnitCard(
    UnitType type,
    UnitCost cost,
    Position position,
    Collider collider,
    Renderable visual = {}
);

bagel::EntityId createPlayerController();

bagel::EntityId createWaveManager(WaveSchedule schedule);

bagel::EntityId createGameState(Average average = {});

bagel::EntityId createEventQueue();

} // namespace grade_defense

namespace bagel {

template <>
struct StoreType<grade_defense::TileTag> {
    using Type = TaggedStore<grade_defense::TileTag>;
};

template <>
struct StoreType<grade_defense::GridCell> {
    using Type = SparseStore<grade_defense::GridCell>;
};

template <>
struct StoreType<grade_defense::Lifetime> {
    using Type = SparseStore<grade_defense::Lifetime>;
};

template <>
struct StoreType<grade_defense::DefenderTag> {
    using Type = TaggedStore<grade_defense::DefenderTag>;
};

template <>
struct StoreType<grade_defense::AssignmentTag> {
    using Type = TaggedStore<grade_defense::AssignmentTag>;
};

template <>
struct StoreType<grade_defense::Shooter> {
    using Type = SparseStore<grade_defense::Shooter>;
};

template <>
struct StoreType<grade_defense::Projectile> {
    using Type = SparseStore<grade_defense::Projectile>;
};

template <>
struct StoreType<grade_defense::StudyProducer> {
    using Type = SparseStore<grade_defense::StudyProducer>;
};

template <>
struct StoreType<grade_defense::CoffeeAura> {
    using Type = SparseStore<grade_defense::CoffeeAura>;
};

template <>
struct StoreType<grade_defense::CoffeeBoost> {
    using Type = SparseStore<grade_defense::CoffeeBoost>;
};

template <>
struct StoreType<grade_defense::AssignmentAI> {
    using Type = SparseStore<grade_defense::AssignmentAI>;
};

template <>
struct StoreType<grade_defense::MeleeAttack> {
    using Type = SparseStore<grade_defense::MeleeAttack>;
};

template <>
struct StoreType<grade_defense::GradePenalty> {
    using Type = SparseStore<grade_defense::GradePenalty>;
};

template <>
struct StoreType<grade_defense::Collectible> {
    using Type = SparseStore<grade_defense::Collectible>;
};

template <>
struct StoreType<grade_defense::ResourceBank> {
    using Type = SparseStore<grade_defense::ResourceBank>;
};

template <>
struct StoreType<grade_defense::StudyClock> {
    using Type = SparseStore<grade_defense::StudyClock>;
};

template <>
struct StoreType<grade_defense::UnitCost> {
    using Type = SparseStore<grade_defense::UnitCost>;
};

template <>
struct StoreType<grade_defense::UnitType> {
    using Type = SparseStore<grade_defense::UnitType>;
};

template <>
struct StoreType<grade_defense::PlayerInput> {
    using Type = SparseStore<grade_defense::PlayerInput>;
};

template <>
struct StoreType<grade_defense::Occupied> {
    using Type = SparseStore<grade_defense::Occupied>;
};

template <>
struct StoreType<grade_defense::LaneTarget> {
    using Type = SparseStore<grade_defense::LaneTarget>;
};

template <>
struct StoreType<grade_defense::WaveSpawner> {
    using Type = TaggedStore<grade_defense::WaveSpawner>;
};

template <>
struct StoreType<grade_defense::WaveSchedule> {
    using Type = SparseStore<grade_defense::WaveSchedule>;
};

template <>
struct StoreType<grade_defense::WaveProgress> {
    using Type = SparseStore<grade_defense::WaveProgress>;
};

template <>
struct StoreType<grade_defense::Average> {
    using Type = SparseStore<grade_defense::Average>;
};

template <>
struct StoreType<grade_defense::GameStatus> {
    using Type = SparseStore<grade_defense::GameStatus>;
};

template <>
struct StoreType<grade_defense::EventQueue> {
    using Type = SparseStore<grade_defense::EventQueue>;
};

} // namespace bagel
