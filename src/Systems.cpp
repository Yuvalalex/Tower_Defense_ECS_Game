// The update() of every system except RenderingSystem. No SDL here: this file also runs in tests and in training.

#include "Engine.h"
#include "Game.h"
#include "GameConfig.h"
#include "Lecturer.h"

#include <algorithm>
#include <cmath>

namespace grade_defense {
namespace {

using EntityId = bagel::id_type;
using config::FixedStep;
using engine::each;
using engine::get;
using engine::matches;

int rowOf(EntityId id) { return config::rowAt(get<Position>(id).y); }
bool alive(EntityId id) { return get<Health>(id).current > 0; }

config::Rect boundsOf(EntityId id)
{
    const auto& position = get<Position>(id);
    const auto& collider = get<Collider>(id);
    return {position.x - collider.width / 2, position.y - collider.height / 2, collider.width, collider.height};
}

bool touchingInLane(EntityId a, EntityId b)
{
    const float reach = (get<Collider>(a).width + get<Collider>(b).width) / 2;
    return rowOf(a) == rowOf(b) && std::abs(get<Position>(a).x - get<Position>(b).x) <= reach;
}

// A unit blocks an assignment that touches it and has not passed its center.
bool blocks(EntityId defender, EntityId assignment)
{
    return alive(defender) && touchingInLane(defender, assignment)
        && get<Position>(defender).x <= get<Position>(assignment).x;
}

void emitAt(GameEventType type, Position position, int value = 0)
{
    emitEvent({type, position.x, position.y, value});
}

Position tileCenter(EntityId tile)
{
    const auto cell = get<GridCell>(tile);
    return {config::columnX(cell.column), config::laneY(cell.row)};
}

// Hands each pending request of one kind to `handle` once, in click order, and leaves the others queued.
template <class Handle>
void takeRequests(const bagel::Mask& controllerMask, InputAction action, Handle handle)
{
    each(controllerMask, [&](EntityId controller) {
        const PlayerInput input = get<PlayerInput>(controller); // A copy: handlers may create entities.
        PlayerInput rest = input;
        rest.pendingCount = 0;
        for (std::size_t i = 0; i < input.pendingCount; ++i) {
            const auto& request = input.pending[i];
            if (request.action == action) handle(request);
            else rest.pending[rest.pendingCount++] = request;
        }
        get<PlayerInput>(controller) = rest;
    });
}

bool anyLivingAssignment(const bagel::Mask& assignmentMask)
{
    bool found = false;
    each(assignmentMask, [&](EntityId id) { found = found || alive(id); });
    return found;
}

void pushRequest(PlayerInput& input, const InputRequest& request)
{
    if (input.pendingCount < InputQueueCapacity) input.pending[input.pendingCount++] = request;
}

void toggleRemoval(PlayerInput& input)
{
    input.mode = input.mode == InputMode::Removal ? InputMode::Placement : InputMode::Removal;
    input.selectedCardId.reset();
}

void toggleCard(PlayerInput& input, EntityId card)
{
    input.mode = InputMode::Placement;
    if (input.selectedCardId == card) input.selectedCardId.reset();
    else input.selectedCardId = card;
}

void applyClick(PlayerInput& input, float x, float y)
{
    if (config::RemoveButton.contains(x, y)) {
        toggleRemoval(input);
        return;
    }
    if (config::LecturerButton.contains(x, y)) {
        callLecturer();
        return;
    }

    std::optional<EntityId> card;
    each(InputSystem::CardMask(), [&](EntityId id) {
        if (boundsOf(id).contains(x, y)) card = id;
    });
    if (card) {
        toggleCard(input, *card);
        return;
    }

    // Study hours win over the tile below them. Of several overlapping pickups, take the closest to the cursor.
    std::optional<EntityId> pickup;
    float closest{};
    each(InputSystem::CollectibleMask(), [&](EntityId id) {
        const auto& position = get<Position>(id);
        const float distance = std::hypot(position.x - x, position.y - y);
        if (boundsOf(id).contains(x, y) && (!pickup || distance < closest)) {
            pickup = id;
            closest = distance;
        }
    });
    if (pickup) {
        pushRequest(input, {InputAction::CollectHours, *pickup});
        return;
    }

    each(InputSystem::TileMask(), [&](EntityId id) {
        const auto& cell = get<GridCell>(id);
        if (cell.row != config::rowAt(y) || cell.column != config::columnAt(x)) return;
        if (input.mode == InputMode::Removal) pushRequest(input, {InputAction::RemoveUnit, id});
        else if (input.selectedCardId) pushRequest(input, {InputAction::Place, id, input.selectedCardId});
    });
}

} // namespace

// ---------------------------------------------------------------- 1. player actions

void InputSystem::update()
{
    bool running = false;
    each(GameMask(), [&](EntityId id) { running = get<GameStatus>(id).state == RoundState::Running; });
    if (running) {
        each(ControllerMask(), [&](EntityId controller) {
            auto& input = get<PlayerInput>(controller); // Nothing below adds or removes components.
            for (const auto& raw : queuedInput()) {
                switch (raw.kind) {
                case RawInput::Kind::Click: applyClick(input, raw.x, raw.y); break;
                case RawInput::Kind::ToggleRemoval: toggleRemoval(input); break;
                case RawInput::Kind::CallLecturer: callLecturer(); break;
                case RawInput::Kind::SelectCard:
                    each(CardMask(), [&](EntityId card) {
                        if (get<UnitType>(card).kind == raw.card) toggleCard(input, card);
                    });
                    break;
                case RawInput::Kind::Cancel:
                    input.selectedCardId.reset();
                    input.mode = InputMode::Placement;
                    break;
                }
            }
        });
    }
    clearQueuedInput();
}

void ResourceCollectionSystem::update()
{
    takeRequests(ControllerMask(), InputAction::CollectHours, [](const InputRequest& request) {
        const auto item = request.targetId;
        if (!matches(item, CollectibleMask()) || get<Lifetime>(item).remainingSeconds <= 0.f) return;
        const int hours = get<Collectible>(item).hours;
        each(BankMask(), [&](EntityId bank) { get<ResourceBank>(bank).hours += hours; });
        get<Lifetime>(item).remainingSeconds = 0.f; // Cleanup removes it; a second click finds it expired.
        emitAt(GameEventType::Collected, get<Position>(item), hours);
    });
}

void UnitPlacementSystem::update()
{
    takeRequests(ControllerMask(), InputAction::Place, [](const InputRequest& request) {
        const auto tile = request.targetId;
        if (!request.cardId || !matches(*request.cardId, CardMask()) || !matches(tile, TileMask())) return;
        const auto deny = [&](DenyReason reason) {
            emitAt(GameEventType::Denied, tileCenter(tile), static_cast<int>(reason));
        };
        if (matches(tile, OccupiedTileMask())) return deny(DenyReason::TileTaken);

        const int cost = get<UnitCost>(*request.cardId).hours;
        const UnitKind kind = get<UnitType>(*request.cardId).kind;
        bool paid = false;
        each(BankMask(), [&](EntityId bank) {
            auto& hours = get<ResourceBank>(bank).hours;
            if (paid || hours < cost) return;
            hours -= cost;
            paid = true;
        });
        if (!paid) return deny(DenyReason::NotEnoughHours);

        engine::add(tile, Occupied{spawnUnit(kind, get<GridCell>(tile))});
        emitAt(GameEventType::Placed, tileCenter(tile), static_cast<int>(kind));
    });
}

void UnitRemovalSystem::update()
{
    takeRequests(ControllerMask(), InputAction::RemoveUnit, [](const InputRequest& request) {
        const auto tile = request.targetId;
        if (matches(tile, OccupiedTileMask())) {
            const auto defender = get<Occupied>(tile).defenderId;
            if (matches(defender, DefenderMask()) && alive(defender)) {
                get<Health>(defender).current = 0; // Cleanup frees the tile. No hours come back.
                emitAt(GameEventType::Removed, tileCenter(tile), get<Renderable>(defender).spriteId);
            }
            return;
        }
        if (matches(tile, UnitPlacementSystem::TileMask()))
            emitAt(GameEventType::Denied, tileCenter(tile), static_cast<int>(DenyReason::NothingToRemove));
    });
}

// ---------------------------------------------------------------- 2. creation and movement

namespace {

void dropStudyHours(Position position, int hours)
{
    createStudyHours(position, config::StudyHourCollider, Collectible{hours}, Lifetime{config::StudyHourLifetime},
                     Renderable{config::StudyHourSprite, 0, config::StudyHourSize, config::StudyHourSize});
}

} // namespace

void ResourceGenerationSystem::update()
{
    each(ClockMask(), [](EntityId id) {
        auto& clock = get<StudyClock>(id);
        clock.remainingSeconds -= FixedStep;
        if (clock.remainingSeconds > 0.f) return;
        clock.remainingSeconds += clock.intervalSeconds;

        // Pick a tile from the game state itself, so that the same round always plays out the same way.
        int spot = 0;
        each(WaveSpawnSystem::SpawnerMask(), [&](EntityId spawner) {
            const auto& progress = get<WaveProgress>(spawner);
            spot = static_cast<int>(progress.elapsedSeconds * 7.f) + static_cast<int>(progress.nextEvent) * 5;
        });
        const int row = spot % config::Rows;
        const int column = 2 + spot % (config::Columns - 3);
        dropStudyHours({config::columnX(column), config::laneY(row) - 8.f}, config::ClockHours);
    });

    each(ProducerMask(), [](EntityId id) {
        if (!alive(id)) return;
        auto& producer = get<StudyProducer>(id);
        producer.remainingSeconds -= FixedStep;
        if (producer.remainingSeconds > 0.f) return;
        producer.remainingSeconds += producer.intervalSeconds;
        const int hours = producer.hoursPerCycle;
        const Position position = get<Position>(id);
        dropStudyHours({position.x + 26.f, position.y - 18.f}, hours);
    });
}

void WaveSpawnSystem::update()
{
    each(SpawnerMask(), [](EntityId id) {
        const WaveSchedule schedule = get<WaveSchedule>(id);
        WaveProgress progress = get<WaveProgress>(id);
        const auto waveSpawned = [&] {
            return progress.nextEvent >= schedule.count
                || schedule.entries[progress.nextEvent].wave != progress.currentWave;
        };

        progress.elapsedSeconds += FixedStep;
        while (!waveSpawned() && schedule.entries[progress.nextEvent].timeSeconds <= progress.elapsedSeconds) {
            const auto& entry = schedule.entries[progress.nextEvent++];
            spawnAssignment(entry.kind, entry.row);
        }
        if (waveSpawned() && progress.nextEvent < schedule.count && !anyLivingAssignment(AssignmentMask())) {
            progress.currentWave = schedule.entries[progress.nextEvent].wave;
            progress.elapsedSeconds = 0.f;
            emitAt(GameEventType::WaveStarted, {config::ScreenWidth / 2, config::ScreenHeight / 2},
                   static_cast<int>(progress.currentWave));
        }
        get<WaveProgress>(id) = progress;
    });
}

void AssignmentAISystem::update()
{
    each(AssignmentMask(), [](EntityId assignment) {
        auto& ai = get<AssignmentAI>(assignment);
        // Search again on every update: an id kept from the last one may already belong to another entity.
        std::optional<EntityId> blocker;
        if (alive(assignment)) {
            each(DefenderMask(), [&](EntityId defender) {
                if (!blocks(defender, assignment)) return;
                if (!blocker || get<Position>(defender).x > get<Position>(*blocker).x) blocker = defender;
            });
        }
        if (blocker && ai.blockerId != blocker && matches(assignment, AssignmentAttackSystem::AssignmentMask())) {
            auto& attack = get<MeleeAttack>(assignment);
            attack.remainingSeconds = attack.intervalSeconds / 2;
        }
        ai.blockerId = blocker;
        ai.state = blocker ? AssignmentState::Attacking : AssignmentState::Moving;
    });
}

void MovementSystem::update()
{
    const auto advance = [](EntityId id) {
        auto& position = get<Position>(id);
        const auto& velocity = get<Velocity>(id);
        position.x += velocity.xPerSecond * FixedStep;
        position.y += velocity.yPerSecond * FixedStep;
    };
    each(ProjectileMask(), advance);
    each(AssignmentMask(), [&](EntityId id) {
        if (alive(id) && get<AssignmentAI>(id).state == AssignmentState::Moving) advance(id);
    });
}

// ---------------------------------------------------------------- 3. targets, hits and grades

void CoffeeSystem::update()
{
    each(TutorMask(), [](EntityId tutor) {
        float strongest = 1.f;
        if (alive(tutor)) {
            const auto cell = get<GridCell>(tutor);
            each(MachineMask(), [&](EntityId machine) {
                const auto& other = get<GridCell>(machine);
                const auto& aura = get<CoffeeAura>(machine);
                const int distance = std::max(std::abs(other.row - cell.row), std::abs(other.column - cell.column));
                if (alive(machine) && distance <= aura.radiusInCells) strongest = std::max(strongest, aura.rateMultiplier);
            });
        }
        const bool boosted = matches(tutor, BoostedTutorMask());
        if (strongest > 1.f) {
            if (boosted) get<CoffeeBoost>(tutor).rateMultiplier = strongest;
            else engine::add(tutor, CoffeeBoost{strongest});
        } else if (boosted) {
            engine::remove<CoffeeBoost>(tutor);
        }
    });
}

void LaneTargetSystem::update()
{
    // One pass over the assignments, however many tutors there are.
    struct Leader {
        std::optional<EntityId> id;
        float x;
    };
    std::array<Leader, config::Rows> leaders{};
    each(AssignmentMask(), [&](EntityId id) {
        ++targetingStats().checks;
        const int row = rowOf(id);
        if (!alive(id) || row < 0 || row >= config::Rows) return;
        auto& leader = leaders[static_cast<std::size_t>(row)];
        const float x = get<Position>(id).x;
        if (!leader.id || x < leader.x) leader = {id, x};
    });
    each(LaneMask(), [&](EntityId id) {
        auto& lane = get<LaneTarget>(id);
        lane.assignmentId = leaders[static_cast<std::size_t>(lane.row)].id;
    });
}

std::optional<EntityId> searchTarget(int row, float x)
{
    std::optional<EntityId> best;
    float bestX{};
    each(ShootingSystem::AssignmentMask(), [&](EntityId id) {
        ++targetingStats().checks;
        const float assignmentX = get<Position>(id).x;
        if (!alive(id) || rowOf(id) != row || assignmentX < x) return;
        if (!best || assignmentX < bestX) {
            best = id;
            bestX = assignmentX;
        }
    });
    return best;
}

std::optional<EntityId> sharedTarget(std::optional<EntityId> leader, int row, float x)
{
    if (!leader) return std::nullopt;
    if (get<Position>(*leader).x >= x) return leader;
    return searchTarget(row, x);
}

void ShootingSystem::update()
{
    std::array<std::optional<EntityId>, config::Rows> leaders{};
    each(LaneMask(), [&](EntityId id) {
        const auto& lane = get<LaneTarget>(id);
        leaders[static_cast<std::size_t>(lane.row)] = lane.assignmentId;
    });

    each(TutorMask(), [&](EntityId tutor) {
        if (!alive(tutor)) return;
        const float rate = matches(tutor, BoostedTutorMask()) ? get<CoffeeBoost>(tutor).rateMultiplier : 1.f;
        auto& shooter = get<Shooter>(tutor);
        shooter.remainingSeconds = std::max(0.f, shooter.remainingSeconds - FixedStep * rate);
        if (shooter.remainingSeconds > 0.f) return;

        const int row = get<GridCell>(tutor).row;
        const Position position = get<Position>(tutor);
        const auto target = sharedTarget(leaders[static_cast<std::size_t>(row)], row, position.x);
        if (!target || get<Position>(*target).x > config::ShootingLimitX) return;

        shooter.remainingSeconds = shooter.intervalSeconds;
        const Shooter shot = shooter; // Creating the solution may move the stored component.
        const Position muzzle{position.x + config::MuzzleOffsetX, position.y};
        createProjectile(muzzle, Velocity{shot.projectileSpeed, 0.f}, config::SolutionCollider, Projectile{shot.damage},
                         Lifetime{config::SolutionLifetime}, Renderable{config::SolutionSprite, 0, 28.f, 28.f});
        emitAt(GameEventType::Fired, muzzle);
    });
}

void ProjectileCollisionSystem::update()
{
    each(ProjectileMask(), [](EntityId solution) {
        std::optional<EntityId> first;
        each(AssignmentMask(), [&](EntityId assignment) {
            if (!alive(assignment) || !touchingInLane(solution, assignment)) return;
            if (!first || get<Position>(assignment).x < get<Position>(*first).x) first = assignment;
        });
        if (!first) return;
        auto& health = get<Health>(*first);
        health.current = std::max(0, health.current - get<Projectile>(solution).damage);
        get<Lifetime>(solution).remainingSeconds = 0.f; // Used up; cleanup removes it in this update.
        emitAt(GameEventType::Hit, get<Position>(solution));
        if (health.current == 0) emitAt(GameEventType::Solved, get<Position>(*first), get<Renderable>(*first).spriteId);
    });
}

void AssignmentAttackSystem::update()
{
    each(AssignmentMask(), [](EntityId assignment) {
        const auto blocker = get<AssignmentAI>(assignment).blockerId;
        if (!alive(assignment) || !blocker || !matches(*blocker, DefenderMask()) || !blocks(*blocker, assignment)) return;
        auto& attack = get<MeleeAttack>(assignment);
        attack.remainingSeconds -= FixedStep;
        if (attack.remainingSeconds > 0.f) return;
        attack.remainingSeconds += attack.intervalSeconds;
        auto& health = get<Health>(*blocker);
        health.current = std::max(0, health.current - attack.damage);
        emitAt(health.current == 0 ? GameEventType::UnitLost : GameEventType::UnitHit, get<Position>(*blocker),
               get<Renderable>(*blocker).spriteId);
    });
}

void GradeSystem::update()
{
    each(AssignmentMask(), [](EntityId assignment) {
        const Position position = get<Position>(assignment);
        if (!alive(assignment) || position.x > config::SubmissionLineX) return;
        const int points = get<GradePenalty>(assignment).points;
        each(GameMask(), [&](EntityId game) {
            auto& average = get<Average>(game);
            average.current = std::max(0, average.current - points);
        });
        get<Health>(assignment).current = 0; // Cleanup removes it.
        emitAt(GameEventType::Submitted, position, points);
    });
}

// ---------------------------------------------------------------- 4. cleanup and result

void CleanupSystem::update()
{
    each(ExpiringMask(), [](EntityId id) {
        auto& lifetime = get<Lifetime>(id);
        lifetime.remainingSeconds -= FixedStep;
        if (lifetime.remainingSeconds <= 0.f) engine::destroy(id);
    });
    each(DamageableMask(), [](EntityId id) {
        if (alive(id)) return;
        if (matches(id, PlacedDefenderMask())) {
            each(OccupiedTileMask(), [&](EntityId tile) {
                if (get<Occupied>(tile).defenderId == id) engine::remove<Occupied>(tile);
            });
        }
        engine::destroy(id);
    });
}

void GameStateSystem::update()
{
    bool finished = !anyLivingAssignment(AssignmentMask());
    each(SpawnerMask(), [&](EntityId id) {
        finished = finished && get<WaveProgress>(id).nextEvent >= get<WaveSchedule>(id).count;
    });
    each(GameMask(), [&](EntityId id) {
        const auto& average = get<Average>(id);
        auto& status = get<GameStatus>(id);
        if (average.current < average.passingGrade) status.state = RoundState::Lost;
        else if (finished) status.state = RoundState::Won;
        else return;
        emitAt(status.state == RoundState::Won ? GameEventType::Won : GameEventType::Lost,
               {config::ScreenWidth / 2, config::ScreenHeight / 2}, average.current);
    });
}

} // namespace grade_defense
