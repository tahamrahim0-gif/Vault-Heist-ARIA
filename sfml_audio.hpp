// sfml_audio.hpp - every sound of the Galaxy Map is SYNTHESISED IN CODE (no audio files needed): ambient space music,
// whoosh, warp, engine hum, alarm, engine sputter, unlock chime, UI ticks. SFML 2.x and 3.x.
// It is built in small pieces, one per frame (sfx::initStep), so start-up never stalls.
// Build without sound at all with  -DVH_NO_AUDIO  (the Galaxy Map then runs silently and you do not need libsfml-audio).
#pragma once
#include "sfml_backend.hpp"

namespace sfx {
const int S_HOVER = 0, S_CLICK = 1, S_WHOOSH = 2, S_WARP = 3, S_ALARM = 4, S_CHIME = 5, S_SPUTTER = 6, S_DENIED = 7, S_BOOM = 8, S_IGNITE = 9, S_PING = 10, S_COUNT = 11;
inline bool& enabled() { static bool on = true; return on; }                     // master switch (M key / Settings)
inline bool& synthMusicOff() { static bool b = false; return b; }                 // true once real music files are loaded -> mute the built-in synth ambience
}

#ifdef VH_NO_AUDIO
namespace sfx {
inline void init() {} inline void initStep() {} inline bool ready() { return true; } inline void play(int, float = 1, float = 1) {} inline void engine(float) {}
inline void musicTarget(float) {} inline void tick(float) {} inline void stopAll() {} inline bool dumpWavs(const char*) { return false; } inline bool available() { return false; }
}
namespace bgm { enum { NONE = -1, MENU = 0, MISSION = 1 }; inline void update(float, int) {} }
#else
#include <SFML/Audio.hpp>
#if SFB3
#include <vector>                                                                 // only for SFML 3's loadFromSamples(channel map) signature
#endif

