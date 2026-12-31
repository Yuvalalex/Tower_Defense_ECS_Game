// Design section 6: one shared pass that finds each lane's leader, against a separate search by every tutor.
// Both choose targets for the same board. Prints assignment checks and average time per update.

#include "Engine.h"
#include "Game.h"
#include "GameConfig.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <optional>
#include <vector>

using namespace grade_defense;
using EntityId = bagel::id_type;
using engine::each;
using engine::get;

namespace {

struct Tutor {
    int row;
    float x;
};
using Targets = std::vector<std::optional<EntityId>>;

void separateSearch(const std::vector<Tutor>& tutors, Targets& targets)
{
    for (std::size_t i = 0; i < tutors.size(); ++i) targets[i] = searchTarget(tutors[i].row, tutors[i].x);
}

void sharedPass(const std::vector<Tutor>& tutors, Targets& targets)
{
    LaneTargetSystem::update();
    std::array<std::optional<EntityId>, config::Rows> leaders{};
    each(LaneTargetSystem::LaneMask(), [&](EntityId id) {
        const auto& lane = get<LaneTarget>(id);
        leaders[static_cast<std::size_t>(lane.row)] = lane.assignmentId;
    });
    for (std::size_t i = 0; i < tutors.size(); ++i)
        targets[i] = sharedTarget(leaders[static_cast<std::size_t>(tutors[i].row)], tutors[i].row, tutors[i].x);
}

struct Measurement {
    double microseconds;
    std::size_t checks;
};

template <class Choose>
Measurement measure(Choose choose, const std::vector<Tutor>& tutors, Targets& targets)
{
    constexpr int Updates = 2000;
    targetingStats().checks = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < Updates; ++i) choose(tutors, targets);
    const std::chrono::duration<double, std::micro> elapsed = std::chrono::steady_clock::now() - start;
    return {elapsed.count() / Updates, targetingStats().checks / Updates};
}

} // namespace

int main()
{
    bool same = true;
    std::printf("%-22s %7s %12s | %15s %15s | %s\n", "leaders", "tutors", "assignments", "separate", "shared", "same targets");
    // "passed": in every lane the leader has already gone by some of the tutors, so those must search again.
    for (const bool passed : {false, true}) {
        for (const int tutorCount : {1, 5, 15, 45}) {
            for (const int assignmentCount : {5, 20, 100}) {
                startGame();
                std::vector<Tutor> tutors;
                for (int i = 0; i < tutorCount; ++i) {
                    const GridCell cell{i % config::Rows, i / config::Rows};
                    spawnUnit(UnitKind::Tutor, cell);
                    tutors.push_back({cell.row, config::columnX(cell.column)});
                }
                for (int i = 0; i < assignmentCount; ++i) {
                    const EntityId id = spawnAssignment(AssignmentKind::Homework, i % config::Rows);
                    const int place = i / config::Rows;
                    get<Position>(id).x = passed && place == 0 ? config::columnX(0) + 10.f : 1130.f + static_cast<float>(place);
                }
                Targets a(tutors.size()), b(tutors.size());
                const auto separate = measure(separateSearch, tutors, a);
                const auto shared = measure(sharedPass, tutors, b);
                same = same && a == b;
                std::printf("%-22s %7d %12d | %6zu %6.2f us | %6zu %6.2f us | %s\n",
                            passed ? "passed some tutors" : "ahead of all tutors", tutorCount, assignmentCount,
                            separate.checks, separate.microseconds, shared.checks, shared.microseconds, a == b ? "yes" : "NO");
            }
        }
    }
    return same ? 0 : 1;
}
