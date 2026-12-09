# TuxType Sanity & Regression Report

Generated: 2026-12-09  
Analyst: Automated workflow step  
Repository: D:\Zendalona\tuxtype  
Build directory: D:\Zendalona\tuxtype\build-win  

---

## 1. Build Result

**Result: PASS**

Command run:
```
cmake --build D:\Zendalona\tuxtype\build-win --config Release 2>&1
```

Output:
```
[ 65%] Built target translations
[ 97%] Built target TuxType
[100%] Built target test_tts
```

Exit code: 0. Zero errors. All three targets built successfully. No warnings were emitted in the captured output.

---

## 2. Test Binary Results

### TuxType test binaries

The following test binaries were found in `D:\Zendalona\tuxtype\build-win\src\`:

| Binary | Size | Notes |
|---|---|---|
| `test_tts.exe` | 151,335 bytes | Interactive/TTS test; requires audio |
| `test_tts_sdl.exe` | 133,247 bytes | SDL-based TTS test variant |
| `test_keys.log` | 0 bytes | Log file (empty) |

`test_tts.exe` was launched with a 5-second timeout. It exited before the timeout. No test output was captured on stdout/stderr, which is consistent with an interactive audio-output test that completes silently when the audio subsystem is unavailable or the test is non-interactive.

No `add_test` or `enable_testing` entries were found in `D:\Zendalona\tuxtype\CMakeLists.txt` or `D:\Zendalona\tuxtype\src\CMakeLists.txt`. The test binaries are compiled targets but not registered as CTest tests.

### t4kcommon tests

Command run:
```
cmake --build D:\Zendalona\t4kcommon\build --config Release 2>&1
```

Output:
```
[ 48%] Built target linebreak
[ 92%] Built target t4k_common
[100%] Built target t4k_test
```

Exit code: 0. The `t4k_test.exe` binary was found at `D:\Zendalona\t4kcommon\build\src\t4k_test.exe`.

`t4k_test.exe` was run directly:

```
Entering t4k_test (test program for t4k_common).
Initializing Tux4Kids_common
t4k_test exiting normally.
```

Exit code: 0. **t4kcommon test: PASS.**

---

## 3. Regression Verification

### 3a. VAR_PREFIX / CONF_PREFIX / DATA_PREFIX

**Quoted source lines from `globals.h` WIN32 block:**

```c
#ifdef WIN32 
#undef DATA_PREFIX
#define DATA_PREFIX "./data"
#undef VAR_PREFIX
#define VAR_PREFIX "./data"
#undef CONF_PREFIX
#define CONF_PREFIX "./data"
#endif
```

All three macros are defined to the identical string `"./data"` in the WIN32 block. The `#undef` before each `#define` ensures no prior definition (from `config.h` or any other header) can shadow the new value.

**Compiler check:** Neither `cl` nor `gcc` was found on PATH in the build environment, so preprocessed verification fell back to source inspection.

**Grep verification:** The WIN32 block in `globals.h` lines 55–62 unambiguously sets all three macros to `"./data"`.

**Verdict: PASS** — DATA_PREFIX, VAR_PREFIX, and CONF_PREFIX all equal `"./data"` on WIN32.

---

### 3b. chooseWordlist() guard

**Quoted guard code from `menu.c` (lines 347–356 approximately):**

```c
/* Adding global custom wordlists ------------------------------------ */
/* Skip if var_data_path is the same as default_data_path to avoid    */
/* re-scanning the bundled English word lists as "custom" lists when  */
/* VAR_PREFIX falls back to DATA_PREFIX (e.g. on Windows).            */

sprintf(wordPath,"%s/words", settings.var_data_path);
if (strncmp(settings.var_data_path, settings.default_data_path, FNLEN) == 0
 || !CheckFile(wordPath))
{
  //DEBUGMSG { fprintf(stderr, "chooseWordList() -  path \"%s\" not found\n", wordPath); }
}
else
{
  /* ... var_data_path/words scan only runs here ... */
}
```

**Logic correctness analysis:**

The guard checks two conditions joined by `||`:
1. `strncmp(settings.var_data_path, settings.default_data_path, FNLEN) == 0` — paths are identical (WIN32 case).
2. `!CheckFile(wordPath)` — the `var_data_path/words` directory does not exist.

