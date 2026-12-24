#include "platform.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <GL/gl.h>

namespace vc {

static Platform* g_platform = nullptr;
static bool g_mouseCaptureDesired = true;

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Platform* p = g_platform;
    switch (msg) {
        case WM_CLOSE:
            if (p) p->_setOpen(false);
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_SIZE:
            if (p) {
                int w = LOWORD(lParam);
                int h = HIWORD(lParam);
                if (h <= 0) h = 1;
                p->_onResize(w, h);
            }
            return 0;
        case WM_SETFOCUS:
            if (p) p->input().focused = true;
            return 0;
        case WM_KILLFOCUS:
            if (p) {
                p->input().focused = false;
                std::memset(p->input().keys, 0, sizeof(p->input().keys));
                std::memset(p->input().mouseButtons, 0, sizeof(p->input().mouseButtons));
                // release mouse when losing focus
                p->setMouseCaptured(false);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (p) { p->input().mouseX = (short)LOWORD(lParam); p->input().mouseY = (short)HIWORD(lParam); }
            return DefWindowProcA(hwnd, msg, wParam, lParam);
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (msg == WM_SYSKEYDOWN && wParam == VK_F4) return DefWindowProcA(hwnd, msg, wParam, lParam); // Alt+F4
            if (p) {
                int vk = (int)wParam & 255;
                if (!(lParam & (1 << 30))) p->input().keyHit[vk] = true; // sin autorrepeticion
                p->input().keys[vk] = true;
            }
            if (wParam == VK_ESCAPE && p) {
                // Toggle capture/pause on ESC (handled in main too, but keep responsive)
            }
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (p) {
                int vk = (int)wParam & 255;
                p->input().keys[vk] = false;
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (p) { p->input().mouseButtons[0] = true; p->input().mouseHit[0] = true; }
            return 0;
        case WM_LBUTTONUP:
            if (p) p->input().mouseButtons[0] = false;
            return 0;
        case WM_RBUTTONDOWN:
            if (p) { p->input().mouseButtons[1] = true; p->input().mouseHit[1] = true; }
            return 0;
        case WM_RBUTTONUP:
            if (p) p->input().mouseButtons[1] = false;
            return 0;
        case WM_MBUTTONDOWN:
            if (p) { p->input().mouseButtons[2] = true; p->input().mouseHit[2] = true; }
            return 0;
        case WM_MBUTTONUP:
            if (p) p->input().mouseButtons[2] = false;
            return 0;
        case WM_MOUSEWHEEL:
            if (p) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                p->_onMouseWheel(delta);
            }
            return 0;
        case WM_ACTIVATE:
            if (p) {
                bool active = (LOWORD(wParam) != WA_INACTIVE);
                p->input().focused = active;
                if (!active) p->setMouseCaptured(false);
            }
            return 0;
        default:
            // Version ANSI: con -DUNICODE, DefWindowProc usa la version W y corrompe el titulo
            return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

bool Platform::init(const char* title, int width, int height) {
    g_platform = this;
    m_input.width = width;
    m_input.height = height;
    if (!createWindowWin32(title, width, height)) return false;
    if (!createGLContext()) return false;
    m_open = true;
    ShowWindow((HWND)m_hwnd, SW_SHOW);
    UpdateWindow((HWND)m_hwnd);
    SetForegroundWindow((HWND)m_hwnd);
    SetFocus((HWND)m_hwnd);
    return true;
}

void Platform::shutdown() {
    setMouseCaptured(false);
    destroyGLContext();
    if (m_hwnd) {
        DestroyWindow((HWND)m_hwnd);
        m_hwnd = nullptr;
    }
    m_open = false;
    g_platform = nullptr;
}

bool Platform::createWindowWin32(const char* title, int width, int height) {
    HINSTANCE hInst = GetModuleHandle(NULL);

    // Usar los pixeles reales aunque Windows tenga escala de 125% o 150%
    typedef BOOL (WINAPI *DpiFn)(void);
    DpiFn dpiAware = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware")));
    if (dpiAware) dpiAware();

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "VoxelCraftWndClass";

    // If already registered, ignore failure.
    RegisterClassA(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    RECT rect = {0, 0, width, height};
    AdjustWindowRect(&rect, style, FALSE);
    int winW = rect.right - rect.left;
    int winH = rect.bottom - rect.top;

    HWND hwnd = CreateWindowExA(
        0, wc.lpszClassName, title, style,
        CW_USEDEFAULT, CW_USEDEFAULT, winW, winH,
        NULL, NULL, hInst, NULL);

    if (!hwnd) return false;
    m_hwnd = hwnd;
    m_hdc = GetDC(hwnd);
    if (!m_hdc) return false;
    return true;
}

bool Platform::createGLContext() {
    HDC hdc = (HDC)m_hdc;
    PIXELFORMATDESCRIPTOR pfd;
    ZeroMemory(&pfd, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pf = ChoosePixelFormat(hdc, &pfd);
    if (!pf) return false;
    if (!SetPixelFormat(hdc, pf, &pfd)) return false;

    HGLRC hrc = wglCreateContext(hdc);
    if (!hrc) return false;
    if (!wglMakeCurrent(hdc, hrc)) {
        wglDeleteContext(hrc);
        return false;
    }
    m_hrc = hrc;

    // Basic GL setup
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_TEXTURE_2D);
    glShadeModel(GL_SMOOTH);
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

    return true;
}

void Platform::destroyGLContext() {
    if (m_hrc) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext((HGLRC)m_hrc);
        m_hrc = nullptr;
    }
    if (m_hwnd && m_hdc) {
        ReleaseDC((HWND)m_hwnd, (HDC)m_hdc);
        m_hdc = nullptr;
    }
}

void Platform::pollEvents() {
    // Save previous input state
    std::memcpy(m_input.prevKeys, m_input.keys, sizeof(m_input.keys));
    std::memcpy(m_input.prevMouseButtons, m_input.mouseButtons, sizeof(m_input.mouseButtons));
    std::memset(m_input.keyHit, 0, sizeof(m_input.keyHit));
    std::memset(m_input.mouseHit, 0, sizeof(m_input.mouseHit));
    m_input.mouseDX = 0;
    m_input.mouseDY = 0;
    m_input.mouseWheel = 0;

    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            m_open = false;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    // Raw mouse delta via cursor recenter when captured
    if (m_input.mouseCaptured && m_input.focused && m_hwnd) {
        POINT center;
        RECT rc;
        GetClientRect((HWND)m_hwnd, &rc);
        center.x = (rc.right - rc.left) / 2;
        center.y = (rc.bottom - rc.top) / 2;
        POINT cur;
        GetCursorPos(&cur);
        POINT centerScreen = center;
        ClientToScreen((HWND)m_hwnd, &centerScreen);

        int dx = (int)cur.x - (int)centerScreen.x;
        int dy = (int)cur.y - (int)centerScreen.y;
        if (dx != 0 || dy != 0) {
            m_input.mouseDX += dx;
            m_input.mouseDY += dy;
            SetCursorPos(centerScreen.x, centerScreen.y);
        }
    }

    // La captura del mouse la decide el juego segun la pantalla (menu o partida)
}

void Platform::swapBuffers() {
    if (m_hdc) SwapBuffers((HDC)m_hdc);
}

void Platform::setMouseCaptured(bool captured) {
    // ShowCursor lleva un contador: solo se llama cuando el estado cambia
    if (captured == m_input.mouseCaptured) return;
    m_input.mouseCaptured = captured;
    g_mouseCaptureDesired = captured;
    if (captured) {
        ShowCursor(FALSE);
        // center cursor
        if (m_hwnd) {
            RECT rc;
            GetClientRect((HWND)m_hwnd, &rc);
            POINT center;
            center.x = (rc.right - rc.left) / 2;
            center.y = (rc.bottom - rc.top) / 2;
            ClientToScreen((HWND)m_hwnd, &center);
            SetCursorPos(center.x, center.y);
        }
        clipCursorToWindow();
    } else {
        ClipCursor(NULL);
        ShowCursor(TRUE);
    }
}

void Platform::clipCursorToWindow() {
    if (!m_hwnd) return;
    RECT rc;
    GetClientRect((HWND)m_hwnd, &rc);
    POINT tl{rc.left, rc.top}, br{rc.right, rc.bottom};
    ClientToScreen((HWND)m_hwnd, &tl);
    ClientToScreen((HWND)m_hwnd, &br);
    RECT clip{tl.x, tl.y, br.x, br.y};
    ClipCursor(&clip);
}

// Pantalla completa sin bordes, en el monitor donde este la ventana
void Platform::toggleFullscreen() {
    HWND hwnd = (HWND)m_hwnd;
    if (!hwnd) return;
    if (!m_fullscreen) {
        RECT r;
        GetWindowRect(hwnd, &r);
        m_windowRect[0] = r.left; m_windowRect[1] = r.top;
        m_windowRect[2] = r.right - r.left; m_windowRect[3] = r.bottom - r.top;
        m_windowStyle = (long)GetWindowLongA(hwnd, GWL_STYLE);
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) return;
        SetWindowLongA(hwnd, GWL_STYLE, (LONG)(WS_POPUP | WS_VISIBLE));
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        SetWindowLongA(hwnd, GWL_STYLE, (LONG)m_windowStyle);
        SetWindowPos(hwnd, NULL, m_windowRect[0], m_windowRect[1], m_windowRect[2], m_windowRect[3],
                     SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }
    m_fullscreen = !m_fullscreen;
    if (m_input.mouseCaptured) {
        clipCursorToWindow();
        RECT rc;
        GetClientRect(hwnd, &rc);
        POINT center{(rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2};
        ClientToScreen(hwnd, &center);
        SetCursorPos(center.x, center.y);
    }
}

void Platform::setTitle(const std::string& title) {
    if (m_hwnd) SetWindowTextA((HWND)m_hwnd, title.c_str());
}

double Platform::timeSeconds() const {
    return nowSeconds();
}

void Platform::_onResize(int w, int h) {
    m_input.width = w;
    m_input.height = h;
    glViewport(0, 0, w, h);
}

void Platform::_onMouseMoveRaw(int dx, int dy) {
    m_input.mouseDX += dx;
    m_input.mouseDY += dy;
}

void Platform::_onMouseWheel(int delta) {
    // Windows delta is multiples of WHEEL_DELTA (120)
    while (delta >= 120) { m_input.mouseWheel += 1; delta -= 120; }
    while (delta <= -120) { m_input.mouseWheel -= 1; delta += 120; }
}

} // namespace vc

#else
#error "This platform layer is implemented for Windows (Win32)."
#endif


