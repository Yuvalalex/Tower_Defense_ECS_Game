#pragma once

// Board layout and balance tables. Everything a designer tunes lives here; no system has per-type code.

#include "GradeDefense.h"

#include <array>
#include <cstddef>

namespace grade_defense::config {

// ---- time
inline constexpr float FixedStep = 1.f / 120.f; // Every system advances by exactly this much.

// ---- board, in logical pixels (the window scales them)
inline constexpr float ScreenWidth = 1200.f, ScreenHeight = 675.f;
inline constexpr int Rows = 5, Columns = 9;
inline constexpr float FirstLaneY = 199.5f, LaneHeight = 85.f;
inline constexpr float FirstColumnX = 205.f, ColumnWidth = 110.f;
inline constexpr float SubmissionLineX = 150.f;
inline constexpr float SpawnX = 1172.f;
inline constexpr float ShootingLimitX = 1160.f; // Tutors wait until an assignment is really on the board.

constexpr float laneY(int row) { return FirstLaneY + LaneHeight * static_cast<float>(row); }
constexpr float columnX(int column) { return FirstColumnX + ColumnWidth * static_cast<float>(column); }
constexpr int rowAt(float y)
{
    const float offset = (y - FirstLaneY) / LaneHeight + 0.5f;
    return offset < 0.f ? -1 : static_cast<int>(offset);
}
constexpr int columnAt(float x)
{
    const float offset = (x - FirstColumnX) / ColumnWidth + 0.5f;
    return offset < 0.f ? -1 : static_cast<int>(offset);
}

struct Rect {
    float x, y, width, height;
    constexpr bool contains(float px, float py) const
    {
        return px >= x && px < x + width && py >= y && py < y + height;
    }
};

inline constexpr Rect RemoveButton{908.f, 114.f, 136.f, 32.f};
inline constexpr Rect LecturerButton{160.f, 114.f, 126.f, 32.f};
inline constexpr float CardWidth = 116.f, CardHeight = 64.f;
constexpr Position cardPosition(UnitKind kind) { return {450.f + 119.f * static_cast<float>(kind), 69.f}; }

// ---- sprites, in the order the renderer loads them
enum SpriteId { TutorSprite, NoteTakerSprite, CoffeeSprite, HomeworkSprite, PopQuizSprite, FinalProjectSprite,
                SolutionSprite, StudyHourSprite, LecturerSprite, SpriteCount };

// ---- defense units
struct UnitSpec {
    const char* label;
    int cost;
    int health;
    const char* cardStat;
};

inline constexpr std::array UnitSpecs{
    UnitSpec{"TUTOR", 100, 6, "1.6s"},
    UnitSpec{"NOTE TAKER", 50, 4, "14s"},
    UnitSpec{"COFFEE", 75, 9, "x1.8"},
};
inline constexpr float UnitSize = 104.f;
inline constexpr Collider UnitCollider{48.f, 70.f};
inline constexpr Shooter TutorShooter{1.6f, 430.f, 1, 0.4f};
inline constexpr StudyProducer NoteTakerProducer{25, 14.f, 7.f}; // The first hours arrive after half a cycle.
inline constexpr CoffeeAura CoffeeMachineAura{1, 1.8f};         // Radius counts diagonal neighbours.

inline constexpr Collider SolutionCollider{20.f, 20.f};
inline constexpr float SolutionLifetime = 2.6f; // Long enough to cross the board from the first column.
inline constexpr float MuzzleOffsetX = 20.f;

// ---- assignments
struct AssignmentSpec {
    const char* label;
    float speed;
    int health;
    MeleeAttack attack;
    int penalty;
    float size;
    Collider collider;
};

inline constexpr std::array AssignmentSpecs{
    AssignmentSpec{"HOMEWORK", 40.f, 11, {1, 1.0f, 0.5f}, 10, 118.f, {47.f, 70.f}},
    AssignmentSpec{"POP QUIZ", 85.f, 5, {1, 0.7f, 0.35f}, 8, 100.f, {40.f, 60.f}},
    AssignmentSpec{"FINAL PROJECT", 26.f, 60, {2, 1.1f, 0.55f}, 25, 162.f, {65.f, 80.f}},
};

constexpr const UnitSpec& spec(UnitKind kind) { return UnitSpecs[static_cast<std::size_t>(kind)]; }
constexpr const AssignmentSpec& spec(AssignmentKind kind) { return AssignmentSpecs[static_cast<std::size_t>(kind)]; }

// ---- study hours
inline constexpr int StartHours = 150;
inline constexpr StudyClock BaseClock{7.f, 4.f};
inline constexpr int ClockHours = 25;
inline constexpr float StudyHourLifetime = 9.f;
inline constexpr Collider StudyHourCollider{52.f, 52.f};
inline constexpr float StudyHourSize = 36.f;

// ---- phone a friend: a lecturer takes over for this long, once in every wave
inline constexpr float LecturerSeconds = 30.f;
inline constexpr float LecturerSpeed = 520.f; // Pixels per second. Only for show: units are placed at once.
inline constexpr float LecturerSize = 118.f;

// ---- the semester. Times are seconds from the start of the wave; entries are sorted by wave, then time.
inline constexpr std::array WaveNames{"FIRST WEEK", "HOMEWORK SEASON", "POP QUIZ WEEK", "MIDTERMS", "FINALS WEEK"};
using enum AssignmentKind;
inline constexpr std::array Semester{
    WaveSpawn{0, 14.f, Homework, 2},
    WaveSpawn{0, 28.f, Homework, 1},
    WaveSpawn{0, 40.f, Homework, 3},

    WaveSpawn{1, 5.f, Homework, 0},
    WaveSpawn{1, 13.f, Homework, 4},
    WaveSpawn{1, 21.f, PopQuiz, 2},
    WaveSpawn{1, 28.f, Homework, 1},
    WaveSpawn{1, 35.f, Homework, 3},
    WaveSpawn{1, 42.f, PopQuiz, 0},
    WaveSpawn{1, 46.f, PopQuiz, 4},

    WaveSpawn{2, 4.f, PopQuiz, 1},
    WaveSpawn{2, 6.f, PopQuiz, 3},
    WaveSpawn{2, 10.f, Homework, 2},
    WaveSpawn{2, 12.f, PopQuiz, 0},
    WaveSpawn{2, 14.f, PopQuiz, 4},
    WaveSpawn{2, 18.f, Homework, 1},
    WaveSpawn{2, 20.f, Homework, 3},
    WaveSpawn{2, 22.f, PopQuiz, 2},
    WaveSpawn{2, 24.f, PopQuiz, 2},
    WaveSpawn{2, 28.f, Homework, 0},
    WaveSpawn{2, 30.f, Homework, 4},

    WaveSpawn{3, 4.f, FinalProject, 2},
    WaveSpawn{3, 7.f, Homework, 0},
    WaveSpawn{3, 9.f, Homework, 4},
    WaveSpawn{3, 12.f, PopQuiz, 1},
    WaveSpawn{3, 13.f, PopQuiz, 3},
    WaveSpawn{3, 17.f, Homework, 1},
    WaveSpawn{3, 18.f, Homework, 3},
    WaveSpawn{3, 20.f, Homework, 0},
    WaveSpawn{3, 22.f, Homework, 4},
    WaveSpawn{3, 25.f, FinalProject, 1},
    WaveSpawn{3, 28.f, PopQuiz, 2},
    WaveSpawn{3, 30.f, PopQuiz, 0},

    WaveSpawn{4, 4.f, FinalProject, 1},
    WaveSpawn{4, 6.f, FinalProject, 3},
    WaveSpawn{4, 9.f, Homework, 0},
    WaveSpawn{4, 10.f, Homework, 4},
    WaveSpawn{4, 12.f, Homework, 2},
    WaveSpawn{4, 15.f, PopQuiz, 2},
    WaveSpawn{4, 17.f, PopQuiz, 0},
    WaveSpawn{4, 18.f, PopQuiz, 4},
    WaveSpawn{4, 21.f, Homework, 0},
    WaveSpawn{4, 22.f, Homework, 4},
    WaveSpawn{4, 24.f, FinalProject, 2},
    WaveSpawn{4, 27.f, FinalProject, 0},
    WaveSpawn{4, 28.f, FinalProject, 4},
    WaveSpawn{4, 30.f, Homework, 1},
    WaveSpawn{4, 31.f, Homework, 3},
    WaveSpawn{4, 34.f, PopQuiz, 1},
    WaveSpawn{4, 35.f, PopQuiz, 3},
    WaveSpawn{4, 36.f, PopQuiz, 2},
};

} // namespace grade_defense::config
