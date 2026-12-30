#include "audio.h"
#include "config.h"
#include "constants.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

static const int AUDIO_SAMPLE_RATE = 44100;
static const int BGM_STREAM_FRAMES = 2048;
static const int SFX_POOL_SIZE = 4;
static const int BGM_TRACK_COUNT = 4;
static const float TWO_PI = 6.28318530718f;
static const float HALF_PI = 1.57079632679f;

enum BgmTrackSlot {
    BGM_TRACK_ORIGINAL = 0, // User's DONG AH RI 3.nwc ("The Song of Common") Studio Chamber Arrangement
    BGM_TRACK_DAY      = 1, // Gemini Official App: Cobblestones and Clover
    BGM_TRACK_NIGHT    = 2, // Gemini Official App: Beneath the Thatch
    BGM_TRACK_COMBAT   = 3  // Gemini Official App: Call to the Ramparts
};

static const char* kBgmTrackPaths[BGM_TRACK_COUNT] = {
    "assets/audio/bgm/bgm_dongahri_arranged.wav",
    "assets/audio/bgm/bgm_day_gemini.mp3",
    "assets/audio/bgm/bgm_night_gemini.mp3",
    "assets/audio/bgm/bgm_combat_gemini.mp3"
};

static const float kBgmTrackTrim[BGM_TRACK_COUNT] = {
    0.78f, // Original Arranged (lossless WAV)
    0.70f, // Gemini Day MP3
    0.74f, // Gemini Night/Winter MP3
    0.76f  // Gemini Battle/Siege MP3
};

static const char* kSfxFilePaths[SFX_COUNT] = {
    "assets/audio/sfx/sfx_ui_click.wav",
    "assets/audio/sfx/sfx_ui_panel.wav",
    "assets/audio/sfx/sfx_gold.wav",
    "assets/audio/sfx/sfx_build.wav",
    "assets/audio/sfx/sfx_demolish.wav",
    "assets/audio/sfx/sfx_sword.wav",
    "assets/audio/sfx/sfx_bow.wav",
    "assets/audio/sfx/sfx_magic.wav",
    "assets/audio/sfx/sfx_heal.wav",
    "assets/audio/sfx/sfx_hit.wav",
    "assets/audio/sfx/sfx_kill.wav",
    "assets/audio/sfx/sfx_work_smith.wav",
    "assets/audio/sfx/sfx_work_chop.wav",
    "assets/audio/sfx/sfx_levelup.wav",
    "assets/audio/sfx/sfx_warhorn.wav",
    "assets/audio/sfx/sfx_cheer.wav"
};

struct BgmStreamTrack {
    Music music{};
    bool loaded = false;
    bool playing = false;
    bool startedOnce = false;
    float weight = 0.0f;
    float silentTimer = 0.0f;
};

// Private audio PRNG so sound pitch variation & wind noise NEVER affect gameplay GetRandomValue()
static unsigned int s_audioRng = 0xA0D10F01u;
static float AudioRand01() {
    s_audioRng = s_audioRng * 1664525u + 1013904223u;
    return (float)((s_audioRng >> 8) & 0x00FFFFFFu) / 16777216.0f;
}
static float AudioRandSigned() { return AudioRand01() * 2.0f - 1.0f; }

struct SfxBankEntry {
    Sound base{};
    Sound aliases[SFX_POOL_SIZE]{};
    int nextAlias = 0;
    float cooldown = 0.0f;
    bool loaded = false;
};

struct BgmSynthState {
    double sampleCursor = 0.0;
    float smoothPeace = 1.0f;
    float smoothAmbience = 0.0f;
    float smoothCombat = 0.0f;
    float combatHoldTimer = 0.0f;
    float targetPeace = 1.0f;
    float targetAmbience = 0.0f;
    float targetCombat = 0.0f;
    float windLp = 0.0f;
    float crackleEnv = 0.0f;
    float warmLpL = 0.0f;
    float warmLpR = 0.0f;
    short pcmBuf[BGM_STREAM_FRAMES * 2]{};
};

static bool g_audioReady = false;
static float g_masterVol = 0.80f;
static float g_bgmVol = 0.70f;
static float g_sfxVol = 0.85f;
static bool g_muted = false;
static Camera2D g_listenerCam{};
static SfxBankEntry g_sfx[SFX_COUNT];
static BgmStreamTrack g_bgmTracks[BGM_TRACK_COUNT];
static bool g_externalBgmReady = false;
static BgmMode g_bgmMode = BGM_MODE_AUTO;
static int g_activeTrackIdx = BGM_TRACK_ORIGINAL;
static AudioStream g_bgmStream{};
static bool g_bgmStreamLoaded = false;
static BgmSynthState g_bgm;
static bool g_audioFogEnabled = false;
static uint8_t g_audioFog[GRID_SIZE][GRID_SIZE]{};

static float MidiToFreq(float midi) {
    return 440.0f * powf(2.0f, (midi - 69.0f) / 12.0f);
}

static Sound BuildSoundFromSamples(const std::vector<float>& mono) {
    Wave w{};
    w.frameCount = (unsigned int)mono.size();
    w.sampleRate = AUDIO_SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    short* pcm = (short*)std::malloc(mono.size() * sizeof(short));
    if (!pcm) return Sound{};
    for (size_t i = 0; i < mono.size(); ++i) {
        float s = tanhf(mono[i]); // smooth soft clip
        int v = (int)(s * 32000.0f);
        if (v < -32767) v = -32767;
        if (v > 32767) v = 32767;
        pcm[i] = (short)v;
    }
    w.data = pcm;
    Sound snd = LoadSoundFromWave(w);
    std::free(pcm);
    return snd;
}

