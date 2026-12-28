#pragma once

// The SDL side of the game: what main.cpp tells the renderer and the sound player.

#include "GradeDefense.h"

#include <SDL3/SDL.h>

#include <span>
#include <string>

namespace grade_defense::presentation {

enum class Screen { Title, Playing, Paused };

// Loads res/*.png by name. Unit and assignment sheets hold 6 square frames in one row, at any resolution.
bool loadArt(SDL_Renderer* renderer, const std::string& directory);
void unloadArt();

struct Frame {
    Screen screen;
    float seconds; // Animation clock. It stands still while the game is paused.
    float mouseX, mouseY;
};
void setFrame(const Frame& frame); // Call before RenderingSystem::update().

// Turns the events of one update into popups, sparks and counters.
void showEvents(std::span<const GameEvent> events);
void clearEffects();

class Sound {
public:
    Sound();
    ~Sound();
    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;
    void play(std::span<const GameEvent> events);
    void toggleMute() { muted = !muted; }

private:
    void tone(float frequency, float seconds = 0.15f);
    void grind();
    SDL_AudioStream* cues{};
    SDL_AudioStream* bites{};
    bool muted{};
};

} // namespace grade_defense::presentation
