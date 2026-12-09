# VibeFood — Application Specification

## 1. Overview

VibeFood is a single-window desktop application for keeping a personal collection of
foods (dishes), the ingredients each food needs, and a free-text recipe per food.
Data is stored locally in an SQLite database. The seed data is in Finnish.

**Main function:** the user sees a list of all ingredients, selects the ones they have,
and the app shows the foods that can be made with them, together with their recipes
(see section 3.2). Maintaining foods, ingredients and recipes is a secondary function
(section 3.3).

| Item        | Value                                   |
|-------------|-----------------------------------------|
| Platform    | Desktop (Windows, Linux, macOS via Qt)  |
| Language    | C++17                                   |
| Framework   | Qt Widgets + Qt SQL (`QT += widgets sql`) |
| Build       | qmake (`VibeFood.pro`)                  |
| Storage     | SQLite (`QSQLITE` driver)               |
| Source files| `main.cpp`, `mainwindow.h/.cpp/.ui`     |

## 2. Data storage

### 2.1 Database location

- File name: `vibefood.db`
- Location: the same directory as the application executable
  (`QCoreApplication::applicationDirPath()`).
- Created automatically on first start if it does not exist.

### 2.2 Schema

Created at startup with `CREATE ... IF NOT EXISTS`; the view and trigger are dropped and
recreated on every start.

**`foods`**

| Column    | Type    | Constraints        | Description            |
|-----------|---------|--------------------|------------------------|
| `food_id` | INTEGER | PRIMARY KEY        | Food identifier        |
| `name`    | TEXT    | NOT NULL, UNIQUE   | Food name              |
| `recipe`  | TEXT    |                    | Free-text recipe       |

**`ingredients`**

| Column          | Type    | Constraints      | Description         |
|-----------------|---------|------------------|---------------------|
| `ingredient_id` | INTEGER | PRIMARY KEY      | Ingredient identifier |
| `name`          | TEXT    | NOT NULL, UNIQUE | Ingredient name     |

Ingredients are shared between foods: one ingredient row can be used by many foods.

**`food_ingredients`** (many-to-many link)

| Column          | Type    | Constraints | Description                         |
|-----------------|---------|-------------|-------------------------------------|
| `food_id`       | INTEGER | NOT NULL    | References `foods.food_id`          |
| `ingredient_id` | INTEGER | NOT NULL    | References `ingredients.ingredient_id` |
| `amount`        | TEXT    |             | Free-text amount, e.g. `400 g`, `1 kynsi` |

Primary key: (`food_id`, `ingredient_id`) — an ingredient appears at most once per food.
No foreign-key constraints are declared; referential cleanup is done in application code.

**`food_view`** (view)

Joins the three tables and exposes `food_id`, `food_name`, `ingredient_name`, `amount`,
ordered by food name, then ingredient name.

**`update_food_view`** (INSTEAD OF UPDATE trigger on `food_view`)

Makes the view editable:
1. Updates `foods.name` from `food_name`.
2. Renames the matching ingredient in `ingredients` from `ingredient_name`.
3. Updates `food_ingredients.amount` for the matching food/ingredient pair.

### 2.3 Seed data

If `food_ingredients` is empty at startup, the database is populated with a starter set
of foods and ingredients (e.g. Tortilla, Lohikeitto, Paistettu maksa, Spagetti Bolognese,
Graavilohi, Hampurilainen, Sienipannu, Lohi nigiri, Makaronilaatikko, Ribsit, Nyhtöpossu).
Seeding uses `INSERT OR IGNORE`, so repeated names are reused rather than duplicated.

## 3. User interface

### 3.1 Main window

- Title: **VibeFood**, default size 800 × 630.
- The window has two tabs:
  1. **Find foods** (default tab, shown at startup) — the main function, section 3.2.
  2. **Manage foods** — editing foods, ingredients and recipes, section 3.3.

### 3.2 Find foods tab (main function)

Layout:

