// Component masks and entity construction. The update() of each system is in Systems.cpp and Rendering.cpp.
#include "GradeDefense.h"

namespace grade_defense {
namespace {

template <class... Components>
bagel::Mask makeMask()
{
    bagel::MaskBuilder builder;
    (builder.set(bagel::ComponentInfo<Components>::Index), ...);
    return builder.build();
}

} // namespace

bagel::Mask InputSystem::ControllerMask()
{
    return makeMask<PlayerInput>();
}

bagel::Mask InputSystem::GameMask()
{
    return makeMask<GameStatus>();
}

bagel::Mask InputSystem::CardMask()
{
    return makeMask<UnitType, Position, Collider>();
}

bagel::Mask InputSystem::CollectibleMask()
{
    return makeMask<Collectible, Position, Collider>();
}

bagel::Mask InputSystem::TileMask()
{
    return makeMask<TileTag, GridCell>();
}

bagel::Mask ResourceCollectionSystem::ControllerMask()
{
    return makeMask<PlayerInput>();
}

bagel::Mask ResourceCollectionSystem::CollectibleMask()
{
    return makeMask<Collectible, Lifetime>();
}

bagel::Mask ResourceCollectionSystem::BankMask()
{
    return makeMask<ResourceBank>();
}

bagel::Mask UnitPlacementSystem::ControllerMask()
{
    return makeMask<PlayerInput>();
}

bagel::Mask UnitPlacementSystem::CardMask()
{
    return makeMask<UnitType, UnitCost>();
}

bagel::Mask UnitPlacementSystem::TileMask()
{
    return makeMask<TileTag, GridCell>();
}

bagel::Mask UnitPlacementSystem::OccupiedTileMask()
{
    return makeMask<TileTag, GridCell, Occupied>();
}

bagel::Mask UnitPlacementSystem::BankMask()
{
    return makeMask<ResourceBank>();
}

bagel::Mask UnitRemovalSystem::ControllerMask()
{
    return makeMask<PlayerInput>();
}

bagel::Mask UnitRemovalSystem::OccupiedTileMask()
{
    return makeMask<TileTag, GridCell, Occupied>();
}

bagel::Mask UnitRemovalSystem::DefenderMask()
{
    return makeMask<DefenderTag, Health>();
}

bagel::Mask ResourceGenerationSystem::ClockMask()
{
    return makeMask<StudyClock>();
}

bagel::Mask ResourceGenerationSystem::ProducerMask()
{
    return makeMask<StudyProducer, Position, Health>();
}

bagel::Mask WaveSpawnSystem::SpawnerMask()
{
    return makeMask<WaveSpawner, WaveSchedule, WaveProgress>();
}

bagel::Mask WaveSpawnSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, Health>();
}

bagel::Mask AssignmentAISystem::AssignmentMask()
{
    return makeMask<AssignmentTag, AssignmentAI, Position, Collider, Health>();
}

bagel::Mask AssignmentAISystem::DefenderMask()
{
    return makeMask<DefenderTag, Position, Collider, Health>();
}

bagel::Mask MovementSystem::ProjectileMask()
{
    return makeMask<Projectile, Position, Velocity>();
}

bagel::Mask MovementSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, AssignmentAI, Position, Velocity, Health>();
}

bagel::Mask CoffeeSystem::MachineMask()
{
    return makeMask<CoffeeAura, GridCell, Health>();
}

bagel::Mask CoffeeSystem::TutorMask()
{
    return makeMask<Shooter, GridCell, Health>();
}

bagel::Mask CoffeeSystem::BoostedTutorMask()
{
    return makeMask<Shooter, GridCell, Health, CoffeeBoost>();
}

bagel::Mask LaneTargetSystem::LaneMask()
{
    return makeMask<LaneTarget>();
}

bagel::Mask LaneTargetSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, Position, Health>();
}

bagel::Mask ShootingSystem::TutorMask()
{
    return makeMask<Shooter, Position, GridCell, Health>();
}

bagel::Mask ShootingSystem::BoostedTutorMask()
{
    return makeMask<Shooter, Position, GridCell, Health, CoffeeBoost>();
}

bagel::Mask ShootingSystem::LaneMask()
{
    return makeMask<LaneTarget>();
}

bagel::Mask ShootingSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, Position, Health>();
}

bagel::Mask ProjectileCollisionSystem::ProjectileMask()
{
    return makeMask<Projectile, Position, Collider>();
}

bagel::Mask ProjectileCollisionSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, Position, Collider, Health>();
}

bagel::Mask AssignmentAttackSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, AssignmentAI, MeleeAttack, Position, Collider, Health>();
}

bagel::Mask AssignmentAttackSystem::DefenderMask()
{
    return makeMask<DefenderTag, Position, Collider, Health>();
}

bagel::Mask GradeSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, Position, Health, GradePenalty>();
}

bagel::Mask GradeSystem::GameMask()
{
    return makeMask<Average>();
}

bagel::Mask CleanupSystem::DamageableMask()
{
    return makeMask<Health>();
}

bagel::Mask CleanupSystem::ExpiringMask()
{
    return makeMask<Lifetime>();
}

bagel::Mask CleanupSystem::PlacedDefenderMask()
{
    return makeMask<Health, DefenderTag, GridCell>();
}

