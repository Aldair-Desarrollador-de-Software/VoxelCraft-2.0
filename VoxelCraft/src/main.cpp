#include "common.h"
#include "platform.h"
#include "world.h"
#include "renderer.h"
#include "player.h"
#include "texture.h"
#include "sound.h"
#include "mobs.h"
#include "storage.h"

#include <windows.h>

using namespace vc;

namespace {

enum Screen { SCREEN_TITLE, SCREEN_PLAY, SCREEN_PAUSE, SCREEN_SETTINGS, SCREEN_INVENTORY, SCREEN_DEAD };

enum ButtonId {
    B_SLOT0 = 0, B_SLOT1, B_SLOT2, B_DELETE0, B_DELETE1, B_DELETE2, B_MODE, B_SETTINGS, B_QUIT,
    B_RESUME, B_TOTITLE, B_BACK, B_DIST_DOWN, B_DIST_UP, B_SENS_DOWN, B_SENS_UP, B_QUALITY,
    B_SOUND, B_MUSIC, B_FULL, B_RESPAWN, B_NONE
};

struct Game {
    Platform platform;
    Renderer renderer;
    TextureAtlas atlas;
    Sound sound;
    World world;
    Mobs mobs;
    Player player;
    Storage storage;
    Settings settings;

    Screen screen = SCREEN_TITLE, settingsReturn = SCREEN_TITLE;
    int slot = -1;                 // mundo abierto, -1 = ninguno
    bool newCreative = true;
    int confirmDelete = -1;
    Vec3 spawn;
    float dayTime = 0.45f;         // tarde dorada
    float autosave = 0, statusTtl = 0, hurtFlash = 0, stepDistance = 0;
    bool wasInWater = false, showHelp = true, showDebug = false;
    std::string status;

    void show(const std::string& t, float seconds = 1.8f) { status = t; statusTtl = seconds; }

    void go(Screen s) {
        screen = s;
        platform.setMouseCaptured(s == SCREEN_PLAY);
        confirmDelete = -1;
    }

    void titleBackground() {
        world.reset(1337u);
        mobs.clear();
        renderer.clearParticles();
        spawn = world.findSpawn();
        world.update(spawn.x, spawn.z, atlas, 0.3);
    }

    bool save() {
        if (slot < 0) return true;
        PlayerData d;
        d.player = player;
        d.spawn = spawn;
        d.dayTime = dayTime;
        const bool ok = storage.save(slot, world, d);
        if (!ok) show("No se pudo guardar. Revisa el espacio en disco", 4.0f);
        autosave = 0;
        return ok;
    }

    void openSlot(int s) {
        mobs.clear();
        renderer.clearParticles();
        PlayerData d;
        d.player = player;
        const LoadResult r = storage.load(s, world, d);
        if (r == LOAD_BROKEN) { show("El mundo esta danado o es de otra version. Borralo para crear uno nuevo", 5.0f); titleBackground(); return; }
        slot = s;
        if (r == LOAD_OK) {
            player = d.player;
            spawn = d.spawn;
            dayTime = d.dayTime;
        } else {
            world.reset((unsigned)(GetTickCount() * 2654435761u) % 1000000u);
            player.reset(newCreative);
            spawn = world.findSpawn();
            player.position = spawn;
            dayTime = 0.45f;
        }
        world.update(player.position.x, player.position.z, atlas, 0.8);
        if (r == LOAD_NONE) save();
        showHelp = true;
        go(player.health > 0 ? SCREEN_PLAY : SCREEN_DEAD);
        show(r == LOAD_OK ? "Mundo cargado" : "Mundo nuevo creado", 3.0f);
    }

    void leaveWorld() {
        if (!save()) return;
        slot = -1;
        titleBackground();
        go(SCREEN_TITLE);
    }

