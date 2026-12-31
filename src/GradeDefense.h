#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <optional>

// bagel.h uses std::max, std::countr_zero and realloc without including their headers, so it comes after them.
#if defined(_MSC_VER) && !defined(__clang__)
#define __attribute__(attributes) // bagel.h marks its registration objects with a GCC/Clang attribute.
#endif
#include "bagel.h"

// Storage names in bagel: PackedStorage keeps values contiguous (the design document's "sparse" components),
// SparseStorage is an array indexed by entity id (the document's "dense" components, bagel's default),
// and TaggedStorage holds no data.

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
    bagel::id_type targetId; // Tile or collectible.
    std::optional<bagel::id_type> cardId{}; // Selection at the time of placement.
};

struct WaveSpawn {
    std::size_t wave;
    float timeSeconds; // Relative to the start of this wave.
    AssignmentKind kind;
    int row;
};

// Preferred storage: Sparse; most visible entities have world coordinates.
struct Position {
    float x{};
    float y{};
};

// Preferred storage: Tag; identifies board tiles even when defenders also have a GridCell.
struct TileTag {};

// Preferred storage: Packed; only tiles and placed defenders use board coordinates.
struct GridCell {
    int row;
    int column;
};

// Preferred storage: Sparse; most entities on the board are drawn.
struct Renderable {
    int spriteId{-1}; // Placeholder until a sprite is assigned.
    int frame{};
    float width{};
    float height{};
};

// Preferred storage: Sparse; moving assignments and solutions are updated every frame.
struct Velocity {
    float xPerSecond;
    float yPerSecond;
};

// Preferred storage: Sparse; all defenders and assignments take damage.
struct Health {
    int current;
    int maximum;
};

// Preferred storage: Sparse; most interactive entities need hit testing.
struct Collider {
    float width;
    float height;
};

// Preferred storage: Packed; only solutions and study hours expire.
struct Lifetime {
    float remainingSeconds;
};

// Preferred storage: Tag; identifies placed defenses without storing data.
struct DefenderTag {};

// Preferred storage: Tag; identifies incoming assignments without storing data.
struct AssignmentTag {};

// Preferred storage: Packed; only tutors shoot solutions.
struct Shooter {
    float intervalSeconds;
    float projectileSpeed;
    int damage;
    float remainingSeconds{};
};

// Preferred storage: Packed; only flying solutions carry impact damage.
struct Projectile {
    int damage;
};

// Preferred storage: Packed; only note takers generate study hours.
struct StudyProducer {
    int hoursPerCycle;
    float intervalSeconds;
    float remainingSeconds{intervalSeconds};
};

// Preferred storage: Packed; only coffee machines affect nearby tutors.
struct CoffeeAura {
    int radiusInCells;
    float rateMultiplier;
};

// Preferred storage: Packed; only tutors in range have this temporary bonus.
struct CoffeeBoost {
    float rateMultiplier;
};

// Preferred storage: Packed; only assignments remember a blocker.
struct AssignmentAI {
    AssignmentState state{AssignmentState::Moving};
    std::optional<bagel::id_type> blockerId{};
};

// Preferred storage: Packed; only assignments attack at close range.
struct MeleeAttack {
    int damage;
    float intervalSeconds;
    float remainingSeconds{};
};

// Preferred storage: Packed; only assignments can lower the average.
struct GradePenalty {
    int points;
};

// Preferred storage: Packed; only study hour pickups carry a reward.
struct Collectible {
    int hours;
};

// Preferred storage: Packed; one entity holds the shared balance.
struct ResourceBank {
    int hours{};
};

// Preferred storage: Packed; only the bank times free study hours.
struct StudyClock {
    float intervalSeconds;
    float remainingSeconds{intervalSeconds};
};

// Preferred storage: Packed; only selection cards display a price.
struct UnitCost {
    int hours;
};

// Preferred storage: Packed; only cards specify which unit to place.
struct UnitType {
    UnitKind kind;
};

// Preferred storage: Packed; one controller holds the input queue.
struct PlayerInput {
    std::optional<bagel::id_type> selectedCardId{};
    InputMode mode{InputMode::Placement};
    InputRequest pending[InputQueueCapacity]{};
    std::size_t pendingCount{};
};

// Preferred storage: Packed; only occupied tiles reference a defender.
struct Occupied {
    bagel::id_type defenderId;
};

// Preferred storage: Packed; one target per lane is cached.
struct LaneTarget {
    int row;
    std::optional<bagel::id_type> assignmentId{};
};

// Preferred storage: Tag; identifies the wave manager without storing data.
struct WaveSpawner {};

// Preferred storage: Packed; only the manager references the ordered spawn list.
struct WaveSchedule {
    const WaveSpawn* entries{}; // The caller keeps this array alive for the game.
    std::size_t count{};
};

// Preferred storage: Packed; only the manager tracks the current wave.
struct WaveProgress {
    std::size_t currentWave{};
    float elapsedSeconds{};
    std::size_t nextEvent{};
};

// Preferred storage: Packed; one entity holds the semester average.
struct Average {
    int current{100};
    int passingGrade{60};
};

// Preferred storage: Packed; one entity tracks the result.
struct GameStatus {
    RoundState state{RoundState::Running};
};

enum class GameEventType {
    Placed, Removed, Denied, Collected, Fired, Hit, Solved, UnitHit, UnitLost, Submitted, WaveStarted, Won, Lost,
    LecturerCame, LecturerLeft
};
enum class DenyReason { NotEnoughHours, TileTaken, NothingToRemove };

