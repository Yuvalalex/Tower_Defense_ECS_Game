<div dir="rtl">

# 5. מערכות

[חזרה לתוכן העניינים](README.md)

17 המערכות מופיעות כאן לפי סדר הריצה שלהן. לכל תפקיד יש mask משלו, שמוגדר ב־`src/GradeDefense.cpp`. הלוגיקה נמצאת ב־`src/Systems.cpp`, חוץ מהציור.

"בתנאי" פירושו צירוף רחב יותר שהמערכת בודקת רק במקרה המצוין.

## שלב 1: פעולות השחקן

### 1. InputSystem

מתרגמת לחיצות ומקשים לבקשות ברכיב `PlayerInput`. אם הנקודה שנלחצה מתאימה לכמה דברים, הראשון ברשימה קובע: כפתור ההסרה, כפתור המרצה, כרטיס, פריט שעות, משבצת. מבין כמה פריטים חופפים נבחר הקרוב ביותר לעכבר.

לחיצה על כפתור המרצה או על `H` קוראת ל־`callLecturer()`. בזמן שהמרצה משחק, המערכת מקבלת את הלחיצות שלו במקום את של השחקן, ולא יודעת מההבדל.

- **בקר:** `PlayerInput`
- **מצב:** `GameStatus`
- **כרטיס:** `UnitType, Position, Collider`
- **פריט:** `Collectible, Position, Collider`
- **משבצת:** `TileTag, GridCell`

### 2. ResourceCollectionSystem

מטפלת בבקשות איסוף. אם הפריט קיים ובתוקף, ערכו נוסף למאגר והזמן שלו מתאפס. לכן לחיצה שנייה על אותו פריט לא נותנת כלום.

- **בקר:** `PlayerInput`
- **פריט:** `Collectible, Lifetime`
- **מאגר:** `ResourceBank`
- **מדווחת:** `Collected`

### 3. UnitPlacementSystem

בודקת שהמשבצת פנויה ושיש מספיק שעות. רק אם שני התנאים מתקיימים היא מנכה את המחיר, יוצרת יחידה ומוסיפה `Occupied` למשבצת.

- **בקר:** `PlayerInput`
- **כרטיס:** `UnitType, UnitCost`
- **משבצת:** `TileTag, GridCell`, ובתנאי שתפוסה גם `Occupied`
- **מאגר:** `ResourceBank`
- **מדווחת:** `Placed`, `Denied`

### 4. UnitRemovalSystem

מאפסת את העמידות של היחידה במשבצת. המשבצת מתפנה בניקוי, ושעות לא חוזרות.

- **בקר:** `PlayerInput`
- **משבצת תפוסה:** `TileTag, GridCell, Occupied`
- **יחידה:** `DefenderTag, Health`
- **מדווחת:** `Removed`, `Denied`

## שלב 2: יצירה ותנועה

### 5. ResourceGenerationSystem

מקדמת את השעון הבסיסי ואת השעון של כל חבר שמסכם, ומניחה פריטי שעות. המקום של פריט בסיסי מחושב ממצב הגל ולא באקראי, כדי שמשחק עם אותן לחיצות יהיה זהה.

- **מאגר:** `StudyClock`
- **חבר שמסכם:** `StudyProducer, Position, Health`

### 6. WaveSpawnSystem

מכניסה כל מטלה בזמן ובמסלול שנקבעו לה. כשכל מטלות הגל נכנסו ואין מטלות חיות, מתחיל הגל הבא.

- **מנהל:** `WaveSpawner, WaveSchedule, WaveProgress`
- **מטלה:** `AssignmentTag, Health`
- **מדווחת:** `WaveStarted`

### 7. AssignmentAISystem

מחפשת לכל מטלה יחידה חיה שנוגעת בה באותו מסלול ושהמרכז שלה לא מימין למטלה. אם יש כמה, נבחרת הימנית ביותר. מטלה חסומה עוברת ל־`Attacking`, ומטלה חופשית ל־`Moving`. הפגיעה הראשונה בחוסם חדש באה אחרי חצי מרווח.

- **מטלה:** `AssignmentTag, AssignmentAI, Position, Collider, Health`
- **יחידה:** `DefenderTag, Position, Collider, Health`

### 8. MovementSystem

מזיזה את כל הפתרונות ואת המטלות שבמצב `Moving`.

- **פתרון:** `Projectile, Position, Velocity`
- **מטלה:** `AssignmentTag, AssignmentAI, Position, Velocity, Health`

