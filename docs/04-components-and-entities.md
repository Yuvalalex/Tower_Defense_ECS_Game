<div dir="rtl">

# 4. רכיבים וישויות

[חזרה לתוכן העניינים](README.md)

במשחק יש 32 רכיבים: 31 ממסמך האפיון ועוד `EventQueue`. כולם מוגדרים ב־`src/GradeDefense.h`.

## איך נבחר האחסון

| צורה במנוע | השם במסמך האפיון | מתי בחרנו בה | כמה רכיבים |
|---|---|---|---|
| `SparseStorage` | דחוס | לרוב הישויות על הלוח יש את הרכיב | 5 |
| `PackedStorage` | דליל | רק למעט ישויות יש את הרכיב | 23 |
| `TaggedStorage` | תגית | אין נתונים, רק סימון | 4 |

**שימו לב לשמות:** מה שהאפיון קורא לו "דליל" נקרא במנוע `Packed`, ולהפך. האפיון מתאר כמה ישויות מחזיקות את הרכיב, והמנוע מתאר איך המערך נראה בזיכרון. ההסבר המלא נמצא ב[מסמך המנוע](06-engine.md).

## הרכיבים

### מיקום, תצוגה ותנועה

| רכיב | שדות | משמעות | אחסון | נימוק |
|---|---|---|---|---|
| `Position` | `x`, `y` | מרכז הישות בפיקסלים לוגיים | Sparse | לרוב הישויות הנראות יש מיקום |
| `TileTag` | | משבצת בלוח | Tagged | רק סימון |
| `GridCell` | `row`, `column` | שורה ועמודה, מ־0 | Packed | רק משבצות ויחידות |
| `Renderable` | `spriteId`, `frame`, `width`, `height` | איזו תמונה ובאיזה גודל | Sparse | רוב הישויות מצוירות |
| `Velocity` | `xPerSecond`, `yPerSecond` | פיקסלים בשנייה | Sparse | נקרא בכל עדכון לכל מה שזז |
| `Health` | `current`, `maximum` | עמידות של יחידה, או העבודה שנותרה במטלה | Sparse | כל היחידות והמטלות |
| `Collider` | `width`, `height` | אזור המגע סביב המרכז | Sparse | רוב הישויות הפעילות |
| `Lifetime` | `remainingSeconds` | זמן עד שהישות נעלמת | Packed | רק פתרונות ופריטי שעות |

השדה `frame` קיים לפי האפיון אבל הציור לא משתמש בו כרגע. הפריים מחושב מהזמן ומהמצב.

### יחידות הגנה ומטלות

| רכיב | שדות | משמעות | אחסון | נימוק |
|---|---|---|---|---|
| `DefenderTag` | | יחידת הגנה על הלוח | Tagged | רק סימון |
| `AssignmentTag` | | מטלה פעילה | Tagged | רק סימון |
| `Shooter` | `intervalSeconds`, `projectileSpeed`, `damage`, `remainingSeconds` | הגדרות הירי והזמן לירייה הבאה | Packed | רק מתרגלים |
| `Projectile` | `damage` | כמה עבודה הפתרון מוריד | Packed | רק פתרונות באוויר |
| `StudyProducer` | `hoursPerCycle`, `intervalSeconds`, `remainingSeconds` | ייצור שעות | Packed | רק חברים שמסכמים |
| `CoffeeAura` | `radiusInCells`, `rateMultiplier` | טווח ומקדם האצה | Packed | רק מכונות קפה |
| `CoffeeBoost` (זמני) | `rateMultiplier` | ההאצה שמתרגל מקבל כרגע | Packed | רק מתרגלים בטווח |
| `AssignmentAI` | `state`, `blockerId` | בתנועה או בתקיפה, ומי חוסם | Packed | רק מטלות |
| `MeleeAttack` | `damage`, `intervalSeconds`, `remainingSeconds` | פגיעת המטלה ביחידה | Packed | רק מטלות |
| `GradePenalty` | `points` | נקודות שיורדות באיחור | Packed | רק מטלות |

### משאבים, בחירה ולוח