struct GameEvent {
    GameEventType type;
    float x;
    float y;
    int value; // Hours, points, wave, or the numeric value of a kind or a DenyReason, depending on the type.
};

inline constexpr std::size_t EventQueueCapacity = 128;

// Preferred storage: Packed; one entity reports what happened in the last update.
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

bagel::id_type createTutor(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    Shooter shooter,
    Renderable visual = {},
    std::optional<CoffeeBoost> boost = {}
);

bagel::id_type createNoteTaker(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    StudyProducer producer,
    Renderable visual = {}
);

bagel::id_type createCoffeeMachine(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    CoffeeAura aura,
    Renderable visual = {}
);

bagel::id_type createAssignment(
    Position position,
    Velocity velocity,
    Health health,
    Collider collider,
    MeleeAttack attack,
    GradePenalty penalty,
    Renderable visual = {}
);

bagel::id_type createProjectile(
    Position position,
    Velocity velocity,
    Collider collider,
    Projectile projectile,
    Lifetime lifetime,
    Renderable visual = {}
);

bagel::id_type createStudyHours(
    Position position,
    Collider collider,
    Collectible reward,
    Lifetime lifetime,
    Renderable visual = {}
);

bagel::id_type createBoardTile(
    GridCell cell,
    Renderable visual = {},
    std::optional<Occupied> occupied = {}
);

bagel::id_type createLane(int row);

bagel::id_type createResourceBank(StudyClock clock, ResourceBank bank = {});

bagel::id_type createUnitCard(
    UnitType type,
    UnitCost cost,
    Position position,
    Collider collider,
    Renderable visual = {}
);

bagel::id_type createPlayerController();

bagel::id_type createWaveManager(WaveSchedule schedule);

bagel::id_type createGameState(Average average = {});

bagel::id_type createEventQueue();

} // namespace grade_defense

namespace bagel {

template <>
struct Storage<grade_defense::TileTag> {
    using type = TaggedStorage<grade_defense::TileTag>;
};

template <>
struct Storage<grade_defense::GridCell> {
    using type = PackedStorage<grade_defense::GridCell>;
};

template <>
struct Storage<grade_defense::Lifetime> {
    using type = PackedStorage<grade_defense::Lifetime>;
};

template <>
struct Storage<grade_defense::DefenderTag> {
    using type = TaggedStorage<grade_defense::DefenderTag>;
};

template <>
struct Storage<grade_defense::AssignmentTag> {
    using type = TaggedStorage<grade_defense::AssignmentTag>;
};

template <>
struct Storage<grade_defense::Shooter> {
    using type = PackedStorage<grade_defense::Shooter>;
};

template <>
struct Storage<grade_defense::Projectile> {
    using type = PackedStorage<grade_defense::Projectile>;
};

template <>
struct Storage<grade_defense::StudyProducer> {
    using type = PackedStorage<grade_defense::StudyProducer>;
};

template <>
struct Storage<grade_defense::CoffeeAura> {
    using type = PackedStorage<grade_defense::CoffeeAura>;
};

template <>
struct Storage<grade_defense::CoffeeBoost> {
    using type = PackedStorage<grade_defense::CoffeeBoost>;
};

template <>
struct Storage<grade_defense::AssignmentAI> {
    using type = PackedStorage<grade_defense::AssignmentAI>;
};

template <>
struct Storage<grade_defense::MeleeAttack> {
    using type = PackedStorage<grade_defense::MeleeAttack>;
};

template <>
struct Storage<grade_defense::GradePenalty> {
    using type = PackedStorage<grade_defense::GradePenalty>;
};

template <>
struct Storage<grade_defense::Collectible> {
    using type = PackedStorage<grade_defense::Collectible>;
};

template <>
struct Storage<grade_defense::ResourceBank> {
    using type = PackedStorage<grade_defense::ResourceBank>;
};

template <>
struct Storage<grade_defense::StudyClock> {
    using type = PackedStorage<grade_defense::StudyClock>;
};

template <>
struct Storage<grade_defense::UnitCost> {
    using type = PackedStorage<grade_defense::UnitCost>;
};

template <>
struct Storage<grade_defense::UnitType> {
    using type = PackedStorage<grade_defense::UnitType>;
};

template <>
struct Storage<grade_defense::PlayerInput> {
    using type = PackedStorage<grade_defense::PlayerInput>;
};

template <>
struct Storage<grade_defense::Occupied> {
    using type = PackedStorage<grade_defense::Occupied>;
};

template <>
struct Storage<grade_defense::LaneTarget> {
    using type = PackedStorage<grade_defense::LaneTarget>;
};

template <>
struct Storage<grade_defense::WaveSpawner> {
    using type = TaggedStorage<grade_defense::WaveSpawner>;
};

template <>
struct Storage<grade_defense::WaveSchedule> {
    using type = PackedStorage<grade_defense::WaveSchedule>;
};

template <>
struct Storage<grade_defense::WaveProgress> {
    using type = PackedStorage<grade_defense::WaveProgress>;
};

template <>
struct Storage<grade_defense::Average> {
    using type = PackedStorage<grade_defense::Average>;
};

template <>
struct Storage<grade_defense::GameStatus> {
    using type = PackedStorage<grade_defense::GameStatus>;
};

template <>
struct Storage<grade_defense::EventQueue> {
    using type = PackedStorage<grade_defense::EventQueue>;
};

} // namespace bagel
