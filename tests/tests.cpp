// Headless checks of the rules in the design document. Prints each failure and returns non-zero if any fails.

#include "Engine.h"
#include "Game.h"
#include "GameConfig.h"
#include "Lecturer.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

using namespace grade_defense;
using EntityId = bagel::id_type;
using engine::each;
using engine::get;

namespace {

int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            ++failures; \
            std::printf("FAILED %s:%d  %s\n", __func__, __LINE__, #condition); \
        } \
    } while (false)

constexpr std::array FarAway{WaveSpawn{0, 1000.f, AssignmentKind::Homework, 0}}; // A round where nothing arrives.

void startEmpty(int hours = 0) { startGame({{FarAway.data(), FarAway.size()}, hours}); }
void run(float seconds)
{
    for (float t = 0.f; t < seconds; t += config::FixedStep) updateGame();
}
void click(float x, float y) { queueInput({RawInput::Kind::Click, x, y}); }
void clickTile(int row, int column) { click(config::columnX(column), config::laneY(row)); }
void clickCard(UnitKind kind) { click(config::cardPosition(kind).x, config::cardPosition(kind).y); }
void clickRemove() { click(config::RemoveButton.x + 5.f, config::RemoveButton.y + 5.f); }

std::vector<EntityId> all(const bagel::Mask& mask)
{
    std::vector<EntityId> ids;
    each(mask, [&](EntityId id) { ids.push_back(id); });
    return ids;
}
std::size_t units() { return all(CleanupSystem::PlacedDefenderMask()).size(); }
std::size_t occupiedTiles() { return all(CleanupSystem::OccupiedTileMask()).size(); }
std::size_t assignments() { return all(WaveSpawnSystem::AssignmentMask()).size(); }
std::size_t solutions() { return all(MovementSystem::ProjectileMask()).size(); }

EntityId placeFree(UnitKind kind, int row, int column)
{
    const EntityId unit = spawnUnit(kind, {row, column});
    each(UnitPlacementSystem::TileMask(), [&](EntityId tile) {
        const auto cell = get<GridCell>(tile);
        if (cell.row == row && cell.column == column) engine::add(tile, Occupied{unit});
    });
    return unit;
}
EntityId assignmentAt(AssignmentKind kind, int row, float x)
{
    const EntityId id = spawnAssignment(kind, row);
    get<Position>(id).x = x;
    return id;
}

void placementCostsHoursAndKeepsTheCard()
{
    startEmpty(250);
    clickCard(UnitKind::Tutor);
    clickTile(1, 3);
    updateGame();
    CHECK(units() == 1 && occupiedTiles() == 1);
    CHECK(viewGame().hours == 150);
    clickTile(1, 3); // Taken.
    updateGame();
    CHECK(units() == 1 && viewGame().hours == 150);
    clickTile(2, 3); // The card is still selected.
    updateGame();
    CHECK(units() == 2 && viewGame().hours == 50);
    clickTile(3, 3); // Too expensive.
    updateGame();
    CHECK(units() == 2 && viewGame().hours == 50);
    CHECK(gameEvents().size() == 1 && gameEvents()[0].type == GameEventType::Denied);
}

void twoPlacementsInOneUpdateCannotShareATile()
{
    startEmpty(500);
    clickCard(UnitKind::Tutor);
    clickTile(0, 0);
    clickTile(0, 0);
    updateGame();
    CHECK(units() == 1 && viewGame().hours == 400);
}

void removalFreesTheTileWithoutRefund()
{
    startEmpty(100);
    clickCard(UnitKind::Tutor);
    clickTile(0, 0);
    updateGame();
    clickRemove();
    clickTile(0, 0);
    updateGame();
    CHECK(units() == 0 && occupiedTiles() == 0);
    CHECK(viewGame().hours == 0);
    CHECK(all(UnitPlacementSystem::TileMask()).size() == 45); // Tiles stay.
}

void collectedHoursPayForAPlacementInTheSameUpdate()
{
    startEmpty(25);
    createStudyHours({config::columnX(4), config::laneY(2)}, config::StudyHourCollider, {25}, {5.f});
    clickCard(UnitKind::NoteTaker);
    clickTile(2, 4); // The pickup wins over the tile below it.
    clickTile(2, 4); // A second click on the same pickup gives nothing.
    clickTile(0, 0);
    updateGame();
    CHECK(viewGame().hours == 0);
    CHECK(units() == 1);
    CHECK(all(InputSystem::CollectibleMask()).empty());
}

