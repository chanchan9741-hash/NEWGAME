#include "vfx.h"
#include "utils.h"
#include <algorithm>
#include <cmath>

static const int MAX_WORLD_PARTICLES = 320;
static const int MAX_WORLD_SLASHES = 48;
static float s_cameraShake = 0.0f;
static Vector2 s_cameraShakeOffset = { 0.0f, 0.0f };

// Private VFX PRNG so cosmetic sparks/smoke/dust NEVER perturb simulation GetRandomValue() determinism!
static unsigned int s_vfxRngState = 0x5A17C0DEu;
static int VfxRand(int lo, int hi) {
    s_vfxRngState = s_vfxRngState * 1664525u + 1013904223u;
    unsigned int span = (unsigned int)(hi - lo + 1);
    return lo + (int)((s_vfxRngState >> 8) % span);
}

int ComputeIsoFacing4(float dx, float dy, int fallbackDir) {
    if (fabsf(dx) < 0.001f && fabsf(dy) < 0.001f) return fallbackDir;
    // Screen projection: sx = (dx - dy), sy = (dx + dy)
    float sx = dx - dy;
    float sy = dx + dy;
    if (sy >= 0.0f) {
        return (sx >= 0.0f) ? 0 : 1; // 0=SE (front-right), 1=SW (front-left)
    } else {
        return (sx >= 0.0f) ? 2 : 3; // 2=NE (back-right),  3=NW (back-left)
    }
}

void TriggerNpcAttackAnim(NPC& npc, Vector2 targetGrid, int animKind, float duration) {
    npc.facingDir = ComputeIsoFacing4(targetGrid.x - npc.gridPos.x, targetGrid.y - npc.gridPos.y, npc.facingDir);
    npc.attackAnimKind = animKind;
    npc.attackAnimTimer = duration;
}

void TriggerNpcHitReaction(NPC& npc, Vector2 attackerGrid) {
    npc.hitFlashTimer = 0.20f;
    Vector2 aw = GetIsometricPos(attackerGrid.x, attackerGrid.y);
    Vector2 vw = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
    float dx = vw.x - aw.x;
    float dy = vw.y - aw.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > 0.01f) {
        npc.knockbackX = (dx / len) * 5.0f;
        npc.knockbackY = (dy / len) * 2.8f;
    } else {
        npc.knockbackX = -3.5f;
        npc.knockbackY = -1.5f;
    }
}

void TriggerNpcEmote(NPC& npc, int emoteKind, float duration) {
    npc.emoteKind = emoteKind;
    npc.emoteTimer = duration;
}

void TriggerMonsterAttackAnim(Monster& mon, Vector2 targetGrid, float duration) {
    mon.facingDir = ComputeIsoFacing4(targetGrid.x - mon.gridPos.x, targetGrid.y - mon.gridPos.y, mon.facingDir);
    mon.attackAnimTimer = duration;
}

void TriggerMonsterHitReaction(Monster& mon, Vector2 attackerGrid) {
    mon.hitFlashTimer = 0.18f;
    Vector2 aw = GetIsometricPos(attackerGrid.x, attackerGrid.y);
    Vector2 vw = GetIsometricPos(mon.gridPos.x, mon.gridPos.y);
    float dx = vw.x - aw.x;
    float dy = vw.y - aw.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > 0.01f) {
        mon.knockbackX = (dx / len) * 5.5f;
        mon.knockbackY = (dy / len) * 3.0f;
    }
}

static void PushParticle(GameState& gs, const WorldParticle& p) {
    if ((int)gs.particles.size() >= MAX_WORLD_PARTICLES) return;
    gs.particles.push_back(p);
}

