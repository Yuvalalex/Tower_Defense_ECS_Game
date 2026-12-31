<div dir="rtl">

# 2. בנייה, הרצה ובדיקות

[חזרה לתוכן העניינים](README.md)

## מה צריך

- CMake 3.24 ומעלה.
- מהדר C++20.
- SDL3 ו־SDL3_image. אם הם לא מותקנים, CMake מוריד ובונה אותם בפעם הראשונה, ולכן צריך אז חיבור לאינטרנט.

## בנייה והרצה

</div>

```sh
cmake -B build
cmake --build build --config Release
./build/grade_defense
```

<div dir="rtl">

ב־Visual Studio הקובץ נמצא ב־`build/Release/grade_defense.exe`. תיקיית `res/` מועתקת ליד הקובץ בזמן הבנייה, והמשחק צריך אותה כדי לעלות.

### Mac

</div>

```sh
brew install cmake sdl3 sdl3_image
```

<div dir="rtl">

### Linux (Ubuntu)

כש־CMake בונה את SDL בעצמו, צריך להתקין קודם את חבילות הפיתוח של החלון והצליל. בלעדיהן ההגדרה נעצרת עם `Couldn't find dependency package for XCURSOR`. הרשימה הזאת הספיקה ב־Ubuntu 24.04:

</div>

```sh
sudo apt-get install libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
    libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev libegl-dev \
    libgles-dev libasound2-dev
```

<div dir="rtl">

### בלי חלון

לבדיקות, למדידות או לאימון אין צורך ב־SDL:

</div>

```sh
cmake -B build -DGRADE_BUILD_GAME=OFF
cmake --build build
```

<div dir="rtl">

## מה נבנה

| מטרה | תוכן | צריכה SDL |
|---|---|---|
| `grade_core` | ספרייה עם כל כללי המשחק | לא |
| `grade_defense` | המשחק עם חלון, ציור וצליל | כן |
| `grade_tests` | בדיקות הכללים | לא |
| `grade_targeting_bench` | השוואת הביצועים, ראו [ביצועים](07-performance.md) | לא |

| אפשרות CMake | ברירת מחדל | משמעות |
|---|---|---|
| `GRADE_BUILD_GAME` | `ON` | האם לבנות את החלון |
| `BAGEL_DIR` | `third_party/bagel` | התיקייה שבה נמצא `bagel.h` |

## הבדיקות

</div>

```sh
ctest --test-dir build -C Release --output-on-failure
```

<div dir="rtl">

הקובץ `tests/tests.cpp` מריץ 21 בדיקות דרך אותו ממשק שהחלון משתמש בו. כל כישלון מודפס עם שם הבדיקה והשורה.

| נושא | מה נבדק |
|---|---|
| הצבה והסרה | המחיר יורד פעם אחת, אי אפשר להציב פעמיים על משבצת, הסרה מפנה משבצת בלי החזר |
| שעות לימוד | שעות שנאספו זמינות לקנייה באותו עדכון, לחיצה כפולה לא מזכה פעמיים, פריטים פגים |
| ירי | מתרגל פותר תרגיל בית, מתעלם ממסלולים אחרים וממטלות שעברו אותו, פתרון פוגע רק במטלה הראשונה ופג בזמן |
| חסימה | מטלה נעצרת, שוחקת וממשיכה. יחידה שהוצבה ממש על מטלה עדיין נלחמת |
| קפה | המכונה החזקה קובעת, ההאצה נעלמת כשהמכונה יורדת |
| ממוצע ותוצאה | מטלה באיחור מורידה נקודות פעם אחת, מטלה שנפתרה באותו עדכון לא מורידה, הפסד מיידי, ממוצע 60 עובר |
| גלים | הגל הבא מחכה ללוח ריק |
| מנוע | ישות שנמחקה לא משאירה נתונים מאחור |
| בחירת מטרות | שתי שיטות החיפוש בוחרות אותן מטרות על לוח אקראי של 200 מטלות |
| סמסטר שלם | מי שלא עושה כלום מפסיד. שחקן אוטומטי סביר מנצח, ושני משחקים עם אותן לחיצות יוצאים זהים |

פלט תקין נראה כך:

</div>

```text
idle player:     lost at 99 s, wave 2, average 52
sensible player: won at 226 s, wave 5, average 100
all checks passed
```

<div dir="rtl">

### מה לא מכוסה

הציור, הצליל והעכבר האמיתי לא נבדקים אוטומטית. הם נבדקו ידנית בחלון ב־Linux. **המשחק עוד לא נבנה ולא הורץ ב־Mac או ב־Windows.**

## תקלות נפוצות

| מה רואים | מה עושים |
|---|---|
| `Couldn't find dependency package for ...` | מתקינים את חבילות ה־Linux שלמעלה |
| `Could not load the images` | מריצים מתיקיית הבנייה שיש בה `res/`, או בונים מחדש כדי שהתיקייה תועתק |
| שגיאות מוזרות אחרי עדכון של המנוע | מוחקים את תיקיית `build` ובונים מחדש, כי CMake זוכר את `BAGEL_DIR` הישן |
| `Raise MaxComponents in bagel.h` | הוחלף `bagel.h` בגרסה המקורית. ראו [המנוע bagel](06-engine.md) |
| אין צליל | המשחק ממשיך לעבוד בלי התקן שמע. בודקים שלא נלחץ `M` |

## בדיקות ה־AI

לתיקייה `ai_training/` יש Makefile משלה, והיא לא חלק מהבנייה הראשית. ההוראות נמצאות ב[מסמך על הסוכן](08-ai.md).

</div>
