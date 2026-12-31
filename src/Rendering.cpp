// RenderingSystem and its short-lived visual effects. It reads components and never changes them.

#include "Engine.h"
#include "Game.h"
#include "GameConfig.h"
#include "Lecturer.h"
#include "Presentation.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace grade_defense {
namespace {

using EntityId = bagel::id_type;
using engine::each;
using engine::get;
using engine::matches;
using presentation::Screen;
using config::ColumnWidth, config::LaneHeight, config::ScreenWidth, config::ScreenHeight;

constexpr float Pi = 3.14159265f;
constexpr float FeetInFrame = 112.f / 128.f; // Every sheet draws its feet at this height of the frame.
constexpr int FramesPerSheet = 6;
constexpr SDL_Color White{255, 255, 255, 255}, Ink{43, 34, 51, 255}, Cream{255, 245, 214, 255}, Gold{255, 214, 102, 255},
    Coral{255, 120, 100, 255}, Mint{150, 235, 160, 255}, Red{230, 57, 70, 255};
constexpr SDL_FPoint BankIcon{1030.f, 69.f};

using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
struct Art {
    Texture board{nullptr, SDL_DestroyTexture}, corner{nullptr, SDL_DestroyTexture}, halo{nullptr, SDL_DestroyTexture};
    std::vector<Texture> sprites; // Indexed by config::SpriteId.
};

struct Effect {
    GameEvent event;
    float bornAt;
};

// Presentation only: nothing here influences the round.
struct {
    SDL_Renderer* renderer{};
    Art art;
    presentation::Frame frame{Screen::Title, 0.f, -1.f, -1.f};
    std::vector<Effect> effects;
    int solved{}, late{};
} state;

constexpr float EffectSeconds = 2.f;

// ---------------------------------------------------------------- helpers

Uint8 toAlpha(float value) { return static_cast<Uint8>(255.f * std::clamp(value, 0.f, 1.f)); }
SDL_Color faded(SDL_Color color, float amount) { return {color.r, color.g, color.b, toAlpha(color.a / 255.f * amount)}; }

void fill(SDL_FRect rect, SDL_Color c)
{
    SDL_SetRenderDrawColor(state.renderer, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(state.renderer, &rect);
}

void outline(SDL_FRect rect, SDL_Color c, int thickness = 3)
{
    SDL_SetRenderDrawColor(state.renderer, c.r, c.g, c.b, c.a);
    for (int i = 0; i < thickness; ++i) {
        const float grow = static_cast<float>(i);
        const SDL_FRect border{rect.x - grow, rect.y - grow, rect.w + 2 * grow, rect.h + 2 * grow};
        SDL_RenderRect(state.renderer, &border);
    }
}

void text(const std::string& value, float x, float y, float scale, SDL_Color c)
{
    SDL_SetRenderDrawColor(state.renderer, c.r, c.g, c.b, c.a);
    SDL_SetRenderScale(state.renderer, scale, scale);
    SDL_RenderDebugText(state.renderer, x / scale, y / scale, value.c_str());
    SDL_SetRenderScale(state.renderer, 1.f, 1.f);
}

float textWidth(const std::string& value, float scale) { return static_cast<float>(value.size()) * 8.f * scale; }
void centered(const std::string& value, float x, float y, float scale, SDL_Color c)
{
    text(value, x - textWidth(value, scale) / 2, y, scale, c);
}

void image(SDL_Texture* texture, SDL_FRect dest, float alpha = 1.f, double angle = 0.0)
{
    SDL_SetTextureAlphaMod(texture, toAlpha(alpha));
    SDL_RenderTextureRotated(state.renderer, texture, nullptr, &dest, angle, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(texture, 255);
}

void glow(float x, float y, float size, SDL_Color c)
{
    SDL_Texture* halo = state.art.halo.get();
    SDL_SetTextureColorMod(halo, c.r, c.g, c.b);
    image(halo, {x - size / 2, y - size / 2, size, size}, c.a / 255.f);
}

SDL_Texture* sheet(int spriteId)
{
    return spriteId >= 0 && spriteId < config::SpriteCount ? state.art.sprites[static_cast<std::size_t>(spriteId)].get() : nullptr;
}

// Draws one frame of a sheet with the feet at (centerX, feetY).
void figure(int spriteId, int index, float centerX, float feetY, float size, SDL_Color tint = White, double angle = 0.0)
{
    SDL_Texture* texture = sheet(spriteId);
    if (!texture) return;
    const float width = static_cast<float>(texture->w) / FramesPerSheet;
    const SDL_FRect source{width * static_cast<float>(index), 0.f, width, static_cast<float>(texture->h)};
    const SDL_FRect dest{centerX - size / 2, feetY - FeetInFrame * size, size, size};
    const SDL_FPoint pivot{size / 2, FeetInFrame * size};
    SDL_SetTextureColorMod(texture, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(texture, tint.a);
    SDL_RenderTextureRotated(state.renderer, texture, &source, &dest, angle, &pivot, SDL_FLIP_NONE);
    SDL_SetTextureColorMod(texture, 255, 255, 255);
    SDL_SetTextureAlphaMod(texture, 255);
}

void healthBar(float x, float y, float width, const Health& health)
{
    const float share = static_cast<float>(std::max(0, health.current)) / static_cast<float>(std::max(1, health.maximum));
    fill({x - width / 2 - 1, y - 1, width + 2, 8}, {35, 34, 28, 230});
    fill({x - width / 2, y, width * share, 6}, share > 0.5f ? SDL_Color{120, 205, 80, 255} : SDL_Color{240, 110, 80, 255});
}

void confetti(float x, float y, float age, SDL_Color first, SDL_Color second)
{
    if (age >= 0.7f) return;
    for (int i = 0; i < 12; ++i) {
        const float dx = (static_cast<float>(i) - 5.5f) * (6.f + 30.f * age);
        const float dy = 260.f * age * age - (90.f + static_cast<float>(i % 3) * 40.f) * age;
        fill({x + dx - 3.f, y + dy - 2.f, 6.f, 4.f}, faded(i % 2 ? second : first, 1.f - age / 0.7f));
    }
}

SDL_FRect tileRect(GridCell cell)
{
    return {config::columnX(cell.column) - ColumnWidth / 2 + 3.f, config::laneY(cell.row) - LaneHeight / 2 + 3.f,
            ColumnWidth - 6.f, LaneHeight - 6.f};
}

// The time since the latest event of this type at this spot, or a large number.
float secondsSince(GameEventType type, float x, float y, float within)
{
    for (auto it = state.effects.rbegin(); it != state.effects.rend(); ++it) {
        if (it->event.type == type && std::abs(it->event.x - x) <= within && std::abs(it->event.y - y) < 1.f)
            return state.frame.seconds - it->bornAt;
    }
    return 1000.f;
}

PlayerInput playerInput()
{
    PlayerInput input;
    each(InputSystem::ControllerMask(), [&](EntityId id) { input = get<PlayerInput>(id); });
    return input;
}

// ---------------------------------------------------------------- the board

void drawTiles(const PlayerInput& input)
{
    if (state.frame.screen != Screen::Playing || viewLecturer().state == LecturerState::Helping) return;
    const int hoverRow = config::rowAt(state.frame.mouseY), hoverColumn = config::columnAt(state.frame.mouseX);
    each(RenderingSystem::TileMask(), [&](EntityId id) {
        const auto cell = get<GridCell>(id);
        const bool hovered = cell.row == hoverRow && cell.column == hoverColumn;
        const bool taken = matches(id, UnitPlacementSystem::OccupiedTileMask());
        const SDL_FRect tile = tileRect(cell);
        if (input.mode == InputMode::Removal) {
            if (taken) fill(tile, {230, 57, 70, static_cast<Uint8>(hovered ? 130 : 45)});
            if (taken && hovered) outline(tile, Red);
        } else if (input.selectedCardId && matches(*input.selectedCardId, InputSystem::CardMask())) {
            if (!taken) fill(tile, {255, 255, 255, static_cast<Uint8>(hovered ? 80 : 22)});
            if (!hovered) return;
            outline(tile, taken ? Red : Gold);
            const auto kind = get<UnitType>(*input.selectedCardId).kind;
            if (!taken)
                figure(static_cast<int>(kind), 0, config::columnX(cell.column), config::laneY(cell.row) + 32.f,
                       config::UnitSize, {255, 255, 255, 150});
        }
    });
}

void drawCoffeeAuras()
{
    const float pulse = 0.5f + 0.5f * std::sin(state.frame.seconds * 3.f);
    each(CoffeeSystem::MachineMask(), [&](EntityId id) {
        const auto& cell = get<GridCell>(id);
        const int radius = get<CoffeeAura>(id).radiusInCells;
        const int top = std::max(0, cell.row - radius), bottom = std::min(config::Rows - 1, cell.row + radius);
        const int left = std::max(0, cell.column - radius), right = std::min(config::Columns - 1, cell.column + radius);
        const SDL_FRect area{config::columnX(left) - ColumnWidth / 2, config::laneY(top) - LaneHeight / 2,
                             ColumnWidth * static_cast<float>(right - left + 1), LaneHeight * static_cast<float>(bottom - top + 1)};
        fill(area, {140, 80, 40, static_cast<Uint8>(26 + 16 * pulse)});
        outline(area, {120, 64, 30, 150}, 1);
    });
}

void drawUnit(EntityId id)
{
    constexpr std::array Idle{0, 1, 2, 1, 0, 5};
    const auto& position = get<Position>(id);
    const auto& visual = get<Renderable>(id);
    const float t = state.frame.seconds, x = position.x, y = position.y;
    const int row = get<GridCell>(id).row;

    int index = static_cast<int>(t * 8.f) % FramesPerSheet;
    std::optional<float> boost;
    if (matches(id, ShootingSystem::TutorMask())) {
        const float sinceShot = secondsSince(GameEventType::Fired, x + config::MuzzleOffsetX, y, 1.f);
        index = sinceShot < 0.12f ? 3 : sinceShot < 0.26f ? 4 : Idle[static_cast<std::size_t>(t * 6.f + static_cast<float>(row)) % Idle.size()];
        if (matches(id, ShootingSystem::BoostedTutorMask())) boost = get<CoffeeBoost>(id).rateMultiplier;
    } else if (matches(id, ResourceGenerationSystem::ProducerMask())) {
        const auto& producer = get<StudyProducer>(id);
        const bool writing = producer.remainingSeconds < 0.7f; // About to hand over a pickup.
        index = writing ? 4 + static_cast<int>(t * 6.f) % 2 : static_cast<int>(t * 5.f + static_cast<float>(row)) % 4;
    }

    const float sincePlaced = secondsSince(GameEventType::Placed, x, y, 1.f);
    const float grow = sincePlaced < 0.35f ? 0.55f + 0.45f * std::sin(sincePlaced / 0.35f * Pi / 2) : 1.f;
    const float sinceHit = secondsSince(GameEventType::UnitHit, x, y, 1.f);
    const float recoil = sinceHit < 0.3f ? std::sin(34.f * sinceHit) * 6.f * (1.f - sinceHit / 0.3f) : 0.f;

    if (boost) glow(x, y - 4.f, 120.f, {255, 190, 110, 120});
    figure(visual.spriteId, index, x - recoil, y + 32.f, visual.width * grow, sinceHit < 0.15f ? SDL_Color{255, 150, 130, 255} : White);
    healthBar(x, y - 52.f, 46.f, get<Health>(id));
    if (boost) {
        char label[16];
        std::snprintf(label, sizeof label, "x%.1f", static_cast<double>(*boost));
        fill({x + 22.f, y - 40.f, 38.f, 15.f}, {111, 69, 24, 235});
        text(label, x + 25.f, y - 36.f, 1.f, {255, 220, 160, 255});
    }
}

void drawAssignment(EntityId id)
{
    const auto& position = get<Position>(id);
    const auto& visual = get<Renderable>(id);
    const auto& attack = get<MeleeAttack>(id);
    const float x = position.x, y = position.y, size = visual.width;

    int index = static_cast<int>((config::SpawnX - x) / 10.f) % 4;
    float lunge = 0.f;
    if (get<AssignmentAI>(id).state == AssignmentState::Attacking) {
        const float sinceBite = attack.intervalSeconds - attack.remainingSeconds;
        const bool biting = sinceBite >= 0.f && sinceBite < 0.28f;
        index = biting ? 5 : 4;
        lunge = biting ? 9.f * std::sin(sinceBite / 0.28f * Pi) : 0.f;
    }
    if (secondsSince(GameEventType::Hit, x, y, get<Collider>(id).width) < 0.18f)
        glow(x, y - 10.f, size * 1.1f, {170, 255, 150, 190});
    figure(visual.spriteId, std::max(0, index), x - lunge, y + 34.f, size);
    healthBar(x, y - size * 0.62f, size * 0.55f, get<Health>(id));
}

void drawSolution(EntityId id)
{
    const auto& position = get<Position>(id);
    const auto& visual = get<Renderable>(id);
    const float y = position.y - 14.f; // Thrown from the hand, not from the center of the tile.
    const SDL_FColor clear{0.4f, 0.85f, 0.45f, 0.f}, green{0.4f, 0.85f, 0.45f, 0.8f};
    const std::array<SDL_Vertex, 3> trail{{{{position.x - 46.f, y}, clear, {}}, {{position.x, y - 8.f}, green, {}},
                                           {{position.x, y + 8.f}, green, {}}}};
    SDL_RenderGeometry(state.renderer, nullptr, trail.data(), 3, nullptr, 0);
    image(sheet(visual.spriteId), {position.x - visual.width / 2, y - visual.height / 2, visual.width, visual.height}, 1.f,
          state.frame.seconds * 540.0);
}

void drawStudyHours(EntityId id)
{
    const auto& position = get<Position>(id);
    const float left = get<Lifetime>(id).remainingSeconds;
    const float age = config::StudyHourLifetime - left;
    const float drop = std::clamp(age / 0.5f, 0.f, 1.f);
    const float y = position.y - 40.f * (1.f - drop * drop) + 3.f * std::sin(age * 4.f);
    const float size = get<Renderable>(id).width * (0.6f + 0.4f * drop) + 2.f * std::sin(age * 6.f);
    const float alpha = left > 2.f ? 1.f : 0.55f + 0.45f * std::sin(left * 14.f); // Blinks before it disappears.
    glow(position.x, y, size * 2.8f, faded({255, 190, 60, 220}, alpha));
    image(sheet(get<Renderable>(id).spriteId), {position.x - size / 2, y - size / 2, size, size}, alpha);
}

void drawLecturer()
{
    const auto lecturer = viewLecturer();
    if (lecturer.state != LecturerState::Helping) return;
    const float x = lecturer.position.x, y = lecturer.position.y, t = state.frame.seconds;
    glow(x, y - 4.f, 150.f, {190, 150, 255, 130});
    figure(config::LecturerSprite, lecturer.walking ? static_cast<int>(t * 10.f) % 4 : 4, x, y + 36.f, config::LecturerSize);
    const std::string left = std::to_string(static_cast<int>(std::ceil(lecturer.secondsLeft))) + "s";
    const float width = textWidth(left, 1.6f) + 12.f;
    fill({x - width / 2, y - 76.f, width, 20.f}, {43, 34, 51, 235});
    centered(left, x, y - 72.f, 1.6f, lecturer.secondsLeft > 5.f ? Gold : Coral);
}

// ---------------------------------------------------------------- effects

struct Popup {
    std::string text;
    SDL_Color color;
    float scale;
};

std::optional<Popup> popupFor(const GameEvent& e)
{
    const auto unit = [&] { return std::string(config::UnitSpecs[static_cast<std::size_t>(e.value)].label); };
    switch (e.type) {
    case GameEventType::Collected: return Popup{"+" + std::to_string(e.value) + "h", Gold, 1.5f};
    case GameEventType::Placed:
        return Popup{unit() + " -" + std::to_string(config::UnitSpecs[static_cast<std::size_t>(e.value)].cost) + "h", Cream, 1.3f};
    case GameEventType::Removed: return Popup{unit() + " REMOVED - NO REFUND", Cream, 1.2f};
    case GameEventType::UnitLost: return Popup{unit() + " LOST", Coral, 1.2f};
    case GameEventType::Submitted: return Popup{"LATE! -" + std::to_string(e.value) + " AVG", Coral, 1.7f};
    case GameEventType::Solved:
        return Popup{std::string(config::AssignmentSpecs[static_cast<std::size_t>(e.value - config::HomeworkSprite)].label) + " SOLVED", Mint, 1.f};
    case GameEventType::Denied:
        switch (static_cast<DenyReason>(e.value)) {
        case DenyReason::NotEnoughHours: return Popup{"NOT ENOUGH HOURS", Coral, 1.4f};
        case DenyReason::TileTaken: return Popup{"TILE TAKEN", Coral, 1.4f};
        case DenyReason::NothingToRemove: return Popup{"NOTHING TO REMOVE", Coral, 1.4f};
        }
        return std::nullopt;
    case GameEventType::LecturerCame: return Popup{"THE LECTURER TAKES OVER!", Gold, 2.4f};
    case GameEventType::LecturerLeft: return Popup{"YOUR TURN AGAIN", Gold, 1.7f};
    default: return std::nullopt;
    }
}

void drawEffect(const Effect& effect)
{
    const auto& e = effect.event;
    const float age = state.frame.seconds - effect.bornAt;
    switch (e.type) {
    case GameEventType::Solved: {
        const auto& spec = config::AssignmentSpecs[static_cast<std::size_t>(e.value - config::HomeworkSprite)];
        const float fall = std::clamp(age / 0.6f, 0.f, 1.f);
        figure(e.value, 0, e.x + 14.f * fall, e.y + 34.f, spec.size, faded({190, 255, 190, 255}, (1.4f - age) / 0.4f), 90.0 * fall * fall);
        confetti(e.x, e.y - 20.f, age, {63, 185, 80, 255}, White);
        break;
    }
    case GameEventType::UnitLost:
        figure(e.value, 0, e.x, e.y + 32.f, config::UnitSize, faded({255, 120, 110, 255}, 1.f - age / 0.35f));
        confetti(e.x, e.y - 10.f, age, White, {246, 189, 96, 255});
        break;
    case GameEventType::Removed:
        figure(e.value, 0, e.x, e.y + 32.f - 60.f * age, config::UnitSize, faded(White, 1.f - age / 0.5f));
        break;
    case GameEventType::LecturerLeft:
        figure(config::LecturerSprite, 5, e.x, e.y + 36.f - 40.f * age, config::LecturerSize, faded(White, 1.f - age / 0.8f));
        break;
    case GameEventType::Submitted:
        if (age < 0.5f) fill({config::SubmissionLineX - 10.f, e.y - 42.f, 20.f, 84.f}, faded(Red, 0.8f - age / 0.6f));
        break;
    case GameEventType::Collected:
        if (age < 0.6f) {
            const float f = age / 0.6f, ease = f * f * (3.f - 2.f * f), size = config::StudyHourSize * (1.f - 0.45f * f);
            image(sheet(config::StudyHourSprite), {std::lerp(e.x, BankIcon.x, ease) - size / 2, std::lerp(e.y, BankIcon.y, ease) - size / 2, size, size});
        }
        break;
    case GameEventType::Hit:
        if (age < 0.25f) {
            const auto c = faded(Mint, 1.f - age / 0.25f);
            SDL_SetRenderDrawColor(state.renderer, c.r, c.g, c.b, c.a);
            for (int i = 0; i < 8; ++i) {
                const float angle = 2.f * Pi * static_cast<float>(i) / 8.f, reach = 14.f + age * 120.f;
                const float dx = std::cos(angle) * reach, dy = std::sin(angle) * reach;
                SDL_RenderLine(state.renderer, e.x + dx / 2, e.y - 14.f + dy / 2, e.x + dx, e.y - 14.f + dy);
            }
        }
        break;
    default: break;
    }
}

void drawPopup(const Effect& effect)
{
    constexpr float Life = 1.3f;
    const float age = state.frame.seconds - effect.bornAt;
    const auto popup = popupFor(effect.event);
    if (!popup || age >= Life) return;
    const float visible = (Life - age) / 0.4f;
    const float width = textWidth(popup->text, popup->scale) + 14.f;
    const float x = std::clamp(effect.event.x, width / 2 + 6.f, ScreenWidth - width / 2 - 6.f);
    const float y = std::max(188.f, effect.event.y - 60.f) - 34.f * age;
    fill({x - width / 2, y - 6.f, width, 8.f * popup->scale + 12.f}, faded({43, 34, 51, 200}, visible));
    centered(popup->text, x, y, popup->scale, faded(popup->color, visible));
}

// ---------------------------------------------------------------- panels

void drawCards(const PlayerInput& input, int hours)
{
    each(RenderingSystem::CardMask(), [&](EntityId id) {
        const auto& position = get<Position>(id);
        const auto kind = get<UnitType>(id).kind;
        const int cost = get<UnitCost>(id).hours;
        const bool affordable = hours >= cost;
        const float left = position.x - config::CardWidth / 2;
        figure(get<Renderable>(id).spriteId, 0, left + 36.f, 96.f, get<Renderable>(id).width);
        text(std::to_string(cost), left + 71.f, 62.f, 1.6f, affordable ? Gold : SDL_Color{190, 160, 120, 255});
        text(config::spec(kind).cardStat, left + 71.f, 83.f, 1.f, {200, 235, 215, 255});
        const SDL_FRect card{left + 2.f, position.y - config::CardHeight / 2 + 1.f, config::CardWidth - 4.f, config::CardHeight - 2.f};
        if (!affordable) fill(card, {20, 30, 26, 120});
        if (input.selectedCardId == id) outline(card, Gold);
    });
}

void drawLecturerButton()
{
    constexpr auto Button = config::LecturerButton;
    const auto lecturer = viewLecturer();
    if (lecturer.state == LecturerState::Missing) return;
    const bool ready = lecturer.state == LecturerState::Ready, helping = lecturer.state == LecturerState::Helping;
    fill({Button.x, Button.y, Button.width, Button.height},
         ready ? SDL_Color{34, 110, 60, 255} : helping ? SDL_Color{123, 63, 160, 255} : SDL_Color{70, 64, 78, 255});
    outline({Button.x, Button.y, Button.width, Button.height}, ready || helping ? Gold : Ink, 2);
    if (helping) // The time that is left.
        fill({Button.x, Button.y + Button.height - 5.f, Button.width * lecturer.secondsLeft / config::LecturerSeconds, 5.f}, Gold);
    centered(ready ? "CALL [H]" : helping ? "HELPING..." : "NEXT WAVE", Button.x + Button.width / 2, Button.y + 11.f, 1.4f,
             ready || helping ? Cream : SDL_Color{170, 164, 178, 255});
}

void drawPanels(const PlayerInput& input)
{
    const auto view = viewGame();
    drawCards(input, view.hours);

    each(RenderingSystem::GameMask(), [&](EntityId id) {
        const auto& average = get<Average>(id);
        const SDL_Color color = average.current >= 75 ? SDL_Color{46, 140, 72, 255}
            : average.current >= average.passingGrade ? SDL_Color{214, 140, 20, 255} : SDL_Color{214, 40, 57, 255};
        constexpr SDL_FRect Track{846.f, 70.f, 128.f, 14.f};
        const float pass = Track.x + Track.w * static_cast<float>(average.passingGrade) / 100.f;
        text(std::to_string(average.current), 762.f, 64.f, 3.2f, color);
        fill(Track, {225, 210, 180, 255});
        fill({Track.x, Track.y, Track.w * static_cast<float>(average.current) / 100.f, Track.h}, color);
        fill({pass - 1.f, Track.y - 5.f, 3.f, Track.h + 10.f}, Ink);
        for (const auto& effect : state.effects) {
            const float age = state.frame.seconds - effect.bornAt;
            if (effect.event.type == GameEventType::Submitted && age < 0.6f)
                outline({751.f, 38.f, 233.f, 62.f}, faded(Red, 1.f - age / 0.6f));
        }
    });

    image(sheet(config::StudyHourSprite), {BankIcon.x - 17.f, BankIcon.y - 17.f, 34.f, 34.f});
    text(std::to_string(view.hours), 1056.f, 58.f, view.hours < 1000 ? 3.f : 2.2f, Gold);

    each(RenderingSystem::SpawnerMask(), [&](EntityId id) {
        const auto& schedule = get<WaveSchedule>(id);
        const auto& progress = get<WaveProgress>(id);
        std::size_t total = 0, arrived = 0;
        for (std::size_t i = 0; i < schedule.count; ++i) {
            if (schedule.entries[i].wave != progress.currentWave) continue;
            ++total;
            if (i < progress.nextEvent) ++arrived;
        }
        const std::size_t waves = schedule.count ? schedule.entries[schedule.count - 1].wave + 1 : 0;
        fill({300.f, 116.f, 600.f, 28.f}, {43, 34, 51, 225});
        text("WAVE " + std::to_string(progress.currentWave + 1) + "/" + std::to_string(waves), 312.f, 124.f, 1.5f, Cream);
        fill({440.f, 125.f, 130.f, 10.f}, {90, 80, 100, 255});
        fill({440.f, 125.f, 130.f * static_cast<float>(arrived) / static_cast<float>(std::max<std::size_t>(1, total)), 10.f}, {255, 183, 3, 255});
        text("SOLVED " + std::to_string(state.solved), 590.f, 124.f, 1.5f, Mint);
        text("LATE " + std::to_string(state.late), 770.f, 124.f, 1.5f, Coral);
        // The long bar at the bottom of the board: the whole semester.
        fill({49.f, 636.f, 1102.f * static_cast<float>(progress.nextEvent) / static_cast<float>(std::max<std::size_t>(1, schedule.count)), 4.f},
             {115, 234, 196, 255});
    });

    const bool removing = input.mode == InputMode::Removal;
    constexpr auto Button = config::RemoveButton;
    fill({Button.x, Button.y, Button.width, Button.height}, removing ? Red : SDL_Color{96, 52, 60, 255});
    outline({Button.x, Button.y, Button.width, Button.height}, removing ? Cream : Ink, 2);
    centered(removing ? "REMOVING..." : "REMOVE [R]", Button.x + Button.width / 2, Button.y + 11.f, 1.4f, Cream);

    drawLecturerButton();

    centered("1 2 3: CHOOSE UNIT    CLICK A TILE: PLACE    CLICK CLOCKS: COLLECT HOURS    R: REMOVE    H: CALL THE LECTURER    P: PAUSE    M: SOUND",
             ScreenWidth / 2, 602.f, 1.f, {70, 42, 20, 255});
}

void drawBanner(const std::string& title, SDL_Color color, std::initializer_list<std::string> lines, float alpha = 1.f)
{
    const float height = 96.f + 32.f * static_cast<float>(lines.size());
    const float top = 370.f - height / 2;
    fill({0.f, 150.f, ScreenWidth, ScreenHeight - 150.f}, faded({27, 15, 25, 165}, alpha));
    fill({250.f, top, 700.f, height}, faded({43, 34, 51, 245}, alpha));
    outline({250.f, top, 700.f, height}, faded(color, alpha));
    centered(title, ScreenWidth / 2, top + 28.f, 3.4f, faded(color, alpha));
    float y = top + 82.f;
    for (const auto& line : lines) {
        centered(line, ScreenWidth / 2, y, 1.6f, faded(Cream, alpha));
        y += 32.f;
    }
}

void drawMessages()
{
    if (state.frame.screen == Screen::Title) {
        drawBanner("GRADE DEFENSE", Gold,
                   {"KEEP YOUR AVERAGE AT 60 OR MORE ALL SEMESTER", "TUTORS SOLVE ASSIGNMENTS IN THEIR LANE",
                    "NOTE TAKERS GIVE STUDY HOURS - CLICK TO COLLECT", "COFFEE MACHINES SPEED UP NEARBY TUTORS", "PRESS H: A LECTURER PLAYS FOR YOU", "30 SECONDS, ONCE IN EVERY WAVE - CALL EARLY", "",
                    "CLICK TO START"});
        return;
    }
    if (state.frame.screen == Screen::Paused) {
        drawBanner("PAUSED", Gold, {"CLICK OR PRESS P TO CONTINUE"});
        return;
    }
    for (const auto& effect : state.effects) {
        if (effect.event.type != GameEventType::WaveStarted) continue;
        const float visible = (EffectSeconds - (state.frame.seconds - effect.bornAt)) / 0.4f;
        const auto wave = static_cast<std::size_t>(effect.event.value);
        fill({330.f, 300.f, 540.f, 64.f}, faded({43, 34, 51, 225}, visible));
        const std::string name = wave < config::WaveNames.size() ? std::string(": ") + config::WaveNames[wave] : "";
        centered("WAVE " + std::to_string(wave + 1) + name, ScreenWidth / 2, 322.f, 2.4f, faded(Gold, visible));
    }
    const auto view = viewGame();
    if (view.state == RoundState::Running) return;
    const bool won = view.state == RoundState::Won;
    drawBanner(won ? "SEMESTER PASSED" : "SEMESTER FAILED", won ? Mint : Coral,
               {"AVERAGE " + std::to_string(view.average) + (won ? " - PASS IS 60" : " - BELOW 60"),
                "SOLVED " + std::to_string(state.solved) + "   LATE " + std::to_string(state.late), "CLICK TO PLAY AGAIN"});
}

} // namespace

void RenderingSystem::update()
{
    SDL_SetRenderDrawColor(state.renderer, 20, 16, 24, 255);
    SDL_RenderClear(state.renderer);
    image(state.art.board.get(), {0.f, 0.f, ScreenWidth, ScreenHeight});

    const PlayerInput input = playerInput();
    drawTiles(input);
    drawCoffeeAuras();
    image(state.art.corner.get(), {0.f, 151.f, 148.f, 443.f});

    // Back to front: upper lanes first, units before assignments, then everything that flies or floats.
    std::vector<EntityId> units, assignments, solutions, pickups;
    each(WorldPositionMask(), [&](EntityId id) {
        if (matches(id, CleanupSystem::PlacedDefenderMask())) units.push_back(id);
        else if (matches(id, AssignmentAttackSystem::AssignmentMask())) assignments.push_back(id);
        else if (matches(id, MovementSystem::ProjectileMask())) solutions.push_back(id);
        else if (matches(id, ResourceCollectionSystem::CollectibleMask())) pickups.push_back(id);
    });
    const auto higher = [](EntityId a, EntityId b) { return get<Position>(a).y < get<Position>(b).y; };
    std::stable_sort(units.begin(), units.end(), higher);
    std::stable_sort(assignments.begin(), assignments.end(), higher);
    for (const auto id : units) drawUnit(id);
    for (const auto id : assignments) drawAssignment(id);
    for (const auto id : solutions) drawSolution(id);
    drawLecturer();
    for (const auto& effect : state.effects) drawEffect(effect);
    for (const auto id : pickups) drawStudyHours(id);
    for (const auto& effect : state.effects) drawPopup(effect);
    drawPanels(input);
    drawMessages();
}

namespace presentation {

bool loadArt(SDL_Renderer* renderer, const std::string& directory)
{
    state.renderer = renderer;
    bool ok = true;
    const auto load = [&](const char* name) {
        Texture texture(IMG_LoadTexture(renderer, (directory + name).c_str()), SDL_DestroyTexture);
        if (!texture) SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Missing image %s%s", directory.c_str(), name);
        ok = ok && texture;
        return texture;
    };
    state.art.board = load("board.png");
    state.art.corner = load("submission_corner.png");
    state.art.halo = load("light_halo.png");
    // Same order as config::SpriteId.
    constexpr std::array<const char*, config::SpriteCount> Names{"tutor.png", "note_taker.png", "coffee_machine.png", "homework.png",
                                                                 "pop_quiz.png", "final_project.png", "solution.png", "study_hour.png",
                                                                 "lecturer.png"};
    state.art.sprites.clear();
    for (const char* name : Names) state.art.sprites.push_back(load(name));
    if (ok) SDL_SetTextureBlendMode(state.art.halo.get(), SDL_BLENDMODE_ADD);
    return ok;
}

void unloadArt() { state.art = {}; }

void setFrame(const Frame& frame)
{
    state.frame = frame;
    std::erase_if(state.effects, [&](const Effect& effect) { return frame.seconds - effect.bornAt >= EffectSeconds; });
}

void showEvents(std::span<const GameEvent> events)
{
    for (const auto& event : events) {
        state.effects.push_back({event, state.frame.seconds});
        if (event.type == GameEventType::Solved) ++state.solved;
        if (event.type == GameEventType::Submitted) ++state.late;
    }
}

void clearEffects()
{
    state.effects.clear();
    state.solved = state.late = 0;
}

} // namespace presentation
} // namespace grade_defense
