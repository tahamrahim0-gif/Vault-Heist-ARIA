// sfml_backend.hpp - a tiny SFML 2.x implementation of the ~40 drawing/input calls the game uses.
// The game code (main.cpp / gfx.hpp / levels.hpp) is written against this small API, so the same
// source builds with SFML (default) or with raylib (-DUSE_RAYLIB). No std::vector / <algorithm> / enums.
#pragma once
#include <SFML/Graphics.hpp>
#include <optional>
#define SFB3 (SFML_VERSION_MAJOR >= 3)          // SFML 3 changed most of the API: both 2.x and 3.x are supported
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>

struct Color { unsigned char r, g, b, a; };
struct Vector2 { float x, y; };
struct Rectangle { float x, y, width, height; };
struct Camera2D { Vector2 offset, target; float rotation, zoom; };

const int KEY_NULL = 0, KEY_ESCAPE = 1, KEY_ENTER = 2, KEY_KP_ENTER = 3, KEY_BACKSPACE = 4, KEY_SPACE = 5,
          KEY_LEFT = 6, KEY_RIGHT = 7, KEY_F = 8, KEY_H = 9, KEY_Z = 10, KEY_TAB = 11, KEY_F11 = 12,
          KEY_UP = 13, KEY_DOWN = 14, KEY_M = 15, KEY_A = 16, KEY_COUNT = 17;      // UP / DOWN / M were added for the Galaxy Map (arrow-key navigation, mute)
const int MOUSE_BUTTON_LEFT = 0, MOUSE_BUTTON_RIGHT = 1, MOUSE_BUTTON_MIDDLE = 2;
const int FLAG_MSAA_4X_HINT = 1;
const Color WHITE = {255, 255, 255, 255}, BLACK = {0, 0, 0, 255};