void hoursComeFromTheClockAndNoteTakersAndExpire()
{
    startEmpty();
    run(config::BaseClock.remainingSeconds + 0.1f);
    CHECK(all(InputSystem::CollectibleMask()).size() == 1);
    placeFree(UnitKind::NoteTaker, 0, 0);
    run(config::NoteTakerProducer.remainingSeconds - 0.5f);
    const auto before = all(InputSystem::CollectibleMask()).size();
    run(0.6f);
    CHECK(all(InputSystem::CollectibleMask()).size() >= before);
    run(60.f);
    CHECK(all(InputSystem::CollectibleMask()).size() <= 4); // Uncollected hours disappear.
    CHECK(viewGame().hours == 0);
}

void tutorSolvesHomeworkBeforeTheLine()
{
    startEmpty();
    placeFree(UnitKind::Tutor, 2, 0);
    spawnAssignment(AssignmentKind::Homework, 2);
    run(40.f);
    CHECK(assignments() == 0 && solutions() == 0);
    CHECK(viewGame().average == 100);
}

void tutorIgnoresOtherLanesAndPassedAssignments()
{
    startEmpty();
    placeFree(UnitKind::Tutor, 2, 5);
    assignmentAt(AssignmentKind::Homework, 1, 900.f);
    assignmentAt(AssignmentKind::Homework, 2, 400.f); // Already behind the tutor.
    run(1.f);
    CHECK(solutions() == 0);
    const auto ahead = assignmentAt(AssignmentKind::Homework, 2, 1000.f);
    run(1.5f);
    CHECK(get<Health>(ahead).current < get<Health>(ahead).maximum);
}

void solutionHitsOnlyTheFirstAssignment()
{
    startEmpty();
    const auto first = assignmentAt(AssignmentKind::Homework, 0, 500.f);
    const auto second = assignmentAt(AssignmentKind::Homework, 0, 505.f);
    createProjectile({480.f, config::laneY(0)}, {430.f, 0.f}, config::SolutionCollider, {1}, {2.f});
    run(1.f);
    CHECK(get<Health>(first).current == get<Health>(first).maximum - 1);
    CHECK(get<Health>(second).current == get<Health>(second).maximum);
    CHECK(solutions() == 0);
}

void solutionExpires()
{
    startEmpty();
    createProjectile({200.f, config::laneY(0)}, {1.f, 0.f}, config::SolutionCollider, {1}, {0.5f});
    run(0.4f);
    CHECK(solutions() == 1);
    run(0.2f);
    CHECK(solutions() == 0);
}

void blockedAssignmentGrindsThenMovesOn()
{
    startEmpty();
    placeFree(UnitKind::NoteTaker, 3, 4);
    const auto homework = assignmentAt(AssignmentKind::Homework, 3, config::columnX(4) + 60.f);
    run(1.5f);
    const float stopped = get<Position>(homework).x;
    CHECK(get<AssignmentAI>(homework).state == AssignmentState::Attacking);
    run(1.f);
    CHECK(get<Position>(homework).x == stopped);
    run(4.f);
    CHECK(units() == 0 && occupiedTiles() == 0);
    CHECK(get<AssignmentAI>(homework).state == AssignmentState::Moving);
    CHECK(get<Position>(homework).x < stopped);
}

void unitPlacedOnTopOfAnAssignmentStillFights()
{
    for (float offset : {0.f, 5.f, 20.f, 45.f}) {
        startEmpty();
        placeFree(UnitKind::Tutor, 1, 4);
        const auto quiz = assignmentAt(AssignmentKind::PopQuiz, 1, config::columnX(4) + offset);
        run(1.f);
        CHECK(get<Health>(quiz).current < get<Health>(quiz).maximum);
    }
}

