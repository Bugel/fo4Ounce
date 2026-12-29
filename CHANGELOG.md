# Changelog

## 1.1 (2026-12-29)

- New option `ram_clock`: the memory at up to 4266 MHz (experimental, off unless you turn it on).
- Without `fo4_options.txt` the graphics chip now runs at 1007 MHz instead of 1389. `gpu_clock = 1389` still raises it.
- The README has a section on overclocking.

## 1.0 (2026-12-29)

First release.

- The whole game runs natively: menus, new game, saving and loading, dialogue, combat, settlement building.
- Direct3D 11 through DXVK 3.2.1 on Vulkan. 900p in handheld, enlarged by AMD FSR 1; 1080p in the dock.
- Sound, controller, rumble and the console's keyboard.
- Processor and graphics chip run faster than an app gets by default, and are set again after sleep and docking.
- Plugins and `.ba2` archives of mods load.
- `place_in_red`: build in the air, inside other things and in water, and move things that could only be scrapped. The
  settlement's border still counts.
- Switch button pictures, made from your own game files.
- The game's videos, converted from your own game files.

### Known issues

- The game's videos are skipped until you convert them (see the README).
- A few smoke and glow effects are left out because they crash the graphics chip.
- On battery the graphics chip can run at about half its speed.
