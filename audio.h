#ifndef AUDIO_H
#define AUDIO_H

#include "raylib.h"
#include "types.h"

enum SfxId {
    SFX_UI_CLICK = 0,
    SFX_UI_PANEL,
    SFX_GOLD,
    SFX_BUILD,
    SFX_DEMOLISH,
    SFX_SWORD,
    SFX_BOW,
    SFX_MAGIC,
    SFX_HEAL,
    SFX_HIT,
    SFX_KILL,
    SFX_WORK_SMITH,
    SFX_WORK_CHOP,
    SFX_LEVELUP,
    SFX_WARHORN,
    SFX_CHEER,
    SFX_COUNT
};

enum BgmMode {
    BGM_MODE_AUTO = 0,
    BGM_MODE_ORIGINAL_ARRANGED,
    BGM_MODE_DAY,
    BGM_MODE_NIGHT,
    BGM_MODE_COMBAT,
    BGM_MODE_COUNT
};

// Lifecycle (skipped automatically in headless --smoke-test / --balance-sim / --capture-screens)
void InitAudioSystem();
void ShutdownAudioSystem();
void ReloadAudioSystem();
bool IsAudioSystemActive();

// Volume, Mute & BGM Track Mode Controls (0.0f .. 1.0f)
void SetAudioVolumes(float masterVol, float bgmVol, float sfxVol, bool muted);
void GetAudioVolumes(float& outMaster, float& outBgm, float& outSfx, bool& outMuted);
void SetBgmMode(BgmMode mode);
BgmMode GetBgmMode();
void CycleBgmMode();
const char* GetActiveBgmTrackName(bool korean);

// Per-frame listener & 3-axis adaptive BGM stream update (Season x Time-of-Day x Combat Threat)
void UpdateAudioSystem(const GameState& gs, const Camera2D& camera, float dt, bool isTitleScreen);

// Signal active combat so battle BGM smoothly swells and lingers ~6s after combat ends
void NotifyCombatAudioActivity(float intensity = 1.0f);

// Play non-positional UI / global fanfare SFX
void PlayUiSfx(SfxId id, float volumeScale = 1.0f);

// Play 2D spatial world SFX with camera distance falloff, zoom-level mixing & stereo panning (-1..+1)
void PlayWorldSfx(SfxId id, Vector2 gridPos, float volumeScale = 1.0f);

#endif // AUDIO_H
