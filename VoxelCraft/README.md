# VoxelCraft

VoxelCraft es un prototipo de sandbox voxel 3D estilo Minecraft escrito en C++ y OpenGL, pensado para compilarse en **Embarcadero Dev-C++** (MinGW) en Windows.

> Nota honesta: este proyecto es una base técnica impresionante y funcional (motor voxel, generación procedural, renderizado 3D, edición de mundo, guardado/carga), no una copia 1:1 completa de Minecraft. Está diseñado para ser un punto de partida sólido y presentable.

## Características

- Mundo voxel 3D procedural (ruido tipo Perlin)
- Sistema de chunks para renderizado eficiente
- Cámara en primera persona (mouse + WASD)
- Colocación y destrucción de bloques
- Múltiples tipos de bloques (pasto, tierra, piedra, arena, agua, madera, hojas, ladrillo, tablones)
- Texturas procedurales generadas en tiempo de ejecución (sin assets externos)
- Iluminación por cara + niebla + ciclo día/noche
- Selección de bloque con resaltado
- Colisión básica y gravedad/salto
- HUD con punto de mira, bloque seleccionado y FPS
- Guardado y carga del mundo (`world.vcx`)
- Proyecto listo para Dev-C++ (`VoxelCraft.dev`)

## Controles

- `W A S D` moverse, `Mouse` mirar, `Espacio` saltar / nadar / salir del agua
- `Ctrl` correr, `Shift` agacharse o bajar
- Clic izquierdo romper (o espantar animales), clic derecho colocar
- `1-9` o rueda: elegir bloque, `E` inventario
- `F` o doble `Espacio`: volar (solo creativo)
- `Esc` pausa, `F11` pantalla completa, `F1` ayuda, `F3` datos

## Partidas

Tres mundos, en modo Creativo o Supervivencia (vida, caida, ahogo, cactus e inventario limitado).
El juego guarda solo cada 45 s, al pausar y al salir, en `%APPDATA%\VoxelCraft`, con copia `.bak`.
Los `world.vcx` de versiones anteriores no se cargan.

Graficos "Altos" (sombras y rayos de sol) requieren OpenGL 2.0 con framebuffers.
Si va lento, bajar Graficos o Distancia en Ajustes.

## Requisitos

- Windows 7/10/11
- Embarcadero Dev-C++ 6.3+ (o Dev-C++ con MinGW compatible)
- Librerías de Windows/OpenGL incluidas con MinGW: `opengl32`, `glu32`, `gdi32`, `winmm`

## Compilación en Embarcadero Dev-C++

1. Abre **Embarcadero Dev-C++**.
2. Ve a `File > Open Project or File...` y selecciona `VoxelCraft.dev`.
3. Verifica en `Project > Project Options > Parameters > Linker` que existan:
   - `-lopengl32`
   - `-lglu32`
   - `-lgdi32`
   - `-lwinmm`
4. En `Project > Project Options > Compiler`, recomendado:
   - Estándar ISO C++: `GNU C++17` (o C++11 mínimo)
   - Optimización: `-O2` (Release)
5. Presiona `F11` (Compile & Run).

### Compilación manual (MinGW g++)

Desde la carpeta del proyecto:

```bash
g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -Isrc src/main.cpp src/platform_win32.cpp src/world.cpp src/renderer.cpp src/player.cpp src/texture.cpp src/sound.cpp src/gfx.cpp src/mobs.cpp src/storage.cpp -o VoxelCraft.exe -lopengl32 -lglu32 -lgdi32 -lwinmm
```

## Estructura del proyecto

```text
VoxelCraft/
├── VoxelCraft.dev          # Proyecto de Embarcadero Dev-C++
├── README.md
├── BUILDING.md
└── src/
    ├── main.cpp            # Bucle principal del juego
    ├── common.h            # Tipos/utilidades comunes
    ├── math3d.h            # Matemática 3D y ruido procedural
    ├── platform.h          # Interfaz de plataforma
    ├── platform_win32.cpp  # Ventana Win32, input, contexto OpenGL
    ├── world.h/.cpp        # Mundo voxel, chunks, generación y edición
    ├── renderer.h/.cpp     # Render OpenGL, cámara, HUD
    ├── player.h/.cpp       # Jugador, física y controles
    └── texture.h/.cpp      # Atlas de texturas procedural
```

## Notas de arquitectura (DevOps/ingeniería)

- Separación por módulos (plataforma, mundo, render, jugador).
- Build reproducible con proyecto Dev-C++ y comando CLI.
- Código C++ estándar con dependencias mínimas del sistema.
- Formato de guardado binario versionado simple.
- Configuración por constantes centralizadas (`common.h`) para ajustar rendimiento/calidad.

## Ideas de extensión

- Iluminación por luz propagada (light propagation)
- Biomas y árboles
- Agua con transparencia y animación
- Inventario y crafting
- Multijugador (cliente/servidor)
- Sonido (OpenAL / WinMM)
- Carga de texturas PNG y shaders GLSL

## Licencia

Uso libre para fines educativos y demostrativos internos.
