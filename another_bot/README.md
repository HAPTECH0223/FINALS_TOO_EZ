# The Finals No Recoil

All recoil patterns still work — just adjust the speed/sensitivity and you're good to go.

## Supported Guns

- AKM
- ARN220
- FCAR
- M11
- XP54
- For other guns, check the original GitHub (add a delay on the first line of the file to make it compatible with this program)

## Info

`main_click.cpp` : Auto-click for V9S \
`main_dd_alone.cpp` : No recoil only \
`main_ai.cpp` : No recoil and AI aimbot combined in one file \
`main_kmboxNET.cpp` : No recoil \
`main_kmboxNET_simple.cpp` : No recoil, simplified version (for XP54) \
`./old_archive/*` : Old AHK no recoil scripts (detected)

> **Note:** The KMBox source code is Linux-only. If you modify it to run on Windows, don't forget to use the custom sleep function from `main_dd_alone.cpp`, because the default windows sleep function is much slower (10–16ms).

## How to Build

Tell Claude to use `build_*.bat` to build the executable.

## How to Use

1. Open CMD (run as admin)
2. Run `main_norecoil.exe ./cfg/AKM.txt`
3. Hold right click
4. Hold left click
5. Done :P

> **Note:** For `main_click.cpp`, use Right Click → Left Click → release Right Click to stop the auto-click.

## Credits

Mouse Driver: [some github link] or https://www.unknowncheats.me/forum/valorant/485746-undetected-mouse-input-reworked-lolmenu-va-lol-rant-bluefires-colorbot.html (this driver has been **undetected** since open beta lol) \
Recoil Pattern: [some github link] \
Recoil AHK Original: https://www.unknowncheats.me/forum/the-finals/614453-finals-recoil-ahk.html \
Python Colorbot Original: https://www.unknowncheats.me/forum/the-finals/669800-finals-colorbot.html \
AI Aimbot Model Original: [some github link]