    void breakBlock(const BlockHit& hit) {
        if (hit.block == BLOCK_BEDROCK) { show("La roca base no se puede romper"); return; }
        BlockId fill = BLOCK_AIR;
        if (world.getBlock(hit.x, hit.y + 1, hit.z) == BLOCK_WATER) fill = BLOCK_WATER;
        if (hit.y <= SEA_LEVEL)
            for (int i = 0; i < 4; ++i) {
                const int dx[4] = {1,-1,0,0}, dz[4] = {0,0,1,-1};
                if (world.getBlock(hit.x + dx[i], hit.y, hit.z + dz[i]) == BLOCK_WATER) fill = BLOCK_WATER;
            }
        world.setBlock(hit.x, hit.y, hit.z, fill);
        if (isPlant(world.getBlock(hit.x, hit.y + 1, hit.z))) {
            player.collect(world.getBlock(hit.x, hit.y + 1, hit.z));
            world.setBlock(hit.x, hit.y + 1, hit.z, BLOCK_AIR);
        }
        player.collect(hit.block);
        sound.playBreak(hit.block);
        renderer.spawnDebris(hit.x, hit.y, hit.z, hit.block);
    }

    void placeBlock(const BlockHit& hit) {
        if (!player.canPlace()) return;
        const BlockId id = player.currentBlock();
        const bool replace = isPlant(hit.block);
        const int x = hit.x + (replace ? 0 : hit.nx), y = hit.y + (replace ? 0 : hit.ny), z = hit.z + (replace ? 0 : hit.nz);
        if (!world.inBounds(y)) { show("Limite de altura"); return; }
        if (isPlant(id)) {
            const BlockId under = world.getBlock(x, y - 1, z);
            if (under != BLOCK_GRASS && under != BLOCK_DIRT && under != BLOCK_SNOW) return;
            if (world.getBlock(x, y, z) != BLOCK_AIR && !replace) return;
        }
        const Vec3& p = player.position;
        if (isSolid(id) && x + 1 > p.x - PLAYER_RADIUS && x < p.x + PLAYER_RADIUS && y + 1 > p.y && y < p.y + PLAYER_HEIGHT &&
            z + 1 > p.z - PLAYER_RADIUS && z < p.z + PLAYER_RADIUS) return;
        world.setBlock(x, y, z, id);
        player.consume();
        sound.playPlace(id);
    }

    void playFrame(float dt, BlockHit& hit, bool acceptClicks, float& walked) {
        InputState& in = platform.input();
        const Vec3 old = player.position;
        const bool jumping = in.keyPressed(VK_SPACE) && player.onGround && !player.flying;
        player.update(dt, in, world);
        if (jumping) sound.playJump();
        if (player.damageTaken > 0) { sound.playHurt(); hurtFlash = 1.0f; }

        const float dx = player.position.x - old.x, dz = player.position.z - old.z;
        if (player.onGround && !player.flying) {
            walked = std::sqrt(dx*dx + dz*dz);
            stepDistance += walked;
            if (stepDistance > 1.7f) {
                stepDistance = 0;
                sound.playStep(world.getBlock((int)std::floor(player.position.x), (int)std::floor(player.position.y - 0.1f),
                                              (int)std::floor(player.position.z)));
            }
        }
        if (player.inWater && !wasInWater) sound.playSplash();
        wasInWater = player.inWater;

        const int call = mobs.update(dt, world, player.position, computeLighting(dayTime).night > 0.5f);
        if (call >= 0) sound.playAnimal(call);

        const Ray ray = player.viewRay();
        hit = world.raycast(ray.origin, ray.dir, 6.0f);
        float mobDist = 0;
        const int mob = mobs.pick(ray.origin, ray.dir, hit.hit ? hit.distance : 5.0f, mobDist);
        if (mob >= 0) hit.hit = false;

        const bool doBreak = acceptClicks && in.mousePressed(0), doPlace = acceptClicks && in.mousePressed(1);
        if (mob >= 0 && (doBreak || doPlace)) {
            sound.playAnimal(mobs.kindOf(mob));
            if (doBreak) mobs.scare(mob, player.position);
            else show(mobName(mobs.kindOf(mob)));
            renderer.swing();
        } else if (hit.hit && (doBreak || doPlace)) {
            if (doBreak) breakBlock(hit); else placeBlock(hit);
            renderer.swing();
            hit = world.raycast(ray.origin, ray.dir, 6.0f);
        }

        dayTime = std::fmod(dayTime + dt / 900.0f, 1.0f);   // ciclo de 15 minutos
        if ((autosave += dt) > 45.0f) save();
        if (player.health <= 0) go(SCREEN_DEAD);
    }