static float PluckedHarmonics(float t, float freq, float decay) {
    if (t < 0.0f) return 0.0f;
    float atk = fminf(1.0f, t / 0.004f);
    float e1 = expf(-t * decay);
    float e2 = expf(-t * decay * 1.9f);
    float e3 = expf(-t * decay * 3.1f);
    return atk * (0.68f * sinf(TWO_PI * freq * t) * e1 +
                  0.24f * sinf(TWO_PI * freq * 2.0f * t) * e2 +
                  0.08f * sinf(TWO_PI * freq * 3.0f * t) * e3);
}

static void RegisterSfxSound(SfxId id, Sound base) {
    if (base.frameCount == 0) return;
    g_sfx[id].base = base;
    for (int k = 0; k < SFX_POOL_SIZE; ++k) {
        g_sfx[id].aliases[k] = LoadSoundAlias(base);
    }
    g_sfx[id].loaded = true;
}

static void LoadExternalSfxBank() {
    for (int i = 0; i < SFX_COUNT; ++i) {
        if (!kSfxFilePaths[i]) continue;
        std::string resolved = ResolveModdedAssetPath(kSfxFilePaths[i]);
        if (FileExists(resolved.c_str())) {
            Sound s = LoadSound(resolved.c_str());
            if (s.frameCount > 0) {
                RegisterSfxSound((SfxId)i, s);
            }
        }
    }
}

