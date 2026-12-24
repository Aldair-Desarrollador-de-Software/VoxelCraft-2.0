#pragma once
#include "common.h"

namespace vc {

struct InputState {
    bool keys[256] = {0};
    bool prevKeys[256] = {0};
    bool mouseButtons[3] = {0};
    bool prevMouseButtons[3] = {0};
    // pulsaciones de este cuadro, aunque se hayan soltado antes de leerlas
    bool keyHit[256] = {0};
    bool mouseHit[3] = {0};
    int mouseX = 0;
    int mouseY = 0;
    int mouseDX = 0;
    int mouseDY = 0;
    int mouseWheel = 0; // accumulated delta (steps)
    int width = WINDOW_WIDTH;
    int height = WINDOW_HEIGHT;
    bool focused = true;
    bool quitRequested = false;
    bool mouseCaptured = false;

    bool keyDown(int vk) const { return vk >= 0 && vk < 256 && keys[vk]; }
    bool keyPressed(int vk) const { return vk >= 0 && vk < 256 && keyHit[vk]; }
    bool mouseDown(int b) const { return b >= 0 && b < 3 && mouseButtons[b]; }
    bool mousePressed(int b) const { return b >= 0 && b < 3 && mouseHit[b]; }
};

class Platform {
public:
    bool init(const char* title, int width, int height);
    void shutdown();
    void pollEvents();
    void swapBuffers();
    void setMouseCaptured(bool captured);
    void setTitle(const std::string& title);
    void toggleFullscreen();
    bool fullscreen() const { return m_fullscreen; }

    InputState& input() { return m_input; }
    const InputState& input() const { return m_input; }
    bool isOpen() const { return m_open; }
    double timeSeconds() const;

    // Internal (used by Win32 proc)
    void _setOpen(bool v) { m_open = v; }
    void _onResize(int w, int h);
    void _onMouseMoveRaw(int dx, int dy);
    void _onMouseWheel(int delta);

    void* hwnd() const { return m_hwnd; }
    void* hdc() const { return m_hdc; }

private:
    bool createWindowWin32(const char* title, int width, int height);
    bool createGLContext();
    void destroyGLContext();

    void* m_hwnd = nullptr;
    void* m_hdc = nullptr;
    void* m_hrc = nullptr;
    bool m_open = false;
    bool m_fullscreen = false;
    long m_windowStyle = 0;
    int m_windowRect[4] = {0, 0, 0, 0};
    void clipCursorToWindow();
    InputState m_input;
};

} // namespace vc