namespace sfb {                                   // all backend state lives here
struct State {
    sf::RenderWindow win;
    sf::Font font, fontHand, fontMono;          // 0 = UI font, 1 = handwriting (assets/hand.ttf), 2 = monospace (assets/mono.ttf)
    bool handOk = false, monoOk = false; int fontSel = 0;
    sf::RenderTexture lay[4]; bool layOk[4] = {}; int nLay = 0; sf::RenderTarget* tgt = nullptr;   // off-screen layers (static pages are drawn once, then blitted)
    int mox = 0, moy = 0;                        // mouse offset (lets a panel that is drawn shifted still hit-test in its own coordinates)
    bool fakeMouse = false; sf::Vector2i fakeMousePos{0, 0};
    bool fullscreen = false;
    bool fullView = false;                       // Galaxy Map: draw in the whole window (game coordinates extended past the 1280x760 box) instead of the letterboxed box
    bool autoFit = true; unsigned winW = 0, winH = 0;   // autoFit: size the first window to the laptop screen. winW/winH: the windowed size to come back to after fullscreen
    sf::String title;
    bool fontOk = false, closeReq = false, hasCam = false, hasScissor = false, msaa = false;
    int exitKey = KEY_ESCAPE;
    Camera2D cam{{0, 0}, {0, 0}, 0, 1};
    Rectangle scissor{0, 0, 0, 0};
    bool keyPressed[KEY_COUNT] = {};
    bool mPressed[3] = {}, mReleased[3] = {};
    float wheel = 0;
    char typed[64]; int nTyped = 0;
    sf::Vector2i mouse{0, 0}, prevMouse{0, 0};
    sf::Clock timeClock, frameClock;
    float frameTime = 1.0f / 60;
    int W = 1280, H = 760;
};
inline State& S() { static State s; return s; }
inline sf::Color col(Color c) { return sf::Color(c.r, c.g, c.b, c.a); }
inline sf::RenderTarget& T() { State& s = S(); return s.tgt ? *s.tgt : static_cast<sf::RenderTarget&>(s.win); }   // current draw target: the window or a layer
inline sf::Font& curFont() { State& s = S(); return (s.fontSel == 1 && s.handOk) ? s.fontHand : ((s.fontSel == 2 && s.monoOk) ? s.fontMono : s.font); }
inline float fontScale() { State& s = S(); return (s.fontSel == 1 && s.handOk) ? 1.0f : 0.92f; }
inline int keyId(sf::Keyboard::Key k) {
    switch (k) {
        case sf::Keyboard::Key::Escape: return KEY_ESCAPE;
        case sf::Keyboard::Key::Enter: return KEY_ENTER;
#if SFB3
        case sf::Keyboard::Key::Backspace: return KEY_BACKSPACE;
#else
        case sf::Keyboard::Key::BackSpace: return KEY_BACKSPACE;
#endif
        case sf::Keyboard::Key::Space: return KEY_SPACE;
        case sf::Keyboard::Key::Left: return KEY_LEFT;
        case sf::Keyboard::Key::Right: return KEY_RIGHT;
        case sf::Keyboard::Key::F: return KEY_F;
        case sf::Keyboard::Key::H: return KEY_H;
        case sf::Keyboard::Key::Z: return KEY_Z;
        case sf::Keyboard::Key::Tab: return KEY_TAB;
        case sf::Keyboard::Key::F11: return KEY_F11;
        case sf::Keyboard::Key::Up: return KEY_UP;
        case sf::Keyboard::Key::Down: return KEY_DOWN;
        case sf::Keyboard::Key::M: return KEY_M;
        case sf::Keyboard::Key::A: return KEY_A;
        default: return KEY_NULL;
    }
}
inline void boxOf(float& ox, float& oy, float& sc) {   // the 1280x760 game area scaled to fit inside the window (black bars on the spare sides), so resizing never stretches it
    State& s = S(); sf::Vector2u ws = s.win.getSize(); float w = (float)(ws.x ? ws.x : 1), h = (float)(ws.y ? ws.y : 1);
    sc = std::fmin(w / s.W, h / s.H); ox = (w - s.W * sc) / 2; oy = (h - s.H * sc) / 2;
}
inline void applyView() {                         // scissor + 2D camera -> one sf::View (coordinates preserved)
    State& s = S();
    Rectangle r = s.hasScissor ? s.scissor : Rectangle{0, 0, (float)s.W, (float)s.H};
    float cx = r.x + r.width / 2, cy = r.y + r.height / 2, z = 1, wx = cx, wy = cy;
    if (s.hasCam) { z = s.cam.zoom; wx = s.cam.target.x + (cx - s.cam.offset.x) / z; wy = s.cam.target.y + (cy - s.cam.offset.y) / z; }
    sf::View v(sf::Vector2f(wx, wy), sf::Vector2f(r.width / z, r.height / z));
    float vx = r.x / s.W, vy = r.y / s.H, vw = r.width / s.W, vh = r.height / s.H;
    if (!s.tgt && s.fullView) {                    // whole-window view: same scale as the box, but the visible area grows with the window
        float ox, oy, k; boxOf(ox, oy, k); sf::Vector2u ws = s.win.getSize(); float fw = (float)(ws.x ? ws.x : 1), fh = (float)(ws.y ? ws.y : 1);
        v = sf::View(sf::Vector2f(s.W / 2.0f, s.H / 2.0f), sf::Vector2f(fw / k, fh / k)); vx = 0; vy = 0; vw = 1; vh = 1;
    } else
    if (!s.tgt) { float ox, oy, k; boxOf(ox, oy, k); sf::Vector2u ws = s.win.getSize(); float fw = (float)(ws.x ? ws.x : 1), fh = (float)(ws.y ? ws.y : 1);
        vx = (ox + r.x * k) / fw; vy = (oy + r.y * k) / fh; vw = r.width * k / fw; vh = r.height * k / fh; }   // (off-screen layers keep their own 1:1 mapping)
#if SFB3
    v.setViewport(sf::FloatRect({vx, vy}, {vw, vh}));
#else
    v.setViewport(sf::FloatRect(vx, vy, vw, vh));
#endif
    T().setView(v);
}
inline void poll() {
    State& s = S();
    for (int i = 0; i < KEY_COUNT; ++i) s.keyPressed[i] = false;
    for (int i = 0; i < 3; ++i) s.mPressed[i] = s.mReleased[i] = false;
    s.wheel = 0; s.nTyped = 0; s.prevMouse = s.mouse;
#if SFB3
    while (const std::optional<sf::Event> ev = s.win.pollEvent()) {
        const sf::Event& e = *ev;
        if (e.is<sf::Event::Closed>()) s.closeReq = true;
        else if (const auto* kp = e.getIf<sf::Event::KeyPressed>()) {
            int k = keyId(kp->code);
            if (k) s.keyPressed[k] = true;
            if (k && k == s.exitKey) s.closeReq = true;
        } else if (const auto* te = e.getIf<sf::Event::TextEntered>()) {
            if (te->unicode >= 32 && te->unicode < 127 && s.nTyped < 63) s.typed[s.nTyped++] = (char)te->unicode;
        } else if (const auto* mw = e.getIf<sf::Event::MouseWheelScrolled>()) s.wheel += mw->delta;
        else if (const auto* mp = e.getIf<sf::Event::MouseButtonPressed>()) {
            int b = mp->button == sf::Mouse::Button::Left ? 0 : (mp->button == sf::Mouse::Button::Right ? 1 : 2); s.mPressed[b] = true;
        } else if (const auto* mr = e.getIf<sf::Event::MouseButtonReleased>()) {
            int b = mr->button == sf::Mouse::Button::Left ? 0 : (mr->button == sf::Mouse::Button::Right ? 1 : 2); s.mReleased[b] = true;
        }
    }
#else
    sf::Event e;
    while (s.win.pollEvent(e)) {
        if (e.type == sf::Event::Closed) s.closeReq = true;
        else if (e.type == sf::Event::KeyPressed) {
            int k = keyId(e.key.code);
            if (k) { s.keyPressed[k] = true; if (k == KEY_ENTER) s.keyPressed[KEY_KP_ENTER] = false; }
            if (e.key.code == sf::Keyboard::Return) s.keyPressed[KEY_ENTER] = true;
            if (k && k == s.exitKey) s.closeReq = true;
        } else if (e.type == sf::Event::TextEntered) {
            if (e.text.unicode >= 32 && e.text.unicode < 127 && s.nTyped < 63) s.typed[s.nTyped++] = (char)e.text.unicode;
        } else if (e.type == sf::Event::MouseWheelScrolled) s.wheel += e.mouseWheelScroll.delta;
        else if (e.type == sf::Event::MouseButtonPressed || e.type == sf::Event::MouseButtonReleased) {
            int b = e.mouseButton.button == sf::Mouse::Left ? 0 : (e.mouseButton.button == sf::Mouse::Right ? 1 : 2);
            if (e.type == sf::Event::MouseButtonPressed) s.mPressed[b] = true; else s.mReleased[b] = true;
        }
    }
#endif
    sf::Vector2i pm = sf::Mouse::getPosition(s.win); float ox, oy, k; boxOf(ox, oy, k);
    s.mouse = sf::Vector2i((int)std::floor((pm.x - ox) / k), (int)std::floor((pm.y - oy) / k));
    if (s.fakeMouse) s.mouse = s.fakeMousePos;
}
inline bool loadFont() {
    State& s = S();
    const char* paths[] = {"assets/font.ttf", "font.ttf", "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/Library/Fonts/Arial.ttf", "/System/Library/Fonts/Supplemental/Arial.ttf"};
    for (int i = 0; i < 7; ++i) if (
#if SFB3
        s.font.openFromFile(paths[i])
#else
        s.font.loadFromFile(paths[i])
#endif
) { s.fontOk = true; return true; }
    return false;
}
inline bool openFont(sf::Font& f, const char* p) {
#if SFB3
    return f.openFromFile(p);
#else
    return f.loadFromFile(p);
#endif
}
inline void loadNoteFonts() {                      // optional extra fonts for the notebook briefing; the game still runs without them
    State& s = S();
    const char* hp[] = {"assets/hand.ttf", "hand.ttf"};
    for (int i = 0; i < 2 && !s.handOk; ++i) s.handOk = openFont(s.fontHand, hp[i]);
    const char* mp[] = {"assets/mono.ttf", "mono.ttf", "C:/Windows/Fonts/consola.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", "/System/Library/Fonts/Menlo.ttc"};
    for (int i = 0; i < 5 && !s.monoOk; ++i) s.monoOk = openFont(s.fontMono, mp[i]);
}
inline void fitWindow() {                         // first call: pick a windowed size that fits this laptop's screen (keeps the 1280:760 shape, leaves room for the title bar and taskbar)
    State& s = S(); if (s.winW) return;
    sf::VideoMode dm = sf::VideoMode::getDesktopMode();
#if SFB3
    float dw = (float)dm.size.x, dh = (float)dm.size.y;
#else
    float dw = (float)dm.width, dh = (float)dm.height;
#endif
    float k = 1.0f; if (s.autoFit) { k = std::fmin(dw * 0.96f / s.W, (dh - 100.0f) / s.H); if (k < 0.6f) k = 0.6f; if (k > 2.0f) k = 2.0f; }
    s.winW = (unsigned)(s.W * k); s.winH = (unsigned)(s.H * k);
}
inline void makeWindow(bool fullscreen) {         // one place that knows how to open a window on SFML 2 and SFML 3
    State& s = S();
#if SFB3
    sf::ContextSettings cs; cs.antiAliasingLevel = s.msaa ? 4 : 0;
    fitWindow();
    if (fullscreen) s.win.create(sf::VideoMode::getDesktopMode(), s.title, sf::Style::Default, sf::State::Fullscreen, cs);
    else s.win.create(sf::VideoMode({s.winW, s.winH}), s.title, sf::Style::Titlebar | sf::Style::Resize | sf::Style::Close, sf::State::Windowed, cs);
#else
    sf::ContextSettings cs; cs.antialiasingLevel = s.msaa ? 4 : 0;
    fitWindow();
    if (fullscreen) s.win.create(sf::VideoMode::getDesktopMode(), s.title, sf::Style::Fullscreen, cs);
    else s.win.create(sf::VideoMode(s.winW, s.winH), s.title, sf::Style::Titlebar | sf::Style::Resize | sf::Style::Close, cs);
#endif
    s.win.setKeyRepeatEnabled(false);
}
struct TexStore { sf::Texture t[16]; bool ok[16] = {}; int n = 0; };
inline TexStore& TS() { static TexStore ts; return ts; }
inline float textScale() { return 0.92f; }       // SFML fonts are a little wider than raylib's default font
}  // namespace sfb