static void SynthesizeMissingSfxBank() {
    auto registerSfx = [&](SfxId id, const std::vector<float>& buf) {
        if (g_sfx[id].loaded) return;
        RegisterSfxSound(id, BuildSoundFromSamples(buf));
    };

    const float sr = (float)AUDIO_SAMPLE_RATE;

    // 1. SFX_UI_CLICK — crisp damped wooden/brass click
    {
        int n = (int)(0.045f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float env = expf(-t * 95.0f);
            b[i] = env * (0.45f * sinf(TWO_PI * 780.0f * t) + 0.25f * sinf(TWO_PI * 1680.0f * t) + 0.14f * AudioRandSigned());
        }
        registerSfx(SFX_UI_CLICK, b);
    }

    // 2. SFX_UI_PANEL — soft parchment rustle + quiet latch
    {
        int n = (int)(0.095f * sr);
        std::vector<float> b(n, 0.0f);
        float lp = 0.0f;
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            lp += (AudioRandSigned() - lp) * 0.16f;
            float env = sinf(fminf(1.0f, t / 0.095f) * 3.14159f) * expf(-t * 16.0f);
            b[i] = env * (lp * 0.55f + 0.18f * sinf(TWO_PI * 420.0f * t));
        }
        registerSfx(SFX_UI_PANEL, b);
    }

    // 3. SFX_GOLD — gleaming dual medieval coin clink
    {
        int n = (int)(0.26f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float c1 = PluckedHarmonics(t, 2637.0f, 17.0f) * 0.55f + PluckedHarmonics(t, 3951.0f, 22.0f) * 0.28f;
            float c2 = PluckedHarmonics(t - 0.055f, 3136.0f, 15.0f) * 0.60f + PluckedHarmonics(t - 0.055f, 4698.0f, 20.0f) * 0.25f;
            b[i] = (c1 + c2) * 0.72f;
        }
        registerSfx(SFX_GOLD, b);
    }

    // 4. SFX_BUILD — heavy timber placement thud + double hammer tap
    {
        int n = (int)(0.34f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float fThud = 128.0f * expf(-t * 18.0f) + 52.0f;
            float thud = sinf(TWO_PI * fThud * t) * expf(-t * 22.0f) * 0.70f;
            float tap1 = PluckedHarmonics(t - 0.075f, 680.0f, 42.0f) * 0.45f;
            float tap2 = PluckedHarmonics(t - 0.165f, 760.0f, 40.0f) * 0.50f;
            b[i] = thud + tap1 + tap2;
        }
        registerSfx(SFX_BUILD, b);
    }

    // 5. SFX_DEMOLISH — timber crunch & low settle
    {
        int n = (int)(0.24f * sr);
        std::vector<float> b(n, 0.0f);
        float lp = 0.0f;
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            lp += (AudioRandSigned() - lp) * 0.22f;
            float env = expf(-t * 14.0f);
            b[i] = env * (lp * 0.75f + 0.35f * sinf(TWO_PI * (90.0f - t * 140.0f) * t));
        }
        registerSfx(SFX_DEMOLISH, b);
    }

    // 6. SFX_SWORD — crisp steel slash whoosh + metallic edge shimmer
    {
        int n = (int)(0.18f * sr);
        std::vector<float> b(n, 0.0f);
        float bp = 0.0f;
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            bp += (AudioRandSigned() - bp) * 0.32f;
            float whoosh = bp * sinf(fminf(1.0f, t / 0.14f) * 3.14159f) * 0.58f;
            float ring = (sinf(TWO_PI * 1740.0f * t) * 0.22f + sinf(TWO_PI * 2610.0f * t) * 0.16f) * expf(-t * 26.0f);
            b[i] = whoosh + ring;
        }
        registerSfx(SFX_SWORD, b);
    }

    // 7. SFX_BOW — taut bowstring twang + arrow zip
    {
        int n = (int)(0.16f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float f = 185.0f + 160.0f * expf(-t * 28.0f);
            float twang = sinf(TWO_PI * f * t) * expf(-t * 24.0f) * 0.62f;
            float zip = AudioRandSigned() * expf(-fabsf(t - 0.03f) * 55.0f) * 0.30f;
            b[i] = twang + zip;
        }
        registerSfx(SFX_BOW, b);
    }

    // 8. SFX_MAGIC — shimmering arcane crystal chord surge
    {
        int n = (int)(0.34f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float vib = 1.0f + 0.012f * sinf(TWO_PI * 11.0f * t);
            float env = fminf(1.0f, t / 0.025f) * expf(-t * 8.5f);
            float s = sinf(TWO_PI * 659.25f * vib * t) * 0.42f +
                      sinf(TWO_PI * 987.77f * vib * t) * 0.34f +
                      sinf(TWO_PI * 1480.0f * vib * t) * 0.24f;
            b[i] = env * s * 0.85f;
        }
        registerSfx(SFX_MAGIC, b);
    }

    // 9. SFX_HEAL — radiant golden sanctuary bell chord
    {
        int n = (int)(0.48f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float c = PluckedHarmonics(t, 587.33f, 5.5f) * 0.45f +
                      PluckedHarmonics(t - 0.04f, 880.0f, 6.0f) * 0.40f +
                      PluckedHarmonics(t - 0.08f, 1174.66f, 6.5f) * 0.35f;
            b[i] = c * 0.80f;
        }
        registerSfx(SFX_HEAL, b);
    }

    // 10. SFX_HIT — punchy damped impact thud
    {
        int n = (int)(0.13f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float f = 148.0f * expf(-t * 32.0f) + 46.0f;
            b[i] = (sinf(TWO_PI * f * t) * 0.72f + AudioRandSigned() * expf(-t * 60.0f) * 0.38f) * expf(-t * 24.0f);
        }
        registerSfx(SFX_HIT, b);
    }

    // 11. SFX_KILL — dramatic enemy defeat thump + sparkling drop chime
    {
        int n = (int)(0.30f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float drop = sinf(TWO_PI * (120.0f * expf(-t * 14.0f) + 38.0f) * t) * expf(-t * 11.0f) * 0.62f;
            float chime = PluckedHarmonics(t - 0.06f, 1318.5f, 13.0f) * 0.32f;
            b[i] = drop + chime;
        }
        registerSfx(SFX_KILL, b);
    }

    // 12. SFX_WORK_SMITH — bright resonant anvil hammer tink-clang
    {
        int n = (int)(0.26f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float anvil = (sinf(TWO_PI * 1920.0f * t) * 0.45f +
                           sinf(TWO_PI * 2890.0f * t) * 0.32f +
                           sinf(TWO_PI * 4320.0f * t) * 0.20f) * expf(-t * 18.0f);
            float strike = AudioRandSigned() * expf(-t * 120.0f) * 0.35f;
            b[i] = (anvil + strike) * 0.68f;
        }
        registerSfx(SFX_WORK_SMITH, b);
    }

    // 13. SFX_WORK_CHOP — crisp woody axe thwack
    {
        int n = (int)(0.12f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float f = 220.0f * expf(-t * 36.0f) + 84.0f;
            b[i] = (sinf(TWO_PI * f * t) * 0.62f + AudioRandSigned() * expf(-t * 80.0f) * 0.42f) * expf(-t * 28.0f);
        }
        registerSfx(SFX_WORK_CHOP, b);
    }

    // 14. SFX_LEVELUP — triumphant ascending D-major medieval harp/bell fanfare
    {
        int n = (int)(0.78f * sr);
        std::vector<float> b(n, 0.0f);
        const float notes[4] = { 587.33f, 739.99f, 880.00f, 1174.66f }; // D5 F#5 A5 D6
        const float starts[4] = { 0.00f, 0.09f, 0.18f, 0.27f };
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += PluckedHarmonics(t - starts[k], notes[k], k == 3 ? 4.0f : 7.5f) * 0.42f;
            }
            b[i] = sum;
        }
        registerSfx(SFX_LEVELUP, b);
    }

    // 15. SFX_WARHORN — deep resonant frontier brass war horn blast
    {
        int n = (int)(0.95f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float env = fminf(1.0f, t / 0.14f) * (t < 0.65f ? 1.0f : fmaxf(0.0f, 1.0f - (t - 0.65f) / 0.30f));
            float f0 = 146.83f * (1.0f - 0.015f * expf(-t * 9.0f)); // D3 heroic brass
            float brass = 0.48f * sinf(TWO_PI * f0 * t) +
                          0.30f * sinf(TWO_PI * f0 * 2.0f * t) +
                          0.16f * sinf(TWO_PI * f0 * 3.0f * t) +
                          0.12f * sinf(TWO_PI * (f0 * 1.498f) * t); // warm fifth overtone
            b[i] = env * brass * 0.78f;
        }
        registerSfx(SFX_WARHORN, b);
    }

    // 16. SFX_CHEER — tavern mug clink + warm bright chime
    {
        int n = (int)(0.26f * sr);
        std::vector<float> b(n, 0.0f);
        for (int i = 0; i < n; ++i) {
            float t = (float)i / sr;
            float s = PluckedHarmonics(t, 1046.5f, 14.0f) * 0.42f +
                      PluckedHarmonics(t - 0.05f, 1318.5f, 12.0f) * 0.44f;
            b[i] = s;
        }
        registerSfx(SFX_CHEER, b);
    }
}