namespace sfx {
// ------------------------------------------------------------------ tiny DSP toolkit
struct Noise { unsigned s; explicit Noise(unsigned seed) : s(seed) {} float next() { s = s * 1664525u + 1013904223u; return ((s >> 8) & 0xFFFF) / 32767.5f - 1.0f; } };
const float TAU = 6.2831853f;
const unsigned SR = 44100;
inline float env(float t, float att, float dur, float rel) {                      // attack / sustain / release envelope (smooth, click-free)
    if (t < 0 || t > dur) return 0; float a = att > 0 ? (t / att < 1 ? t / att : 1.0f) : 1.0f, r = rel > 0 ? ((dur - t) / rel < 1 ? (dur - t) / rel : 1.0f) : 1.0f; return a * a * (3 - 2 * a) * r * r * (3 - 2 * r);
}
inline void normalize(float* d, int n, float peak) { float m = 1e-6f; for (int i = 0; i < n; ++i) if (std::fabs(d[i]) > m) m = std::fabs(d[i]); float k = peak / m; for (int i = 0; i < n; ++i) d[i] *= k; }
inline float fsin(double cycles) {                                               // table sine: fast enough for the ~14 million samples of the music
    static float tab[8193]; static bool ok = false; if (!ok) { for (int i = 0; i <= 8192; ++i) tab[i] = std::sin(TAU * i / 8192.0f); ok = true; }
    double f = cycles - std::floor(cycles), x = f * 8192.0; int i = (int)x; float fr = (float)(x - i); return tab[i] + (tab[i + 1] - tab[i]) * fr;
}

const int MUSIC_PIECES = 44;                                                     // 20 pad voices x 2 halves, then drone+wind, bells, normalise, hand over to SFML (each piece is a few milliseconds)
struct Audio {
    sf::SoundBuffer buf[S_COUNT], engBuf, musBuf; bool built = false, haveDevice = false, have[S_COUNT] = {};
    sf::Sound* voice[10]; int nVoice = 0; sf::Sound* eng = nullptr; sf::Sound* mus = nullptr;
    float musVol = 0, musTarget = 0, engLevel = 0, engTarget = 0;
    int step = 0; float* mdat = nullptr; int mn = 0; unsigned mrate = 22050;      // incremental build state
};
inline Audio& A() { static Audio a; return a; }
inline bool available() { return A().built && A().haveDevice; }
inline bool ready() { return A().step >= 3 + MUSIC_PIECES; }

inline bool loadMono(sf::SoundBuffer& b, const float* d, int n, unsigned rate) {   // float samples -> 16 bit -> SFML
    short* pcm = new short[(size_t)n]; for (int i = 0; i < n; ++i) { float v = d[i] < -1 ? -1 : (d[i] > 1 ? 1 : d[i]); pcm[i] = (short)(v * 32000.0f); }
#if SFB3
    std::vector<sf::SoundChannel> ch; ch.push_back(sf::SoundChannel::Mono);
    bool ok = b.loadFromSamples(pcm, (std::uint64_t)n, 1, rate, ch);
#else
    bool ok = b.loadFromSamples(pcm, (sf::Uint64)n, 1, rate);
#endif
    delete[] pcm; return ok;
}
inline sf::Sound* newSound(sf::SoundBuffer& b) {
#if SFB3
    return new sf::Sound(b);
#else
    sf::Sound* s = new sf::Sound(); s->setBuffer(b); return s;
#endif
}
inline bool isPlaying(sf::Sound* s) { return s->getStatus() == sf::SoundSource::Status::Playing; }

// ------------------------------------------------------------------ the sound designs (44.1 kHz mono unless noted)
inline void bell(float* d, int n, float t0, float f, float amp, float decay, unsigned rate, bool wrap) {    // inharmonic bell: three partials that die at different speeds
    static const float ratio[3] = {1.0f, 2.76f, 5.40f}, gain[3] = {1.0f, 0.34f, 0.12f}, dk[3] = {1.0f, 1.9f, 3.4f};
    int start = (int)(t0 * rate), len = (int)(decay * 2.6f * rate); float e[3], k[3]; for (int p = 0; p < 3; ++p) { e[p] = gain[p]; k[p] = std::exp(-dk[p] / decay / rate); }
    for (int i = 0; i < len; ++i) { double t = (double)i / rate; float s = 0; for (int p = 0; p < 3; ++p) { s += e[p] * fsin(f * ratio[p] * t); e[p] *= k[p]; }
        float a = (i < (int)(0.004f * rate) ? (float)i / (0.004f * rate) : 1.0f) * amp * s; int idx = start + i; if (idx >= n) { if (!wrap) break; idx %= n; } d[idx] += a; }
}
inline void synth(int id, float*& out, int& n) {
    Noise rn(1234u + id * 77u); float lp = 0, lp2 = 0;
    float dur = id == S_HOVER ? 0.08f : id == S_CLICK ? 0.14f : id == S_WHOOSH ? 1.6f : id == S_WARP ? 2.4f : id == S_ALARM ? 2.6f : id == S_CHIME ? 2.4f : id == S_SPUTTER ? 1.5f : id == S_DENIED ? 0.5f : id == S_BOOM ? 1.8f : id == S_IGNITE ? 1.1f : 0.6f;
    n = (int)(dur * SR); out = new float[(size_t)n](); float ph = 0, ph2 = 0;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / SR, u = t / dur, x = 0;
        switch (id) {
        case S_HOVER: x = (std::sin(TAU * 1480 * t) + 0.3f * std::sin(TAU * 2960 * t)) * std::exp(-t * 55) * 0.5f; break;
        case S_CLICK: { float f = 520 + 360 * (1 - std::exp(-t * 40)); ph += TAU * f / SR; x = std::sin(ph) * std::exp(-t * 26) * 0.8f + rn.next() * std::exp(-t * 400) * 0.25f; } break;
        case S_PING: x = (std::sin(TAU * 880 * t) + 0.3f * std::sin(TAU * 1760 * t) + 0.1f * std::sin(TAU * 2640 * t)) * std::exp(-t * 7) * 0.6f; break;
        case S_WHOOSH: { float cut = 0.02f + 0.38f * std::sin(u * 3.14159f) * std::sin(u * 3.14159f); lp += cut * (rn.next() - lp); lp2 += cut * (lp - lp2);
            float sub = std::sin(TAU * (70 - 30 * u) * t) * 0.25f; x = (lp2 * 2.6f + sub) * env(t, 0.5f, dur, 0.8f); } break;
        case S_WARP: { float f = 70 * std::pow(16.0f, u * u * 0.8f + u * 0.2f); ph += TAU * f / SR; ph2 += TAU * f * 1.503f / SR;
            float saw = (std::fmod(ph, TAU) / TAU) * 2 - 1, saw2 = (std::fmod(ph2, TAU) / TAU) * 2 - 1; float cut = 0.03f + 0.5f * u; lp += cut * (saw * 0.6f + saw2 * 0.4f + rn.next() * 0.35f * u - lp);
            x = lp * 1.6f * env(t, 0.9f, dur, 0.7f); } break;
        case S_ALARM: { int seg = (int)(t / 0.32f); float tt = std::fmod(t, 0.32f); float f = (seg & 1) ? 980.0f : 740.0f; float s = 0; for (int h = 1; h <= 5; h += 2) s += std::sin(TAU * f * h * t) / h;
            x = s * 0.55f * env(tt, 0.012f, 0.32f, 0.03f) * env(t, 0.02f, dur, 0.4f); } break;
        case S_SPUTTER: { float gateRate = 5.0f + 16.0f * u * u, g = std::sin(TAU * gateRate * t) > (-0.2f + 0.9f * u) ? 1.0f : 0.0f; float f = 95 - 38 * u; ph += TAU * f / SR;
            float saw = (std::fmod(ph, TAU) / TAU) * 2 - 1; lp += 0.12f * (saw + rn.next() * 0.5f - lp); x = lp * g * 1.5f * (1 - 0.8f * u) * env(t, 0.01f, dur, 0.3f); } break;
        case S_DENIED: { float tt = t < 0.22f ? t : t - 0.26f; bool on = (t < 0.2f) || (t > 0.26f && t < 0.46f); float sq = std::sin(TAU * 150 * t) > 0 ? 1.0f : -1.0f; lp += 0.2f * (sq - lp); x = on ? lp * 0.7f * env(tt, 0.005f, 0.2f, 0.04f) : 0.0f; } break;
        case S_BOOM: { float f = 140 * std::exp(-t * 2.6f) + 28; ph += TAU * f / SR; lp += 0.08f * (rn.next() - lp); x = std::sin(ph) * std::exp(-t * 2.2f) * 1.1f + lp * std::exp(-t * 7) * 1.5f; } break;
        case S_IGNITE: { float cut = 0.015f + 0.32f * u; lp += cut * (rn.next() - lp); float thump = std::sin(TAU * 58 * t) * std::exp(-std::fabs(t - 0.32f) * 9) * 0.9f; x = lp * 2.2f * env(t, 0.35f, dur, 0.6f) + thump; } break;
        default: break; }
        out[i] = x; (void)ph2; (void)lp2;
    }
    if (id == S_CHIME) { static const float f[5] = {659.3f, 830.6f, 987.8f, 1318.5f, 1661.2f}; for (int k = 0; k < 5; ++k) bell(out, n, 0.11f * k, f[k], 0.55f, 0.55f, SR, false); }   // rising arpeggio of bells
    { int fade = (int)(0.02f * SR); if (fade > n) fade = n; for (int i = 0; i < fade; ++i) out[n - 1 - i] *= (float)i / fade; }   // 20 ms taper: no click at the end of a one-shot
    normalize(out, n, id == S_HOVER ? 0.30f : id == S_CLICK ? 0.45f : id == S_ALARM ? 0.55f : 0.80f);
}
inline void buildEngine(float*& out, int& n) {                                    // 2 s seamless loop: low rumble + three sines with whole numbers of cycles (so the loop has no click)
    n = (int)(2.0f * SR); int xf = (int)(0.25f * SR); float* nz = new float[(size_t)(n + xf)]; Noise rn(99u); float lp = 0, br = 0;
    for (int i = 0; i < n + xf; ++i) { br += 0.02f * (rn.next() - br); lp += 0.05f * (br * 9.0f - lp); nz[i] = lp; }
    out = new float[(size_t)n];
    for (int i = 0; i < n; ++i) { float t = (float)i / SR, w = i < xf ? (float)i / xf : 1.0f, noise = i < xf ? nz[i] * w + nz[n + i] * (1 - w) : nz[i];
        float am = 0.8f + 0.2f * std::sin(TAU * 4 * t); out[i] = noise * 1.6f + (std::sin(TAU * 55 * t) * 0.5f + std::sin(TAU * 110 * t) * 0.3f + std::sin(TAU * 165 * t) * 0.12f) * am; }
    delete[] nz; normalize(out, n, 0.7f);
}
inline void setLoop(sf::Sound* s, bool on) {
#if SFB3
    s->setLooping(on);
#else
    s->setLoop(on);
#endif
}
inline void musicPiece(Audio& a, int piece) {                                     // 32 s ambient loop @ 22.05 kHz: four slow pad chords, a deep drone, a breathing wind, sparse echoing bells
    const float LEN = 32.0f; unsigned rate = 22050;
    if (piece == 0) { a.mrate = rate; a.mn = (int)(LEN * rate); a.mdat = new float[(size_t)a.mn](); }
    float* out = a.mdat; int n = a.mn;
    static const float chord[4][5] = {{110.0f, 164.81f, 246.94f, 261.63f, 329.63f}, {87.31f, 130.81f, 220.0f, 261.63f, 329.63f}, {130.81f, 196.0f, 246.94f, 293.66f, 329.63f}, {98.0f, 146.83f, 220.0f, 293.66f, 329.63f}};
    if (piece < 40) {                                                             // pad voice: chord c, note v (two halves of the loop). Frequencies are multiples of 1/32 Hz so every voice loops perfectly
        int vo = piece / 2, half = piece % 2, c = vo / 5, v = vo % 5; float f = std::floor(chord[c][v] * LEN + 0.5f) / LEN, f2 = std::floor(chord[c][v] * 1.003f * LEN + 0.5f) / LEN, amp = v == 0 ? 0.30f : 0.16f;
        for (int i = half * (n / 2); i < (half + 1) * (n / 2); ++i) { double t = (double)i / rate; float tf = (float)t, w = 0.5f + 0.5f * std::cos(TAU * (tf / LEN - c / 4.0f)); w = w * std::sqrt(w); if (w < 0.0005f) continue;
            float trem = 0.85f + 0.15f * fsin((double)(tf / LEN) * 8 + v / 6.2831853); out[i] += w * amp * trem * (fsin(f * t) + 0.7f * fsin(f2 * t) + 0.12f * fsin(f * 2 * t)); }
    } else if (piece == 40) {                                                     // deep drone + breathing wind (noise crossfaded at the loop point)
        for (int i = 0; i < n; ++i) { double t = (double)i / rate; out[i] += 0.22f * fsin(55 * t) * (0.8f + 0.2f * fsin(t / LEN * 4)); }
        int xf = (int)(1.5f * rate); float* nz = new float[(size_t)(n + xf)]; Noise rn(4242u); float lp = 0, lp2 = 0; for (int i = 0; i < n + xf; ++i) { lp += 0.03f * (rn.next() - lp); lp2 += 0.03f * (lp - lp2); nz[i] = lp2 * 14.0f; }
        for (int i = 0; i < n; ++i) { float w = i < xf ? (float)i / xf : 1.0f, x = i < xf ? nz[i] * w + nz[n + i] * (1 - w) : nz[i]; out[i] += x * 0.12f * (0.5f + 0.5f * fsin((double)i / rate / LEN * 2)); } delete[] nz;
    } else if (piece == 41) {                                                     // sparse bells with echoes; their tails wrap round to the start of the loop
        static const float pent[5] = {440.0f, 523.25f, 587.33f, 659.25f, 783.99f}; Noise bn(777u);
        for (int k = 0; k < 11; ++k) { float t0 = k * 2.9f + 0.7f + (bn.next() * 0.5f + 0.5f) * 0.6f, f = pent[(int)((bn.next() * 0.5f + 0.5f) * 4.99f)] * ((k % 4 == 3) ? 0.5f : 1.0f);
            bell(out, n, t0, f, 0.16f, 1.4f, rate, true); bell(out, n, t0 + 0.55f, f, 0.07f, 1.4f, rate, true); bell(out, n, t0 + 1.1f, f, 0.03f, 1.4f, rate, true); }
    } else if (piece == 42) {
        normalize(out, n, 0.62f);
    }
}

