// Measures the lecturer in the game itself: a simulated beginner plays whole semesters through clicks.
//   ./evaluate_game <net.bin | none> <first game> <games> [seconds into the wave to call at]
// Every game uses the game's own semester; only the beginner's choices differ. Prints: games wins sum-of-averages.
// The engine holds one world, so run several processes for more speed: see `make measure`.
#include <cstdio>
#include <string>
#include "Game.h"
#include "Lecturer.h"
#include "net.h"
using namespace grade_defense;

int main(int argc, char** argv) {
    if (argc < 4) { std::fprintf(stderr, "usage: evaluate_game <net.bin | none> <first game> <games> [call at]\n"); return 2; }
    const bool help = std::string(argv[1]) != "none";
    if (help && !loadLecturer(argv[1])) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    const int first = std::stoi(argv[2]), games = std::stoi(argv[3]);
    const float callAt = argc > 4 ? std::stof(argv[4]) : 0.f;
    int wins = 0; long average = 0;
    for (int game = first; game < first + games; ++game) {
        gd::Rng rng(1'000'000 + static_cast<std::uint64_t>(game));
        startGame();
        for (long update = 0; viewGame().state == RoundState::Running && update < 120L * 900; ++update) {
            queuePickups();
            if (update % 60 == 0) {
                if (help && viewGame().waveSeconds >= callAt) queueInput({RawInput::Kind::CallLecturer});
                gd::Game round;
                copyRound(round);
                queueAction(gd::beginnerDefender(round, rng));
            }
            updateGame();
        }
        wins += viewGame().state == RoundState::Won;
        average += viewGame().average;
    }
    std::printf("%d %d %ld\n", games, wins, average);
}
