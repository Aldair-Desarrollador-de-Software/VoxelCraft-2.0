@echo off
setlocal
echo ==========================================
echo   VoxelCraft - Build (MinGW g++)
echo ==========================================

where g++ >nul 2>nul
if errorlevel 1 (
  echo [ERROR] No se encontro g++ en PATH.
  echo Instala MinGW/Embarcadero Dev-C++ y agrega g++ al PATH.
  pause
  exit /b 1
)

if not exist bin mkdir bin

g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -Isrc ^
  src\main.cpp src\platform_win32.cpp src\world.cpp src\renderer.cpp src\player.cpp src\texture.cpp src\sound.cpp src\gfx.cpp src\mobs.cpp src\storage.cpp ^
  -o bin\VoxelCraft.exe ^
  -lopengl32 -lglu32 -lgdi32 -lwinmm

if errorlevel 1 (
  echo.
  echo [ERROR] Fallo la compilacion.
  pause
  exit /b 1
)

echo.
echo [OK] Compilado: bin\VoxelCraft.exe
echo Ejecutando...
start "" "bin\VoxelCraft.exe"
endlocal