    std::vector<Button> buttons() {
        std::vector<Button> out;
        const int cx = renderer.width() / 2, cy = renderer.height() / 2;
        auto add = [&](int id, int x, int y, int w, const std::string& label) { out.push_back({id, x, y, w, 40, label}); };
        auto center = [&](int id, int y, const std::string& label) { add(id, cx - 180, y, 360, label); };
        if (screen == SCREEN_TITLE) {
            for (int i = 0; i < 3; ++i) {
                const bool used = storage.exists(i);
                add(B_SLOT0 + i, cx - 180, cy - 100 + i * 48, 310,
                    "Mundo " + std::to_string(i + 1) + (used ? "  -  Continuar" : "  -  Nuevo"));
                if (used) add(B_DELETE0 + i, cx + 134, cy - 100 + i * 48, confirmDelete == i ? 120 : 46, confirmDelete == i ? "Borrar?" : "X");
            }
            center(B_MODE, cy + 56, std::string("Mundos nuevos: ") + (newCreative ? "Creativo" : "Supervivencia"));
            center(B_SETTINGS, cy + 104, "Ajustes");
            center(B_QUIT, cy + 152, "Salir");
        } else if (screen == SCREEN_PAUSE) {
            center(B_RESUME, cy - 70, "Continuar");
            center(B_SETTINGS, cy - 20, "Ajustes");
            center(B_TOTITLE, cy + 30, "Guardar y salir al menu");
        } else if (screen == SCREEN_SETTINGS) {
            auto stepper = [&](int down, int up, int y, const std::string& label) {
                add(down, cx - 180, y, 46, "-");
                add(B_NONE, cx - 130, y, 260, label);
                add(up, cx + 134, y, 46, "+");
            };
            stepper(B_DIST_DOWN, B_DIST_UP, cy - 150, "Distancia: " + std::to_string(settings.distance) + " chunks");
            stepper(B_SENS_DOWN, B_SENS_UP, cy - 102, "Sensibilidad: " + std::to_string(settings.sensitivity) + "%");
            static const char* q[3] = { "Bajos", "Medios", "Altos" };
            center(B_QUALITY, cy - 54, std::string("Graficos: ") + (renderer.shadersAvailable() ? q[settings.quality] : "Bajos (sin shaders)"));
            center(B_SOUND, cy - 6, std::string("Sonido: ") + (settings.sound ? "Si" : "No"));
            center(B_MUSIC, cy + 42, std::string("Musica: ") + (settings.music ? "Si" : "No"));
            center(B_FULL, cy + 90, std::string("Pantalla completa: ") + (settings.fullscreen ? "Si" : "No"));
            center(B_BACK, cy + 150, "Volver");
        } else if (screen == SCREEN_DEAD) {
            center(B_RESPAWN, cy, "Reaparecer");
            center(B_TOTITLE, cy + 50, "Guardar y salir al menu");
        }
        return out;
    }

    void applySettings() {
        world.setViewRadius(settings.distance);
        player.sensitivity = settings.sensitivity / 100.0f;
        if (sound.enabled() != settings.sound) sound.setEnabled(settings.sound);
        if (sound.music() != settings.music) sound.setMusic(settings.music);
        if (platform.fullscreen() != settings.fullscreen) platform.toggleFullscreen();
    }

    void click(int id) {
        if (id != B_NONE) sound.playSelect();
        const bool settingsButton = id >= B_DIST_DOWN && id <= B_FULL;
        switch (id) {
            case B_SLOT0: case B_SLOT1: case B_SLOT2: openSlot(id - B_SLOT0); break;
            case B_DELETE0: case B_DELETE1: case B_DELETE2:
                if (confirmDelete == id - B_DELETE0) { storage.erase(confirmDelete); confirmDelete = -1; show("Mundo borrado"); }
                else confirmDelete = id - B_DELETE0;
                break;
            case B_MODE: newCreative = !newCreative; break;
            case B_SETTINGS: settingsReturn = screen; go(SCREEN_SETTINGS); break;
            case B_QUIT: PostMessageA((HWND)platform.hwnd(), WM_CLOSE, 0, 0); break;
            case B_RESUME: go(SCREEN_PLAY); break;
            case B_TOTITLE: leaveWorld(); break;
            case B_BACK: storage.saveSettings(settings); go(settingsReturn); break;
            case B_DIST_DOWN: settings.distance = clampi(settings.distance - 1, MIN_VIEW_CHUNKS, MAX_VIEW_CHUNKS); break;
            case B_DIST_UP: settings.distance = clampi(settings.distance + 1, MIN_VIEW_CHUNKS, MAX_VIEW_CHUNKS); break;
            case B_SENS_DOWN: settings.sensitivity = clampi(settings.sensitivity - 10, 30, 250); break;
            case B_SENS_UP: settings.sensitivity = clampi(settings.sensitivity + 10, 30, 250); break;
            case B_QUALITY: settings.quality = (settings.quality + 1) % 3; break;
            case B_SOUND: settings.sound = !settings.sound; break;
            case B_MUSIC: settings.music = !settings.music; break;
            case B_FULL: settings.fullscreen = !settings.fullscreen; break;
            case B_RESPAWN:
                player.health = MAX_HEALTH;
                player.air = 10.0f;
                player.velocity = Vec3();
                player.position = spawn;
                world.update(spawn.x, spawn.z, atlas, 0.3);
                go(SCREEN_PLAY);
                break;
        }
        if (settingsButton) applySettings();
    }

