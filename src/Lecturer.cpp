#include "Lecturer.h"

#include "Engine.h"
#include "Game.h"
#include "GameConfig.h"
#include "net.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <optional>

namespace grade_defense {
namespace {

using EntityId = bagel::id_type;
using engine::each;
using engine::get;
using engine::matches;

constexpr Position Door{config::SpawnX - 20.f, config::laneY(0)}; // Comes in from the lecturers' room.
constexpr int UpdatesPerDecision = static_cast<int>(gd::TickSeconds / config::FixedStep + 0.5f);

// All 32 components of the engine are in use, so this is plain state, like the queue of raw input.
struct {
    std::optional<gd::Net> net;
    std::optional<std::size_t> calledInWave;
    int updatesLeft{};
    Position position{Door}, destination{Door};
    gd::Rng rng{1};
} lecturer;

int decide()
{
    gd::Game round;
    copyRound(round);
    float seen[gd::ObsSize], chance[gd::DefActions];
    std::uint8_t legal[gd::DefActions];
    gd::Net::Pass pass;
    gd::observe(round, -1, seen);
    gd::defMask(round, legal);
    lecturer.net->forward(seen, pass);
    gd::softmax(pass.logits, legal, gd::DefActions, chance);
    return gd::sample(chance, gd::DefActions, lecturer.rng);
}

void walk()
{
    const float dx = lecturer.destination.x - lecturer.position.x, dy = lecturer.destination.y - lecturer.position.y;
    const float distance = std::hypot(dx, dy), step = config::LecturerSpeed * config::FixedStep;
    if (distance <= step) lecturer.position = lecturer.destination;
    else lecturer.position = {lecturer.position.x + dx / distance * step, lecturer.position.y + dy / distance * step};
}

} // namespace

LecturerView viewLecturer()
{
    LecturerState state = LecturerState::Ready;
    if (!lecturer.net) state = LecturerState::Missing;
    else if (lecturer.updatesLeft > 0) state = LecturerState::Helping;
    else if (lecturer.calledInWave == viewGame().wave) state = LecturerState::UsedThisWave;
    return {state, static_cast<float>(lecturer.updatesLeft) * config::FixedStep, lecturer.position,
            lecturer.position.x != lecturer.destination.x || lecturer.position.y != lecturer.destination.y};
}

bool loadLecturer(const std::string& path)
{
    lecturer.net.reset();
    try {
        auto net = gd::Net::load(path);
        if (net.out == gd::DefActions) lecturer.net = std::move(net);
    } catch (const std::exception&) {
    }
    return lecturer.net.has_value();
}

void callLecturer()
{
    if (viewLecturer().state != LecturerState::Ready) return;
    lecturer.calledInWave = viewGame().wave;
    lecturer.updatesLeft = static_cast<int>(config::LecturerSeconds / config::FixedStep + 0.5f);
    lecturer.position = Door;
    lecturer.destination = {config::columnX(config::Columns - 1), config::laneY(config::Rows / 2)};
    emitEvent({GameEventType::LecturerCame, config::ScreenWidth / 2, config::ScreenHeight / 2, 0});
}

void resetLecturer()
{
    lecturer.calledInWave.reset();
    lecturer.updatesLeft = 0;
    lecturer.rng = gd::Rng(1); // The same clicks and calls always give the same round.
}

void updateLecturer()
{
    if (lecturer.updatesLeft == 0) return;
    clearQueuedInput();
    queuePickups();
    if (lecturer.updatesLeft % UpdatesPerDecision == 0) {
        if (const int action = decide(); action > 0) {
            queueAction(action);
            const int cell = (action - 1) % gd::Cells;
            lecturer.destination = {config::columnX(cell % config::Columns) + 40.f, config::laneY(cell / config::Columns)};
        }
    }
    walk();
    if (--lecturer.updatesLeft == 0)
        emitEvent({GameEventType::LecturerLeft, lecturer.position.x, lecturer.position.y, 0});
}

void copyRound(gd::Game& round)
{
    const auto view = viewGame();
    round = gd::Game{};
    round.hours = view.hours;
    round.average = view.average;
    round.wave = static_cast<int>(view.wave);
    round.now = view.waveSeconds; // Agents see only the time since the wave started, so waveStart stays 0.
    each(CleanupSystem::PlacedDefenderMask(), [&](EntityId id) {
        const auto& cell = get<GridCell>(id);
        auto& unit = round.grid[static_cast<std::size_t>(cell.row * config::Columns + cell.column)];
        unit.kind = matches(id, CoffeeSystem::TutorMask()) ? gd::Tutor
            : matches(id, CoffeeSystem::MachineMask())     ? gd::Coffee
                                                           : gd::NoteTaker;
        unit.health = get<Health>(id).current;
    });
    each(GradeSystem::AssignmentMask(), [&](EntityId id) {
        const auto& position = get<Position>(id);
        round.tasks.push_back({get<Renderable>(id).spriteId - config::HomeworkSprite, config::rowAt(position.y),
                               position.x, get<Health>(id).current});
    });
}

void queuePickups()
{
    each(ResourceCollectionSystem::CollectibleMask(), [](EntityId id) {
        if (get<Lifetime>(id).remainingSeconds > config::StudyHourLifetime - gd::PickupDelay) return;
        const auto& position = get<Position>(id);
        queueInput({RawInput::Kind::Click, position.x, position.y});
    });
}

void queueAction(int action)
{
    if (action <= 0) return;
    const int cell = (action - 1) % gd::Cells;
    queueInput({RawInput::Kind::Cancel}); // Selecting a selected card would drop it.
    queueInput({RawInput::Kind::SelectCard, 0.f, 0.f, static_cast<UnitKind>((action - 1) / gd::Cells)});
    // The lower left corner of the tile: study hours float over the middle and would take the click.
    queueInput({RawInput::Kind::Click, config::columnX(cell % config::Columns) - 45.f, config::laneY(cell / config::Columns) + 30.f});
    queueInput({RawInput::Kind::Cancel});
}

} // namespace grade_defense