void SpawnCombatSlash(GameState& gs, Vector2 attackerGrid, Vector2 targetGrid, Color color, float radius) {
    if ((int)gs.slashes.size() >= MAX_WORLD_SLASHES) return;
    Vector2 aw = GetIsometricPos(attackerGrid.x, attackerGrid.y);
    Vector2 tw = GetIsometricPos(targetGrid.x, targetGrid.y);
    Vector2 mid = { (aw.x + tw.x) * 0.5f, (aw.y + tw.y) * 0.5f - 16.0f };
    float ang = atan2f(tw.y - aw.y, tw.x - aw.x) * (180.0f / 3.14159265f);
    SlashVfx s;
    s.worldPos = mid;
    s.angleDeg = ang;
    s.timer = 0.0f;
    s.duration = 0.22f;
    s.radius = radius;
    s.color = color;
    s.flipX = (tw.x < aw.x);
    gs.slashes.push_back(s);
}

void SpawnImpactSparks(GameState& gs, Vector2 gridPos, Color color, int count, int kind) {
    Vector2 wp = GetIsometricPos(gridPos.x, gridPos.y);
    wp.y -= 15.0f;
    for (int i = 0; i < count; ++i) {
        float ang = ((float)VfxRand(0, 359)) * (3.14159265f / 180.0f);
        float spd = (float)VfxRand(22, 68);
        WorldParticle p;
        p.worldPos = Vector2{ wp.x + (float)VfxRand(-4, 4), wp.y + (float)VfxRand(-4, 4) };
        p.vel = Vector2{ cosf(ang) * spd, sinf(ang) * spd - 18.0f };
        p.timer = 0.0f;
        p.maxTimer = (float)VfxRand(24, 48) / 100.0f;
        p.size = (float)VfxRand(2, 4);
        p.color = color;
        p.kind = kind;
        PushParticle(gs, p);
    }
}

void SpawnLevelUpBurst(GameState& gs, Vector2 gridPos) {
    Vector2 wp = GetIsometricPos(gridPos.x, gridPos.y);
    for (int i = 0; i < 16; ++i) {
        float ang = ((float)i / 16.0f) * 6.283185f;
        WorldParticle p;
        p.worldPos = Vector2{ wp.x + cosf(ang) * 10.0f, wp.y - 4.0f + sinf(ang) * 4.0f };
        p.vel = Vector2{ cosf(ang) * 16.0f, -(float)VfxRand(36, 72) };
        p.timer = 0.0f;
        p.maxTimer = (float)VfxRand(65, 115) / 100.0f;
        p.size = (float)VfxRand(3, 5);
        p.color = (i % 2 == 0) ? COLOR_GOLD : Color{ 255, 245, 195, 255 };
        p.kind = 2;
        PushParticle(gs, p);
    }
}

void SpawnWorkParticles(GameState& gs, Vector2 gridPos, int workType) {
    Vector2 wp = GetIsometricPos(gridPos.x, gridPos.y);
    wp.y -= 14.0f;
    Color c = (workType == 3) ? Color{ 255, 185, 62, 255 }
            : ((workType == 2) ? Color{ 196, 146, 86, 255 } : Color{ 232, 198, 92, 255 });
    int cnt = (workType == 3) ? 5 : 3;
    for (int i = 0; i < cnt; ++i) {
        WorldParticle p;
        p.worldPos = Vector2{ wp.x + (float)VfxRand(-5, 5), wp.y + (float)VfxRand(-3, 3) };
        p.vel = Vector2{ (float)VfxRand(-28, 28), -(float)VfxRand(22, 54) };
        p.timer = 0.0f;
        p.maxTimer = (float)VfxRand(30, 58) / 100.0f;
        p.size = (workType == 3) ? 2.5f : 3.0f;
        p.color = c;
        p.kind = 1;
        PushParticle(gs, p);
    }
}

void SpawnFootstepDust(GameState& gs, Vector2 gridPos) {
    Vector2 wp = GetIsometricPos(gridPos.x, gridPos.y);
    WorldParticle p;
    p.worldPos = Vector2{ wp.x + (float)VfxRand(-4, 4), wp.y + (float)VfxRand(-2, 2) };
    p.vel = Vector2{ (float)VfxRand(-8, 8), -(float)VfxRand(4, 12) };
    p.timer = 0.0f;
    p.maxTimer = 0.42f;
    p.size = (float)VfxRand(2, 4);
    p.color = Color{ 182, 174, 156, 110 };
    p.kind = 0;
    PushParticle(gs, p);
}