bagel::Mask CleanupSystem::OccupiedTileMask()
{
    return makeMask<TileTag, GridCell, Occupied>();
}

bagel::Mask GameStateSystem::GameMask()
{
    return makeMask<Average, GameStatus>();
}

bagel::Mask GameStateSystem::SpawnerMask()
{
    return makeMask<WaveSchedule, WaveProgress>();
}

bagel::Mask GameStateSystem::AssignmentMask()
{
    return makeMask<AssignmentTag, Health>();
}

bagel::Mask RenderingSystem::WorldPositionMask()
{
    return makeMask<Renderable, Position>();
}

bagel::Mask RenderingSystem::TileMask()
{
    return makeMask<Renderable, TileTag, GridCell>();
}

bagel::Mask RenderingSystem::CardMask()
{
    return makeMask<Renderable, Position, UnitCost>();
}

bagel::Mask RenderingSystem::BankMask()
{
    return makeMask<ResourceBank>();
}

bagel::Mask RenderingSystem::GameMask()
{
    return makeMask<Average, GameStatus>();
}

bagel::Mask RenderingSystem::SpawnerMask()
{
    return makeMask<WaveProgress, WaveSchedule>();
}

bagel::EntityId createTutor(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    Shooter shooter,
    Renderable visual,
    std::optional<CoffeeBoost> boost
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, cell);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, health);
    bagel::World::addComponent(entity, collider);
    bagel::World::addComponent(entity, DefenderTag{});
    bagel::World::addComponent(entity, shooter);
    if (boost) {
        bagel::World::addComponent(entity, *boost);
    }
    return entity.id;
}

bagel::EntityId createNoteTaker(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    StudyProducer producer,
    Renderable visual
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, cell);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, health);
    bagel::World::addComponent(entity, collider);
    bagel::World::addComponent(entity, DefenderTag{});
    bagel::World::addComponent(entity, producer);
    return entity.id;
}

bagel::EntityId createCoffeeMachine(
    Position position,
    GridCell cell,
    Health health,
    Collider collider,
    CoffeeAura aura,
    Renderable visual
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, cell);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, health);
    bagel::World::addComponent(entity, collider);
    bagel::World::addComponent(entity, DefenderTag{});
    bagel::World::addComponent(entity, aura);
    return entity.id;
}

bagel::EntityId createAssignment(
    Position position,
    Velocity velocity,
    Health health,
    Collider collider,
    MeleeAttack attack,
    GradePenalty penalty,
    Renderable visual
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, velocity);
    bagel::World::addComponent(entity, health);
    bagel::World::addComponent(entity, collider);
    bagel::World::addComponent(entity, AssignmentTag{});
    bagel::World::addComponent(entity, AssignmentAI{});
    bagel::World::addComponent(entity, attack);
    bagel::World::addComponent(entity, penalty);
    return entity.id;
}

bagel::EntityId createProjectile(
    Position position,
    Velocity velocity,
    Collider collider,
    Projectile projectile,
    Lifetime lifetime,
    Renderable visual
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, velocity);
    bagel::World::addComponent(entity, collider);
    bagel::World::addComponent(entity, projectile);
    bagel::World::addComponent(entity, lifetime);
    return entity.id;
}

bagel::EntityId createStudyHours(
    Position position,
    Collider collider,
    Collectible reward,
    Lifetime lifetime,
    Renderable visual
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, collider);
    bagel::World::addComponent(entity, reward);
    bagel::World::addComponent(entity, lifetime);
    return entity.id;
}

bagel::EntityId createBoardTile(
    GridCell cell,
    Renderable visual,
    std::optional<Occupied> occupied
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, TileTag{});
    bagel::World::addComponent(entity, cell);
    bagel::World::addComponent(entity, visual);
    if (occupied) {
        bagel::World::addComponent(entity, *occupied);
    }
    return entity.id;
}

bagel::EntityId createLane(int row)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, LaneTarget{row});
    return entity.id;
}

bagel::EntityId createResourceBank(StudyClock clock, ResourceBank bank)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, bank);
    bagel::World::addComponent(entity, clock);
    return entity.id;
}

bagel::EntityId createUnitCard(
    UnitType type,
    UnitCost cost,
    Position position,
    Collider collider,
    Renderable visual
)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, type);
    bagel::World::addComponent(entity, cost);
    bagel::World::addComponent(entity, position);
    bagel::World::addComponent(entity, visual);
    bagel::World::addComponent(entity, collider);
    return entity.id;
}

bagel::EntityId createPlayerController()
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, PlayerInput{});
    return entity.id;
}

bagel::EntityId createWaveManager(WaveSchedule schedule)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, WaveSpawner{});
    bagel::World::addComponent(entity, schedule);
    bagel::World::addComponent(entity, WaveProgress{});
    return entity.id;
}

bagel::EntityId createGameState(Average average)
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, average);
    bagel::World::addComponent(entity, GameStatus{});
    return entity.id;
}

bagel::EntityId createEventQueue()
{
    const auto entity = bagel::World::createEntity();
    bagel::World::addComponent(entity, EventQueue{});
    return entity.id;
}

} // namespace grade_defense
