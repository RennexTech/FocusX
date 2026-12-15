# FocusX (Qt 6 / QML)  -  deep work protocol for devs

Port + big upgrade of the WinAPI FocusX. One codebase for Windows, macOS and Linux.

## Build
- **Windows:** double-click `build.bat` (expects Qt 6.12.1 MinGW at `C:\Qt`, edit the top of the file otherwise). Output: `dist\FocusX\FocusX.exe` and `dist\FocusX.zip`.
- **Linux / macOS:** `./build.sh`

## What's in it
- **Analog clock** with numbers, 5 styles (classic, minimal, roman, neon, mono), smooth sweep, date, digital readout, and a pomodoro progress ring. Embedded in the app or **floating**: frameless, always-on-top, solid / glass / no background, opacity, click-through, drag to move, wheel = opacity, Ctrl+wheel = size, right-click menu.
- **Floating digital timer** (same controls).
- **Pomodoro** with warnings, long breaks, auto-next, daily goal, presets (25/5, 40/2, 50/10, 52/17, 90/20).
- **Two+ discipline modes**: Hardcore (keyboard + mouse locked on breaks), Chill (blackout only, hold-to-skip), Zen (no blackout). Every lock is an individual toggle. Black screen covers all monitors; box-breathing circle, tip, joke and meme on it.
- **Timetable**: days down the left, time slots across the top. Click any cell to set activity, color, focus/break length. Start it and the active cell gets a progress bar that fills as the slot passes, then the next activity takes over and the pomodoro starts on it. *Follow the clock* or *Run in sequence*. Fullscreen button (Esc exits), presets, copy day (right-click a day label).
- **Sleep lock** (off by default): bedtime to wake time lock, 5 and 2 minute warnings, "letmein" last-chance banner then shutdown.
- **Extras from research** (Forest, Flowkeeper, Pomatez, Session, Focus To-Do...): task list tied to sessions, stats + GitHub-style heatmap, streaks, XP/levels, achievements, focus garden (finished = grows, given up = wilts), CSV/Markdown/JSON export, ambient noise (rain/brown/pink/white, generated on the fly), distraction blocker (kills listed processes during focus), automation hooks (run a command on focus/break/done), 8 themes + accent color, tray icon, autostart, global hotkeys (Windows: Ctrl+Alt+F6..F9), NTP time, rubber-duck debugger, jokes and memes.

## Notes
- Real keyboard/mouse blocking: Windows (low-level hooks) and macOS (needs Accessibility permission). On Linux it is a fullscreen input grab: works on X11, Wayland cannot block other apps.
- The macOS path and the Windows build were written against the Qt docs but only the Linux build was run and tested, so give the first Windows/macOS build a smoke test. Update: Windows build also tested.
- Data lives in `%APPDATA%\FocusX` (settings.ini, history.json, tasks.json, timetable.json).
