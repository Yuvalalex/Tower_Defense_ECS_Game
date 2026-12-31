#include "Presentation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace grade_defense::presentation {
namespace {

constexpr int Rate = 24000;
constexpr int MaxQueuedBytes = 9600; // Skip a cue rather than let a backlog fall behind the picture.
constexpr float Pi = 3.14159265f;

} // namespace

Sound::Sound()
{
    // The game stays playable without audio, so failures only leave the streams empty.
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    const SDL_AudioSpec format{SDL_AUDIO_F32, 1, Rate};
    for (auto* stream : {&cues, &bites}) {
        *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, nullptr, nullptr);
        if (*stream) SDL_ResumeAudioStreamDevice(*stream);
        else SDL_Log("No sound: %s", SDL_GetError());
    }
}

Sound::~Sound()
{
    SDL_DestroyAudioStream(cues);
    SDL_DestroyAudioStream(bites);
}

void Sound::tone(float frequency, float seconds)
{
    if (!cues || SDL_GetAudioStreamQueued(cues) > MaxQueuedBytes) return;
    std::vector<float> samples(static_cast<std::size_t>(Rate * seconds));
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const float t = static_cast<float>(i) / Rate;
        const float envelope = std::min(1.f, t * 220.f) * (1.f - static_cast<float>(i) / static_cast<float>(samples.size()));
        samples[i] = 0.11f * envelope * std::sin(2.f * Pi * frequency * t * (1.f - t));
    }
    SDL_PutAudioStreamData(cues, samples.data(), static_cast<int>(samples.size() * sizeof(float)));
}

// A short scratchy noise: an assignment grinding a unit down.
void Sound::grind()
{
    if (!bites || SDL_GetAudioStreamQueued(bites) > MaxQueuedBytes) return;
    std::array<float, 4800> samples{};
    Uint32 noise = 0x4765724du;
    float smooth = 0.f;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        noise = noise * 1664525u + 1013904223u;
        smooth += 0.25f * (static_cast<float>(noise >> 16) / 32768.f - 1.f - smooth);
        const float t = static_cast<float>(i) / Rate;
        samples[i] = 0.32f * smooth * (std::sin(2.f * Pi * 38.f * t) > 0.f ? 1.f : 0.45f) * std::exp(-9.f * t);
    }
    SDL_PutAudioStreamData(bites, samples.data(), static_cast<int>(sizeof samples));
}

void Sound::play(std::span<const GameEvent> events)
{
    if (muted) return;
    for (const auto& event : events) {
        switch (event.type) {
        case GameEventType::Collected: tone(1120.f); break;
        case GameEventType::Placed: tone(480.f); break;
        case GameEventType::Denied: tone(170.f, 0.22f); break;
        case GameEventType::Removed: tone(330.f); break;
        case GameEventType::Solved: tone(900.f); break;
        case GameEventType::UnitHit: grind(); break;
        case GameEventType::UnitLost: tone(205.f); break;
        case GameEventType::Submitted: tone(125.f, 0.3f); break;
        case GameEventType::WaveStarted: tone(650.f, 0.3f); break;
        case GameEventType::Won: tone(1300.f, 0.4f); break;
        case GameEventType::Lost: tone(95.f, 0.6f); break;
        case GameEventType::LecturerCame: tone(1500.f, 0.35f); break;
        case GameEventType::LecturerLeft: tone(750.f, 0.25f); break;
        case GameEventType::Fired:
        case GameEventType::Hit: break;
        }
    }
}

} // namespace grade_defense::presentation