void coffeeUsesTheStrongestMachineAndEnds()
{
    startEmpty();
    const auto tutor = placeFree(UnitKind::Tutor, 2, 2);
    const auto far = placeFree(UnitKind::Tutor, 2, 4);
    const auto machine = placeFree(UnitKind::CoffeeMachine, 1, 1); // Neighbouring lane, diagonal.
    const auto weak = placeFree(UnitKind::CoffeeMachine, 2, 1);
    get<CoffeeAura>(weak).rateMultiplier = 1.2f;
    updateGame();
    CHECK(engine::matches(tutor, CoffeeSystem::BoostedTutorMask()));
    CHECK(get<CoffeeBoost>(tutor).rateMultiplier == 1.8f); // Not added up.
    CHECK(!engine::matches(far, CoffeeSystem::BoostedTutorMask()));
    get<Health>(machine).current = 0;
    run(0.05f);
    CHECK(get<CoffeeBoost>(tutor).rateMultiplier == 1.2f);
    get<Health>(weak).current = 0;
    run(0.05f);
    CHECK(!engine::matches(tutor, CoffeeSystem::BoostedTutorMask()));
}

void lateAssignmentCostsPointsOnce()
{
    startEmpty();
    assignmentAt(AssignmentKind::PopQuiz, 0, config::SubmissionLineX + 5.f);
    run(1.f);
    CHECK(viewGame().average == 92 && assignments() == 0);
}

void assignmentSolvedInTheSameUpdateCostsNothing()
{
    startEmpty();
    const auto quiz = assignmentAt(AssignmentKind::PopQuiz, 0, config::SubmissionLineX + 0.1f);
    get<Health>(quiz).current = 1;
    createProjectile({config::SubmissionLineX - 4.f, config::laneY(0)}, {430.f, 0.f}, config::SolutionCollider, {1}, {1.f});
    updateGame();
    CHECK(viewGame().average == 100 && assignments() == 0);
}

void losingIsImmediateEvenOnTheLastAssignment()
{
    static constexpr std::array One{WaveSpawn{0, 0.f, AssignmentKind::FinalProject, 0}};
    startGame({{One.data(), One.size()}, 0});
    updateGame();
    each(GradeSystem::GameMask(), [](EntityId id) { get<Average>(id).current = 80; });
    each(GradeSystem::AssignmentMask(), [](EntityId id) { get<Position>(id).x = config::SubmissionLineX; });
    updateGame();
    CHECK(viewGame().average == 55 && viewGame().state == RoundState::Lost);
    clickCard(UnitKind::Tutor);
    run(1.f);
    CHECK(viewGame().state == RoundState::Lost); // Frozen.
}

void sixtyStillPasses()
{
    static constexpr std::array One{WaveSpawn{0, 0.f, AssignmentKind::Homework, 0}};
    startGame({{One.data(), One.size()}, 0});
    updateGame();
    each(GradeSystem::GameMask(), [](EntityId id) { get<Average>(id).current = 70; });
    run(40.f);
    CHECK(viewGame().average == 60 && viewGame().state == RoundState::Won);
}

void nextWaveWaitsForAClearBoard()
{
    static constexpr std::array Two{WaveSpawn{0, 0.f, AssignmentKind::Homework, 0},
                                    WaveSpawn{1, 1.f, AssignmentKind::PopQuiz, 1}};
    startGame({{Two.data(), Two.size()}, 0});
    run(10.f);
    CHECK(viewGame().wave == 0 && viewGame().nextEvent == 1);
    each(WaveSpawnSystem::AssignmentMask(), [](EntityId id) { get<Health>(id).current = 0; });
    run(0.1f);
    CHECK(viewGame().wave == 1 && viewGame().state == RoundState::Running);
    run(1.2f);
    CHECK(viewGame().nextEvent == 2 && assignments() == 1);
}

void destroyedEntitiesLeaveNoDataBehind()
{
    startEmpty();
    const auto shot = [] { return createProjectile({200.f, 200.f}, {}, config::SolutionCollider, {1}, {1.f}); };
    const auto first = shot();
    for (int i = 0; i < 1000; ++i) engine::destroy(shot());
    const auto last = shot();
    CHECK(&get<Lifetime>(last) - &get<Lifetime>(first) == 1); // Still next to each other in packed storage.
    CHECK(!engine::matches(last, CoffeeSystem::TutorMask()));
}