// ------------------------------------------------------------------ window / frame
inline void SetConfigFlags(unsigned f) { sfb::S().msaa = (f & FLAG_MSAA_4X_HINT) != 0; }
inline void InitWindow(int w, int h, const char* title) {
    sfb::State& s = sfb::S(); s.W = w; s.H = h;
    s.title = title; sfb::makeWindow(false);
    if (!sfb::loadFont()) std::fprintf(stderr, "No font found: put a .ttf at assets/font.ttf\n");
    sfb::loadNoteFonts();
    sfb::poll();
}
inline void CloseWindow() { sfb::S().win.close(); }
inline bool WindowShouldClose() { return sfb::S().closeReq || !sfb::S().win.isOpen(); }
inline void SetTargetFPS(int f) { sfb::S().win.setFramerateLimit(f > 0 ? f : 0); }
inline void SetExitKey(int k) { sfb::S().exitKey = k; }
inline void BeginDrawing() { sfb::State& s = sfb::S(); s.hasCam = false; s.hasScissor = false; s.fullView = false; s.win.clear(sf::Color::Black); sfb::applyView(); }
inline void EndDrawing() {
    sfb::State& s = sfb::S();
    s.win.display();
    s.frameTime = s.frameClock.restart().asSeconds();
    sfb::poll();
}
inline float GetFrameTime() { return sfb::S().frameTime; }
inline double GetTime() { return sfb::S().timeClock.getElapsedTime().asSeconds(); }
inline void ClearBackground(Color c) { sfb::T().clear(sfb::col(c)); }
inline void BeginScissorMode(int x, int y, int w, int h) { sfb::State& s = sfb::S(); s.hasScissor = true; s.scissor = {(float)x, (float)y, (float)w, (float)h}; sfb::applyView(); }
inline void EndScissorMode() { sfb::S().hasScissor = false; sfb::applyView(); }
inline void BeginMode2D(Camera2D c) { sfb::State& s = sfb::S(); s.hasCam = true; s.cam = c; sfb::applyView(); }
inline void EndMode2D() { sfb::S().hasCam = false; sfb::applyView(); }
// ---- full-window view (Galaxy Map): game coordinates stay 1:1 with the 1280x760 box, but everything the window can show is drawn
inline void BeginFullView() { sfb::State& s = sfb::S(); s.fullView = true; s.hasCam = false; s.hasScissor = false; sfb::applyView(); }
inline void EndFullView() { sfb::State& s = sfb::S(); s.fullView = false; s.hasCam = false; s.hasScissor = false; sfb::applyView(); }
inline Rectangle ViewBounds() {                  // visible area in game coordinates (the 1280x760 box, plus whatever the window shows beyond it)
    sfb::State& s = sfb::S(); float ox, oy, k; sfb::boxOf(ox, oy, k); sf::Vector2u ws = s.win.getSize(); float fw = (float)(ws.x ? ws.x : 1), fh = (float)(ws.y ? ws.y : 1);
    return Rectangle{s.W / 2.0f - fw / k / 2.0f, s.H / 2.0f - fh / k / 2.0f, fw / k, fh / k};
}
inline Vector2 GetScreenToWorld2D(Vector2 p, Camera2D c) { return {c.target.x + (p.x - c.offset.x) / c.zoom, c.target.y + (p.y - c.offset.y) / c.zoom}; }
inline bool TakeScreenshot(const char* path) {
    sfb::State& s = sfb::S(); sf::Texture t;
#if SFB3
    if (!t.resize(s.win.getSize())) return false;
#else
    t.create(s.win.getSize().x, s.win.getSize().y);
#endif
    t.update(s.win);
    return t.copyToImage().saveToFile(path);
}

