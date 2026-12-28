// TEMPORARY stand-in for the course engine header "bagel.h".
//
// It provides only the calls GradeDefense.h/.cpp already make, plus the few that src/Engine.h needs, so the
// game can be built and tested without the engine. It is not the course engine. To switch:
//   cmake -B build -DBAGEL_DIR=/path/to/folder/with/the/real/bagel.h
// If the real engine names something differently, adapt src/Engine.h and the creation code in GradeDefense.cpp.
#pragma once

#include <bitset>
#include <cassert>
#include <cstddef>
#include <vector>

namespace bagel {

using EntityId = int;

struct Entity {
    EntityId id{-1};
};

inline constexpr std::size_t MaxComponents = 64;

class Mask {
public:
    // True when every bit of `required` is also set here.
    bool test(const Mask& required) const { return (bits & required.bits) == required.bits; }
    void set(int index) { bits.set(static_cast<std::size_t>(index)); }
    void clear(int index) { bits.reset(static_cast<std::size_t>(index)); }
    void clear() { bits.reset(); }

private:
    std::bitset<MaxComponents> bits;
};

class MaskBuilder {
public:
    MaskBuilder& set(int index)
    {
        mask.set(index);
        return *this;
    }
    Mask build() const { return mask; }

private:
    Mask mask;
};

struct ComponentCounter {
    static int next()
    {
        static int count = 0;
        assert(count < static_cast<int>(MaxComponents));
        return count++;
    }
};

template <class T>
struct ComponentInfo {
    inline static const int Index = ComponentCounter::next();
};

// Indexed directly by entity id.
template <class T>
class DenseStore {
public:
    static void add(EntityId id, const T& value)
    {
        if (static_cast<std::size_t>(id) >= data.size()) data.resize(static_cast<std::size_t>(id) + 1);
        data[static_cast<std::size_t>(id)] = value;
    }
    static void remove(EntityId) {}
    static T& get(EntityId id) { return data[static_cast<std::size_t>(id)]; }

private:
    inline static std::vector<T> data;
};

// Sparse set: values are contiguous, removal swaps with the last value.
template <class T>
class SparseStore {
public:
    static void add(EntityId id, const T& value)
    {
        if (static_cast<std::size_t>(id) >= sparse.size()) sparse.resize(static_cast<std::size_t>(id) + 1, -1);
        int& slot = sparse[static_cast<std::size_t>(id)];
        if (slot >= 0) {
            data[static_cast<std::size_t>(slot)] = value;
            return;
        }
        slot = static_cast<int>(data.size());
        data.push_back(value);
        owners.push_back(id);
    }
    static void remove(EntityId id)
    {
        const int slot = sparse[static_cast<std::size_t>(id)];
        const EntityId last = owners.back();
        data[static_cast<std::size_t>(slot)] = data.back();
        owners[static_cast<std::size_t>(slot)] = last;
        sparse[static_cast<std::size_t>(last)] = slot;
        sparse[static_cast<std::size_t>(id)] = -1;
        data.pop_back();
        owners.pop_back();
    }
    static T& get(EntityId id) { return data[static_cast<std::size_t>(sparse[static_cast<std::size_t>(id)])]; }

private:
    inline static std::vector<int> sparse;
    inline static std::vector<EntityId> owners;
    inline static std::vector<T> data;
};

// No data: the bit in the entity mask is the whole component.
template <class T>
class TaggedStore {
public:
    static void add(EntityId, const T&) {}
    static void remove(EntityId) {}
};

template <class T>
struct StoreType {
    using Type = DenseStore<T>;
};

class World {
public:
    static Entity createEntity()
    {
        if (!freeIds.empty()) {
            const EntityId id = freeIds.back();
            freeIds.pop_back();
            return {id};
        }
        masks.emplace_back();
        return {static_cast<EntityId>(masks.size()) - 1};
    }

    static void destroyEntity(Entity entity)
    {
        for (int i = 0; i < static_cast<int>(MaxComponents); ++i) {
            if (removers[i] && masks[index(entity)].test(MaskBuilder{}.set(i).build())) removers[i](entity.id);
        }
        masks[index(entity)].clear();
        freeIds.push_back(entity.id);
    }

    template <class T>
    static void addComponent(Entity entity, const T& value)
    {
        StoreType<T>::Type::add(entity.id, value);
        masks[index(entity)].set(ComponentInfo<T>::Index);
        removers[ComponentInfo<T>::Index] = &StoreType<T>::Type::remove;
    }

    template <class T>
    static void removeComponent(Entity entity)
    {
        StoreType<T>::Type::remove(entity.id);
        masks[index(entity)].clear(ComponentInfo<T>::Index);
    }

    template <class T>
    static T& getComponent(Entity entity) { return StoreType<T>::Type::get(entity.id); }

    static const Mask& mask(Entity entity) { return masks[index(entity)]; }
    static int entityCount() { return static_cast<int>(masks.size()); } // Highest id ever used, plus one.

private:
    static std::size_t index(Entity entity) { return static_cast<std::size_t>(entity.id); }

    inline static std::vector<Mask> masks;
    inline static std::vector<EntityId> freeIds;
    inline static void (*removers[MaxComponents])(EntityId){};
};

} // namespace bagel