void bothTargetSearchesAgree()
{
    startEmpty();
    unsigned seed = 7;
    const auto random = [&](unsigned range) { return (seed = seed * 1103515245u + 12345u) / 65536u % range; };
    for (int i = 0; i < 200; ++i)
        assignmentAt(static_cast<AssignmentKind>(random(3)), static_cast<int>(random(5)), 160.f + static_cast<float>(random(1000)));
    LaneTargetSystem::update();
    each(LaneTargetSystem::LaneMask(), [](EntityId id) {
        const auto lane = get<LaneTarget>(id);
        for (int column = 0; column < config::Columns; ++column) {
            const float x = config::columnX(column);
            CHECK(sharedTarget(lane.assignmentId, lane.row, x) == searchTarget(lane.row, x));
        }
    });
}

void callHelp() { queueInput({RawInput::Kind::CallLecturer}); }

void withoutANetworkThereIsNoLecturer()
{
    CHECK(!loadLecturer("no such file"));
    startEmpty(500);
    callHelp();
    run(1.f);
    CHECK(viewLecturer().state == LecturerState::Missing && units() == 0);
}

void lecturerPlaysForHalfAMinuteOnceInAWave()
{
    CHECK(loadLecturer(LECTURER_FILE));
    startEmpty(1000);
    CHECK(viewLecturer().state == LecturerState::Ready);
    click(config::LecturerButton.x + 5.f, config::LecturerButton.y + 5.f);
    updateGame();
    CHECK(viewLecturer().state == LecturerState::Helping);
    CHECK(gameEvents().size() == 1 && gameEvents()[0].type == GameEventType::LecturerCame);

    // The player's own input is dropped: a click on REMOVE would otherwise change the mode.
    clickRemove();
    updateGame();
    each(InputSystem::ControllerMask(), [](EntityId id) { CHECK(get<PlayerInput>(id).mode == InputMode::Placement); });

    run(config::LecturerSeconds - 1.f);
    CHECK(viewLecturer().state == LecturerState::Helping);
    CHECK(units() > 0 && units() == occupiedTiles());
    CHECK(viewGame().hours < 1000);
    run(1.1f);
    CHECK(viewLecturer().state == LecturerState::UsedThisWave);

    const auto before = units();
    callHelp(); // A second call in the same wave does nothing.
    run(5.f);
    CHECK(viewLecturer().state == LecturerState::UsedThisWave && units() == before);

    startEmpty();
    CHECK(viewLecturer().state == LecturerState::Ready); // A new round starts fresh.
}

void lecturerCollectsStudyHours()
{
    startEmpty();
    callHelp();
    run(config::BaseClock.remainingSeconds + 1.5f);
    CHECK(viewGame().hours == config::ClockHours && all(InputSystem::CollectibleMask()).empty());
}

void lecturerComesBackInTheNextWave()
{
    static constexpr std::array Two{WaveSpawn{0, 0.f, AssignmentKind::Homework, 0},
                                    WaveSpawn{1, 100.f, AssignmentKind::PopQuiz, 1}};
    startGame({{Two.data(), Two.size()}, 0});
    callHelp();
    run(config::LecturerSeconds + 1.f);
    CHECK(viewLecturer().state == (viewGame().wave == 0 ? LecturerState::UsedThisWave : LecturerState::Ready));
    each(WaveSpawnSystem::AssignmentMask(), [](EntityId id) { get<Health>(id).current = 0; });
    run(0.1f);
    CHECK(viewGame().wave == 1 && viewLecturer().state == LecturerState::Ready);
}

// ---- whole rounds, played through the same clicks a person makes

struct Result {
    GameView view;
    float seconds;
};

template <class Player>
Result playSemester(Player player)
{
    startGame();
    float seconds = 0.f;
    int step = 0;
    while (viewGame().state == RoundState::Running && seconds < 1200.f) {
        if (step++ % 60 == 0) player(); // Two decisions per second.
        updateGame();
        seconds += config::FixedStep;
        CHECK(viewGame().hours >= 0);
        CHECK(units() == occupiedTiles());
    }
    return {viewGame(), seconds};
}

void collectEverything()
{
    each(InputSystem::CollectibleMask(), [](EntityId id) { click(get<Position>(id).x, get<Position>(id).y); });
}