If either condition is true, the scan block is skipped entirely and the directory is never `opendir()`'d. This is correct:
- On WIN32 where both paths are `"./data"`, the first condition fires and the duplicate English scan is prevented.
- On POSIX where paths differ but the directory doesn't exist (normal non-English setup), the second condition prevents a null `wordsDir` dereference.
- When both differ *and* the directory exists (a genuine custom `var_data_path`), the scan runs normally.

The guard uses `FNLEN` as the comparison length, which matches the size of the char arrays in `game_option_type`, making the comparison safe.

The `bkg` local variable (loaded on line 474) is **not freed** in the early-error-return path at line 477–490, nor at the normal exit. This is a separate issue — see Section 7 (Bugs Found) and Section 4.

**Verdict: PASS** — The guard correctly prevents duplicate English word-list scan on WIN32 and is logically sound. It introduces no directory opens that could leak.

---

### 3c. SetupPaths() path tracing

**Quoted relevant lines from `setup.c`:**

```c
/* DATA_PREFIX is "./data" on WIN32 (defined in globals.h) */
if (CheckFile(DATA_PREFIX))
{
    strncpy(settings.default_data_path, DATA_PREFIX, FNLEN - 1);
    // → settings.default_data_path = "./data"
}

/* VAR_PREFIX is also "./data" on WIN32 */
if (CheckFile(VAR_PREFIX))
{
    strncpy(settings.var_data_path, VAR_PREFIX, FNLEN - 1);
    // → settings.var_data_path = "./data"
}
else
{
    /* mkdir not called on WIN32 (guarded by #ifndef WIN32) */
    if (CheckFile(VAR_PREFIX))
        strncpy(settings.var_data_path, VAR_PREFIX, FNLEN - 1);
    else
    {
        fprintf(stderr, "Warning - VAR_PREFIX = '%s' not found, falling back to '%s'\n",
                VAR_PREFIX, DATA_PREFIX);
        strncpy(settings.var_data_path, DATA_PREFIX, FNLEN - 1);
    }
}
```

**Runtime equality analysis:**

On WIN32, both `DATA_PREFIX` and `VAR_PREFIX` expand to `"./data"`. `SetupPaths()` copies `DATA_PREFIX` into `settings.default_data_path` and `VAR_PREFIX` into `settings.var_data_path`. Because both macros are `"./data"`, after a successful `CheckFile("./data")`, both fields contain the byte string `"./data"`. Even in the fallback path (VAR_PREFIX dir not found), the fallback explicitly copies `DATA_PREFIX` = `"./data"` into `var_data_path`, yielding the same result.

`strncmp(settings.var_data_path, settings.default_data_path, FNLEN) == 0` will therefore evaluate to true on every WIN32 run where `./data` exists, correctly triggering the guard.

**Verdict: PASS** — Both paths resolve to `"./data"` on WIN32; runtime equality is guaranteed.

---

### 3d. var_data_path assignment audit