// ============================================================================
// 3-AXIS ADAPTIVE MEDIEVAL BGM REAL-TIME SYNTHESIZER (D DORIAN FOLK & WAR)
// ============================================================================
static void RefillBgmStreamChunk() {
    if (!g_bgmStreamLoaded) return;

    // 8-bar D Dorian chord progression: Dm -> C -> Bb -> Am -> Dm -> F -> C -> Dm
    static const int kChordRoot[8]  = { 50, 48, 46, 45, 50, 53, 48, 50 }; // D3 C3 Bb2 A2 D3 F3 C3 D3
    static const int kChordMid[8]   = { 53, 52, 50, 48, 53, 57, 52, 53 };
    static const int kChordFifth[8] = { 57, 55, 53, 52, 57, 60, 55, 57 };
    static const int kChordTop[8]   = { 62, 60, 58, 57, 62, 65, 60, 62 };

    // Lyrical 32-step (8-bar, half-bar phrasing) medieval flute melody in D Dorian (0 = gentle rest)
    static const int kFluteNotes[32] = {
        69, 0,  72, 74,  72, 69, 67, 0,
        65, 67, 69, 0,   67, 65, 64, 0,
        69, 72, 74, 0,   76, 74, 72, 69,
        67, 69, 65, 64,  62, 0,  0,  0
    };

    const double sr = (double)AUDIO_SAMPLE_RATE;
    const double beatsPerSec = 92.0 / 60.0; // Warm 92 BPM medieval strolling tempo
    const double stepSec = 0.5 / beatsPerSec; // 8th-note grid (~0.326s)
    const double barSec = 4.0 / beatsPerSec;  // 4/4 bar (~2.609s)

    float effectiveBgm = g_muted ? 0.0f : (g_masterVol * g_bgmVol);

    for (int i = 0; i < BGM_STREAM_FRAMES; ++i) {
        // Smooth per-sample crossfade (zero zipper noise!)
        g_bgm.smoothPeace    += (g_bgm.targetPeace    - g_bgm.smoothPeace)    * 0.00018f;
        g_bgm.smoothAmbience += (g_bgm.targetAmbience - g_bgm.smoothAmbience) * 0.00018f;
        g_bgm.smoothCombat   += (g_bgm.targetCombat   - g_bgm.smoothCombat)   * 0.00028f;

        double tSec = g_bgm.sampleCursor / sr;
        g_bgm.sampleCursor += 1.0;

        int barIdx = ((int)(tSec / barSec)) % 8;
        double barLocal = fmod(tSec, barSec);
        int stepTotal = (int)(tSec / stepSec);
        int stepInBar = stepTotal % 8;
        float stepT = (float)fmod(tSec, stepSec);

        // --- LAYER 1: PEACETIME LUTE / CELTIC HARP ARPEGGIO + WOODEN RECORDER FLUTE ---
        int arpMidi = kChordRoot[barIdx];
        if (stepInBar == 1 || stepInBar == 5) arpMidi = kChordFifth[barIdx];
        else if (stepInBar == 2 || stepInBar == 6) arpMidi = kChordMid[barIdx] + 12;
        else if (stepInBar == 3) arpMidi = kChordTop[barIdx];
        else if (stepInBar == 4) arpMidi = kChordRoot[barIdx] + 12;
        else if (stepInBar == 7) arpMidi = kChordFifth[barIdx] + 12;

        float luteNote = PluckedHarmonics(stepT, MidiToFreq((float)arpMidi), 4.6f) * 0.19f;
        float bassLute = PluckedHarmonics((float)barLocal, MidiToFreq((float)(kChordRoot[barIdx] - 12)), 1.6f) * 0.16f;

        // Lyrical Flute (quarter-note steps across 8 bars, resting softly on zeros)
        int fluteStep = (stepTotal / 2) % 32;
        float fluteT = (float)fmod(tSec, stepSec * 2.0);
        float fluteSig = 0.0f;
        int fMidi = kFluteNotes[fluteStep];
        if (fMidi > 0) {
            float fFreq = MidiToFreq((float)fMidi) * (1.0f + 0.0045f * sinf(TWO_PI * 5.2f * (float)tSec));
            float fDur = (float)(stepSec * 1.85);
            float fEnv = fminf(1.0f, fluteT / 0.065f) * fmaxf(0.0f, 1.0f - fmaxf(0.0f, fluteT - fDur * 0.55f) / (fDur * 0.45f));
            fluteSig = fEnv * (0.78f * sinf(TWO_PI * fFreq * fluteT) + 0.16f * sinf(TWO_PI * fFreq * 2.0f * fluteT)) * 0.14f;
        }
        float peaceDuck = 1.0f - 0.35f * g_bgm.smoothAmbience - 0.65f * g_bgm.smoothCombat;
        float peaceL = (luteNote * 0.85f + bassLute + fluteSig * 1.05f) * g_bgm.smoothPeace * fmaxf(0.15f, peaceDuck);
        float peaceR = (luteNote * 1.12f + bassLute + fluteSig * 0.92f) * g_bgm.smoothPeace * fmaxf(0.15f, peaceDuck);

        // --- LAYER 2: WINTER / NIGHT CELLO DRONE + GENTLE WIND + HEARTH CRACKLE ---
        float celloFreq1 = MidiToFreq((float)(kChordRoot[barIdx] - 12));
        float celloFreq2 = MidiToFreq((float)(kChordFifth[barIdx] - 12));
        float breath = 0.78f + 0.22f * sinf(TWO_PI * 0.18f * (float)tSec);
        float cello = (0.55f * sinf(TWO_PI * celloFreq1 * (float)tSec) +
                       0.24f * sinf(TWO_PI * celloFreq1 * 2.0f * (float)tSec) +
                       0.28f * sinf(TWO_PI * celloFreq2 * (float)tSec)) * 0.16f * breath;
        // Soft silky low-pass wind breeze
        g_bgm.windLp += (AudioRandSigned() - g_bgm.windLp) * 0.015f;
        float windMod = 0.45f + 0.55f * sinf(TWO_PI * 0.11f * (float)tSec + 1.2f);
        float windSig = g_bgm.windLp * 0.11f * windMod;
        // Occasional gentle cozy fireplace crackle pop
        if (AudioRand01() < 0.00018f) g_bgm.crackleEnv = 0.22f;
        float crackle = AudioRandSigned() * g_bgm.crackleEnv;
        g_bgm.crackleEnv *= 0.985f;

        float ambL = (cello + windSig * 0.90f + crackle * 0.70f) * g_bgm.smoothAmbience;
        float ambR = (cello + windSig * 1.10f + crackle * 0.40f) * g_bgm.smoothAmbience;

        // --- LAYER 3: COMBAT / INVASION WAR DRUMS + FRONTIER BRASS HORNS ---
        float combatSigL = 0.0f;
        float combatSigR = 0.0f;
        if (g_bgm.smoothCombat > 0.004f) {
            // Driving war drum pattern on 8th-note steps: 0(BOOM), 2(boom), 4(BOOM), 6(tap), 7(tap)
            float drum = 0.0f;
            if (stepInBar == 0 || stepInBar == 4) {
                float df = 96.0f * expf(-stepT * 20.0f) + 46.0f;
                drum = sinf(TWO_PI * df * stepT) * expf(-stepT * 11.0f) * 0.36f;
            } else if (stepInBar == 2 || stepInBar == 6 || stepInBar == 7) {
                float df = 135.0f * expf(-stepT * 26.0f) + 64.0f;
                drum = sinf(TWO_PI * df * stepT) * expf(-stepT * 18.0f) * 0.22f;
            }
            // Solemn brass horn fifth chord sustaining per bar
            float hFreq = MidiToFreq((float)kChordRoot[barIdx]);
            float hEnv = fminf(1.0f, (float)barLocal / 0.18f) * fmaxf(0.25f, 1.0f - (float)(barLocal / barSec) * 0.45f);
            float horn = hEnv * (0.45f * sinf(TWO_PI * hFreq * (float)tSec) +
                                 0.26f * sinf(TWO_PI * hFreq * 2.0f * (float)tSec) +
                                 0.14f * sinf(TWO_PI * hFreq * 1.498f * (float)tSec)) * 0.16f;
            // Urgent low staccato string ostinato
            float ost = PluckedHarmonics(stepT, MidiToFreq((float)(kChordRoot[barIdx] - 12)), 9.5f) * 0.14f;
            combatSigL = (drum + horn * 0.92f + ost * 1.05f) * g_bgm.smoothCombat;
            combatSigR = (drum + horn * 1.08f + ost * 0.95f) * g_bgm.smoothCombat;
        }

        // Gentle warm master polish filter + stereo soft clipper (SetMasterVolume already applies g_masterVol)
        float bgmGain = g_muted ? 0.0f : g_bgmVol;
        float rawL = (peaceL + ambL + combatSigL) * bgmGain;
        float rawR = (peaceR + ambR + combatSigR) * bgmGain;
        (void)effectiveBgm;
        g_bgm.warmLpL += (rawL - g_bgm.warmLpL) * 0.42f;
        g_bgm.warmLpR += (rawR - g_bgm.warmLpR) * 0.42f;

        float outL = tanhf(g_bgm.warmLpL);
        float outR = tanhf(g_bgm.warmLpR);
        g_bgm.pcmBuf[i * 2]     = (short)(outL * 30000.0f);
        g_bgm.pcmBuf[i * 2 + 1] = (short)(outR * 30000.0f);
    }

    UpdateAudioStream(g_bgmStream, g_bgm.pcmBuf, BGM_STREAM_FRAMES);
}