// ------------------------------------------------------------------ input
inline bool IsKeyPressed(int k) { return k > 0 && k < KEY_COUNT && sfb::S().keyPressed[k]; }
inline int GetCharPressed() {
    sfb::State& s = sfb::S(); if (s.nTyped == 0) return 0;
    int c = s.typed[0]; for (int i = 1; i < s.nTyped; ++i) s.typed[i - 1] = s.typed[i]; --s.nTyped; return c;
}
inline bool IsMouseButtonPressed(int b) { return sfb::S().mPressed[b]; }
inline bool IsMouseButtonReleased(int b) { return sfb::S().mReleased[b]; }
inline bool IsMouseButtonDown(int b) {
    sf::Mouse::Button m = b == 0 ? sf::Mouse::Button::Left : (b == 1 ? sf::Mouse::Button::Right : sf::Mouse::Button::Middle);
    return sf::Mouse::isButtonPressed(m);
}
inline Vector2 GetMousePosition() { return {(float)(sfb::S().mouse.x + sfb::S().mox), (float)(sfb::S().mouse.y + sfb::S().moy)}; }
inline void SetMouseOffset(int x, int y) { sfb::S().mox = x; sfb::S().moy = y; }
inline int GetMouseX() { return sfb::S().mouse.x + sfb::S().mox; }
inline Vector2 GetMouseDelta() { sfb::State& s = sfb::S(); return {(float)(s.mouse.x - s.prevMouse.x), (float)(s.mouse.y - s.prevMouse.y)}; }
inline float GetMouseWheelMove() { return sfb::S().wheel; }
inline bool CheckCollisionPointRec(Vector2 p, Rectangle r) { return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height; }