    // Inventario: clic en un bloque lo pone en la casilla elegida
    void inventory() {
        InputState& in = platform.input();
        const int cols = 5, cell = 64;
        const int count = BLOCK_COUNT - 1;
        const int rows = (count + cols - 1) / cols;
        const int x0 = renderer.width() / 2 - cols * cell / 2, y0 = renderer.height() / 2 - rows * cell / 2 - 20;
        renderer.drawRect2D(0, 0, renderer.width(), renderer.height(), 0, 0, 0, 0.35f);
        renderer.drawRect2D(x0 - 14, y0 - 40, cols * cell + 28, rows * cell + 54, 0.09f, 0.08f, 0.12f, 0.92f);
        renderer.drawText2D(renderer.width() / 2, y0 - 16, "INVENTARIO (E para cerrar)", true);
        std::string hover;
        for (int i = 0; i < count; ++i) {
            const BlockId id = (BlockId)(i + 1);
            const int x = x0 + (i % cols) * cell, y = y0 + (i / cols) * cell;
            const bool over = in.mouseX >= x && in.mouseX < x + cell && in.mouseY >= y && in.mouseY < y + cell;
            const bool have = player.creative || player.stock[id] > 0;
            renderer.drawRect2D(x + 2, y + 2, cell - 4, cell - 4, 0.6f, 0.6f, 0.68f, over ? 0.6f : 0.25f);
            if (have) {
                renderer.renderIcon(x + cell * 0.5f, y + cell * 0.5f, 20.0f, id, atlas);
                if (!player.creative) renderer.drawText2D(x + 30, y + cell - 8, std::to_string(player.stock[id]));
            }
            if (over && have) {
                hover = blockInfo(id).name;
                if (in.mousePressed(0)) {
                    for (int k = 0; k < HOTBAR; ++k) if (player.hotbar[k] == id) player.hotbar[k] = player.currentBlock();
                    player.hotbar[player.selected] = id;
                    sound.playSelect();
                }
            }
        }
        for (int k = 0; k < HOTBAR; ++k) if (in.keyPressed('1' + k)) player.selected = k;
        if (!hover.empty()) renderer.drawText2D(renderer.width() / 2, y0 + rows * cell + 30, hover, true);
    }

