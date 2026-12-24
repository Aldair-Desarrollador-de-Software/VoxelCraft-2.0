# Guía de compilación (Embarcadero Dev-C++)

Esta guía está pensada para compilar el proyecto sin complicaciones en Windows.

## 1) Abrir el proyecto

- Abre Embarcadero Dev-C++.
- `File -> Open Project or File...`
- Selecciona `VoxelCraft.dev`.

## 2) Verificar toolchain

Asegúrate de usar un perfil con compilador MinGW (TDM-GCC/MinGW-w64) que incluya OpenGL.

En `Tools -> Compiler Options`:
- Selecciona un compilador 64-bit o 32-bit disponible.
- Confirma que el compilador soporta C++17.

## 3) Opciones del proyecto (recomendadas)

En `Project -> Project Options`:

### General
- Type: `Win32 GUI`

### Compiler
- C++ standard: `ISO C++17` (o `GNU C++17`)
- Optimization: `-O2` (Release) / `-O0 -g` (Debug)

### Parameters -> Linker
Agregar (si no aparecen):
- `-lopengl32`
- `-lglu32`
- `-lgdi32`
- `-lwinmm`

## 4) Compilar y ejecutar

- `Execute -> Compile & Run` o `F11`.
- El ejecutable se genera en la carpeta del proyecto (`VoxelCraft.exe`).

## 5) Problemas comunes

### "cannot find -lopengl32"
Tu instalación de MinGW no tiene librerías de Windows correctamente configuradas. Reinstala Embarcadero Dev-C++ con el paquete MinGW completo o selecciona otro compiler set.

### Pantalla negra / no abre ventana
- Actualiza drivers gráficos.
- Ejecuta en modo Release (`-O2`).
- Verifica que no haya otro proceso capturando el mouse.

### Bajo FPS
- Reduce el tamaño del mundo en `src/common.h`:
  - `WORLD_CHUNKS_X/Z`
  - `VIEW_DISTANCE`
- Compila en Release (`-O2`).

## 6) Build por línea de comandos (opcional)

Si tienes `g++` en PATH:

```bash
g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -Isrc src/main.cpp src/platform_win32.cpp src/world.cpp src/renderer.cpp src/player.cpp src/texture.cpp src/sound.cpp src/gfx.cpp src/mobs.cpp src/storage.cpp -o VoxelCraft.exe -lopengl32 -lglu32 -lgdi32 -lwinmm
```

## 7) Empaquetado

Para entregar el proyecto:
- Incluye la carpeta `VoxelCraft/` completa.
- (Opcional) Adjunta `VoxelCraft.exe` compilado.
- Comprime en ZIP.