// ------------------------------------------------------------------ public API
inline void initStep() {                                                          // call once per frame until ready(): builds the next small piece of audio. Safe with no sound card.
    Audio& a = A(); if (ready()) return; int st = a.step++; a.built = true;
    if (st == 0) { for (int id = 0; id <= S_ALARM; ++id) { float* d; int n; synth(id, d, n); a.haveDevice = loadMono(a.buf[id], d, n, SR) || a.haveDevice; a.have[id] = true; delete[] d; } }
    else if (st == 1) { for (int id = S_CHIME; id <= S_DENIED; ++id) { float* d; int n; synth(id, d, n); loadMono(a.buf[id], d, n, SR); a.have[id] = true; delete[] d; } }
    else if (st == 2) {
        for (int id = S_BOOM; id < S_COUNT; ++id) { float* d; int n; synth(id, d, n); loadMono(a.buf[id], d, n, SR); a.have[id] = true; delete[] d; }
        { float* d; int n; buildEngine(d, n); loadMono(a.engBuf, d, n, SR); delete[] d; }
        if (a.haveDevice) { for (int i = 0; i < 10; ++i) a.voice[i] = newSound(a.buf[0]); a.nVoice = 10; a.eng = newSound(a.engBuf); setLoop(a.eng, true); a.eng->setVolume(0); }
    } else {
        int piece = st - 3; musicPiece(a, piece);
        if (piece == MUSIC_PIECES - 1) {                                          // mixed and normalised: hand over to SFML
            loadMono(a.musBuf, a.mdat, a.mn, a.mrate); delete[] a.mdat; a.mdat = nullptr;
            if (a.haveDevice) { a.mus = newSound(a.musBuf); setLoop(a.mus, true); a.mus->setVolume(0); }
        }
    }
}
inline void init() { while (!ready()) initStep(); }                               // build everything now (used by --dump-audio)
inline void play(int id, float vol = 1, float pitch = 1) {
    Audio& a = A(); if (!enabled() || !a.built || !a.haveDevice || id < 0 || id >= S_COUNT || !a.have[id] || a.nVoice == 0) return;
    sf::Sound* s = nullptr; for (int i = 0; i < a.nVoice && !s; ++i) if (!isPlaying(a.voice[i])) s = a.voice[i];
    if (!s) s = a.voice[0];                                                       // all busy: steal the first
    s->setBuffer(a.buf[id]); s->setVolume(vol * 80.0f); s->setPitch(pitch); s->play();
}
inline void engine(float level) { A().engTarget = level < 0 ? 0 : (level > 1 ? 1 : level); }          // engine hum loop: 0 = off, 1 = full thrust (call every frame)
inline void musicTarget(float vol) { A().musTarget = vol < 0 ? 0 : (vol > 1 ? 1 : vol); }
inline void tick(float dt) {                                                      // fades the music / engine volume smoothly; call once per frame
    Audio& a = A(); if (!a.built || !a.haveDevice || !a.eng) return;
    float mt = enabled() && a.mus && !synthMusicOff() ? a.musTarget : 0.0f, et = enabled() ? a.engTarget : 0.0f;
    a.musVol += (mt - a.musVol) * (1 - std::exp(-dt * 1.6f)); a.engLevel += (et - a.engLevel) * (1 - std::exp(-dt * 6.0f));
    if (a.mus) { if (a.musVol > 0.004f) { a.mus->setVolume(a.musVol * 42.0f); if (!isPlaying(a.mus)) a.mus->play(); } else if (isPlaying(a.mus)) a.mus->stop(); }
    if (a.engLevel > 0.01f) { a.eng->setVolume(a.engLevel * 52.0f); a.eng->setPitch(0.85f + 0.5f * a.engLevel); if (!isPlaying(a.eng)) a.eng->play(); } else if (isPlaying(a.eng)) a.eng->stop();
}
inline void stopAll() { Audio& a = A(); if (!a.built || !a.haveDevice || !a.eng) return; for (int i = 0; i < a.nVoice; ++i) a.voice[i]->stop(); a.eng->stop(); if (a.mus) a.mus->stop(); a.musVol = a.engLevel = 0; }
inline bool dumpWavs(const char* dir) {                                           // developer helper: writes every generated sound as a .wav so you can listen / inspect it:  vaultheist --dump-audio <folder>
    init(); Audio& a = A(); static const char* nm[S_COUNT] = {"hover", "click", "whoosh", "warp", "alarm", "chime", "sputter", "denied", "boom", "ignite", "ping"}; bool ok = true; char p[256];
    for (int i = 0; i < S_COUNT; ++i) { std::snprintf(p, sizeof p, "%s/%s.wav", dir, nm[i]); ok = a.buf[i].saveToFile(p) && ok; }
    std::snprintf(p, sizeof p, "%s/engine.wav", dir); ok = a.engBuf.saveToFile(p) && ok; std::snprintf(p, sizeof p, "%s/music.wav", dir); ok = a.musBuf.saveToFile(p) && ok; return ok;
}
}  // namespace sfx

