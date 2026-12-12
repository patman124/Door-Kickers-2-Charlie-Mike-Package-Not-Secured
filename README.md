# Door Kickers 2: Charlie Mike - Package Not Secured (Modloader version)

> This branch is the version for the [Door Kickers 2 Modloader](https://github.com/gabrweu/doorkickers-modloader) (dk2ml).
> For the standalone version, which needs no modloader, see the [`main` branch](../../tree/main).

In stock Door Kickers 2, a mission ends in victory as soon as every enemy is dead, even when the real objective isn't done. You never have to walk the hostages to the rescue zone, so every mission plays like Clear Hostiles.

This mod removes that shortcut. Missions keep going ("Charlie Mike", continue mission) until the package is actually secured.

| Mission type | Stock game | With this mod |
|---|---|---|
| Hostage Rescue | Win when all enemies are dead | Every living hostage has to reach the rescue zone |
| Abduction | Win when the HVT is arrested and all enemies are dead | The HVT has to be brought to the extraction zone |
| Extract VIP / Escort VIP | Win when all enemies are dead | The VIP has to reach the safe zone |

The mission objective text is updated to match, for example "Escort every surviving hostage to the Rescue Zone". This text is in English in every game language.

How you lose is unchanged: a dead hostage, HVT or VIP, or your squad wiped out. Other mission types aren't affected.

## Which version should I use?

- **Modloader version (this branch):** install the Door Kickers 2 Modloader once, then subscribe to the mod on the Steam Workshop. No files to copy for the mod itself.
- **Standalone version ([`main`](../../tree/main)):** a single `dbghelp.dll` you copy into the game folder. No modloader needed.

Don't install both. The modloader and the standalone version are both a `dbghelp.dll` in the game folder, so whichever is copied last replaces the other. With the modloader installed, use this version.

## Install

1. Install the [Door Kickers 2 Modloader](https://github.com/gabrweu/doorkickers-modloader) (see its install steps). If you had the standalone `dbghelp.dll`, the modloader's `dbghelp.dll` replaces it.
2. Subscribe to Charlie Mike - Package Not Secured on the Steam Workshop and enable it in the game's Mods menu.
3. Quit the game and start it again through Steam. The modloader asks for permission before it runs a Workshop mod's code: choose Continue.

On Linux / Steam Deck (Proton), the modloader needs this launch option (Steam → right-click Door Kickers 2 → Properties → Launch Options):
```
WINEDLLOVERRIDES="dbghelp=n,b" %command%
```

### Check that it's working

`dk2ml.log` in the game folder should contain a line from `charlie_mike.dll` starting with `OK:`. Hostage Rescue missions show "Escort every surviving hostage to the Rescue Zone" as the objective.

If the objective instead starts with `[!] DOOR KICKERS 2 MODLOADER NOT INSTALLED`, the mod is enabled but its code isn't running, and the stock rules apply.

## Game updates

The plugin finds everything it uses by name in the `DoorKickers2.pdb` the game ships with, so it usually keeps working after an update. If an update removes a name it needs, the plugin switches itself off: you get stock rules, and `dk2ml.log` says which name is missing.

## Co-op

Only the host's game decides when a mission ends, so the host needs the mod.

## Custom maps

Every built-in Hostage Rescue map has a rescue zone. A custom map without one can't be won by rescuing hostages. End that mission manually.

## How it works

The game decides whether a mission is won or lost in `Scenario_Server::Evaluate`. The plugin puts a modloader safe hook after it. When the game has just declared a win in a Hostage Rescue, Abduction or VIP mission, and not every living hostage, HVT or VIP has been extracted, the plugin changes the result to "mission continues". The game's code itself is never patched, so turning the mod off returns to the stock rules immediately.

It also points the four mission types' objective-text entries at text that matches the new rules. The Workshop mod's own text files show a "Modloader not installed" warning for these entries, which players only see when the plugin isn't running. If you turn the mod off mid-session, the rules go back to stock at once, but the new objective text stays until you restart the game.

## For other mods

Charlie Mike publishes a modloader interface, so another plugin can ask whether the current mission's objective is met, whichever mod's hook runs first. [No Man Left Behind](https://github.com/patman124/Door-Kickers-2-No-Man-Left-Behind) uses it to wait for the package before it holds the mission for fallen troopers.

```c
typedef struct CharlieMike_Objective {
    uint32_t structSize;
    int (*ObjectiveMet)(void);   /* 1 = met (or not a mission type Charlie Mike changes), 0 = package not secured */
} CharlieMike_Objective;

const CharlieMike_Objective *cm = api->GetInterface("patman124.CharlieMike.Objective", 1, NULL);
if (cm && cm->ObjectiveMet && !cm->ObjectiveMet()) { /* Charlie Mike is holding the mission */ }
```

Call it from a hook on `Scenario_Server::Evaluate` (it reads the head counts that function just filled). `GetInterface` returns NULL when Charlie Mike isn't installed or is switched off, and during plugin init.

## Building from source

With [Zig](https://ziglang.org/) (also available through `pip install ziglang`):

```
zig cc -target x86_64-windows-gnu -shared -O2 -s -o charlie_mike.dll charlie_mike_plugin.c
```

or with MinGW-w64:

```
x86_64-w64-mingw32-gcc -shared -O2 -s -o charlie_mike.dll charlie_mike_plugin.c
```

Put the DLL in a `native` folder inside the mod folder (`<mod>\native\charlie_mike.dll`).

`dk2ml/dk2ml.h` is the modloader's plugin API header, copied unchanged from the modloader (MIT, see `dk2ml/LICENSE`).

## License

MIT. See [LICENSE](LICENSE). You can use, modify and share the source, including in your own mods, as long as the copyright notice comes with it.

Door Kickers 2 is made by KillHouse Games. This is an unofficial fan mod and isn't affiliated with them.
