# NextCrime-PSP

A 3D open-world crime game prototype for Sony PSP, playable in PPSSPP.

## Current milestone

- PSPSDK homebrew project with automatic GitHub Actions builds.
- Initial 3D scene rendered with PSP GU.
- Third-person follow camera.
- Player movement and turning with the D-pad.
- Simple city blockout for the first playable test.

This is an early technical prototype, not the finished open-world game. Vehicles, NPCs, police, missions, combat, save system and story will be developed in later milestones.

## Build

Every push to `main` and every pull request targeting `main` starts the PSP build workflow. When it succeeds, open **Actions → NextCrime PSP Build → Artifacts** and download **NextCrime-PSP-EBOOT**. Extract `EBOOT.PBP` into `PSP/GAME/NextCrime/` on your device, then launch it from PPSSPP.

## Controls

- D-pad Up/Down: move forward/backward
- D-pad Left/Right: turn

## Toolchain

The GitHub Actions workflow uses the `pspdev/pspdev` Docker image to compile the homebrew executable.