// ------------------------------------------------------------------ drawing
inline Color Fade(Color c, float a) { if (a < 0) a = 0; if (a > 1) a = 1; return Color{c.r, c.g, c.b, (unsigned char)(c.a * a)}; }
inline void DrawRectangleRec(Rectangle r, Color c) {
    sf::RectangleShape sh(sf::Vector2f(r.width, r.height)); sh.setPosition(sf::Vector2f(r.x, r.y)); sh.setFillColor(sfb::col(c)); sfb::T().draw(sh);
}
inline void DrawRectangle(int x, int y, int w, int h, Color c) { DrawRectangleRec(Rectangle{(float)x, (float)y, (float)w, (float)h}, c); }
inline void DrawRectangleLinesEx(Rectangle r, float t, Color c) {
    DrawRectangleRec({r.x, r.y, r.width, t}, c); DrawRectangleRec({r.x, r.y + r.height - t, r.width, t}, c);
    DrawRectangleRec({r.x, r.y + t, t, r.height - 2 * t}, c); DrawRectangleRec({r.x + r.width - t, r.y + t, t, r.height - 2 * t}, c);
}
inline void DrawRectangleLines(int x, int y, int w, int h, Color c) { DrawRectangleLinesEx(Rectangle{(float)x, (float)y, (float)w, (float)h}, 1, c); }
inline void DrawLineEx(Vector2 a, Vector2 b, float th, Color c) {
    float dx = b.x - a.x, dy = b.y - a.y, len = std::sqrt(dx * dx + dy * dy); if (len < 0.001f) return;
    sf::RectangleShape sh(sf::Vector2f(len, th)); sh.setOrigin(sf::Vector2f(0, th / 2)); sh.setPosition(sf::Vector2f(a.x, a.y));
    
#if SFB3
    sh.setRotation(sf::degrees(std::atan2(dy, dx) * 180.0f / 3.14159265f));
#else
    sh.setRotation(std::atan2(dy, dx) * 180.0f / 3.14159265f);
#endif
    sh.setFillColor(sfb::col(c)); sfb::T().draw(sh);
}
inline void DrawLine(int x1, int y1, int x2, int y2, Color c) { DrawLineEx({(float)x1, (float)y1}, {(float)x2, (float)y2}, 1, c); }
inline void DrawCircleV(Vector2 p, float r, Color c) {
    sf::CircleShape sh(r, 48); sh.setOrigin(sf::Vector2f(r, r)); sh.setPosition(sf::Vector2f(p.x, p.y)); sh.setFillColor(sfb::col(c)); sfb::T().draw(sh);
}
inline void DrawCircle(int x, int y, float r, Color c) { DrawCircleV({(float)x, (float)y}, r, c); }
inline void DrawRing(Vector2 p, float inner, float outer, float a0, float a1, int seg, Color c) {
    if (seg < 3) seg = 3;
    sf::VertexArray va(sf::PrimitiveType::TriangleStrip, (size_t)(seg + 1) * 2); sf::Color k = sfb::col(c);
    for (int i = 0; i <= seg; ++i) {
        float a = (a0 + (a1 - a0) * i / seg) * 3.14159265f / 180.0f, cs = std::cos(a), sn = std::sin(a);
        va[i * 2].position = sf::Vector2f(p.x + cs * inner, p.y + sn * inner); va[i * 2].color = k;
        va[i * 2 + 1].position = sf::Vector2f(p.x + cs * outer, p.y + sn * outer); va[i * 2 + 1].color = k;
    }
    sfb::T().draw(va);
}
inline void DrawTriangle(Vector2 a, Vector2 b, Vector2 c, Color col) {      // filled triangle (any winding)
    sf::VertexArray va(sf::PrimitiveType::Triangles, 3); sf::Color k = sfb::col(col);
    va[0].position = sf::Vector2f(a.x, a.y); va[1].position = sf::Vector2f(b.x, b.y); va[2].position = sf::Vector2f(c.x, c.y);
    va[0].color = va[1].color = va[2].color = k; sfb::T().draw(va);
}
inline int MeasureText(const char* s, int size) {
    sfb::State& st = sfb::S(); if (!st.fontOk) return (int)(std::strlen(s) * size * 0.55f);
    
#if SFB3
    sf::Text t(sfb::curFont(), s, (unsigned)(size * sfb::fontScale() + 0.5f)); return (int)t.getLocalBounds().size.x;
#else
    sf::Text t(s, sfb::curFont(), (unsigned)(size * sfb::fontScale() + 0.5f)); return (int)t.getLocalBounds().width;
#endif
}
inline void DrawText(const char* s, int x, int y, int size, Color c) {
    sfb::State& st = sfb::S(); if (!st.fontOk) return;
    unsigned cs = (unsigned)(size * sfb::fontScale() + 0.5f);
    
#if SFB3
    sf::Text t(sfb::curFont(), s, cs);
#else
    sf::Text t(s, sfb::curFont(), cs);
#endif
    t.setFillColor(sfb::col(c)); t.setPosition(sf::Vector2f((float)x, (float)y - cs * 0.12f)); sfb::T().draw(t);
}