```
+----------------------+--------------------------------------------+
| Ingredients          | Matching foods                             |
| [filter...........]  |  Food                                      |
| [x] Jauheliha        |  Hampurilainen                             |
| [ ] Lohi             |  Makaronilaatikko                          |
| [x] Maito            |                                            |
| [x] Muna             +--------------------------------------------+
| ...                  | Recipe of the selected food (read-only)    |
| [Clear selection]    | Ingredients: ...                           |
+----------------------+--------------------------------------------+
```

**Ingredient list**
- Shows **all** ingredients from the `ingredients` table that are used by at least one
  food, sorted alphabetically.
- Each ingredient has a checkbox; the user can select any number of them (zero, one or
  more).
- A filter text field above the list narrows the visible ingredients by name
  (case-insensitive substring). Filtering does not change which ingredients are selected.
- A **Clear selection** button unchecks all ingredients.

**Matching foods list**
- Updates immediately whenever the ingredient selection changes.
- Every food that uses **at least one** selected ingredient is shown.
- **Complete** foods — all ingredients linked to the food are selected
  (food ingredients ⊆ selected ingredients) — are shown in normal text.
- **Partial** foods — some of their ingredients are not selected — are shown dimmed
  (the palette's disabled text color). Their tooltip lists the missing ingredients,
  e.g. `Missing: Peruna, Porkkana`.
- Complete foods are listed first, then partial foods; each group is sorted
  alphabetically (case-insensitive) by food name.
- Foods with no ingredients are never shown.
- With no ingredients selected the list is empty.

Reference query (`:selected` = the selected ingredient ids):

```sql
SELECT f.food_id, f.name,
       SUM(fi.ingredient_id IN (:selected)) = COUNT(*) AS complete,
       GROUP_CONCAT(CASE WHEN fi.ingredient_id NOT IN (:selected)
                         THEN i.name END, ', ') AS missing
FROM foods f
JOIN food_ingredients fi ON fi.food_id = f.food_id
JOIN ingredients i ON i.ingredient_id = fi.ingredient_id
GROUP BY f.food_id
HAVING SUM(fi.ingredient_id IN (:selected)) > 0
ORDER BY complete DESC, f.name COLLATE NOCASE;
```

**Recipe panel**
- Selecting a food in the matching list shows its ingredients (with amounts) and its
  recipe text, read-only.
- If the selected food disappears from the list after the ingredient selection changes,
  the panel is cleared.

**Data refresh**
- Changes made in the **Manage foods** tab (new/renamed/deleted foods or ingredients,
  edited recipes) are reflected in this tab when it is shown again.

### 3.3 Manage foods tab

The original editing UI from `mainwindow.ui` (sections 3.3.1–3.3.3 below and section 4).

Layout:

```
+---------------------------------+---------------------------------+
| Foods table                     | Ingredients table               |
|  [id] [Food]                    |  [id] [Ingredient] [Amount]     |
|                                 |                                 |
| [Add] [Delete]                  | [Add] [Delete]                  |
+---------------------------------+---------------------------------+
| Recipe text editor (full width)                                   |
+-------------------------------------------------------------------+
```

- The upper two panels share the width equally (stretch 1:1).
- Menu bar and status bar exist but are empty.

#### 3.3.1 Foods panel (`foodView`)

- Shows the `foods` table: columns `food_id` and **Food**; the recipe column is hidden.
- Sorted by food name ascending by default; the user can sort by clicking headers.
- Single-row selection; selected row highlighted light blue (`#add8ff`, `#cce9ff` when
  the view is not focused).
- The first row is selected at startup.
- Food names are editable in place; changes are saved immediately (`OnFieldChange`).

#### 3.3.2 Ingredients panel (`ingredientView`)

- Shows rows of `food_view` filtered to the currently selected food.
- Visible columns: `food_id`, **Ingredient**, **Amount** (`food_name` hidden).
- Single-row selection, sortable by header.
- Ingredient name and amount are editable in place and saved immediately through the
  `update_food_view` trigger.
- If no food is selected, the filter is cleared and all food/ingredient rows are shown.

#### 3.3.3 Recipe editor (`textEdit`)

- Plain-text editor showing the `recipe` of the selected food.
- Every edit is saved immediately to `foods.recipe` of the selected food.
- Switching food selection loads that food's recipe without triggering a save.

## 4. Functional requirements

### 4.1 Startup

1. Open (or create) `vibefood.db`. On failure show "Database error — Failed to open
   SQLite database." and stop initialization.
2. Create tables, view and trigger. On failure show "Database error — Failed to create
   tables." and stop initialization.
3. Seed data if empty.
4. Set up models and views, select the first food, show its ingredients and recipe.

### 4.2 Select food

Selecting a food row:
- filters the ingredients panel to that food;
- loads that food's recipe into the recipe editor.

### 4.3 Add food (Foods → **Add**)

- Inserts a food named `New Food` with an empty recipe.
- Refreshes the list, then selects and scrolls to the new row so the user can rename it.
- On SQL failure shows a warning "Add food failed" with the database error
  (e.g. a second `New Food` violates the UNIQUE name constraint).

### 4.4 Delete food (Foods → **Delete**)

- Deletes all `food_ingredients` rows of the selected food, then the food itself.
- Ingredient rows in `ingredients` are kept (they may be used by other foods).
- After deletion selects the row at the same position (clamped to the last row).
- If no foods remain, clears the ingredient filter and the recipe editor.
- No confirmation dialog is shown. On SQL failure shows "Delete food failed".

### 4.5 Add ingredient (Ingredients → **Add**)

- Requires a selected food; otherwise does nothing.
- Ensures an ingredient named `New Ingredient` exists, then links it to the selected
  food with an empty amount (`INSERT OR REPLACE`).
- Refreshes the panel and selects/scrolls to the new row so the user can rename it.
- On SQL failure shows "Add ingredient failed".

### 4.6 Delete ingredient (Ingredients → **Delete**)

- Removes the link between the selected food and the selected ingredient
  (`food_ingredients` row only; the `ingredients` row is kept).
- Selects the row at the same position (clamped) afterwards.
- No confirmation dialog. On SQL failure shows "Delete ingredient failed".

### 4.7 Edit data in place

| Edit                         | Effect                                                     |
|------------------------------|------------------------------------------------------------|
| Food name in foods panel     | Updates `foods.name`; ingredients panel refreshes          |
| Ingredient name              | Renames the shared `ingredients` row (affects every food using it) |
| Amount                       | Updates `food_ingredients.amount` for this food only       |
| Recipe text                  | Updates `foods.recipe` for the selected food               |

## 5. Known limitations and issues

- **Shared ingredient renaming**: renaming an ingredient in one food renames it in all
  foods. Renaming to an existing ingredient name fails due to the UNIQUE constraint.
- **Placeholder name collisions**: pressing Add twice without renaming fails for foods
  (`New Food` already exists); for ingredients, a second Add on the same food replaces
  the existing `New Ingredient` link and resets its amount.
- **No confirmation** before deleting foods or ingredients; no undo.
- **Orphaned ingredients**: ingredients no longer used by any food stay in the
  `ingredients` table.
- **No foreign keys / cascades** in the schema; consistency relies on application code.
- **Seed data typo**: `addItem("Ribs", "BBQ-kastike", "")` creates a separate food
  `Ribs` instead of adding BBQ-kastike to `Ribsit`.
- **Database next to executable**: may not be writable when installed to a protected
  location (e.g. `Program Files`).
- Menu bar and status bar are unused; the `food_id` column is visible in both tables.

## 6. Build and run

```
qmake VibeFood.pro
make            # or nmake / jom on Windows (MSVC), mingw32-make (MinGW)
./VibeFood
```

Requires Qt 5 or Qt 6 with the Widgets and SQL modules and the SQLite driver plugin.
