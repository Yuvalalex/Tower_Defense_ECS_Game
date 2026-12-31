#pragma once

// The only place where the systems touch bagel::World. A different engine version is adapted here.
// GradeDefense.h/.cpp also depend on the engine, for storage, masks and creation.

#include "GradeDefense.h"

namespace grade_defense::engine {

template <class... Components>
struct ComponentList {
    static constexpr int Count = sizeof...(Components);

    static void removeAll(bagel::ent_type entity)
    {
        (removeIfPresent<Components>(entity), ...);
    }

private:
    template <class T>
    static void removeIfPresent(bagel::ent_type entity)
    {
        if (bagel::World::mask(entity).test(bagel::Component<T>::Bit)) bagel::World::delComponent<T>(entity);
    }
};

// Every component in GradeDefense.h. destroy() relies on this list being complete.
using AllComponents = ComponentList<
    Position, TileTag, GridCell, Renderable, Velocity, Health, Collider, Lifetime, DefenderTag, AssignmentTag,
    Shooter, Projectile, StudyProducer, CoffeeAura, CoffeeBoost, AssignmentAI, MeleeAttack, GradePenalty,
    Collectible, ResourceBank, StudyClock, UnitCost, UnitType, PlayerInput, Occupied, LaneTarget, WaveSpawner,
    WaveSchedule, WaveProgress, Average, GameStatus, EventQueue>;
static_assert(AllComponents::Count <= bagel::MaxComponents, "Raise MaxComponents in bagel.h");
static_assert(AllComponents::Count <= 32, "bagel::Mask::bit shifts an int, so it supports at most 32 components");

inline bool matches(bagel::id_type id, const bagel::Mask& required)
{
    return bagel::World::mask(bagel::ent_type{id}).test(required);
}

// References stay valid only until the next entity or component is added or removed.
template <class T>
T& get(bagel::id_type id)
{
    return bagel::World::getComponent<T>(bagel::ent_type{id});
}

// The entity must not have the component yet: PackedStorage would keep both values.
template <class T>
void add(bagel::id_type id, const T& component)
{
    bagel::World::addComponent(bagel::ent_type{id}, component);
}

template <class T>
void remove(bagel::id_type id)
{
    bagel::World::delComponent<T>(bagel::ent_type{id});
}

// With bagel's default settings deleteEntity leaves the values behind in PackedStorage, so they are removed first.
inline void destroy(bagel::id_type id)
{
    AllComponents::removeAll(bagel::ent_type{id});
    bagel::World::deleteEntity(bagel::ent_type{id});
}

// Calls visit(id) for each entity that has all the required components.
// Entities created during the pass may be missed until the next pass.
template <class Visit>
void each(const bagel::Mask& required, Visit visit)
{
    const int count = bagel::World::maxId() + 1;
    for (int id = 0; id < count; ++id) {
        if (matches(id, required)) visit(bagel::id_type{id});
    }
}

} // namespace grade_defense::engine