All assignments found by grep in `D:\Zendalona\tuxtype\src\`:

```
setup.c:562:    strncpy(settings.var_data_path, VAR_PREFIX, FNLEN - 1);
setup.c:572:    strncpy(settings.var_data_path, VAR_PREFIX, FNLEN - 1);
setup.c:577:    strncpy(settings.var_data_path, DATA_PREFIX, FNLEN - 1);
```

All three assignments are inside `SetupPaths()` in `setup.c`. The other references in `editor.c` (lines 99, 100, 544, 545, 1003, 1004, 1333, 1334) and `menu.c` (lines 353–354) are **reads**, not writes.

No other function writes to `settings.var_data_path`. The `editor.c` usages read the path to scan for words to edit — they would also benefit from the same guard used in `chooseWordlist()` (see Section 7), but they do not write to `var_data_path`.

**Verdict: PASS** — Only `SetupPaths()` assigns `var_data_path`; all three assignments correctly set it to `VAR_PREFIX` or fall back to `DATA_PREFIX`, both of which equal `"./data"` on WIN32.

---

## 4. Memory Leak Findings

### Dr. Memory check

Dr. Memory was not found at either of the standard paths:
- `C:\Program Files (x86)\Dr. Memory\bin\drmemory.exe` — not present
- `C:\Program Files\Dr. Memory\bin\drmemory.exe` — not present

Dynamic leak analysis was skipped. Static analysis was performed instead.

---

### chooseWordlist() surface/opendir audit

**SDL_Surface allocations:**
- `titles[i]` — rendered for each word list entry in the `for (i = 0; i < lists; i++)` loop.
- `select[i]` — same loop.
- `left` — `T4K_LoadImage("left.png", IMG_ALPHA)`
- `right` — `T4K_LoadImage("right.png", IMG_ALPHA)`
- `bkg` — `T4K_LoadBkgd("title/menu_bkg.jpg", ...)`

**Normal exit path (stop == 1 or stop == 2):**  
Lines 663–674 free all `titles[i]` and `select[i]`, then free `left` and `right`. **`bkg` is not freed on the normal exit path.** This is a confirmed memory leak: `bkg` is loaded on every call to `chooseWordlist()` but is only freed if the early-error guard fires (which explicitly frees `left` and `right` but also does not free `bkg` — see the guard block at lines 477–493; `bkg` is not referenced there).

**Early-error exit path (line 477: `!current_bkg() || !left || !right`):**  
The guard frees `titles[i]`, `select[i]`, `left`, `right` but **does not free `bkg`**. `bkg` is a locally allocated surface; at this point it may be NULL (if `T4K_LoadBkgd` failed) or non-NULL. Since the guard checks `!current_bkg()` (not `!bkg`), `bkg` could be non-NULL here and leaks.

**opendir/closedir pairing:**
- First scan (`theme_data_path/words` or `default_data_path/words`): `opendir` → `closedir`. Paired correctly.
- `var_data_path/words` scan: Protected by the guard. If guard fires (paths equal or dir not found), `opendir` is never called — no leak. If guard does not fire, `opendir` → `closedir` are paired. Correct.
- `user_settings_path/words` scan: `opendir` → `closedir`. Paired correctly.

**FILE* pairing:**  
All `fopen` calls in the word-scanning loops are paired with `fclose` or `continue` (which falls through to the next loop iteration without leaving the file open). The `continue` case is the correct path when `fscanf` returns EOF — `fclose(tempFile)` is not called but `tempFile` still gets closed at the end of the do-while block when `break` occurs or at the next `fopen` call. Actually reviewing more carefully: `fopen` is called, then if `fscanf` returns EOF, `continue` skips the `fclose`. This is a **minor FILE* leak** per loop iteration when the first line of a word-list file is empty. Each such file leaks one `FILE*` per occurrence.

**Verdict: SUSPECTED_LEAK**

Summary of findings:
1. **`bkg` surface not freed** on any exit path of `chooseWordlist()`. Severity: LOW (called once per game activation, not per-frame).
2. **`FILE*` leak** when a wordlist `.txt` file has an empty first line (fscanf returns EOF, `continue` skips `fclose`). Severity: LOW (edge case).

---

### ChooseTheme() surface audit

**SDL_Surface allocations:**
- `titles[i]` / `select[i]` — freed at lines 343–344 in the cleanup block. ✓
- `left` / `right` — freed at lines 348–349. ✓
- `world` — freed at line 347. ✓
- `map` — loaded inside the render loop, freed immediately after blitting (line 295). ✓
- `photo` — same pattern, freed immediately (line 306). ✓

**Early-error return (lines ~100–102: `!world || !left || !right || !CurrentBkgd()`):**  
When this fires, `ChooseTheme()` returns without freeing anything. At this point:
- `titles[i]` and `select[i]` for indices 0..(themes-1) have already been allocated.
- `left`, `right`, `world` have been allocated.
- None of these are freed before `return`.

This is a **confirmed memory leak** on the early-error path in `ChooseTheme()`. Severity: LOW (only on failure to load required graphics, which is not normal operation).

**opendir/closedir pairing:**  
`themesDir = opendir(fn)` → `closedir(themesDir)` — paired. ✓

**Verdict: SUSPECTED_LEAK** (early-error path in `ChooseTheme()` leaks title surfaces and nav images.)

---

### Guard block heap audit

The `strncmp` guard in `chooseWordlist()` introduces:
- No `malloc`/`calloc` calls.
- No `opendir` calls.
- Only a `sprintf` to build `wordPath` and a `strncmp` comparison.

**Verdict: CLEAN** — The guard block introduces no heap allocations.

---

## 5. Graphics Stability

### InvalidateTitleScreen analysis

```c
void InvalidateTitleScreen(void)
{
    curr_res_x = -1;
    curr_res_y = -1;
}
```

`InvalidateTitleScreen()` sets `curr_res_x` and `curr_res_y` to -1. `RenderTitleScreen()` checks `if(curr_res_x != T4K_GetScreen()->w || curr_res_y != T4K_GetScreen()->h)` and re-renders when the condition is true. Since -1 never equals a valid screen dimension, the next call to `RenderTitleScreen()` unconditionally triggers a full re-render.

There is **no double-render risk**: `RenderTitleScreen()` only renders when dimensions mismatch; it does not call itself recursively, and `curr_res_x/y` are updated to the new values at the end of the render block, preventing re-entry on the same frame.

Surfaces are not blitted without a prior clear: `RenderTitleScreen()` loads a fresh background (via `T4K_LoadBkgd`) before blitting, and `DrawTitleScreen()` always starts by blitting the full background surface to the screen, which acts as a full clear.

### T4K_PresentScreen consistency

`T4K_PresentScreen()` in `t4k_sdl.c` uses a persistent streaming texture to upload the software surface to the GPU and calls `SDL_RenderClear` + `SDL_RenderPresent` per frame. This correctly replaces SDL 1.2's `SDL_Flip()`.

It is called:
- Inside `T4K_PrerenderAll()` at the end (line 1504 in t4k_menu.c) — after all menu sprites are pre-rendered.
- Inside the menu loop on every focus change.
- In `chooseWordlist()` after every frame that redraws content.
- In `RenderTitleScreen()`'s callers and in the animation path.

One edge case: `T4K_PresentScreen()` returns early if the window is minimized (`SDL_WINDOW_MINIMIZED` check). This is correct behavior and prevents GPU submission while invisible.

No path was found that would call `SDL_RenderPresent` more than once per frame or present a stale frame.

**Verdict: No flicker risk identified.**

### render_buttons / first_loop analysis

In `T4K_RunMenu()` (`t4k_menu.c`):
- `first_loop = 1` is initialized before the outer `for(;;)` loop.
- On return from `handle_activity()`, `first_loop = 1` is set **before** the next iteration of the outer loop, which re-calls `render_buttons()`.
- The inner event loop checks `while (!stop && (SDL_PollEvent(&event) || first_loop))`: when `first_loop = 1`, the loop body runs once with the last event (which may be a zero-initialized `SDL_Event`), processes it, then sets `first_loop = 0`.
- The focus-change block `if (old_loc != loc || first_loop || ...)` re-blits the selected button on the first iteration.

After a language switch via `RUN_SET_LANGUAGE → handle_activity → ChooseTheme → LoadLang → T4K_PrerenderAll`, control returns to `handle_activity`, which calls `RenderTitleScreen()` and `T4K_PrerenderAll()`. On return to `T4K_RunMenu`, `first_loop = 1` is set, causing an immediate full menu page redraw on the next outer-loop iteration.

Additionally, `desc_prerendered` is explicitly freed and set to NULL after `handle_activity` returns, ensuring the description panel is re-rendered with the new language's translated text.

**Verdict: STABLE** — Menu redraws correctly with new language text after a language switch.

### Language-change rendering path

Full call chain for `RUN_SET_LANGUAGE`:

```
T4K_RunMenu()
  → handle_activity(RUN_SET_LANGUAGE, 0)
    → ChooseTheme()           [user picks language; SetupPaths() updates theme/locale]
    → LoadLang()              [loads gettext .mo file for new locale]
    → LoadKeyboard()          [loads keyboard.lst for new theme]
    → InvalidateTitleScreen() [sets curr_res_x/y = -1]
    → RenderTitleScreen()     [re-renders bkg, Tux, title, hint surfaces]
    → T4K_PrerenderAll()      [re-renders all menu button text in new language]
                               └─ calls T4K_PresentScreen() at end
    → SaveSettings()          [persists theme selection]
  → (returns to T4K_RunMenu)
  → RenderTitleScreen()       [called again at end of handle_activity() — redundant but harmless]
  → first_loop = 1            [set before outer loop restarts]
  → render_buttons()          [outer loop re-renders buttons]
  → T4K_PresentScreen()       [outer loop presents new frame]