bool occupied(int row, int column)
{
    bool found = false;
    each(CleanupSystem::OccupiedTileMask(), [&](EntityId id) {
        const auto cell = get<GridCell>(id);
        found = found || (cell.row == row && cell.column == column);
    });
    return found;
}

// Buys one unit: protects the most threatened lane first, then follows a fixed build order.
void sensiblePlayer()
{
    collectEverything();
    std::array<int, config::Rows> work{}, tutors{};
    each(LaneTargetSystem::AssignmentMask(), [&](EntityId id) {
        work[static_cast<std::size_t>(config::rowAt(get<Position>(id).y))] += get<Health>(id).current;
    });
    each(CoffeeSystem::TutorMask(), [&](EntityId id) { ++tutors[static_cast<std::size_t>(get<GridCell>(id).row)]; });

    const auto buy = [](UnitKind kind, int row, int column) {
        if (occupied(row, column) || viewGame().hours < config::spec(kind).cost) return;
        queueInput({RawInput::Kind::Cancel});
        clickCard(kind);
        clickTile(row, column);
    };
    int worst = -1, worstNeed = 0;
    for (int row = 0; row < config::Rows; ++row) {
        const auto r = static_cast<std::size_t>(row);
        const int need = work[r] - 10 * tutors[r];
        if (need > worstNeed) worst = row, worstNeed = need;
    }
    if (worst >= 0) {
        for (int column = 1; column < 6; ++column)
            if (!occupied(worst, column)) return buy(UnitKind::Tutor, worst, column);
        return;
    }
    for (int row : {2, 1, 3, 0, 4})
        if (!occupied(row, 0)) return buy(UnitKind::NoteTaker, row, 0);
    for (int column : {1, 2})
        for (int row : {2, 1, 3, 0, 4})
            if (!occupied(row, column)) return buy(UnitKind::Tutor, row, column);
    for (int row : {1, 3})
        if (!occupied(row, 3)) return buy(UnitKind::CoffeeMachine, row, 3);
}

void doingNothingLoses()
{
    const auto result = playSemester([] {});
    std::printf("idle player:     lost at %.0f s, wave %zu, average %d\n", result.seconds, result.view.wave + 1, result.view.average);
    CHECK(result.view.state == RoundState::Lost);
}

void sensiblePlayWins()
{
    const auto result = playSemester(sensiblePlayer);
    std::printf("sensible player: %s at %.0f s, wave %zu, average %d\n",
                result.view.state == RoundState::Won ? "won" : "lost", result.seconds, result.view.wave + 1, result.view.average);
    CHECK(result.view.state == RoundState::Won);
    const auto again = playSemester(sensiblePlayer);
    CHECK(again.seconds == result.seconds && again.view.average == result.view.average); // Same clicks, same round.
}

} // namespace

int main()
{
    placementCostsHoursAndKeepsTheCard();
    twoPlacementsInOneUpdateCannotShareATile();
    removalFreesTheTileWithoutRefund();
    collectedHoursPayForAPlacementInTheSameUpdate();
    hoursComeFromTheClockAndNoteTakersAndExpire();
    tutorSolvesHomeworkBeforeTheLine();
    tutorIgnoresOtherLanesAndPassedAssignments();
    solutionHitsOnlyTheFirstAssignment();
    solutionExpires();
    blockedAssignmentGrindsThenMovesOn();
    unitPlacedOnTopOfAnAssignmentStillFights();
    coffeeUsesTheStrongestMachineAndEnds();
    lateAssignmentCostsPointsOnce();
    assignmentSolvedInTheSameUpdateCostsNothing();
    losingIsImmediateEvenOnTheLastAssignment();
    sixtyStillPasses();
    nextWaveWaitsForAClearBoard();
    destroyedEntitiesLeaveNoDataBehind();
    bothTargetSearchesAgree();
    withoutANetworkThereIsNoLecturer();
    lecturerPlaysForHalfAMinuteOnceInAWave();
    lecturerCollectsStudyHours();
    lecturerComesBackInTheNextWave();
    doingNothingLoses();
    sensiblePlayWins();
    std::printf(failures ? "%d checks FAILED\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
