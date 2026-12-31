<div dir="rtl">

# 3. ארכיטקטורה

[חזרה לתוכן העניינים](README.md)

## הרעיון המרכזי

הקוד מחולק לשני חלקים שלא מתערבבים:

1. **כללי המשחק** (`grade_core`): רכיבים, מערכות וסדר עדכון. לא מכירים את SDL.
2. **התצוגה** (`main.cpp`, `Rendering.cpp`, `Sound.cpp`): חלון, קלט, ציור וצליל. קוראת את מצב המשחק ולא משנה אותו ישירות.

בזכות ההפרדה אותם כללים רצים בחלון, בבדיקות ובמדידות, ואפשר להריץ אותם גם לאימון.

</div>

```mermaid
flowchart TB
  subgraph FE["Front end (SDL3)"]
    MAIN["main.cpp<br/>window, input, fixed loop"]
    REN["Rendering.cpp"]
    SND["Sound.cpp"]
  end
  subgraph CORE["grade_core (no SDL)"]
    API["Game.h / Game.cpp<br/>startGame, queueInput, updateGame, viewGame"]
    SYS["Systems.cpp<br/>16 systems"]
    LEC["Lecturer.h / .cpp<br/>plays for the player"]
    CFG["GameConfig.h<br/>all numbers"]
    DEF["GradeDefense.h / .cpp<br/>components, masks, creation"]
    ENG["Engine.h<br/>thin adapter"]
  end
  BAGEL["third_party/bagel/bagel.h"]
  NET["ai_training/<br/>sim.h, net.h"]
  MAIN --> API
  MAIN --> REN
  MAIN --> SND
  REN --> ENG
  API --> SYS
  API --> LEC
  LEC -- clicks --> API
  LEC --> NET
  SYS --> CFG
  SYS --> ENG
  ENG --> DEF
  DEF --> BAGEL
  TESTS["tests, benchmark"] --> API
```

<div dir="rtl">

## קובץ אחר קובץ

| קובץ | תפקיד |
|---|---|
| `src/GradeDefense.h` | הגדרות הרכיבים, בחירת האחסון לכל רכיב והצהרות על המערכות |
| `src/GradeDefense.cpp` | ה־masks של כל מערכת ופונקציות היצירה של הישויות |
| `src/Systems.cpp` | ה־`update()` של 16 מערכות, כולן חוץ מהציור |
| `src/Game.h`, `src/Game.cpp` | הממשק החיצוני, בניית הלוח וסדר העדכון |
| `src/GameConfig.h` | כל המספרים: מידות, מחירים, מהירויות וגלים |
| `src/Engine.h` | הפונקציות שדרכן המערכות פונות למנוע |
| `src/Lecturer.h`, `src/Lecturer.cpp` | המרצה: מעתיק את מצב הלוח לרשת המאומנת ושולח את ההחלטות שלה כלחיצות |
| `src/Presentation.h` | הממשק בין `main.cpp` לציור ולצליל |
| `src/Rendering.cpp` | `RenderingSystem` והאפקטים הקצרים |
| `src/Sound.cpp` | צלילים שנוצרים בקוד |
| `src/main.cpp` | החלון, קריאת העכבר והמקלדת ולולאת המשחק |

## לולאת המשחק

קצב הציור משתנה ממחשב למחשב, אבל הכללים תמיד מתקדמים בצעדים של 1/120 שנייה. `main.cpp` צובר את הזמן שעבר ומריץ כמה עדכונים שצריך:

</div>

```mermaid
flowchart LR
  A["Read SDL events"] --> B["queueInput()"]
  B --> C["Add elapsed time<br/>(at most 0.1 s)"]
  C --> D{"1/120 s<br/>collected?"}
  D -- yes --> E["updateGame()"]
  E --> F["effects and sound<br/>from gameEvents()"]
  F --> D
  D -- no --> G["RenderingSystem::update()"]
  G --> A
```

<div dir="rtl">

- **למה צעד קבוע:** מהירות המטלות לא תלויה במחשב, ואותן לחיצות באותם עדכונים נותנות אותו משחק.
- **למה חוסמים ב־0.1 שנייה:** אם החלון נתקע לרגע, המשחק לא קופץ קדימה.
- **השהיה:** במסך הפתיחה ובהשהיה פשוט לא קוראים ל־`updateGame()`.

## מה קורה בעדכון אחד

`updateGame()` ב־`src/Game.cpp` מנקה את האירועים של העדכון הקודם, בודקת שהמשחק עוד פעיל ומריצה את המערכות בסדר הזה:

| שלב | מערכות | למה כאן |
|---|---|---|
| 1. פעולות השחקן | `updateLecturer()` ואז Input, ResourceCollection, UnitPlacement, UnitRemoval | שעות שנאספו זמינות לקנייה באותו עדכון |
| 2. יצירה ותנועה | ResourceGeneration, WaveSpawn, AssignmentAI, Movement | קודם בודקים מי חסום ורק אז מזיזים |
| 3. מטרות ופגיעות | Coffee, LaneTarget, Shooting, ProjectileCollision, AssignmentAttack, Grade | מטלה שנפתרה כבר לא פוגעת ולא מורידה ממוצע |
| 4. ניקוי ותוצאה | Cleanup, GameState | התוצאה נקבעת אחרי שהלוח נוקה |

`updateLecturer()` היא פונקציה ולא מערכת. כשאין קריאה פעילה היא חוזרת מיד, ובזמן קריאה היא מחליפה את הלחיצות של השחקן בלחיצות של המרצה.

