@echo off
echo Building Little Star...
g++ -o little-star.exe src/main.cpp src/scene0.cpp src/scene1.cpp src/scene2.cpp src/scene3.cpp src/scene4.cpp src/scene5.cpp src/scene6.cpp -I include -I "C:/mingw64/include" -L "C:/mingw64/lib" -lfreeglut -lopengl32 -lglu32 -std=c++17
if %errorlevel%==0 (
    echo.
    echo Build successful! Running...
    little-star.exe
) else (
    echo.
    echo Build FAILED. Check errors above.
)