static void LoadExternalBgmTracks() {
    g_externalBgmReady = false;
    for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
        g_bgmTracks[i] = BgmStreamTrack{};
        if (!kBgmTrackPaths[i]) continue;
        std::string resolved = ResolveModdedAssetPath(kBgmTrackPaths[i]);
        if (FileExists(resolved.c_str())) {
            Music m = LoadMusicStream(resolved.c_str());
            if (m.ctxData != nullptr && m.frameCount > 0) {
                m.looping = true;
                g_bgmTracks[i].music = m;
                g_bgmTracks[i].loaded = true;
                g_externalBgmReady = true;
            }
        }
    }
}

static int ResolveTargetBgmTrack(const GameState& gs, bool isTitleScreen, bool isNight, bool isWinterOrStorm) {
    int desired = BGM_TRACK_ORIGINAL;
    if (g_bgmMode == BGM_MODE_ORIGINAL_ARRANGED) desired = BGM_TRACK_ORIGINAL;
    else if (g_bgmMode == BGM_MODE_DAY)          desired = BGM_TRACK_DAY;
    else if (g_bgmMode == BGM_MODE_NIGHT)        desired = BGM_TRACK_NIGHT;
    else if (g_bgmMode == BGM_MODE_COMBAT)       desired = BGM_TRACK_COMBAT;
    else {
        // Automatic 4-Track Adaptive Selection
        bool inCombat = gs.invasionActive || (g_bgm.combatHoldTimer > 0.0f);
        if (isTitleScreen) {
            desired = BGM_TRACK_ORIGINAL;
        } else if (inCombat) {
            desired = BGM_TRACK_COMBAT;
        } else if (isNight || isWinterOrStorm) {
            desired = BGM_TRACK_NIGHT;
        } else {
            // Peacetime Daytime: alternate seamlessly between Gemini Village (odd days) & User's DONG AH RI 3 Arranged (even days)
            desired = ((gs.totalDaysElapsed % 2) == 0) ? BGM_TRACK_ORIGINAL : BGM_TRACK_DAY;
        }
    }
    if (g_bgmTracks[desired].loaded) return desired;
    // Fallback to any loaded track if one file is missing
    for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
        if (g_bgmTracks[i].loaded) return i;
    }
    return BGM_TRACK_ORIGINAL;
}

