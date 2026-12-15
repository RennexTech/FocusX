# FocusX (Qt 6 / QML)  -  deep work protocol for devs

Port + big upgrade of the WinAPI FocusX. <br>
One codebase for Windows, macOS and Linux.

## Build
- **Windows:** double-click `build.bat` (expects Qt 6.12.1 MinGW at `C:\Qt`, edit the top of the file otherwise).
- Output: `dist\FocusX\FocusX.exe` and `dist\FocusX.zip`.
- **Linux / macOS:** `./build.sh`

## What's in it
- **Analog clock**  and a pomodoro progress ring.
- Floating digital timer or floating analog clock.
- **Pomodoro** with warnings, long breaks, auto-next, daily goal, presets (25/5, 40/2, 50/10, 52/17, 90/20).
- **Discipline modes**: Hardcore (keyboard + mouse locked on breaks), Chill (blackout only, hold-to-skip), Zen (no blackout). 
- **Timetable**: days down the left, time slots across the top. Click any cell to set activity, color, focus/break length. Start it and the active cell gets a progress bar that fills as the slot passes, then the next activity takes over and the pomodoro starts on it. 
- **Sleep lock** (off by default): bedtime to wake time lock, 5 and 2 minute warnings, "letmein" last-chance banner then shutdown.
- Jokes.

## Notes
- Real keyboard/mouse blocking: Windows verified.
- Data lives in `%APPDATA%\FocusX` (settings.ini, history.json, tasks.json, timetable.json).
