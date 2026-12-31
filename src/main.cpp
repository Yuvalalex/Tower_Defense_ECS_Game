// The window: collects mouse and keyboard input, runs fixed updates, then draws.

#include "Game.h"
#include "GameConfig.h"
#include "Lecturer.h"
#include "Presentation.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <memory>
#include <string>

using namespace grade_defense;
using presentation::Screen;

namespace {

struct SdlSession {
    ~SdlSession() { SDL_Quit(); }
};
using Window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>;
using Renderer = std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>;
struct ArtSession {
    ~ArtSession() { presentation::unloadArt(); }
};

int fail(const char* what)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: %s", what, SDL_GetError());
    return 1;
}

} // namespace

int main(int, char**)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("Could not start SDL");
    const SdlSession session;

    SDL_Window* rawWindow = nullptr;
    SDL_Renderer* rawRenderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("Grade Defense", 1200, 675, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY,
                                     &rawWindow, &rawRenderer))
        return fail("Could not open the window");
    const Window window(rawWindow, SDL_DestroyWindow);
    const Renderer renderer(rawRenderer, SDL_DestroyRenderer);
    SDL_SetRenderLogicalPresentation(rawRenderer, static_cast<int>(config::ScreenWidth), static_cast<int>(config::ScreenHeight),
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetRenderDrawBlendMode(rawRenderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderVSync(rawRenderer, 1);

    const char* base = SDL_GetBasePath();
    const ArtSession art;
    if (!presentation::loadArt(rawRenderer, (base ? std::string(base) : std::string()) + "res/"))
        return fail("Could not load the images");
    if (!loadLecturer((base ? std::string(base) : std::string()) + "res/lecturer.bin"))
        SDL_Log("No lecturer in this game: could not read res/lecturer.bin");
    presentation::Sound sound;

    Screen screen = Screen::Title;
    float animationSeconds = 0.f, pendingSeconds = 0.f, endedFor = 0.f;
    float mouseX = -1.f, mouseY = -1.f;
    startGame();

    const auto restart = [&] {
        startGame();
        presentation::clearEffects();
        endedFor = 0.f;
        pendingSeconds = 0.f;
        screen = Screen::Playing;
    };

    Uint64 previous = SDL_GetTicksNS();
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            SDL_ConvertEventToRenderCoordinates(rawRenderer, &event);
            const bool ended = viewGame().state != RoundState::Running;
            const bool mayRestart = ended && endedFor > 1.f; // Do not restart on a click meant for the last second of play.
            switch (event.type) {
            case SDL_EVENT_QUIT:
                return 0;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                if (screen == Screen::Playing && !ended) screen = Screen::Paused;
                break;
            case SDL_EVENT_MOUSE_MOTION:
                mouseX = event.motion.x;
                mouseY = event.motion.y;
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                mouseX = event.button.x;
                mouseY = event.button.y;
                if (screen != Screen::Playing) screen = Screen::Playing;
                else if (mayRestart) restart();
                else if (event.button.button == SDL_BUTTON_LEFT) queueInput({RawInput::Kind::Click, mouseX, mouseY});
                else queueInput({RawInput::Kind::Cancel});
                break;
            case SDL_EVENT_KEY_DOWN:
                if (event.key.repeat) break;
                switch (event.key.scancode) { // Physical keys, so shortcuts also work with a Hebrew layout.
                case SDL_SCANCODE_1:
                case SDL_SCANCODE_2:
                case SDL_SCANCODE_3:
                    if (screen == Screen::Playing)
                        queueInput({RawInput::Kind::SelectCard, 0.f, 0.f,
                                    static_cast<UnitKind>(event.key.scancode - SDL_SCANCODE_1)});
                    break;
                case SDL_SCANCODE_R:
                    if (screen == Screen::Playing) queueInput({RawInput::Kind::ToggleRemoval});
                    break;
                case SDL_SCANCODE_H:
                    if (screen == Screen::Playing) queueInput({RawInput::Kind::CallLecturer});
                    break;
                case SDL_SCANCODE_ESCAPE:
                    if (screen == Screen::Playing) queueInput({RawInput::Kind::Cancel});
                    break;
                case SDL_SCANCODE_M:
                    sound.toggleMute();
                    break;
                case SDL_SCANCODE_P:
                case SDL_SCANCODE_SPACE:
                case SDL_SCANCODE_RETURN:
                    if (screen != Screen::Playing) screen = Screen::Playing;
                    else if (mayRestart) restart();
                    else if (!ended && event.key.scancode != SDL_SCANCODE_RETURN) screen = Screen::Paused;
                    break;
                default:
                    break;
                }
                break;
            default:
                break;
            }
        }

        const Uint64 now = SDL_GetTicksNS();
        const float elapsed = std::min(0.1f, static_cast<float>(now - previous) / 1e9f); // No jump after a stall.
        previous = now;
        if (screen == Screen::Playing) {
            pendingSeconds += elapsed;
            for (; pendingSeconds >= config::FixedStep; pendingSeconds -= config::FixedStep) {
                animationSeconds += config::FixedStep;
                presentation::setFrame({screen, animationSeconds, mouseX, mouseY});
                updateGame();
                presentation::showEvents(gameEvents());
                sound.play(gameEvents());
            }
            if (viewGame().state != RoundState::Running) endedFor += elapsed;
        }

        presentation::setFrame({screen, animationSeconds, mouseX, mouseY});
        RenderingSystem::update();
        if (!SDL_RenderPresent(rawRenderer)) return fail("Could not draw");
        int vsync = 0;
        if (!SDL_GetRenderVSync(rawRenderer, &vsync) || vsync == 0) SDL_Delay(8);
    }
}