static void UpdateExternalBgmStreams(int targetIdx, float dt) {
    g_activeTrackIdx = targetIdx;
    for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
        BgmStreamTrack& tr = g_bgmTracks[i];
        if (!tr.loaded) continue;

        float targetW = (i == targetIdx) ? 1.0f : 0.0f;
        float fadeSec = (i == BGM_TRACK_COMBAT && targetW > tr.weight) ? 0.85f : 2.1f;
        float step = dt / fadeSec;
        if (tr.weight < targetW) tr.weight = fminf(targetW, tr.weight + step);
        else if (tr.weight > targetW) tr.weight = fmaxf(targetW, tr.weight - step);

        if (tr.weight > 0.002f) {
            if (!tr.playing) {
                if (!tr.startedOnce) {
                    PlayMusicStream(tr.music);
                    tr.startedOnce = true;
                } else {
                    if (i == BGM_TRACK_COMBAT && tr.silentTimer > 15.0f) {
                        SeekMusicStream(tr.music, 0.0f);
                    }
                    ResumeMusicStream(tr.music);
                }
                tr.playing = true;
            }
            tr.silentTimer = 0.0f;
            float eqPower = sinf(tr.weight * HALF_PI);
            float vol = g_muted ? 0.0f : (eqPower * g_bgmVol * kBgmTrackTrim[i]);
            SetMusicVolume(tr.music, fmaxf(0.0f, fminf(1.0f, vol)));
            UpdateMusicStream(tr.music);
        } else {
            if (tr.playing) {
                SetMusicVolume(tr.music, 0.0f);
                PauseMusicStream(tr.music);
                tr.playing = false;
            }
            tr.silentTimer += dt;
        }
    }
}

// ============================================================================
// PUBLIC API
// ============================================================================
void InitAudioSystem() {
    if (g_audioReady) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;

    g_audioReady = true;
    SetMasterVolume(g_muted ? 0.0f : g_masterVol);
    LoadExternalSfxBank();
    SynthesizeMissingSfxBank();
    LoadExternalBgmTracks();

    if (g_externalBgmReady) {
        int startIdx = g_bgmTracks[BGM_TRACK_ORIGINAL].loaded ? BGM_TRACK_ORIGINAL : 0;
        for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
            if (g_bgmTracks[i].loaded) { startIdx = (g_bgmTracks[BGM_TRACK_ORIGINAL].loaded ? BGM_TRACK_ORIGINAL : i); break; }
        }
        g_bgmTracks[startIdx].weight = 0.25f;
        g_activeTrackIdx = startIdx;
        UpdateExternalBgmStreams(startIdx, 0.016f);
    } else {
        // Fallback procedural D-Dorian BGM stream when external audio files are absent
        SetAudioStreamBufferSizeDefault(BGM_STREAM_FRAMES);
        g_bgmStream = LoadAudioStream(AUDIO_SAMPLE_RATE, 16, 2);
        if (g_bgmStream.buffer != nullptr) {
            g_bgmStreamLoaded = true;
            SetAudioStreamVolume(g_bgmStream, 1.0f);
            PlayAudioStream(g_bgmStream);
            RefillBgmStreamChunk();
        }
    }
}

void ShutdownAudioSystem() {
    if (!g_audioReady) return;
    for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
        if (g_bgmTracks[i].loaded) {
            StopMusicStream(g_bgmTracks[i].music);
            UnloadMusicStream(g_bgmTracks[i].music);
            g_bgmTracks[i].loaded = false;
            g_bgmTracks[i].playing = false;
            g_bgmTracks[i].startedOnce = false;
        }
    }
    g_externalBgmReady = false;
    if (g_bgmStreamLoaded) {
        UnloadAudioStream(g_bgmStream);
        g_bgmStreamLoaded = false;
    }
    for (int i = 0; i < SFX_COUNT; ++i) {
        if (g_sfx[i].loaded) {
            for (int k = 0; k < SFX_POOL_SIZE; ++k) {
                UnloadSoundAlias(g_sfx[i].aliases[k]);
            }
            UnloadSound(g_sfx[i].base);
            g_sfx[i].loaded = false;
        }
    }
    CloseAudioDevice();
    g_audioReady = false;
}