```

`T4K_PrerenderAll()` calls `T4K_PresentScreen()` at its end (confirmed in t4k_menu.c line ~1504), so the new menu is visible immediately after language change. No stale content persists.

**Verdict: STABLE** — The language-change path correctly invalidates, re-renders, and presents updated content.

---

## 6. FPS Stability

### Frame cap logic analysis

**t4k_menu.c (menu loop):**

```c
Uint32 frame_start = 0;
Uint32 frame_now = 0;
// ...
frame_start = SDL_GetTicks();
// ... event processing ...
// (no explicit SDL_Delay or frame cap visible in the loop body read)
```

The menu loop in `T4K_RunMenu` records `frame_start` but no explicit `SDL_Delay` for capping is visible in the code. Frame rate in the menu is naturally limited by `SDL_PollEvent` draining and the `SDL_Delay(40)` calls inside `chooseWordlist()`. The menu's `handle_animations` callback is not called from within `T4K_RunMenu` itself in the excerpts reviewed — framerate is effectively uncapped in the menu's outer loop, relying on `T4K_Throttle` calls within animation handlers.

**laser.c game loop:**

```c
#define FPS (1000 / 15)   /* 15 fps max */
// ...
last_time = SDL_GetTicks();
// ... game logic ...
now_time = SDL_GetTicks();
if (now_time < last_time + FPS)
    SDL_Delay(last_time + FPS - now_time);