void SpawnConstructionBurst(GameState& gs, Vector2 gridPos) {
    Vector2 wp = GetIsometricPos(gridPos.x, gridPos.y);
    for (int i = 0; i < 12; ++i) {
        float ang = ((float)i / 12.0f) * 6.283185f;
        WorldParticle p;
        p.worldPos = Vector2{ wp.x + cosf(ang) * 14.0f, wp.y + sinf(ang) * 7.0f };
        p.vel = Vector2{ cosf(ang) * (float)VfxRand(16, 36), sinf(ang) * (float)VfxRand(8, 18) - (float)VfxRand(12, 26) };
        p.timer = 0.0f;
        p.maxTimer = (float)VfxRand(35, 65) / 100.0f;
        p.size = (float)VfxRand(3, 5);
        p.color = (i % 3 == 0) ? Color{ 214, 184, 122, 220 } : Color{ 196, 176, 146, 165 };
        p.kind = (i % 2 == 0) ? 0 : 1;
        PushParticle(gs, p);
    }
}

void TriggerCameraShake(float intensity) {
    if (intensity > s_cameraShake) {
        s_cameraShake = fminf(7.0f, intensity);
    }
}

Vector2 GetCameraShakeOffset() {
    return s_cameraShakeOffset;
}

void UpdateWorldVfxAndAmbient(GameState& gs, float dt, float timeScale, bool headless) {
    // Always decay NPC & Monster ephemeral animation timers even in headless mode
    float effDt = fminf(dt, 0.08f);
    float scaledDt = effDt * fminf(timeScale, 4.0f);

    for (auto& n : gs.npcs) {
        if (n.attackAnimTimer > 0.0f) n.attackAnimTimer = fmaxf(0.0f, n.attackAnimTimer - effDt);
        if (n.hitFlashTimer > 0.0f)   n.hitFlashTimer   = fmaxf(0.0f, n.hitFlashTimer - effDt);
        if (n.emoteTimer > 0.0f)      n.emoteTimer      = fmaxf(0.0f, n.emoteTimer - effDt);
        if (n.dustTimer > 0.0f)       n.dustTimer       = fmaxf(0.0f, n.dustTimer - effDt);
        float damp = fmaxf(0.0f, 1.0f - effDt * 12.0f);
        n.knockbackX *= damp;
        n.knockbackY *= damp;
    }
    for (auto& m : gs.monsters) {
        if (m.attackAnimTimer > 0.0f) m.attackAnimTimer = fmaxf(0.0f, m.attackAnimTimer - effDt);
        if (m.hitFlashTimer > 0.0f)   m.hitFlashTimer   = fmaxf(0.0f, m.hitFlashTimer - effDt);
        float damp = fmaxf(0.0f, 1.0f - effDt * 12.0f);
        m.knockbackX *= damp;
        m.knockbackY *= damp;
    }

    if (headless) {
        s_cameraShake = 0.0f;
        s_cameraShakeOffset = Vector2{ 0.0f, 0.0f };
        gs.particles.clear();
        gs.slashes.clear();
        return;
    }

    // Damped camera screen shake update
    if (s_cameraShake > 0.05f) {
        s_cameraShakeOffset.x = ((float)VfxRand(-100, 100) / 100.0f) * s_cameraShake;
        s_cameraShakeOffset.y = ((float)VfxRand(-100, 100) / 100.0f) * s_cameraShake * 0.7f;
        s_cameraShake *= fmaxf(0.0f, 1.0f - effDt * 11.0f);
    } else {
        s_cameraShake = 0.0f;
        s_cameraShakeOffset = Vector2{ 0.0f, 0.0f };
    }

    // Update active combat slashes
    for (int i = (int)gs.slashes.size() - 1; i >= 0; --i) {
        gs.slashes[i].timer += effDt;
        if (gs.slashes[i].timer >= gs.slashes[i].duration) {
            gs.slashes.erase(gs.slashes.begin() + i);
        }
    }

    // Update active world particles
    for (int i = (int)gs.particles.size() - 1; i >= 0; --i) {
        WorldParticle& p = gs.particles[i];
        p.timer += effDt;
        if (p.timer >= p.maxTimer) {
            gs.particles.erase(gs.particles.begin() + i);
            continue;
        }
        p.worldPos.x += p.vel.x * effDt;
        p.worldPos.y += p.vel.y * effDt;
        if (p.kind == 1 || p.kind == 3) {
            p.vel.y += 110.0f * effDt; // light gravity for sparks & chips
        } else if (p.kind == 0) {
            p.vel.x += 5.0f * effDt;   // gentle breeze drift for smoke
            p.size += 3.2f * effDt;    // smoke expands softly as it rises
        }
    }

    // Ambient Living-Town Emitters (Chimney Smoke, Forge Embers, Ward Motes)
    static float s_ambientAcc = 0.0f;
    s_ambientAcc += scaledDt;
    if (s_ambientAcc >= 0.22f) {
        s_ambientAcc = 0.0f;
        for (int y = 0; y < GRID_SIZE; ++y) {
            for (int x = 0; x < GRID_SIZE; ++x) {
                const Building& b = gs.grid[y][x];
                if (b.isRuined || b.type == NONE) continue;
                if (b.type == BLACKSMITH) {
                    Vector2 wp = GetIsometricPos((float)x, (float)y);
                    // Chimney smoke puff
                    if (VfxRand(0, 100) < 62) {
                        WorldParticle sm;
                        sm.worldPos = Vector2{ wp.x + 12.0f + (float)VfxRand(-2, 2), wp.y - 68.0f };
                        sm.vel = Vector2{ (float)VfxRand(4, 11), -(float)VfxRand(14, 24) };
                        sm.maxTimer = (float)VfxRand(130, 210) / 100.0f;
                        sm.size = 3.2f;
                        sm.color = Color{ 165, 168, 178, 95 };
                        sm.kind = 0;
                        PushParticle(gs, sm);
                    }
                    // Tiny warm forge hearth ember
                    if (VfxRand(0, 100) < 42) {
                        WorldParticle em;
                        em.worldPos = Vector2{ wp.x + 18.0f + (float)VfxRand(-5, 5), wp.y - 12.0f };
                        em.vel = Vector2{ (float)VfxRand(-8, 12), -(float)VfxRand(18, 34) };
                        em.maxTimer = 0.75f;
                        em.size = 2.0f;
                        em.color = Color{ 255, 162, 48, 235 };
                        em.kind = 2;
                        PushParticle(gs, em);
                    }
                } else if (b.type == TAVERN || b.type == ADVENTURER_LODGING ||
                           (b.type == PEASANT_HUT && b.level >= 2)) {
                    if (VfxRand(0, 100) < 24) {
                        Vector2 wp = GetIsometricPos((float)x, (float)y);
                        WorldParticle sm;
                        sm.worldPos = Vector2{ wp.x + 10.0f, wp.y - 64.0f };
                        sm.vel = Vector2{ (float)VfxRand(3, 9), -(float)VfxRand(12, 20) };
                        sm.maxTimer = 1.75f;
                        sm.size = 2.8f;
                        sm.color = Color{ 190, 194, 202, 72 };
                        sm.kind = 0;
                        PushParticle(gs, sm);
                    }
                } else if (b.type == WARD_PYLON && b.wardEnabled && b.wardFuel > 0.0f) {
                    if (VfxRand(0, 100) < 48) {
                        Vector2 wp = GetIsometricPos((float)x, (float)y);
                        Color wc = (b.wardMode == WARD_THERMAL) ? COLOR_WARMTH
                                 : (b.wardMode == WARD_SNARE ? COLOR_GOLD : COLOR_DARK_CORE);
                        WorldParticle m;
                        m.worldPos = Vector2{ wp.x + (float)VfxRand(-10, 10), wp.y - 24.0f + (float)VfxRand(-8, 8) };
                        m.vel = Vector2{ (float)VfxRand(-5, 5), -(float)VfxRand(16, 28) };
                        m.maxTimer = 1.15f;
                        m.size = 2.4f;
                        m.color = wc;
                        m.kind = 2;
                        PushParticle(gs, m);
                    }
                }
            }
        }
    }
}