void ReloadAudioSystem() {
    if (!g_audioReady) return;
    int prevTrack = g_activeTrackIdx;
    for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
        if (g_bgmTracks[i].loaded) {
            StopMusicStream(g_bgmTracks[i].music);
            UnloadMusicStream(g_bgmTracks[i].music);
            g_bgmTracks[i] = BgmStreamTrack{};
        }
    }
    g_externalBgmReady = false;
    if (g_bgmStreamLoaded) {
        UnloadAudioStream(g_bgmStream);
        g_bgmStreamLoaded = false;
    }
    for (int i = 0; i < SFX_COUNT; ++i) {
        if (g_sfx[i].loaded) {
            for (int k = 0; k < SFX_POOL_SIZE; ++k) {
                UnloadSoundAlias(g_sfx[i].aliases[k]);
            }
            UnloadSound(g_sfx[i].base);
            g_sfx[i] = SfxBankEntry{};
        }
    }
    LoadExternalSfxBank();
    SynthesizeMissingSfxBank();
    LoadExternalBgmTracks();
    if (g_externalBgmReady) {
        int startIdx = (prevTrack >= 0 && prevTrack < BGM_TRACK_COUNT && g_bgmTracks[prevTrack].loaded)
            ? prevTrack : BGM_TRACK_ORIGINAL;
        if (!g_bgmTracks[startIdx].loaded) {
            for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
                if (g_bgmTracks[i].loaded) { startIdx = i; break; }
            }
        }
        g_bgmTracks[startIdx].weight = 0.25f;
        g_activeTrackIdx = startIdx;
        UpdateExternalBgmStreams(startIdx, 0.016f);
    } else {
        SetAudioStreamBufferSizeDefault(BGM_STREAM_FRAMES);
        g_bgmStream = LoadAudioStream(AUDIO_SAMPLE_RATE, 16, 2);
        if (g_bgmStream.buffer != nullptr) {
            g_bgmStreamLoaded = true;
            SetAudioStreamVolume(g_bgmStream, 1.0f);
            PlayAudioStream(g_bgmStream);
            RefillBgmStreamChunk();
        }
    }
}

bool IsAudioSystemActive() {
    return g_audioReady;
}

void SetAudioVolumes(float masterVol, float bgmVol, float sfxVol, bool muted) {
    g_masterVol = fmaxf(0.0f, fminf(1.0f, masterVol));
    g_bgmVol    = fmaxf(0.0f, fminf(1.0f, bgmVol));
    g_sfxVol    = fmaxf(0.0f, fminf(1.0f, sfxVol));
    g_muted     = muted;
    if (g_audioReady) {
        SetMasterVolume(g_muted ? 0.0f : g_masterVol);
        for (int i = 0; i < BGM_TRACK_COUNT; ++i) {
            if (g_bgmTracks[i].loaded && g_bgmTracks[i].playing) {
                float eqPower = sinf(g_bgmTracks[i].weight * HALF_PI);
                float vol = g_muted ? 0.0f : (eqPower * g_bgmVol * kBgmTrackTrim[i]);
                SetMusicVolume(g_bgmTracks[i].music, fmaxf(0.0f, fminf(1.0f, vol)));
            }
        }
    }
}

void GetAudioVolumes(float& outMaster, float& outBgm, float& outSfx, bool& outMuted) {
    outMaster = g_masterVol;
    outBgm    = g_bgmVol;
    outSfx    = g_sfxVol;
    outMuted  = g_muted;
}

void SetBgmMode(BgmMode mode) {
    if (mode < BGM_MODE_AUTO || mode >= BGM_MODE_COUNT) mode = BGM_MODE_AUTO;
    g_bgmMode = mode;
}

BgmMode GetBgmMode() {
    return g_bgmMode;
}

void CycleBgmMode() {
    g_bgmMode = (BgmMode)(((int)g_bgmMode + 1) % BGM_MODE_COUNT);
}

const char* GetActiveBgmTrackName(bool korean) {
    if (!g_externalBgmReady) {
        return korean ? "중세 3축 프로시저럴 BGM" : "Procedural Medieval BGM";
    }
    switch (g_activeTrackIdx) {
        case BGM_TRACK_ORIGINAL: return korean ? "The Song of Common (원곡 편곡)" : "The Song of Common (Arranged)";
        case BGM_TRACK_DAY:      return korean ? "Cobblestones and Clover (평시)" : "Cobblestones and Clover (Day)";
        case BGM_TRACK_NIGHT:    return korean ? "Beneath the Thatch (겨울·야간)" : "Beneath the Thatch (Night)";
        case BGM_TRACK_COMBAT:   return korean ? "Call to the Ramparts (전투)" : "Call to the Ramparts (Battle)";
        default:                 return korean ? "The Song of Common" : "The Song of Common";
    }
}

void NotifyCombatAudioActivity(float intensity) {
    if (!g_audioReady) return;
    g_bgm.combatHoldTimer = fmaxf(g_bgm.combatHoldTimer, 6.5f * fmaxf(0.3f, intensity));
}