## שלב 3: מטרות, פגיעות וציונים

### 9. CoffeeSystem

מוצאת לכל מתרגל את ההאצה החזקה ביותר בטווח, כולל באלכסון. היא מוסיפה או מעדכנת את `CoffeeBoost`, ומסירה אותו כשאין מכונה פעילה בטווח.

- **מכונה:** `CoffeeAura, GridCell, Health`
- **מתרגל:** `Shooter, GridCell, Health`, ובתנאי שמואץ גם `CoffeeBoost`

### 10. LaneTargetSystem

עוברת פעם אחת על כל המטלות ושומרת לכל מסלול את החיה הקרובה ביותר לקו ההגשה, או ערך ריק. זו הסריקה המשותפת ש[מסמך הביצועים](07-performance.md) מודד.

- **מסלול:** `LaneTarget`
- **מטלה:** `AssignmentTag, Position, Health`

### 11. ShootingSystem

מקדמת את שעון הירי של כל מתרגל, מהר יותר אם הוא מואץ. כשהגיע הזמן היא לוקחת את המטלה המובילה במסלול. אם המובילה כבר עברה את המתרגל, היא מחפשת את הקרובה ביותר שעדיין לפניו. מתרגל בלי מטרה נשאר מוכן ויורה מיד כשתופיע אחת.

- **מתרגל:** `Shooter, Position, GridCell, Health`, ובתנאי שמואץ גם `CoffeeBoost`
- **מסלול:** `LaneTarget`
- **מטלה:** `AssignmentTag, Position, Health`
- **מדווחת:** `Fired`

### 12. ProjectileCollisionSystem

בודקת מגע בין פתרונות למטלות חיות באותו מסלול. הפתרון פוגע רק במטלה הקרובה ביותר לקו ההגשה מבין אלה שהוא נוגע בהן, ונעלם.

- **פתרון:** `Projectile, Position, Collider`
- **מטלה:** `AssignmentTag, Position, Collider, Health`
- **מדווחת:** `Hit`, `Solved`

### 13. AssignmentAttackSystem

מטלה חסומה מורידה עמידות מהיחידה שחוסמת אותה. לפני כל פגיעה נבדק ששתיהן חיות ועדיין במגע.

- **מטלה:** `AssignmentTag, AssignmentAI, MeleeAttack, Position, Collider, Health`
- **יחידה:** `DefenderTag, Position, Collider, Health`
- **מדווחת:** `UnitHit`, `UnitLost`

### 14. GradeSystem

מטלה חיה שהגיעה לקו ההגשה מורידה את הקנס שלה מהממוצע ומסומנת להסרה. מטלה שנפתרה באותו עדכון כבר אינה חיה, ולכן לא מורידה נקודות.

- **מטלה:** `AssignmentTag, Position, Health, GradePenalty`
- **מצב:** `Average`
- **מדווחת:** `Submitted`

## שלב 4: ניקוי, תוצאה ותצוגה

### 15. CleanupSystem

מקדמת את זמני החיים, מוחקת ישויות שזמנן או עמידותן נגמרו ומפנה את המשבצות של יחידות שנמחקו.

- **ישות עם עמידות:** `Health`
- **ישות זמנית:** `Lifetime`
- **יחידה:** `Health, DefenderTag, GridCell`
- **משבצת:** `TileTag, GridCell, Occupied`

### 16. GameStateSystem

קודם בודקת אם הממוצע מתחת לציון המעבר, ואז הפסד. אחרת, אם כל המטלות נכנסו ואין מטלות חיות, ניצחון. הסדר הזה הוא מה שהופך את ההפסד למיידי גם במטלה האחרונה.

- **מצב:** `Average, GameStatus`
- **מנהל:** `WaveSchedule, WaveProgress`
- **מטלה:** `AssignmentTag, Health`
- **מדווחת:** `Won`, `Lost`

### 17. RenderingSystem

מציירת את הלוח, היחידות, המטלות, הפתרונות, הפריטים, הפאנלים וההודעות. היא קוראת רכיבים ולא משנה אותם. היא רצה פעם בכל תמונה, גם אחרי סוף המשחק.

- **ישות בעולם:** `Renderable, Position`
- **משבצת:** `Renderable, TileTag, GridCell`
- **כרטיס:** `Renderable, Position, UnitCost`
- **מאגר:** `ResourceBank`
- **מצב:** `Average, GameStatus`
- **מנהל:** `WaveProgress, WaveSchedule`

</div>