| רכיב | שדות | משמעות | אחסון | נימוק |
|---|---|---|---|---|
| `Collectible` | `hours` | ערך הפריט | Packed | רק פריטי שעות |
| `ResourceBank` | `hours` | יתרת השעות | Packed | ישות אחת |
| `StudyClock` | `intervalSeconds`, `remainingSeconds` | קצב השעות הבסיסיות | Packed | ישות אחת |
| `UnitCost` | `hours` | המחיר שעל הכרטיס | Packed | שלושה כרטיסים |
| `UnitType` | `kind` | היחידה שהכרטיס מציב | Packed | שלושה כרטיסים |
| `PlayerInput` | `selectedCardId`, `mode`, `pending`, `pendingCount` | הבחירה הנוכחית ותור של עד 32 בקשות | Packed | ישות אחת |
| `Occupied` (זמני) | `defenderId` | היחידה שתופסת את המשבצת | Packed | רק משבצות תפוסות |
| `LaneTarget` | `row`, `assignmentId` | המטלה המובילה במסלול | Packed | חמישה מסלולים |

### גלים ותוצאה

| רכיב | שדות | משמעות | אחסון | נימוק |
|---|---|---|---|---|
| `WaveSpawner` | | מנהל הגלים | Tagged | רק סימון |
| `WaveSchedule` | `entries`, `count` | רשימת ההופעות של כל המטלות | Packed | ישות אחת |
| `WaveProgress` | `currentWave`, `elapsedSeconds`, `nextEvent` | איפה אנחנו ברשימה | Packed | ישות אחת |
| `Average` | `current`, `passingGrade` | הממוצע וציון המעבר | Packed | ישות אחת |
| `GameStatus` | `state` | פעיל, ניצחון או הפסד | Packed | ישות אחת |
| `EventQueue` | `events`, `count` | מה קרה בעדכון האחרון | Packed | ישות אחת. **תוספת שלנו** |

## הישויות

ישות היא רק מספר. הטבלה מראה אילו רכיבים מקבלת כל ישות בפונקציית היצירה שלה ב־`src/GradeDefense.cpp`.

| ישות | פונקציה | רכיבים | רכיב זמני |
|---|---|---|---|
| מתרגל | `createTutor` | `Position, GridCell, Renderable, Health, Collider, DefenderTag, Shooter` | `CoffeeBoost` |
| חבר שמסכם | `createNoteTaker` | `Position, GridCell, Renderable, Health, Collider, DefenderTag, StudyProducer` | |
| מכונת קפה | `createCoffeeMachine` | `Position, GridCell, Renderable, Health, Collider, DefenderTag, CoffeeAura` | |
| מטלה | `createAssignment` | `Position, Renderable, Velocity, Health, Collider, AssignmentTag, AssignmentAI, MeleeAttack, GradePenalty` | |
| פתרון | `createProjectile` | `Position, Renderable, Velocity, Collider, Projectile, Lifetime` | |
| שעות לאיסוף | `createStudyHours` | `Position, Renderable, Collider, Collectible, Lifetime` | |
| משבצת | `createBoardTile` | `TileTag, GridCell, Renderable` | `Occupied` |
| מסלול | `createLane` | `LaneTarget` | |
| מאגר השעות | `createResourceBank` | `ResourceBank, StudyClock` | |
| כרטיס בחירה | `createUnitCard` | `UnitType, UnitCost, Position, Renderable, Collider` | |
| בקר השחקן | `createPlayerController` | `PlayerInput` | |
| מנהל הגלים | `createWaveManager` | `WaveSpawner, WaveSchedule, WaveProgress` | |
| מצב המשחק | `createGameState` | `Average, GameStatus` | |
| תור האירועים | `createEventQueue` | `EventQueue` | |

שלושת סוגי המטלות הם אותה ישות עם מספרים שונים מ־`AssignmentSpecs`. אין קוד נפרד לתרגיל בית ולעבודת סיום.

### כמה ישויות יש

בתחילת משחק יש 58 ישויות: 45 משבצות, 5 מסלולים, 3 כרטיסים ו־5 ישויות ניהול. במשחק של השחקן האוטומטי מהבדיקות המזהה הגבוה ביותר היה 114, כלומר לא היו יותר מ־115 ישויות בו־זמנית.

</div>