void UpdateAudioSystem(const GameState& gs, const Camera2D& camera, float dt, bool isTitleScreen) {
    if (!g_audioReady) return;
    g_listenerCam = camera;

    float safeDt = fminf(dt, 0.1f);
    for (int i = 0; i < SFX_COUNT; ++i) {
        if (g_sfx[i].cooldown > 0.0f) {
            g_sfx[i].cooldown = fmaxf(0.0f, g_sfx[i].cooldown - safeDt);
        }
    }
    if (g_bgm.combatHoldTimer > 0.0f) {
        g_bgm.combatHoldTimer = fmaxf(0.0f, g_bgm.combatHoldTimer - safeDt);
    }

    // 3-Axis Adaptive Mix Targets:
    float dayDur = fmaxf(1.0f, GetConfig().sim.dayDuration);
    float gameHour = fmodf((gs.dayTimer / dayDur) * 24.0f, 24.0f);
    bool isNight = (gameHour >= 20.0f || gameHour < 5.5f);
    bool isWinterOrStorm = (gs.currentSeason == WINTER || gs.currentWeather == WEATHER_BLIZZARD ||
                            gs.currentWeather == WEATHER_RAIN || gs.currentBiome == BIOME_TUNDRA);

    if (g_externalBgmReady) {
        int targetIdx = ResolveTargetBgmTrack(gs, isTitleScreen, isNight, isWinterOrStorm);
        UpdateExternalBgmStreams(targetIdx, safeDt);
        return;
    }

    if (isTitleScreen) {
        g_bgm.targetPeace = 0.85f;
        g_bgm.targetAmbience = 0.45f;
        g_bgm.targetCombat = 0.0f;
    } else {
        g_bgm.targetPeace = 1.0f;
        g_bgm.targetAmbience = (isNight ? 0.65f : 0.0f) + (isWinterOrStorm ? 0.50f : 0.0f);
        if (g_bgm.targetAmbience > 1.0f) g_bgm.targetAmbience = 1.0f;
        bool inCombat = gs.invasionActive || (g_bgm.combatHoldTimer > 0.0f);
        g_bgm.targetCombat = gs.invasionActive ? 1.0f : (inCombat ? 0.72f : 0.0f);
    }

    // Snapshot Fog of War visibility so world SFX in hidden fog never leaks enemy positions
    g_audioFogEnabled = (!isTitleScreen && gs.fogEnabled);
    if (g_audioFogEnabled) {
        std::memcpy(g_audioFog, gs.fogGrid, sizeof(g_audioFog));
    }

    if (g_bgmStreamLoaded && IsAudioStreamProcessed(g_bgmStream)) {
        RefillBgmStreamChunk();
    }
}

void PlayUiSfx(SfxId id, float volumeScale) {
    if (!g_audioReady || g_muted || id < 0 || id >= SFX_COUNT) return;
    SfxBankEntry& e = g_sfx[id];
    if (!e.loaded || e.cooldown > 0.0f) return;

    float vol = g_sfxVol * fmaxf(0.0f, fminf(1.5f, volumeScale));
    if (vol <= 0.01f) return;

    e.cooldown = 0.06f;
    Sound& s = e.aliases[e.nextAlias];
    e.nextAlias = (e.nextAlias + 1) % SFX_POOL_SIZE;
    SetSoundVolume(s, fminf(1.0f, vol));
    SetSoundPitch(s, 0.96f + AudioRand01() * 0.08f);
    SetSoundPan(s, 0.0f); // Raylib 6.0 center = 0.0f
    PlaySound(s);
}

void PlayWorldSfx(SfxId id, Vector2 gridPos, float volumeScale) {
    if (!g_audioReady || g_muted || id < 0 || id >= SFX_COUNT) return;
    if (g_audioFogEnabled) {
        int gx = ClampGridCoord((int)floorf(gridPos.x + 0.5f));
        int gy = ClampGridCoord((int)floorf(gridPos.y + 0.5f));
        if (g_audioFog[gy][gx] < 2) return;
    }
    SfxBankEntry& e = g_sfx[id];
    if (!e.loaded || e.cooldown > 0.0f) return;

    Vector2 wp = GetIsometricPos(gridPos.x, gridPos.y);
    float dx = wp.x - g_listenerCam.target.x;
    float dy = wp.y - g_listenerCam.target.y;
    float dist = sqrtf(dx * dx + dy * dy);

    // Distance attenuation + zoom-level intimacy mixing (louder when zoomed in, gentle ambient when zoomed out)
    float maxHearingDist = 920.0f / fmaxf(0.45f, g_listenerCam.zoom);
    float distFactor = fmaxf(0.0f, 1.0f - (dist / maxHearingDist));
    distFactor = distFactor * distFactor;
    if (distFactor < 0.04f) return;

    float zoomMix = fmaxf(0.55f, fminf(1.15f, 0.55f + g_listenerCam.zoom * 0.45f));
    float vol = g_sfxVol * volumeScale * distFactor * zoomMix;
    if (vol <= 0.015f) return;

    // Raylib 6.0 Stereo Pan (-1.0 left .. 0.0 center .. +1.0 right)
    float halfSpan = fmaxf(200.0f, (float)GetViewW() * 0.55f / fmaxf(0.4f, g_listenerCam.zoom));
    float pan = fmaxf(-0.82f, fminf(0.82f, dx / halfSpan));

    e.cooldown = 0.08f; // Anti-clipping 80ms cooldown per SFX channel
    Sound& s = e.aliases[e.nextAlias];
    e.nextAlias = (e.nextAlias + 1) % SFX_POOL_SIZE;
    SetSoundVolume(s, fminf(1.0f, vol));
    SetSoundPitch(s, 0.94f + AudioRand01() * 0.12f);
    SetSoundPan(s, pan);
    PlaySound(s);
}