`RenderingSystem` היא המערכת ה־17. היא רצה פעם אחת לכל תמונה ולא לכל עדכון. הפירוט המלא נמצא ב[מסמך המערכות](05-systems.md).

## המסלול של לחיצה

לדוגמה, לחיצה על משבצת כשכרטיס המתרגל בחור:

1. `main.cpp` ממיר את מקום העכבר לקואורדינטות של 1200×675 וקורא ל־`queueInput`.
2. `InputSystem` בודקת על מה לחצו, לפי הסדר: כפתור ההסרה, כפתור המרצה, כרטיס, פריט שעות ולבסוף משבצת. היא רושמת בקשת `Place` ברכיב `PlayerInput`.
3. `UnitPlacementSystem` מוציאה את הבקשה מהתור, בודקת שהמשבצת פנויה ושיש מספיק שעות, מנכה את המחיר, יוצרת מתרגל ומוסיפה למשבצת את `Occupied`.
4. היא מדווחת על אירוע `Placed`, והתצוגה משמיעה צליל ומציגה את המחיר.

המערכות לא קוראות זו ל־`update()` של זו. הן מתקשרות דרך רכיבים.

## המסלול של קריאה למרצה

המרצה הוא **שחקן נוסף ולא חלק מהכללים**. הוא לא משנה רכיבים בעצמו, אלא שולח את אותן לחיצות שאדם היה שולח:

</div>

```mermaid
flowchart LR
  H["H or CALL"] --> C["callLecturer()<br/>30 s, once a wave"]
  C --> U["updateLecturer()<br/>drops the player's clicks"]
  U --> D["every half second:<br/>copyRound, observe, network"]
  D --> Q["queueAction()<br/>card + tile clicks"]
  Q --> I["InputSystem<br/>as usual"]
```

<div dir="rtl">

היתרון: מחיר, משבצת תפוסה ואיסוף שעות נבדקים באותן מערכות, ולא נכתבו פעמיים. המצב שלו (כמה זמן נשאר ובאיזה גל כבר נקרא) נשמר במבנה רגיל ב־`Lecturer.cpp`, כי כל 32 הרכיבים שהמנוע מאפשר תפוסים. ההסבר על הרשת נמצא ב[מסמך על הסוכן](08-ai.md).

## מחזור החיים של ישות

מערכת שרוצה להוריד משהו מהלוח לא מוחקת אותו בעצמה. היא מאפסת את `Health` או את `Lifetime`, ו־`CleanupSystem` מוחקת בסוף העדכון. כך אף מערכת לא נתקלת באמצע העדכון בישות שנעלמה.

המנוע ממחזר מזהים של ישויות שנמחקו, ואין בו מונה שמבדיל בין הישנה לחדשה. לכן לא סומכים על מזהה ששמרנו מעדכון קודם בלי לבדוק אותו:

- `AssignmentAISystem` מחפשת את החוסם מחדש בכל עדכון.
- `LaneTargetSystem` קובעת את המובילה מחדש בכל עדכון.
- הניקוי מפנה משבצת רק אם `Occupied` עדיין מצביע על היחידה שנמחקת.

## אירועים

המערכות מדווחות על מה שקרה דרך `emitEvent`, אל הרכיב `EventQueue`. רק הצליל והאפקטים קוראים אותו. אף כלל במשחק לא תלוי בו, ואם התור מתמלא (128 אירועים בעדכון) האירועים הנוספים פשוט לא מוצגים.

| אירוע | מתי | הערך `value` |
|---|---|---|
| `Placed` | יחידה הוצבה | סוג היחידה |
| `Removed` | השחקן הסיר יחידה | מזהה התמונה |
| `Denied` | בקשה נדחתה | הסיבה, `DenyReason` |
| `Collected` | נאספו שעות | מספר השעות |
| `Fired` | מתרגל ירה | לא בשימוש |
| `Hit` | פתרון פגע | לא בשימוש |
| `Solved` | מטלה נפתרה | מזהה התמונה |
| `UnitHit` | יחידה נפגעה | מזהה התמונה |
| `UnitLost` | יחידה נשחקה עד הסוף | מזהה התמונה |
| `Submitted` | מטלה חצתה את הקו | הנקודות שירדו |
| `WaveStarted` | גל חדש התחיל, מהגל השני והלאה | מספר הגל, החל מ־0 |
| `Won`, `Lost` | המשחק נגמר | הממוצע |
| `LecturerCame`, `LecturerLeft` | המרצה נכנס או יצא | לא בשימוש |

## הרצה בלי גרפיקה

הדוגמה הבאה מציבה מתרגל, משחקת עד הסוף ומדפיסה את התוצאה:

</div>

```cpp
#include "Game.h"
#include "GameConfig.h"

#include <cstdio>

using namespace grade_defense;

int main()
{
    startGame();
    queueInput({RawInput::Kind::SelectCard, 0.f, 0.f, UnitKind::Tutor});
    queueInput({RawInput::Kind::Click, config::columnX(0), config::laneY(2)});
    while (viewGame().state == RoundState::Running) updateGame();
    std::printf("average %d, wave %zu\n", viewGame().average, viewGame().wave + 1);
}
```

<div dir="rtl">

מקשרים מול `grade_core` בלבד. `startGame` מקבלת גם רשימת גלים אחרת ומספר שעות אחר, דרך `GameSetup`. מערך הגלים צריך להישאר בזיכרון כל עוד המשחק רץ.

העולם של המנוע הוא סטטי, ולכן אפשר להריץ רק משחק אחד בכל תהליך בו־זמנית.

</div>
