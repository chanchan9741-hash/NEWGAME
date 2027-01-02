#include "audio.h"
#include "core_api.h"
#include <algorithm>
#include <vector>

namespace {
struct AudioBridgeState {
    std::vector<CoreAudioEvent> queue;
    float masterVol = 0.80f;
    float bgmVol = 0.70f;
    float sfxVol = 0.85f;
    bool muted = false;
    BgmMode bgmMode = BGM_MODE_AUTO;
    float combatIntensity = 0.0f;
};

AudioBridgeState& GetAudioBridge() {
    static AudioBridgeState s_state;
    return s_state;
}
} // namespace

void InitAudioSystem() {}
void ShutdownAudioSystem() { GetAudioBridge().queue.clear(); }
void ReloadAudioSystem() {}
bool IsAudioSystemActive() { return true; }

void SetAudioVolumes(float masterVol, float bgmVol, float sfxVol, bool muted) {
    auto& st = GetAudioBridge();
    st.masterVol = std::clamp(masterVol, 0.0f, 1.0f);
    st.bgmVol = std::clamp(bgmVol, 0.0f, 1.0f);
    st.sfxVol = std::clamp(sfxVol, 0.0f, 1.0f);
    st.muted = muted;
}

void GetAudioVolumes(float& outMaster, float& outBgm, float& outSfx, bool& outMuted) {
    const auto& st = GetAudioBridge();
    outMaster = st.masterVol;
    outBgm = st.bgmVol;
    outSfx = st.sfxVol;
    outMuted = st.muted;
}

void SetBgmMode(BgmMode mode) { GetAudioBridge().bgmMode = mode; }
BgmMode GetBgmMode() { return GetAudioBridge().bgmMode; }
void CycleBgmMode() {
    auto& st = GetAudioBridge();
    st.bgmMode = static_cast<BgmMode>((static_cast<int>(st.bgmMode) + 1) % BGM_MODE_COUNT);
}

const char* GetActiveBgmTrackName(bool korean) {
    return korean ? "DONG AH RI 3 (적응형)" : "DONG AH RI 3 (Adaptive)";
}

void UpdateAudioSystem(const GameState&, const Camera2D&, float dt, bool) {
    auto& st = GetAudioBridge();
    st.combatIntensity = std::max(0.0f, st.combatIntensity - dt * 0.16f);
}

void NotifyCombatAudioActivity(float intensity) {
    auto& st = GetAudioBridge();
    st.combatIntensity = std::max(st.combatIntensity, std::clamp(intensity, 0.0f, 1.0f));
}

void PlayUiSfx(SfxId id, float volumeScale) {
    auto& st = GetAudioBridge();
    if (st.queue.size() >= 128) return;
    CoreAudioEvent ev{};
    ev.sfxId = static_cast<int32_t>(id);
    ev.isWorld = 0;
    ev.gridX = 20.0f;
    ev.gridY = 20.0f;
    ev.volume = std::clamp(volumeScale, 0.0f, 2.0f);
    st.queue.push_back(ev);
}

void PlayWorldSfx(SfxId id, Vector2 gridPos, float volumeScale) {
    auto& st = GetAudioBridge();
    if (st.queue.size() >= 128) return;
    CoreAudioEvent ev{};
    ev.sfxId = static_cast<int32_t>(id);
    ev.isWorld = 1;
    ev.gridX = gridPos.x;
    ev.gridY = gridPos.y;
    ev.volume = std::clamp(volumeScale, 0.0f, 2.0f);
    st.queue.push_back(ev);
}

int32_t CoreAudio_DrainQueue(CoreAudioEvent* outEvents, int32_t maxCount) {
    auto& st = GetAudioBridge();
    if (!outEvents || maxCount <= 0) {
        st.queue.clear();
        return 0;
    }
    int32_t n = std::min<int32_t>(static_cast<int32_t>(st.queue.size()), maxCount);
    for (int32_t i = 0; i < n; ++i) {
        outEvents[i] = st.queue[static_cast<size_t>(i)];
    }
    st.queue.clear();
    return n;
}

float CoreAudio_GetCombatIntensity() {
    return GetAudioBridge().combatIntensity;
}

void CoreAudio_DecayCombat(float dt) {
    auto& st = GetAudioBridge();
    st.combatIntensity = std::max(0.0f, st.combatIntensity - dt * 0.16f);
}
