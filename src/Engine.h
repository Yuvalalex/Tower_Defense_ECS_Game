#pragma once

// The only place where the systems touch bagel::World. A different engine version is adapted here. (GradeDefense.h/.cpp also use it, for storage, masks and creation.)

#include "bagel.h"

namespace grade_defense::engine {

inline bool matches(bagel::EntityId id, const bagel::Mask& required)
{
    return bagel::World::mask(bagel::Entity{id}).test(required);
}

// References stay valid only until the next entity or component is added or removed.
template <class T>
T& get(bagel::EntityId id)
{
    return bagel::World::getComponent<T>(bagel::Entity{id});
}

template <class T>
void add(bagel::EntityId id, const T& component)
{
    bagel::World::addComponent(bagel::Entity{id}, component);
}

template <class T>
void remove(bagel::EntityId id)
{
    bagel::World::removeComponent<T>(bagel::Entity{id});
}

inline void destroy(bagel::EntityId id) { bagel::World::destroyEntity(bagel::Entity{id}); }

// Calls visit(id) for each entity that has all the required components.
// Entities created during the pass may be missed until the next pass.
template <class Visit>
void each(const bagel::Mask& required, Visit visit)
{
    const int count = bagel::World::entityCount();
    for (int id = 0; id < count; ++id) {
        if (matches(id, required)) visit(bagel::EntityId{id});
    }
}

} // namespace grade_defense::engine