// ------------------------------------------------------------------ notebook extras: fonts, rotated text, generated textures, off-screen layers
inline void SetNoteFont(int f) { sfb::S().fontSel = f; }                 // 0 = UI font (default), 1 = handwriting, 2 = monospace. Falls back to the UI font if the file is missing
inline void DrawTextRot(const char* s, float x, float y, int size, float deg, Color c) {   // text rotated about the left edge, vertically centred on y
    sfb::State& st = sfb::S(); if (!st.fontOk) return;
    unsigned cs = (unsigned)(size * sfb::fontScale() + 0.5f);
#if SFB3
    sf::Text t(sfb::curFont(), s, cs);
#else
    sf::Text t(s, sfb::curFont(), cs);
#endif
    t.setFillColor(sfb::col(c)); t.setOrigin(sf::Vector2f(0, cs * 0.5f)); t.setPosition(sf::Vector2f(x, y - cs * 0.12f + cs * 0.5f));
#if SFB3
    t.setRotation(sf::degrees(deg));
#else
    t.setRotation(deg);
#endif
    sfb::T().draw(t);
}
inline float CharAdvance(int c, int prev, int size) {                    // exact pen advance of one character (with kerning), used for jittered handwriting
    sfb::State& st = sfb::S(); if (!st.fontOk) return size * 0.55f; unsigned cs = (unsigned)(size * sfb::fontScale() + 0.5f);
    sf::Font& f = sfb::curFont(); float a = f.getGlyph((unsigned int)c, cs, false).advance; if (prev) a += f.getKerning((unsigned int)prev, (unsigned int)c, cs); return a;
}
inline void SetMousePosition(int x, int y) { sfb::State& s = sfb::S(); s.fakeMouse = true; s.fakeMousePos = sf::Vector2i(x, y); s.mouse = s.fakeMousePos; }   // used by screenshot scenarios
namespace sfb { struct GenTex { sf::Texture t; bool ok = false; }; inline GenTex* GT() { static GenTex g[4]; return g; } }
inline int GenTexture(int w, int h, Color (*fn)(int, int)) {             // builds a texture from a per-pixel function (procedural desk / paper). Returns -1 on failure
    static int n = 0; if (n >= 4) return -1;
    sf::Image img;
#if SFB3
    img.resize(sf::Vector2u((unsigned)w, (unsigned)h));
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) img.setPixel(sf::Vector2u((unsigned)x, (unsigned)y), sfb::col(fn(x, y)));
    if (!sfb::GT()[n].t.loadFromImage(img)) return -1;
