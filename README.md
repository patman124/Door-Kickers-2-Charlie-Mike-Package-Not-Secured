# Door Kickers 2: Charlie Mike - Package Not Secured

> Using the [Door Kickers 2 Modloader](https://github.com/gabrweu/doorkickers-modloader)? Use the [`modloader` branch](../../tree/modloader) version instead: it installs through the Steam Workshop, and the standalone `dbghelp.dll` below can't be installed alongside the modloader.

In stock Door Kickers 2, a mission ends in victory as soon as every enemy is dead, even when the real objective isn't done. You never have to walk the hostages to the rescue zone, so every mission plays like Clear Hostiles.

This mod removes that shortcut. Missions keep going ("Charlie Mike", continue mission) until the package is actually secured.

| Mission type | Stock game | With this mod |
|---|---|---|
| Hostage Rescue | Win when all enemies are dead | Every living hostage has to reach the rescue zone |
| Abduction | Win when the HVT is arrested and all enemies are dead | The HVT has to be brought to the extraction zone |
| Extract VIP / Escort VIP | Win when all enemies are dead | The VIP has to reach the safe zone |

The mission objective text is updated to match, for example "Escort every surviving hostage to the Rescue Zone". This text is in English in every game language.

How you lose is unchanged: a dead hostage, HVT or VIP, or your squad wiped out. Other mission types aren't affected.

## Install

The mod is a single file, `dbghelp.dll`, that goes next to `DoorKickers2.exe`.

### Windows

1. In Steam, right-click Door Kickers 2 → Manage → Browse local files.
2. Copy `dbghelp.dll` into that folder.

### Linux / Steam Deck (Proton)

1. Copy `dbghelp.dll` into the game folder (usually `~/.local/share/Steam/steamapps/common/DoorKickers2/`).
2. In Steam, right-click Door Kickers 2 → Properties → Launch Options, and set:
   ```
   WINEDLLOVERRIDES="dbghelp=n,b" %command%
   ```

### Check that it's working

After you launch the game, a file named `charlie_mike_log.txt` appears in the game folder. It should contain a line starting with `OK:`, and Hostage Rescue missions should show "Escort every surviving hostage to the Rescue Zone" as the objective.

## Uninstall

Delete `dbghelp.dll` from the game folder. On Linux, also clear the launch option.

## Game updates

The mod finds the code it changes by searching for byte patterns, not fixed addresses, so it often keeps working after a game update. If an update changes that code and the mod can't find all three patch sites, it **changes nothing**: you get stock rules, and the log says so. It won't crash the game.

## Co-op

Only the host's game decides when a mission ends, so the host needs the mod.

## Custom maps

Every built-in Hostage Rescue map has a rescue zone. A custom map without one can't be won by rescuing hostages. End that mission manually.

## How it works

`dbghelp.dll` is a proxy. The game imports one function from the real `dbghelp.dll` (`MiniDumpWriteDump`, used for crash reports), and the proxy passes that call through to the system copy. When it loads, it patches the game's mission-evaluation code in memory:

- **Hostage Rescue:** the "not all hostages rescued, but enemies are dead → win" branch now goes to "mission continues".
- **Abduction:** removes the swap that counts an arrested HVT as extracted once all enemies are dead.
- **Extract / Escort VIP:** the same branch redirect as Hostage Rescue.
- **Objective text:** points the four mission types' objective-text entries at built-in text that matches the new rules. This only happens when the rule patches applied, so the text never claims rules that aren't active.

`DoorKickers2.exe` on disk is never modified, and Steam's "Verify integrity of game files" won't remove the mod.

## Building from source

With [Zig](https://ziglang.org/) (also available through `pip install ziglang`):

```
zig cc -target x86_64-windows-gnu -shared -O2 -s -o dbghelp.dll charlie_mike.c
```

or with MinGW-w64:

```
x86_64-w64-mingw32-gcc -shared -O2 -s -o dbghelp.dll charlie_mike.c
```

## License

MIT. See [LICENSE](LICENSE). You can use, modify and share the source, including in your own mods, as long as the copyright notice comes with it.

Door Kickers 2 is made by KillHouse Games. This is an unofficial fan mod and isn't affiliated with them.
