# Installing / running the SFML version in VS Code (Windows)

No Visual Studio Community needed. VS Code is the editor; MSYS2
provides the g++ compiler, CMake and Ninja underneath it.

## Already done with Buddy

- Step 0: VS Code installed and open
- Step 1: Extensions installed — **C/C++** and **CMake Tools** (Microsoft)

## Step 2 — MSYS2 (g++ + CMake + Ninja)

1. Download MSYS2 from https://www.msys2.org/ and install to the
   default folder `C:\msys64` (do not change it — this package
   expects that exact path).
2. Tick "Run MSYS2 now" at the end. In the terminal run:

   ```
   pacman -Syu
   ```

   Press Enter at questions. If it says to close the terminal,
   close it, reopen **MSYS2 MINGW64** from the Start menu, and run
   `pacman -Syu` once more.
3. In the **MSYS2 MINGW64** terminal (check the window title —
   MINGW64, not plain MSYS2), run:

   ```
   pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja
   ```

   Press Enter to confirm and let it finish.

## Step 3 — Add MSYS2 to the Windows PATH

1. Press the Windows key, type **Edit the system environment
   variables**, open it.
2. Click **Environment Variables…**
3. Under **User variables**, select **Path** → **Edit** → **New**,
   and add exactly:

   ```
   C:\msys64\mingw64\bin
   ```

4. OK out of every window.
5. **Close and reopen VS Code** — it only sees the new PATH after
   a restart. (Skipping this is the #1 cause of "cmake not found".)

## Step 4 — Verify

In VS Code: **Terminal → New Terminal**, then:

```
g++ --version
cmake --version
```

Both should print version numbers. If either says "not
recognized", recheck Step 3 and that you restarted VS Code.

## Step 5 — Open, build and run Magic Tiles

1. Unzip this package somewhere simple, e.g. `C:\MagicTilesDSA`
   (avoid very long paths and OneDrive folders).
2. In VS Code: **File → Open Folder…** and select the
   `MagicTilesDSA_VSCode` folder (the one containing
   `CMakeLists.txt`). Trust the authors if asked.
3. CMake Tools may ask to configure the project — say **Yes**.
   This package includes `CMakePresets.json`, so it already knows
   to use the MSYS2 MINGW64 g++ and Ninja; you should **not** be
   asked to pick a "kit". First configure needs internet: it
   downloads SFML 2.6.1 as a ZIP (no Git needed) and takes a few
   minutes.
4. Build: press `Ctrl+Shift+P`, type **CMake: Build**, Enter.
   (Or click the Build button in the bottom status bar.)
   The first build also compiles SFML, so give it a few minutes.
5. Run: `Ctrl+Shift+P` → **CMake: Run Without Debugging**, or run
   `build\MagicTiles.exe` from the terminal. The build copies
   the `assets` font folder and `openal32.dll` next to the .exe
   automatically.
6. Controls: `D F J K` or mouse click, `U` undo, `P` pause,
   `M` mute, `R` restart.

## If something goes wrong

- **Asked to select a kit / compiler:** choose the GCC one whose
  path contains `msys64\mingw64`. If none appears, Step 3 (PATH)
  or the VS Code restart was missed.
- **Configure fails with red errors:** delete the `build` folder
  inside the project, then `Ctrl+Shift+P` → **CMake: Configure**
  with internet on. (A build folder configured with the wrong
  compiler cannot be fixed in place — deleting it is the fix.)
- **"openal32.dll was not found" when running:** rebuild once
  with CMake: Build; the build now copies that DLL next to the
  .exe automatically.
- **Font / assets error:** run the .exe from the `build` folder
  after a successful build — `assets` is copied there.
- **Still stuck:** send Buddy a screenshot of the VS Code
  **Output** panel (View → Output → "CMake/Build") with the
  exact error.

## Lab note

Only submit `REPORT.md` from this SFML package if you demo the
SFML version. If you demo in Embarcadero Dev-C++, submit the
final Win32/GDI package's report instead, so report and code match.