#else
    img.create((unsigned)w, (unsigned)h);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) img.setPixel((unsigned)x, (unsigned)y, sfb::col(fn(x, y)));
    if (!sfb::GT()[n].t.loadFromImage(img)) return -1;
#endif
    sfb::GT()[n].t.setSmooth(true); sfb::GT()[n].ok = true; return n++;
}
inline void DrawGenTexture(int id, float x, float y, Color tint) {
    if (id < 0 || id >= 4 || !sfb::GT()[id].ok) return;
#if SFB3
    sf::Sprite sp(sfb::GT()[id].t);
#else
    sf::Sprite sp; sp.setTexture(sfb::GT()[id].t);
#endif
    sp.setPosition(sf::Vector2f(x, y)); sp.setColor(sfb::col(tint)); sfb::T().draw(sp);
}
inline int MakeLayer() {                                                   // an off-screen WIN_W x WIN_H canvas with transparent background (max 4). Returns -1 on failure
    sfb::State& s = sfb::S(); if (s.nLay >= 4) return -1; int id = s.nLay;
    sf::ContextSettings cs;
#if SFB3
    cs.antiAliasingLevel = 4;
    bool ok = s.lay[id].resize(sf::Vector2u((unsigned)s.W, (unsigned)s.H), cs);
    if (!ok) ok = s.lay[id].resize(sf::Vector2u((unsigned)s.W, (unsigned)s.H));
#else
    cs.antialiasingLevel = 4;
    bool ok = s.lay[id].create((unsigned)s.W, (unsigned)s.H, cs);
    if (!ok) ok = s.lay[id].create((unsigned)s.W, (unsigned)s.H);
#endif
    if (!ok) return -1;
    s.lay[id].setSmooth(true); s.layOk[id] = true; ++s.nLay; return id;
}
inline void BeginLayer(int id) {                                           // everything drawn until EndLayer goes into the layer (cleared to transparent first)
    sfb::State& s = sfb::S(); if (id < 0 || id >= s.nLay || !s.layOk[id]) return;
    s.tgt = &s.lay[id]; s.hasCam = false; s.hasScissor = false; s.tgt->clear(sf::Color(0, 0, 0, 0)); sfb::applyView();
}
inline void EndLayer() {
    sfb::State& s = sfb::S(); if (!s.tgt) return;
    for (int i = 0; i < s.nLay; ++i) if (s.tgt == &s.lay[i]) s.lay[i].display();
    s.tgt = nullptr; s.hasCam = false; s.hasScissor = false; sfb::applyView();
}
inline void DrawLayer(int id, float x, float y, float alpha) {             // blit a layer (premultiplied alpha, so soft pencil edges stay clean). alpha 0..1
    sfb::State& s = sfb::S(); if (id < 0 || id >= s.nLay || !s.layOk[id]) return;
    if (alpha < 0) alpha = 0; if (alpha > 1) alpha = 1;
#if SFB3
    sf::Sprite sp(s.lay[id].getTexture());
#else
    sf::Sprite sp; sp.setTexture(s.lay[id].getTexture());
#endif
    unsigned char a = (unsigned char)(255 * alpha); sp.setColor(sf::Color(a, a, a, a)); sp.setPosition(sf::Vector2f(x, y));
#if SFB3
    sfb::T().draw(sp, sf::BlendMode(sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcAlpha));
#else
    sfb::T().draw(sp, sf::BlendMode(sf::BlendMode::One, sf::BlendMode::OneMinusSrcAlpha));
#endif
}

// ------------------------------------------------------------------ sprites (optional art; returns -1 if the file is missing)
inline int LoadSprite(const char* path) {
    sfb::TexStore& ts = sfb::TS(); if (ts.n >= 16) return -1;
    if (!ts.t[ts.n].loadFromFile(path)) return -1;
    ts.t[ts.n].setSmooth(true); ts.ok[ts.n] = true; return ts.n++;
}
inline void DrawSprite(int id, float cx, float cy, float size, Color tint) {
    sfb::TexStore& ts = sfb::TS(); if (id < 0 || id >= ts.n || !ts.ok[id]) return;
    sf::Vector2u sz = ts.t[id].getSize(); float k = size / (float)(sz.x > sz.y ? sz.x : sz.y);
#if SFB3
    sf::Sprite sp(ts.t[id]);
#else
    sf::Sprite sp; sp.setTexture(ts.t[id]);
#endif
    sp.setOrigin(sf::Vector2f(sz.x / 2.0f, sz.y / 2.0f)); sp.setPosition(sf::Vector2f(cx, cy)); sp.setScale(sf::Vector2f(k, k)); sp.setColor(sfb::col(tint));
    sfb::T().draw(sp);
}

