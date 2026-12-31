#pragma once

// "Phone a friend": a lecturer, played by the trained network, takes the player's place for a while.
// The lecturer is a second player and not part of the rules: it only sends the clicks a person would send.

#include "GradeDefense.h"

#include <string>

namespace gd {
class Game;
}

namespace grade_defense {

enum class LecturerState { Missing, Ready, Helping, UsedThisWave };

struct LecturerView {
    LecturerState state;
    float secondsLeft;
    Position position; // Where to draw the lecturer: next to the last tile chosen.
    bool walking;
};
LecturerView viewLecturer();

// Reads a network trained by ai_training/train.cpp. Without one the game plays as usual, with no lecturer.
bool loadLecturer(const std::string& path);

// Starts the help if the lecturer is ready. Works once in every wave.
void callLecturer();

// Forgets the calls of the last round.
void resetLecturer();

// While helping: drops the player's input and queues the lecturer's own. Runs before InputSystem.
void updateLecturer();

// Copies the round into the training simulator's form, so the network sees exactly what it was trained on.
void copyRound(gd::Game& round);

// Queues the clicks that collect study hours which have been waiting for the simulator's PickupDelay.
void queuePickups();

// Queues the clicks for one of the simulator's player actions. 0 does nothing.
void queueAction(int action);

} // namespace grade_defense