    int run() {
        if (!platform.init(APP_TITLE, WINDOW_WIDTH, WINDOW_HEIGHT)) {
            MessageBoxA(NULL, "No se pudo iniciar OpenGL. Actualiza el controlador de video.", APP_TITLE, MB_ICONERROR | MB_OK);
            return 1;
        }
        storage.init();
        std::string log = "VoxelCraft 2.0\n";
        const char* gpu = storage.glRenderer();
        log += std::string("GPU: ") + gpu + "\n";
        renderer.init(log);
        if (!atlas.build()) {
            MessageBoxA(NULL, "No se pudieron crear las texturas.", APP_TITLE, MB_ICONERROR | MB_OK);
            return 1;
        }
        sound.init();
        settings = storage.loadSettings();
        applySettings();
        storage.writeLog(log);
        titleBackground();

        double lastTime = platform.timeSeconds(), fpsTimer = lastTime;
        int frames = 0;
        float fps = 0;

        while (platform.isOpen()) {
            const bool wasCaptured = platform.input().mouseCaptured;
            platform.pollEvents();
            InputState& in = platform.input();
            if (in.quitRequested || !platform.isOpen()) break;
            renderer.resize(in.width, in.height);

            const double now = platform.timeSeconds();
            const float dt = clampf((float)(now - lastTime), 0.0f, 0.05f);
            lastTime = now;

            if (in.keyPressed(VK_F11)) { settings.fullscreen = !settings.fullscreen; applySettings(); storage.saveSettings(settings); }
            if (in.keyPressed(VK_F3)) showDebug = !showDebug;

            // Al perder el foco se pausa (y se guarda)
            if (screen == SCREEN_PLAY && !in.focused) { save(); go(SCREEN_PAUSE); }

            if (in.keyPressed(VK_ESCAPE)) {
                if (screen == SCREEN_PLAY) { go(SCREEN_PAUSE); save(); }
                else if (screen == SCREEN_PAUSE || screen == SCREEN_INVENTORY) go(SCREEN_PLAY);
                else if (screen == SCREEN_SETTINGS) click(B_BACK);
            } else if (in.keyPressed('E')) {
                if (screen == SCREEN_PLAY) go(SCREEN_INVENTORY);
                else if (screen == SCREEN_INVENTORY) go(SCREEN_PLAY);
            }

            BlockHit hit;
            float walked = 0;
            if (screen == SCREEN_PLAY) {
                if (in.keyPressed(VK_F1)) showHelp = !showHelp;
                playFrame(dt, hit, wasCaptured && in.mouseCaptured, walked);
            }

            const Vec3 focus = slot < 0 ? spawn : player.position;
            renderer.update(dt, walked);
            world.update(focus.x, focus.z, atlas, 0.006);

            Vec3 eye = player.eyePosition(), forward = player.forward();
            if (slot < 0) {   // fondo del menu: la camara gira sobre el paisaje
                eye = spawn + Vec3(0, 17.0f, 0);
                const float a = (float)now * 0.05f + 2.4f;
                forward = normalize(Vec3(std::cos(a), -0.22f, std::sin(a)));
                mobs.update(dt, world, spawn, false);
            }
            renderer.renderScene(world, mobs, eye, forward, hit, atlas, slot < 0 ? 0.465f : dayTime, now, settings.quality);

            renderer.begin2D();
            if (slot >= 0) {
                HudInfo hud;
                hud.fps = fps;
                hud.showHelp = showHelp && screen == SCREEN_PLAY;
                hud.showDebug = showDebug;
                hud.hurtFlash = hurtFlash;
                hud.mobs = mobs.count();
                hud.status = status;
                hud.statusTtl = screen == SCREEN_PLAY ? statusTtl : 0;
                renderer.renderHUD(player, world, atlas, hud);
            }
            if (screen == SCREEN_INVENTORY) inventory();
            else if (screen != SCREEN_PLAY) {
                const int cx = renderer.width() / 2, cy = renderer.height() / 2;
                if (screen == SCREEN_TITLE) {
                    renderer.drawTitle(cx, cy - 210, "VOXELCRAFT", std::max(6, std::min(14, renderer.width() / 90)));
                    renderer.drawText2D(12, renderer.height() - 14, "Version 2.0");
                } else {
                    renderer.drawRect2D(0, 0, renderer.width(), renderer.height(), 0, 0, 0, 0.45f);
                    renderer.drawText2D(cx, cy - 190, screen == SCREEN_PAUSE ? "PAUSA" : (screen == SCREEN_DEAD ? "HAS MUERTO" : "AJUSTES"), true);
                }
                const std::vector<Button> list = buttons();
                renderer.renderButtons(list, in.mouseX, in.mouseY);
                if (statusTtl > 0) renderer.drawText2D(cx, renderer.height() - 40, status, true);
                if (in.mousePressed(0) && !wasCaptured)
                    for (const auto& b : list)
                        if (b.contains(in.mouseX, in.mouseY)) { click(b.id); break; }
            }
            renderer.end2D();
            platform.swapBuffers();

            ++frames;
            if (now - fpsTimer >= 0.5) {
                fps = (float)(frames / (now - fpsTimer));
                frames = 0;
                fpsTimer = now;
            }
            statusTtl = std::max(0.0f, statusTtl - dt);
            hurtFlash = std::max(0.0f, hurtFlash - dt * 2.5f);
            Sleep(1);
        }

        save();
        storage.saveSettings(settings);
        sound.shutdown();
        world.clear();
        renderer.shutdown();
        platform.shutdown();
        return 0;
    }
};

} // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    static Game game;
    return game.run();
}
