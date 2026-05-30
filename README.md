# Quine Mcclusky

Boolean expression minimizer using the Quine-McCluskey method, with CLI and GUI variants.

## Purpose and target
- Purpose: Minimize SOP expressions from minterms and don't-cares.
- Target: Learn boolean minimization and build a small GUI tool.

## What's inside
- Quine_Mcclusky_terminal.c: terminal version
- Quine_Mcclusky_gui.c: GUI version
- main.glade: GUI layout
- Quine Mcclusky Program/: packaged GUI assets
- Quine_Mcclusky.exe, Quine Mcclusky Program.7z: prebuilt artifacts
- Quineeee.rc, Quineeee.ico, Quineeee.jpg: GUI resources
- build/: build outputs (if present)
- logs.txt: notes/logs

## Build (CLI)
```bash
gcc Quine_Mcclusky_terminal.c -o Quine_Mcclusky_terminal
```

## Notes
- The GUI files are provided for the desktop demo and require GTK/Glade to build.
