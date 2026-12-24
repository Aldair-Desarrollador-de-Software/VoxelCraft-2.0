#pragma once
#include "common.h"

namespace vc {

// Sonidos y musica originales, sintetizados al arrancar (sin archivos externos).
class Sound {
public:
    void init();
    void shutdown();
    void playPlace(int block);
    void playBreak(int block);
    void playStep(int block);
    void playJump();
    void playSplash();
    void playSelect();
    void playSave();
    void playAnimal(int kind);
    void playHurt();
    void setEnabled(bool on);
    void setMusic(bool on);
    bool enabled() const { return m_enabled; }
    bool music() const { return m_music; }

private:
    typedef std::vector<short> Samples;
    enum Material { MAT_STONE, MAT_SOIL, MAT_SAND, MAT_WOOD, MAT_LEAVES, MAT_COUNT };
    static Material materialOf(int block);
    void play(const Samples& s);
    void startMusic();

    bool m_enabled = true;
    bool m_music = true;
    Samples m_step[MAT_COUNT], m_dig[MAT_COUNT], m_put[MAT_COUNT];
    Samples m_jump, m_splash, m_select, m_save, m_song, m_animal[4], m_hurt;
};

} // namespace vc