// ------------------------------------------------------------------ background music: streamed tracks with crossfade
namespace bgm {
enum { NONE = -1, MENU = 0, MISSION = 1 };
struct Player { sf::Music m[2]; bool loaded[2] = {false, false}, tried = false; float vol[2] = {0, 0}; };
inline Player& P() { static Player p; return p; }
inline void setLoopM(sf::Music& m, bool on) {
#if SFB3
    m.setLooping(on);
#else
    m.setLoop(on);
#endif
}
inline void load() {
    Player& p = P(); if (p.tried) return; p.tried = true;
    const char* names[2][2] = {{"assets/music/menu_theme.ogg", "assets/music/menu_theme.mp3"},
                               {"assets/music/mission_theme.ogg", "assets/music/mission_theme.mp3"}};
    for (int i = 0; i < 2; ++i)
        for (int k = 0; k < 2 && !p.loaded[i]; ++k)
            if (p.m[i].openFromFile(names[i][k])) { p.loaded[i] = true; setLoopM(p.m[i], true); }
}
// call once per frame; want = bgm::MENU, bgm::MISSION or bgm::NONE
inline void update(float dt, int want) {
    load(); Player& p = P();
    sfx::synthMusicOff() = p.loaded[0] || p.loaded[1];
    const float MAXV = 55.0f, FADE = 1.5f;                                       // volume 0-100, seconds for a full crossfade
    for (int i = 0; i < 2; ++i) {
        if (!p.loaded[i]) continue;
        float target = (sfx::enabled() && i == want) ? 1.0f : 0.0f, step = dt / FADE;
        if (p.vol[i] < target) { p.vol[i] += step; if (p.vol[i] > target) p.vol[i] = target; }
        else if (p.vol[i] > target) { p.vol[i] -= step; if (p.vol[i] < target) p.vol[i] = target; }
        bool playing = p.m[i].getStatus() == sf::SoundSource::Status::Playing;
        if (p.vol[i] > 0.001f) { p.m[i].setVolume(p.vol[i] * MAXV); if (!playing) p.m[i].play(); }
        else if (playing) p.m[i].pause();                                       // pause, not stop: the track resumes where it left off
    }
}
}  // namespace bgm
#endif
