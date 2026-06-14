# ⭐ The Little Star's Journey
> A 2D animated cartoon film built with OpenGL and C++

*A little star, restless in the night sky, asks the Moon for permission to explore the world below. The Moon grants the wish and hands it a broken diamond — collect all its scattered fragments across every world, and you may find your way home. What follows is a journey through the ocean, a dark forest, and a glowing city, where the star faces currents, thickets, and temptation, slowly gathering the pieces it needs. In the end, the star ignites and rockets back to the sky — because the way home was never a straight line. You have to explore, push through every challenge, and earn it.*

---

## 🎬 Scenes

| Scene | World | Member | Story |
|-------|-------|--------|-------|
| 1 | The Sky | Member 1 | Star says goodbye to the Moon, receives the diamond, and falls |
| 2 | The Ocean | Member 2 | Star explores the ocean floor and collects the first fragment |
| 3 | The Forest | Member 3 | Star rolls through a dark forest and breaks through thickets |
| 4 | The City | Member 4 | Star resists temptation in a glowing city and climbs upward |
| 5 | The Return | Member 5 | Star reunites all fragments and rockets back home |

---

## 🛠️ Requirements

- **OS:** Windows 10 / 11
- **Compiler:** MinGW-w64 (GCC) — [Download here](https://winlibs.com)
- **Library:** FreeGLUT 3.0 for MinGW — provided in the repo as `freeglut.dll`
- **IDE:** Visual Studio Code (recommended)

---

## 📁 Project Structure

```
little-star/
├── include/
│   └── star.h              # Shared star struct, drawing primitives, expressions
├── src/
│   ├── main.cpp            # Entry point, scene switcher, timer loop
│   ├── scene1.cpp          # Scene 1 — The Sky      (Member 1)
│   ├── scene2.cpp          # Scene 2 — The Ocean    (Member 2)
│   ├── scene3.cpp          # Scene 3 — The Forest   (Member 3)
│   ├── scene4.cpp          # Scene 4 — The City     (Member 4)
│   └── scene5.cpp          # Scene 5 — The Return   (Member 5)
├── freeglut.dll            # FreeGLUT runtime DLL (must stay next to .exe)
├── build.bat               # One-click build script
├── .vscode/
│   ├── tasks.json          # VS Code build task
│   ├── settings.json       # Terminal set to cmd.exe
│   └── c_cpp_properties.json  # IntelliSense config
└── README.md
```

---

## ⚙️ Setup

### 1. Install MinGW-w64
Download and extract to `C:\mingw64`.
Add `C:\mingw64\bin` to your Windows **PATH** environment variable.

Verify:
```cmd
g++ --version
```

### 2. Copy FreeGLUT files
From the lecturer-provided FreeGLUT zip:

```
freeglut\include\GL\   →   C:\mingw64\include\GL\
freeglut\lib\x64\libfreeglut.a   →   C:\mingw64\lib\libfreeglut.a
freeglut\bin\x64\freeglut.dll    →   little-star\freeglut.dll
```

> ⚠️ Make sure to use the `x64` versions if your GCC is 64-bit.
> Check with: `g++ -dumpmachine` — if it says `x86_64` you need x64.

### 3. Clone the repo
```cmd
git clone https://github.com/yourusername/little-star.git
cd little-star
```

### 4. Open in VS Code
```cmd
code .
```

---

## 🔨 Building

### Option A — build.bat (recommended)
Double-click `build.bat` or run in terminal:
```cmd
build.bat
```

### Option B — VS Code shortcut
Press `Ctrl+Shift+B` (uses `.vscode/tasks.json`)

### Option C — Manual command
Open a **Command Prompt** terminal and run:
```cmd
g++ -o little-star.exe src/main.cpp src/scene1.cpp src/scene2.cpp src/scene3.cpp src/scene4.cpp src/scene5.cpp -I include -I "C:/mingw64/include" -L "C:/mingw64/lib" -lfreeglut -lopengl32 -lglu32 -std=c++17
```

> ⚠️ Always use **Command Prompt**, not PowerShell.
> PowerShell breaks the `-Wl,--subsystem,windows` flag.

---

## ▶️ Running

```cmd
little-star.exe
```

The animation runs automatically. Each scene lasts approximately 1 minute and transitions automatically to the next.

**Keyboard shortcuts (for testing):**
| Key | Action |
|-----|--------|
| `Space` or `N` | Skip to next scene immediately |

---

## 🐛 Common Errors

| Error | Cause | Fix |
|-------|-------|-----|
| `freeglut.dll not found` | DLL not next to .exe | Copy `freeglut.dll` to the project root |
| `libfreeglut.a: No such file` | Wrong architecture | Use `lib\x64\` not `lib\` |
| `Missing argument` in PowerShell | Wrong terminal | Switch to Command Prompt |
| Black window, nothing visible | Coordinate system mismatch | Check `gluOrtho2D(0,800,0,600)` is in main |
| Scene never switches | Phase timer too long | Press Space to skip, or check `triggerSceneEnd()` |


## 📐 Computer Graphics Concepts Covered

| Concept | Where used |
|---------|-----------|
| Bresenham's Line | All scenes — edges, outlines, stems |
| Midpoint Circle (8-way symmetry) | Stars, bubbles, ripples, coral tips |
| Scan-line Polygon Fill | Backgrounds, character bodies, shapes |
| Flood Fill | Clam glow, moon crescent shadow |
| Boundary Fill (8-connected) | Coral, seagrass irregular shapes |
| Translation Matrix | All movement across scenes |
| Rotation Matrix | Falling, rolling, wing flap, tail curl |
| Scaling Matrix | Squash/stretch, twinkle, eye expressions |
| Shear Matrix | Seagrass sway, moon/star talking mouth |
| Reflection (negative scale) | Fish direction flip, star wave |
| Composite T×R×S | Diamond gift, star swimming, fragment orbit |
| Cohen-Sutherland Clipping | Fall trail lines (Scene 1) |
| Liang-Barsky Clipping | Bubble trail lines (Scene 2) |
| Sutherland-Hodgman Clipping | Fish polygon bodies at viewport edges |
| Window-to-Viewport Mapping | `gluOrtho2D` world coordinate system |
| Double Buffering | `GLUT_DOUBLE` + `glutSwapBuffers` |
| Squash & Stretch | Splash impact, freefall, launch |
| Anticipation | Pre-jump squash pose |
| Follow-through | Clam closes after gifting, tentacle lag |
| Periodic Motion | Seagrass, bubbles, fish swim cycles |

