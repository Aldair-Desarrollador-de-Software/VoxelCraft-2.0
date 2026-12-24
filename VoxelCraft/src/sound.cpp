#include "sound.h"
#include "math3d.h"
#include <windows.h>
#include <mmsystem.h>

namespace vc {

namespace {
const int RATE = 22050;
const int VOICES = 6;

// Varios canales waveOut para que los sonidos no se corten entre si
struct Voice { HWAVEOUT dev = NULL; WAVEHDR hdr; bool used = false; };
Voice g_voice[VOICES];
Voice g_musicVoice;
int g_next = 0;

bool openVoice(Voice& v) {
    WAVEFORMATEX f;
    std::memset(&f, 0, sizeof(f));
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 1;
    f.nSamplesPerSec = RATE;
    f.wBitsPerSample = 16;
    f.nBlockAlign = 2;
    f.nAvgBytesPerSec = RATE * 2;
    return waveOutOpen(&v.dev, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR;
}

void stopVoice(Voice& v) {
    if (!v.dev || !v.used) return;
    waveOutReset(v.dev);
    waveOutUnprepareHeader(v.dev, &v.hdr, sizeof(v.hdr));
    v.used = false;
}

void startVoice(Voice& v, const std::vector<short>& s, bool loop) {
    if (!v.dev || s.empty()) return;
    stopVoice(v);
    std::memset(&v.hdr, 0, sizeof(v.hdr));
    v.hdr.lpData = (LPSTR)const_cast<short*>(s.data());
    v.hdr.dwBufferLength = (DWORD)(s.size() * sizeof(short));
    if (waveOutPrepareHeader(v.dev, &v.hdr, sizeof(v.hdr)) != MMSYSERR_NOERROR) return;
    // las marcas de bucle se ponen despues de preparar el bloque
    if (loop) { v.hdr.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP; v.hdr.dwLoops = 0xFFFFFFFF; }
    waveOutWrite(v.dev, &v.hdr, sizeof(v.hdr));
    v.used = true;
}

unsigned g_seed = 1234567u;
float noise() {
    g_seed ^= g_seed << 13; g_seed ^= g_seed >> 17; g_seed ^= g_seed << 5;
    return (g_seed & 0xFFFF) / 32767.5f - 1.0f;
}

// Ruido filtrado + golpe grave + granos: cubre pasos y golpes de cada material
std::vector<short> impact(float dur, float vol, float bright, float decay, float thump, float thumpVol, int grains) {
    std::vector<short> out((size_t)(RATE * dur));
    float low = 0.0f;
    for (size_t i = 0; i < out.size(); ++i) {
        float t = (float)i / RATE;
        low += bright * (noise() - low);
        float grain = 1.0f;
        if (grains > 0) grain = 0.35f + std::fabs(std::sin((float)M_PI * grains * t / dur));
        float v = low * std::exp(-decay * t) * grain;
        v += std::sin(2.0f * (float)M_PI * thump * t) * thumpVol * std::exp(-decay * 1.6f * t);
        float attack = std::min(1.0f, t * 600.0f);
        out[i] = (short)(clampf(v * vol * attack, -1.0f, 1.0f) * 32767.0f);
    }
    return out;
}

std::vector<short> sweep(float f0, float f1, float dur, float vol) {
    std::vector<short> out((size_t)(RATE * dur));
    float phase = 0.0f;
    for (size_t i = 0; i < out.size(); ++i) {
        float k = (float)i / out.size();
        phase += 2.0f * (float)M_PI * lerp(f0, f1, k) / RATE;
        float env = std::sin((float)M_PI * std::min(1.0f, k * 1.02f));
        out[i] = (short)(std::sin(phase) * env * vol * 32767.0f);
    }
    return out;
}

void addNote(std::vector<short>& song, float start, float midi, float dur, float vol) {
    float freq = 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
    size_t first = (size_t)(start * RATE);
    size_t len = (size_t)(dur * RATE);
    for (size_t i = 0; i < len; ++i) {
        float t = (float)i / RATE;
        float env = std::min(1.0f, t * 25.0f) * std::exp(-2.2f * t / dur * 1.5f) * std::min(1.0f, (dur - t) * 8.0f);
        float w = std::sin(2.0f * (float)M_PI * freq * t) + 0.25f * std::sin(4.0f * (float)M_PI * freq * t);
        size_t j = (first + i) % song.size();   // la cola vuelve al inicio: bucle sin cortes
        int v = song[j] + (int)(w * env * vol * 32767.0f);
        song[j] = (short)clampi(v, -32767, 32767);
    }
}
} // namespace

Sound::Material Sound::materialOf(int block) {
    switch (block) {
        case BLOCK_GRASS: case BLOCK_DIRT: return MAT_SOIL;
        case BLOCK_SAND: return MAT_SAND;
        case BLOCK_WOOD: case BLOCK_PLANK: return MAT_WOOD;
        case BLOCK_LEAVES: return MAT_LEAVES;
        default: return MAT_STONE;
    }
}

void Sound::init() {
    //                 dur    vol   brillo caida  golpe  vol.golpe granos
    m_step[MAT_STONE]  = impact(0.09f, 0.35f, 0.60f, 45, 190, 0.5f, 0);
    m_step[MAT_SOIL]   = impact(0.11f, 0.45f, 0.18f, 35, 100, 0.4f, 3);
    m_step[MAT_SAND]   = impact(0.14f, 0.30f, 0.40f, 24,  90, 0.1f, 5);
    m_step[MAT_WOOD]   = impact(0.09f, 0.30f, 0.20f, 45, 260, 1.0f, 0);
    m_step[MAT_LEAVES] = impact(0.13f, 0.25f, 0.85f, 25, 120, 0.0f, 6);

    m_dig[MAT_STONE]   = impact(0.28f, 0.70f, 0.55f, 14, 130, 0.5f, 5);
    m_dig[MAT_SOIL]    = impact(0.24f, 0.80f, 0.16f, 14,  90, 0.4f, 4);
    m_dig[MAT_SAND]    = impact(0.30f, 0.55f, 0.35f, 11,  80, 0.1f, 9);
    m_dig[MAT_WOOD]    = impact(0.22f, 0.55f, 0.25f, 17, 210, 1.0f, 3);
    m_dig[MAT_LEAVES]  = impact(0.26f, 0.50f, 0.85f, 12, 100, 0.0f, 9);

    m_put[MAT_STONE]   = impact(0.12f, 0.60f, 0.45f, 30, 170, 0.8f, 0);
    m_put[MAT_SOIL]    = impact(0.13f, 0.70f, 0.14f, 28, 110, 0.6f, 0);
    m_put[MAT_SAND]    = impact(0.15f, 0.45f, 0.35f, 22, 100, 0.3f, 4);
    m_put[MAT_WOOD]    = impact(0.11f, 0.50f, 0.18f, 35, 300, 1.2f, 0);
    m_put[MAT_LEAVES]  = impact(0.14f, 0.40f, 0.80f, 24, 140, 0.2f, 4);

    m_jump   = sweep(220.0f, 330.0f, 0.08f, 0.10f);
    m_select = sweep(900.0f, 900.0f, 0.03f, 0.10f);
    m_save   = sweep(520.0f, 1040.0f, 0.20f, 0.14f);
    m_splash = impact(0.45f, 0.60f, 0.30f, 7, 70, 0.2f, 7);

    // Voces de los animales: conejo, venado, pato, zorro
    m_animal[0] = sweep(1500.0f, 2100.0f, 0.07f, 0.10f);
    m_animal[1] = sweep(240.0f, 160.0f, 0.45f, 0.22f);
    m_animal[2] = sweep(620.0f, 330.0f, 0.14f, 0.22f);
    m_animal[3] = sweep(700.0f, 1150.0f, 0.18f, 0.16f);
    for (int k : {1, 2}) {   // timbre mas aspero
        for (size_t i = 0; i < m_animal[k].size(); ++i)
            m_animal[k][i] = (short)(m_animal[k][i] * (0.55f + 0.45f * std::sin(i * (k == 1 ? 0.02f : 0.09f))));
    }
    m_hurt = impact(0.18f, 0.80f, 0.10f, 18, 140, 1.2f, 0);

    // Musica ambiental propia: cuatro acordes con melodia tranquila, 32 s en bucle
    m_song.assign(RATE * 32, 0);
    const int chords[4][3] = { {50,57,66}, {47,54,62}, {43,50,59}, {45,52,61} };
    const int melody[4][4] = { {74,78,81,76}, {74,71,78,73}, {71,74,79,78}, {76,73,81,74} };
    for (int c = 0; c < 4; ++c) {
        for (int n = 0; n < 3; ++n) addNote(m_song, c * 8.0f + n * 0.12f, (float)chords[c][n], 8.5f, 0.035f);
        for (int n = 0; n < 4; ++n) addNote(m_song, c * 8.0f + 1.0f + n * 1.6f, (float)melody[c][n], 2.8f, 0.030f);
    }

    for (int i = 0; i < VOICES; ++i) openVoice(g_voice[i]);
    openVoice(g_musicVoice);
    startMusic();
}

void Sound::startMusic() {
    if (m_enabled && m_music) startVoice(g_musicVoice, m_song, true);
}

void Sound::shutdown() {
    for (int i = 0; i < VOICES; ++i) {
        stopVoice(g_voice[i]);
        if (g_voice[i].dev) { waveOutClose(g_voice[i].dev); g_voice[i].dev = NULL; }
    }
    stopVoice(g_musicVoice);
    if (g_musicVoice.dev) { waveOutClose(g_musicVoice.dev); g_musicVoice.dev = NULL; }
}

void Sound::play(const Samples& s) {
    if (!m_enabled) return;
    startVoice(g_voice[g_next], s, false);
    g_next = (g_next + 1) % VOICES;
}

void Sound::setEnabled(bool on) {
    m_enabled = on;
    if (on) startMusic();
    else {
        for (int i = 0; i < VOICES; ++i) stopVoice(g_voice[i]);
        stopVoice(g_musicVoice);
    }
}

void Sound::setMusic(bool on) {
    m_music = on;
    if (on) startMusic(); else stopVoice(g_musicVoice);
}

void Sound::playStep(int block)  { play(m_step[materialOf(block)]); }
void Sound::playBreak(int block) { play(m_dig[materialOf(block)]); }
void Sound::playPlace(int block) { play(m_put[materialOf(block)]); }
void Sound::playJump()   { play(m_jump); }
void Sound::playSplash() { play(m_splash); }
void Sound::playSelect() { play(m_select); }
void Sound::playSave()   { play(m_save); }
void Sound::playAnimal(int kind) { play(m_animal[clampi(kind, 0, 3)]); }
void Sound::playHurt()   { play(m_hurt); }

} // namespace vc
