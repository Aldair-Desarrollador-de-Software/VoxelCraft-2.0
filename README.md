# VoxelCraft 2.0

VoxelCraft es un juego sandbox de bloques en 3D, inspirado en Minecraft, escrito en C++17 con OpenGL y la API de Windows. Las texturas, los sonidos y la música se generan al arrancar, así que no necesita archivos externos.

## Características

- Mundo procedural con biomas de pradera, bosque, pinar, desierto y nieve.
- 20 tipos de bloques, inventario y barra rápida de 9 casillas.
- Modos Creativo y Supervivencia (caídas, ahogo, cactus e inventario limitado).
- Animales: conejo, venado, pato y zorro.
- Ciclo de día y noche de 15 minutos.
- Tres mundos independientes con guardado automático.
- Ajustes de distancia, sensibilidad, gráficos, sonido, música y pantalla completa.

## Requisitos

### Para compilar

| Requisito | Detalle |
|---|---|
| Sistema operativo | Windows 7, 10 u 11 |
| IDE | Embarcadero Dev-C++ 6.3 |
| Compilador | TDM-GCC 9.2.0 de 64 bits (u otro MinGW-w64 con C++17) |
| Estándar | C++17 |
| Bibliotecas | `opengl32`, `glu32`, `gdi32`, `winmm` (incluidas en MinGW) |

No se necesitan GLFW, SDL, GLEW ni otras bibliotecas de terceros.

### Para jugar

- Windows con controlador de video compatible con OpenGL.
- Teclado y mouse.
- Para los gráficos con shaders se requiere OpenGL 2.0 o superior; las sombras necesitan además soporte de framebuffers. Sin shaders, el juego usa gráficos bajos.

## Compilación en Dev-C++

1. Descomprime el proyecto en una carpeta.
2. Abre Dev-C++ y carga `VoxelCraft.dev`.
3. Selecciona el compilador **TDM-GCC 9.2.0 64-bit Release**.
4. Comprueba en las opciones del proyecto que el enlazador incluya `-lopengl32 -lglu32 -lgdi32 -lwinmm` (ya vienen configuradas).
5. Pulsa **F11** (*Ejecutar → Compilar y Ejecutar*).

El ejecutable `VoxelCraft.exe` se genera en la carpeta del proyecto.

### Compilación por línea de comandos

Con `g++` en el `PATH`, desde la carpeta del proyecto:

```bat
g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -Isrc src/main.cpp src/platform_win32.cpp src/world.cpp src/renderer.cpp src/player.cpp src/texture.cpp src/sound.cpp src/gfx.cpp src/mobs.cpp src/storage.cpp -o VoxelCraft.exe -mwindows -lopengl32 -lglu32 -lgdi32 -lwinmm
```

También puedes ejecutar `build_mingw.bat`, que deja el ejecutable en `bin\`.

## Capturas

### 1. Proyecto compilado sin errores

![Dev-C++ con player.h abierto y el registro de compilación](docs/01-proyecto-compilado.png)

Dev-C++ muestra `player.h`, donde se define la clase `Player` (posición, cámara, vuelo, modo de juego e inventario). En el registro inferior se ve que la compilación terminó con **0 errores y 0 advertencias** en 39.38 segundos, y generó un ejecutable de 3.23 MiB.

### 2. Compilar y ejecutar

![Menú Ejecutar con la opción Compilar y Ejecutar resaltada](docs/02-compilar-y-ejecutar.png)

En el menú **Ejecutar**, la opción **Compilar y Ejecutar** (F11) compila los cambios y abre el juego.

### 3. Menú principal

![Menú principal de VoxelCraft con tres mundos](docs/03-menu-principal.png)

Se puede elegir entre tres mundos; "Nuevo" indica que la casilla está libre. El botón **Mundos nuevos** alterna entre Creativo y Supervivencia. En el fondo se ve el paisaje con la cámara girando.

En la captura la ventana es pequeña, por lo que no se ven el título ni los botones **Ajustes** y **Salir**. Al agrandar la ventana aparecen.

### 4. Dentro de la partida

![Partida en modo creativo con la ayuda de controles y la barra de bloques](docs/04-en-partida.png)

Partida en modo Creativo. A la izquierda está la ayuda de controles (se oculta con F1), en el centro el punto de mira y abajo la barra rápida, con **Tablones** seleccionado en la casilla 5.

## Controles

| Tecla o botón | Acción |
|---|---|
| W A S D | Moverse |
| Mouse | Mirar |
| Espacio | Saltar o nadar |
| Ctrl | Correr |
| Shift | Caminar despacio o bajar |
| Clic izquierdo | Romper bloque o espantar animal |
| Clic derecho | Colocar bloque |
| 1–9 o rueda | Elegir bloque |
| E | Inventario |
| F o doble Espacio | Volar (solo en Creativo) |
| F1 | Mostrar u ocultar la ayuda |
| F3 | Datos en pantalla |
| F11 | Pantalla completa |
| Esc | Pausa |

## Guardado

El juego guarda cada 45 segundos, al pausar y al salir, en `%APPDATA%\VoxelCraft`, y conserva copias `.bak`. Los archivos `world.vcx` de versiones anteriores no se cargan.

## Solución de problemas

- **`cannot find -lopengl32`:** el compilador está incompleto. Selecciona TDM-GCC o reinstala Dev-C++.
- **No se pudo iniciar OpenGL:** actualiza el controlador de video.
- **El juego va lento:** en **Ajustes**, baja los gráficos o la distancia de visión.

## Estructura del proyecto

```text
VoxelCraft/
├── VoxelCraft.dev          Proyecto de Dev-C++
├── Makefile.win
├── build_mingw.bat
├── BUILDING.md
├── README.md
├── docs/                   Capturas
└── src/
    ├── main.cpp            Bucle principal y menús
    ├── common.h            Constantes y tipos de bloques
    ├── math3d.h            Matemática 3D
    ├── platform*           Ventana, entrada y contexto OpenGL
    ├── world.*             Generación y edición del mundo
    ├── renderer.* gfx.*    Dibujo, interfaz y shaders
    ├── player.*            Física y supervivencia
    ├── mobs.*              Animales
    ├── texture.*           Texturas procedurales
    ├── sound.*             Sonido y música
    └── storage.*           Guardado y ajustes
```