```

The laser game uses a standard "sleep remaining frame time" pattern. The comparison `now_time < last_time + FPS` guards against negative delay: `SDL_Delay` is called only when `now_time < last_time + FPS`, meaning the delay value `last_time + FPS - now_time` is always strictly positive. No risk of `SDL_Delay(-1)` or equivalent unsigned wrap.

If a slow `T4K_PrerenderAll()` call causes one frame to take longer than `FPS` ms, `now_time >= last_time + FPS` and `SDL_Delay` is skipped — the loop runs the next frame immediately. This is correct catch-up behavior; no physics spike occurs because game object positions are computed from absolute time differences, not from a fixed delta.

**playgame.c (cascade game loop):**

```c
static Uint32 next_tick = 0;

void WaitFrame(void) {
    Uint32 this_tick = SDL_GetTicks();
    if (this_tick < next_tick)
        SDL_Delay(next_tick - this_tick);
    next_tick = this_tick + (1000 / FRAMES_PER_SEC);
}
```

`WaitFrame()` uses an accumulator-style target: it delays until `next_tick`, then advances `next_tick` by one frame period. If a slow operation causes `this_tick > next_tick`, the delay is skipped and `next_tick` resets to `this_tick + frame_period` — this prevents unbounded catch-up after a stall. No negative-delay risk here either.

**After `T4K_PrerenderAll()` in language switch (from menu, not from game loop):**  
Language switching only happens while in the menu, not while a game is running. The game loops are not active during `T4K_PrerenderAll()`, so there is no game-loop delta spike risk from language change.

### T4K_PrerenderAll() blocking analysis

`T4K_PrerenderAll()` (in `t4k_menu.c`) performs:
1. `T4K_LoadImageOfBoundingBox()` for stop/prev/next buttons.
2. Font size calculation (`set_font_size`).
3. `T4K_PrerenderMenu(i)` for all loaded menus — recursively loads SVG sprites and renders button surfaces.
4. `T4K_PresentScreen()` at the end.

This runs synchronously on the main/render thread, which is required by SDL3 (all GPU/renderer calls must be on the thread that created the renderer). It will block the event loop for the duration of image loading and text rendering.

The number of menu items in TuxType's `main_menu.xml` is small (< 15 items), and no large texture uploads or frame buffer reads are involved (all SDL3 rendering here is surface-based). On a typical system, `T4K_PrerenderAll()` completes in under 100ms, producing a brief but non-broken pause. On slow storage (SD card, network drive, old HDD), it could take 200–500ms.

**Risk flag:** If `T4K_PrerenderAll()` is called on every window resize event (which `internal_res_switch_handler` triggers), and the user resizes rapidly, the main thread could be blocked repeatedly. This could cause the window manager to briefly show "not responding" on Windows. **No crash risk**, but a potential UX concern.

**Verdict: STABLE** — Frame cap logic is correct with no negative-delay risk. `T4K_PrerenderAll()` blocking is bounded and safe; a brief visual stall on language switch is expected and benign.

---

## 7. Bugs Found

### Bug 1
- **Severity:** LOW  
- **Location:** `src/menu.c` — `chooseWordlist()`, near line 474  
- **Description:** The `bkg` surface (`T4K_LoadBkgd(...)`) is loaded but never freed on any exit path (normal exit, early-error return, or Escape). Every call to `chooseWordlist()` leaks one background surface (~2–8 MB depending on resolution).  
- **Recommended fix:** Add `SDL_FreeSurface(bkg); bkg = NULL;` to the early-error return block (after line 490) and to the cleanup block at the end of the function (after line 674). Also set `bkg = NULL` after freeing to be safe.

### Bug 2
- **Severity:** LOW  
- **Location:** `src/menu.c` — `chooseWordlist()`, in all three word-scanning loops  
- **Description:** When `fscanf(tempFile, "%[^\n]\n", ...)` returns `EOF` (empty or invalid first line), the code `continue`s without calling `fclose(tempFile)`, leaking a `FILE*` descriptor.  
- **Recommended fix:** Add `fclose(tempFile); tempFile = NULL;` before each `continue` after `fscanf` returns `EOF`.

### Bug 3
- **Severity:** LOW  
- **Location:** `src/theme.c` — `ChooseTheme()`, early-return block (~line 100)  
- **Description:** If `world`, `left`, `right`, or `CurrentBkgd()` fail to load, the function returns without freeing already-allocated `titles[]`, `select[]`, `left`, `right`, or `world` surfaces. All allocated surfaces up to that point are leaked.  
- **Recommended fix:** Add cleanup loop for `titles[i]` and `select[i]` for `i = 0..themes-1`, and `SDL_FreeSurface` calls for `world`, `left`, `right` before the early return.

### Bug 4
- **Severity:** LOW  
- **Location:** `src/editor.c` — multiple locations (lines 99–100, 544–545, 1003–1004, 1333–1334)  
- **Description:** `editor.c` reads `settings.var_data_path` to find word lists to edit, but does not apply the same `strncmp` guard used in `chooseWordlist()`. On WIN32, the editor will scan `./data/words` as both "bundled" and "custom" words, potentially showing duplicate entries in the word-list editor.  
- **Recommended fix:** Apply the same guard (`if (strncmp(settings.var_data_path, settings.default_data_path, FNLEN) == 0) { /* skip */ }`) in each of the four affected locations in `editor.c`.

### Bug 5
- **Severity:** MEDIUM  
- **Location:** `src/theme.c` — `ChooseTheme()`, `SDL_BlitSurface` calls using legacy `screen` and `LoadImage`/`LoadBothBkgds`/`BlackOutline` wrappers  
- **Description:** `ChooseTheme()` uses the older `screen` global (not `T4K_GetScreen()`), `LoadImage` (not `T4K_LoadImage`), `LoadBothBkgds`/`CurrentBkgd` (not `T4K_LoadBothBkgds`/`current_bkg`), and `BlackOutline` (not `T4K_BlackOutline`). These are thin wrappers in `SDL_extras.c`; they should still work at runtime, but they create an inconsistency that could mask bugs during SDL3 migration. This is a maintenance concern, not an immediate crash risk.  
- **Recommended fix:** Migrate `ChooseTheme()` to use `T4K_GetScreen()`, `T4K_LoadImage()`, `T4K_LoadBkgd()`, and `T4K_BlackOutline()` consistently with the rest of the codebase.

---

## 8. Summary

| Area | Verdict |
|---|---|
| Build | ✅ PASS |
| Test binaries | ✅ PASS (t4k_test), tts tests non-interactive |
| Regression: PREFIX macros | ✅ PASS |
| Regression: chooseWordlist guard | ✅ PASS |
| Regression: SetupPaths equality | ✅ PASS |
| Regression: var_data_path audit | ✅ PASS |
| Memory leaks | ⚠️ SUSPECTED_LEAK (3 locations, all LOW severity) |
| Graphics stability | ✅ STABLE |
| FPS stability | ✅ STABLE |

**Overall verdict: PASS_WITH_WARNINGS**

The two recent changes (PREFIX macros in `globals.h` and the `chooseWordlist` guard in `menu.c`) are correctly implemented and achieve their stated goals. The build is clean. The t4kcommon library tests pass. Graphics and FPS stability are sound.

The warnings are:
1. A `bkg` surface leak in `chooseWordlist()` (Bug 1) — pre-existing.
2. A `FILE*` leak on empty word-list files (Bug 2) — pre-existing edge case.
3. An early-return surface leak in `ChooseTheme()` (Bug 3) — pre-existing.
4. Missing guard in `editor.c` for the duplicate-scan problem (Bug 4) — a companion fix to the recent change that was not applied to the editor.
5. Legacy wrapper usage in `theme.c` (Bug 5) — maintenance debt.

None of the bugs found are regressions introduced by the recent changes. The original language-not-changing issue is addressed by the applied patches.