// ------------------------------------------------------------------ file text (same contract as raylib)
inline char* LoadFileText(const char* path) {
    FILE* f = std::fopen(path, "rb"); if (!f) return nullptr;
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    char* b = (char*)std::malloc(n + 1); size_t r = std::fread(b, 1, n, f); b[r] = 0; std::fclose(f); return b;
}
inline void UnloadFileText(char* t) { std::free(t); }
inline bool SaveFileText(const char* path, char* text) {
    FILE* f = std::fopen(path, "wb"); if (!f) return false; std::fputs(text, f); std::fclose(f); return true;
}

inline bool FileExists(const char* path) { FILE* f = std::fopen(path, "rb"); if (!f) return false; std::fclose(f); return true; }
inline const char* TextFormat(const char* fmt, ...) {      // printf into a small ring of static buffers (like raylib)
    static char buf[4][256]; static int i = 0; i = (i + 1) & 3;
    va_list ap; va_start(ap, fmt); std::vsnprintf(buf[i], 256, fmt, ap); va_end(ap); return buf[i];
}
// ------------------------------------------------------------------ video background (a folder of numbered JPG frames: f0001.jpg, f0002.jpg, ...)
namespace sfb {
struct Video { sf::Texture tex; sf::Image img; char dir[128]; int count = 0, cur = -1; float fps = 24; bool ok = false; };
inline Video& V() { static Video v; return v; }
inline void vidPath(char* out, const char* dir, int i) { std::snprintf(out, 192, "%s/f%04d.jpg", dir, i + 1); }
}
inline bool VideoOpen(const char* dir, float fps) {         // counts the frames in 'dir' and loads the first one; false if there are none
    sfb::Video& v = sfb::V(); v.ok = false; v.count = 0; v.fps = fps; std::snprintf(v.dir, sizeof v.dir, "%s", dir);
    char p[192];
    for (;;) { sfb::vidPath(p, dir, v.count); FILE* f = std::fopen(p, "rb"); if (!f || v.count >= 5000) { if (f) std::fclose(f); break; } std::fclose(f); ++v.count; }
    if (v.count == 0) return false;
    sfb::vidPath(p, dir, 0);
    if (!v.img.loadFromFile(p) || !v.tex.loadFromImage(v.img)) return false;
    v.tex.setSmooth(true); v.cur = 0; v.ok = true; return true;
}
inline bool VideoReady() { return sfb::V().ok; }
inline void VideoDraw(float t, bool pingPong, Color tint) {  // current frame (by time t in seconds), scaled to cover the whole window
    sfb::Video& v = sfb::V(); if (!v.ok) return;
    int n = v.count, k = (int)(t * v.fps), idx = k % n;
    if (pingPong && n > 1) { int period = 2 * (n - 1), m = k % period; idx = m < n ? m : period - m; }   // forward then backward = no visible jump
    if (idx != v.cur) {
        char p[192]; sfb::vidPath(p, v.dir, idx);
        if (v.img.loadFromFile(p)) { if (v.img.getSize() == v.tex.getSize()) v.tex.update(v.img); else v.tex.loadFromImage(v.img); }
        v.cur = idx;
    }
    sf::Vector2u sz = v.tex.getSize(); float W = (float)sfb::S().W, H = (float)sfb::S().H;
    float sc = W / sz.x > H / sz.y ? W / sz.x : H / sz.y;
#if SFB3
    sf::Sprite sp(v.tex);
#else
    sf::Sprite sp; sp.setTexture(v.tex);
#endif
    sp.setOrigin(sf::Vector2f(sz.x / 2.0f, sz.y / 2.0f)); sp.setPosition(sf::Vector2f(W / 2, H / 2)); sp.setScale(sf::Vector2f(sc, sc)); sp.setColor(sfb::col(tint));
    sfb::T().draw(sp);
}

inline void ToggleFullscreen() {
    sfb::State& s = sfb::S(); if (!s.fullscreen) { sf::Vector2u z = s.win.getSize(); if (z.x > 200 && z.y > 150) { s.winW = z.x; s.winH = z.y; } }   // remember the windowed size
    s.fullscreen = !s.fullscreen;
    sfb::makeWindow(s.fullscreen); s.win.setFramerateLimit(60);
}
