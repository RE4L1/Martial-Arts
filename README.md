# ME-ACH-RESTORE

**Restores the built-in achievements of Mirror's Edge (2009, PC) — offline, locally, with PS4-style trophy popups.**

One file. Drag `dinput8.dll` into the game's `Binaries` folder, play, and earn trophies again.

![Trophy popup and Ctrl+Alt+M list](docs/screenshot.png)

---

## Contents

- [Install](#install)
- [What you get](#what-you-get)
- [Supported versions](#supported-versions)
- [Uninstall](#uninstall)
- [Settings (optional)](#settings-optional)
- [Where your trophies are stored](#where-your-trophies-are-stored)
- [The 44 achievements](#the-44-achievements)
- [How it works (technical)](#how-it-works-technical)
- [Building from source](#building-from-source)
- [FAQ / troubleshooting](#faq--troubleshooting)
- [Status and testing](#status-and-testing)
- [Credits and legal](#credits-and-legal)

---

## Install

1. Download **`dinput8.dll`** from the [latest release](../../releases/latest).
2. Open your Mirror's Edge folder and go into **`Binaries`** — the folder that contains `MirrorsEdge.exe`.
   - Steam: `...\steamapps\common\Mirror's Edge\Binaries`
   - GOG: `C:\GOG Games\Mirror's Edge\Binaries`
   - EA app / Origin: `...\Mirror's Edge\Binaries`
3. Drop `dinput8.dll` in there.
4. Start the game the way you normally do.

A few seconds after the main menu appears you'll see a small popup:
*"Mirror's Edge trophies restored — N / 44 earned · Ctrl+Alt+M for the list"*.
That means the hook is active. Nothing else to install: no Python, no launcher, no overlay app.

> If you play in exclusive fullscreen, Windows may draw the popups behind the game.
> Use **windowed** or **borderless** mode if you want to see them (they are recorded either way).

## What you get

- **Real achievement unlocks.** The game's own logic decides when you've earned something — exactly as it did in 2009. Nothing is faked or triggered by this mod.
- **Trophy popup** at the top-left: *"You've earned a trophy."*, the achievement name and a bronze/silver/gold cup, with a chime.
- **Platinum popup** when all 44 are earned.
- **Trophy list** — press **Ctrl+Alt+M** (in game or on the desktop) to show/hide it. Esc or the close button hides it too. Scroll with the mouse wheel.
- **A permanent record** of every unlock with date and time (see [below](#where-your-trophies-are-stored)).

## Supported versions

The mod looks for one exact piece of the game's code before touching anything. It has been checked against:

| Version | Status |
|---|---|
| **GOG** (`MirrorsEdge.exe`, 31,596,544 bytes) | Verified in-game |
| **Steam** (`MirrorsEdge.exe`, 31,946,072 bytes, with Steam DRM wrapper) | Same game code byte-for-byte as GOG; hook waits for the DRM to unpack. Expected to work, not yet confirmed in-game |
| EA app / Origin / retail disc 1.01 | Untested. Same build date (`0x4965FFF1`) → probably identical. If the code doesn't match, the mod does nothing |

If your exe is different, the game runs normally and the record file gets the line
`hook: game code not recognised (unsupported exe version), nothing patched`. Please open an issue with your exe's size and where you bought the game.

## Uninstall

Delete `dinput8.dll` from `Binaries`. The game is back to 100% stock — the mod never modifies any file on disk, only the running game in memory.

Your trophy record stays in `Documents` (delete it too if you want a clean slate).

## Settings (optional)

Create a file **`ME-ACH-RESTORE.ini`** next to `dinput8.dll` (a sample is in [`extras/`](extras/ME-ACH-RESTORE.ini)):

```ini
[Popups]
Enabled=1     ; 0 = no popups (unlocks are still recorded)
Sound=1       ; 0 = silent
Seconds=5     ; how long a popup stays on screen
X=32          ; popup position in pixels from the top-left of the screen
Y=32

[List]
Hotkey=1      ; 0 = don't register Ctrl+Alt+M
```

**Custom sound:** put a file named **`trophy.wav`** next to `dinput8.dll` and it is played instead of the built-in chime.

## Where your trophies are stored

```
Documents\EA Games\Mirror's Edge\TdGame\LocalAchievements.txt
```

This is the same folder the game uses for its own settings and saves, so **Steam, GOG and EA copies all share it** — switch versions and your trophies come with you.

The file is plain text, one line per unlock, tab-separated:

```
#	hook: installed, achievements are recorded locally
2026-12-13 20:18:46	11	Complete_Tutorial	37	1
```

| Column | Meaning |
|---|---|
| 1 | Local date and time of the unlock |
| 2 | Achievement id (from the game's `DefaultAchievements.ini`) |
| 3 | Achievement code |
| 4 | Xbox 360 achievement id the game passes along |
| 5 | PS3 trophy id the game passes along |

Lines beginning with `#` are status messages from the mod. Want to reset a trophy? Delete its line. Want to reset everything? Delete the file.

## The 44 achievements

Ids and codes come straight from the game's `TdGame\Config\DefaultAchievements.ini`. The PC version never shipped display names or descriptions, so only *Running Man, Martial Arts, Mine, Tango Down, Taunt* and *Hey, It's-a-me!* use their original console names; the other names, descriptions and all trophy grades were written for this project. Edit [`tools/achievements.json`](tools/achievements.json) and rebuild if you'd like different ones.

| Id | Code | Name | Grade |
|---:|---|---|---|
| 11 | Complete_Tutorial | Training Complete | Bronze |
| 1–8 | Level_1_Complete … Level_8_Complete | Chapter 1–8 Complete | Bronze |
| 9 | Level_9_Complete | Chapter 9 Complete | Silver |
| 26 | Complete_SP | Story Complete | Gold |
| 27 | Complete_SP_On_Hard | Story Complete on Hard | Gold |
| 10 | Complete_Time_Trial | Time Trial | Bronze |
| 12 | Unlock_All_Time_Trial_Stretches | All Stretches | Silver |
| 13 | TT_SkillRating_20 | 20 Stars | Bronze |
| 14 | TT_SkillRating_35 | 35 Stars | Silver |
| 15 | TT_SkillRating_50 | 50 Stars | Gold |
| 16–24 | SpeedRun_1_Complete … SpeedRun_9_Complete | Speedrun: Prologue / Chapter 1–8 | Bronze |
| 25 | SpeedRun_10_Complete | Speedrun: Chapter 9 | Silver |
| 28 | Beat_Level_Without_Getting_Shot | Untouched | Silver |
| 29 | Beat_Level_Without_Heavy_Landing | Soft Landings | Silver |
| 30 | Beat_Level_Without_Shooting | Unarmed | Silver |
| 31 | Beat_Game_Without_Bullet_Hurting | Pacifist Run | Gold |
| 32 | Full_Momentum_For_X_Seconds | Running Man | Bronze |
| 33 | Perform_Air_Melee_Kill | Martial Arts | Bronze |
| 34 | Perform_X_Disarms | Mine | Bronze |
| 35 | Perform_X_Melee_Kills | Tango Down | Bronze |
| 36 | 180_Taunt | Taunt | Bronze |
| 37 | Land_On_Enemy_Head | Hey, It's-a-me! | Bronze |
| 38 | StringJumpCoilSlide | Move String: Jump, Coil, Slide | Bronze |
| 39 | StringWallrunJumpSV | Move String: Wallrun, Jump, Speed Vault | Bronze |
| 40 | StringWallrun90JumpWC180Jump | Move String: Wallrun 90, Wall Climb 180 | Bronze |
| 41 | StringWallrunJumpCoilSkillroll | Move String: Wallrun, Coil, Skill Roll | Bronze |
| 44 | X_PackagesFound | Bag Collector | Bronze |
| 43 | AllPackagesInLevelFound | Chapter Bags | Silver |
| 42 | All_PackagesFound | All Bags | Gold |

## How it works (technical)

### Why achievements stopped working

Mirror's Edge on PC runs on Unreal Engine 3 (package version 536, licensee 43). Its online layer is DICE/EA's **`Tp.TpSystem`**, which talked to EA's *FESL* backend. Achievements were never stored on your PC — the game sent each one to EA's servers. Those servers were shut down years ago, so every award has been going nowhere ever since. The game logic that *detects* achievements is still fully intact.

### The award path inside the game

```
TdPlayerController.UnlockAchievement           (UnrealScript, TdGame.u)
  └─ ClientUnlockAchievement                   (replicated to the client)
      └─ TpUoPlayerEx.UnlockAchievement(Id)     (UnrealScript, Tp.u)
          └─ native UTpAchievementManager::execGrantAward    @ 0x01196C30
              └─ this->GrantAward(&Award)        virtual, vtable + 0x11C  → online backend (dead)
```

`Award` is an `FAchBind` (24 bytes), filled from the `[Tp.TpAchievementManager]` `AchievementBindings` in `DefaultAchievements.ini`:

```c
struct FAchBind {
    int      Id;        // 1..44
    FString  AchCode;   // wchar_t* Data; int Num; int Max   e.g. L"Complete_Tutorial"
    int      XboxId;
    int      TrophyId;
};
```

### The hook

`MirrorsEdge.exe` is a 32-bit exe with a fixed base address (`0x400000`, no ASLR), so the code lives at the same address every time. Inside `execGrantAward`, at `0x01196CF5`, the virtual call is made with these 5 bytes:

```asm
55        push ebp          ; ebp = &Award
8B CF     mov  ecx, edi     ; this = achievement manager
FF D0     call eax          ; this->GrantAward(&Award)
```

The DLL overwrites exactly those 5 bytes with a 5-byte `call GrantAwardStub`. The stub:

```asm
pushad / pushfd           ; save every register and the flags
push ebp
call RecordAward          ; write the line, queue the popup
add  esp, 4
popfd / popad             ; restore everything
push ebp                  ; ...then run the original three instructions
mov  ecx, edi
call eax
ret
```

So the game's own call still happens exactly as before — the mod only *observes* the award on its way out.

Safety checks before patching:

1. The 9-byte function prolog at `0x01196C30` (`6A FF 68 B8 2A 9D 01 64 A1`) must match **and** the 5 call-site bytes must match. Otherwise nothing is written.
2. The patch is attempted for up to 60 seconds (every 100 ms), because the Steam version is wrapped in SteamStub DRM, which decrypts the game code only after start-up. GOG/EA exes match immediately.
3. All reads are inside SEH (`__try`) so a mismatch can never crash the game.
4. Already-patched code (e.g. a second copy of the DLL) is detected and left alone.

### Why `dinput8.dll`?

The game imports `dinput8.dll` for its input, and Windows looks for DLLs in the exe's folder first. This DLL is a **proxy**: it exports the same six functions with the same ordinals as the system `dinput8.dll` (`DirectInput8Create`, `DllCanUnloadNow`, `DllGetClassObject`, `DllRegisterServer`, `DllUnregisterServer`, `GetdfDIJoystick`) and forwards every call to the real one in `C:\Windows\SysWOW64`. Input works exactly as before.

### Popups and list

A separate UI thread owns two plain Win32 windows drawn with GDI:

- The **popup** is a layered, click-through, no-activate, topmost tool window — it never steals focus from the game. It slides in, holds for `Seconds`, and slides out. Unlocks that arrive together are queued.
- The **list** is a topmost tool window toggled by a `RegisterHotKey` global hotkey (Ctrl+Alt+M).
- The **chime** (two-note D6 → G6) is synthesised in memory at start-up and played with `PlaySound(SND_MEMORY)`.

The game thread does only two cheap things per award: append one line to the text file and post a message to the UI thread.

On start-up the DLL reads `LocalAchievements.txt` so already-earned trophies don't pop again and the list shows your progress.

### What was ruled out

- **Re-enabling logging** — the script-side log strings were stripped from the shipped bytecode, and the native achievement log channels are suppressed, so there is nothing reliable to read.
- **Editing game packages** — the `.u` script packages are LZO-compressed and any change shifts offsets throughout the file; patching them is fragile and permanently modifies game files. A 5-byte in-memory patch is smaller and fully reversible.
- **Fake online servers** — the FESL protocol is complex and would also require redirecting network traffic. Overkill for writing one line to a file.

## Building from source

Requirements: Windows, **Visual Studio 2019/2022** or **Build Tools** with *Desktop development with C++* (MSVC; the stub uses MSVC inline x86 assembly). Python 3 only if you change the achievement list.

```bat
git clone https://github.com/RE4L1/ME-ACH-RESTORE
cd ME-ACH-RESTORE
build.bat
```

Output: `dist\dinput8.dll` (32-bit, static CRT — no Visual C++ redistributable needed).

To change names, descriptions or grades:

```bat
notepad tools\achievements.json
python tools\gen_table.py
build.bat
```

### Repository layout

```
src/me_ach_restore.c       the whole mod: proxy, hook, record, popup, list, chime
src/achievements_table.h   generated from tools/achievements.json
src/dinput8.def            export table matching the system dinput8.dll
tools/achievements.json    44 achievements: id, code, name, description, grade
tools/gen_table.py         regenerates the header
extras/ME-ACH-RESTORE.ini  sample settings file
build.bat                  finds MSVC and builds dist/dinput8.dll
```

## FAQ / troubleshooting

**No popup at all.**
Check `Documents\EA Games\Mirror's Edge\TdGame\LocalAchievements.txt`:
- File doesn't exist → the DLL wasn't loaded. Make sure it's in the same folder as `MirrorsEdge.exe` and is named exactly `dinput8.dll`.
- `hook: installed` → working. If you play in exclusive fullscreen, switch to windowed/borderless to see the popups.
- `game code not recognised` → your exe version isn't supported yet. Please open an issue.

**I already have another `dinput8.dll` there (another mod).**
Only one file can have that name, so the two can't be installed side by side as-is. Open an issue and say which mod — chain-loading can be added.

**Does it touch my Steam/EA account or achievements?**
No. It talks to nothing online. It doesn't unlock Steam achievements (Mirror's Edge on Steam has none) and doesn't send anything anywhere.

**Is this a cheat? Can I get banned?**
It cannot unlock anything by itself — only the game decides. Mirror's Edge has no anti-cheat and its online services are offline.

**Antivirus flags it.**
Unsigned DLLs that patch a game's memory sometimes trigger heuristic warnings. The full source is here; build it yourself if you prefer. Compare your download against the SHA-256 in the release notes.

**Can I unlock everything / edit the list?**
The text file is yours — you can add or delete lines. But that's on you; the mod itself only ever records what the game grants.

**The same achievement appears twice in the file.**
If the game grants an award again (it happens for a few repeatable ones), a second line is recorded; the popup is shown only the first time.

## Status and testing

- Hook stub unit-tested in a 32-bit harness: the original `GrantAward` receives the same `this` and award pointer; `ebx`, `esi`, `ebp` are preserved; duplicates pop once.
- Verified in-game on the GOG version: *Training Complete* was granted by the game and recorded as `11  Complete_Tutorial  37  1`, matching the game's own binding.
- Steam: code verified identical to GOG at every byte the mod relies on; not yet run in-game with the Steam DRM.
- Not every one of the 44 achievements has been earned with the mod yet. They all use the same code path, so they should behave the same — reports welcome.

## Credits and legal

Made by RE4L1 with Claude Code (Anthropic).

Mirror's Edge is © Electronic Arts / EA DICE. This project contains no game code or assets; it only reads the game's achievement data at run time. Not affiliated with or endorsed by EA or DICE.

Released under the [MIT License](LICENSE).
