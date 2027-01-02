#include "military.h"
#include "audio.h"
#include "config.h"
#include "loc.h"
#include "settlement_systems.h"
#include "utils.h"
#include "vfx.h"
#include <algorithm>
#include <cmath>
#include <vector>

static void ClearCivilianFlags(NPC& npc) {
    npc.isSleeping = false;
    npc.isWorking = false;
    npc.headingToEat = false;
    npc.headingToWarm = false;
    npc.isForaging = false;
    npc.headingToTrade = false;
    npc.headingToPickItem = false;
    npc.headingToLodging = false;
    npc.headingToTavern = false;
    npc.headingToBlacksmith = false;
    npc.isRunningAway = false;
    npc.isIdle = false;
    npc.path.clear();
}

static bool IsControllableTroop(const NPC& n) {
    return n.isMilitia || n.isHiredMerc || n.isLord;
}

static float GetEffectiveMaxMorale(const GameState& gs, const NPC& n) {
    if (IsLordPassiveActive(gs) && gs.lordOrigin == LORD_KNIGHT && (n.isMilitia || n.isGuard || n.isLord)) {
        return 115.0f;
    }
    return 100.0f;
}

int FindLordNpcIndex(const GameState& gs) {
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
        if (gs.npcs[i].isLord) return (int)i;
    }
    return -1;
}

bool IsWithinLordAura(const GameState& gs, Vector2 gridPos) {
    if (!gs.lordDeployed || gs.lordWoundedDays > 0) return false;
    int lIdx = FindLordNpcIndex(gs);
    if (lIdx < 0) return false;
    float r = GetConfig().combat.lord.auraRadius;
    return GridDist(gridPos.x, gridPos.y, gs.npcs[lIdx].gridPos.x, gs.npcs[lIdx].gridPos.y) <= r;
}

bool DeployLordToField(GameState& gs) {
    if (gs.lordDeployed) return false;
    if (gs.lordWoundedDays > 0) {
        std::string err = (GetLanguage() == LANG_KO)
            ? ("영주 중상 회복 중 (" + std::to_string(gs.lordWoundedDays) + "일 남음) — 출정 불가")
            : ("Lord recovering from severe wound (" + std::to_string(gs.lordWoundedDays) + "d left)");
        ShowBanner(gs, err, COLOR_HEALTH, 2.8f);
        return false;
    }

    int thX = 22, thY = 20;
    bool foundHall = false;
    for (int y = 0; y < GRID_SIZE && !foundHall; ++y) {
        for (int x = 0; x < GRID_SIZE && !foundHall; ++x) {
            if (gs.grid[y][x].type == TOWN_HALL) { thX = x; thY = y; foundHall = true; }
        }
    }
    int sx = ClampGridCoord(thX - 1);
    int sy = ClampGridCoord(thY);

    const LordSpec& ls = GetConfig().combat.lord;
    NPC lord;
    lord.id = gs.nextNpcId++;
    lord.name = TR("영주 (주인공)", "Lord Commander");
    lord.gender = "Male";
    lord.familyName = GetLordOriginShortName(gs.lordOrigin);
    lord.familyId = 0;
    lord.isLord = true;
    lord.isSelected = true;
    lord.gridPos = Vector2{ (float)sx, (float)sy };
    lord.health = fmaxf(40.0f, fminf(ls.maxHp, gs.lordSavedHp));
    lord.hunger = 100.0f;
    lord.warmth = 100.0f;
    lord.sleep = 100.0f;
    lord.mood = 100.0f;
    lord.moveSpeed = 1.65f;
    if (gs.lordNamedTrait == 0 && gs.lordEnhanceLevel == 0 && gs.lordWeaponKills == 0) {
        gs.lordWeaponTier = (gs.lordOrigin == LORD_SCHOLAR) ? 2 : 1;
        gs.lordArmorTier = 1;
        gs.lordEnhanceLevel = (gs.lordOrigin == LORD_SMITH) ? 3 : 2;
    }
    lord.weaponTier = gs.lordWeaponTier;
    lord.armorTier = gs.lordArmorTier;
    lord.enhanceLevel = gs.lordEnhanceLevel;
    lord.enchantType = gs.lordEnchantType;
    lord.namedTrait = gs.lordNamedTrait;
    lord.namedWeaponTitle = gs.lordNamedTitle;
    lord.weaponKills = gs.lordWeaponKills;
    lord.weaponDurability = fmaxf(0.0f, fminf(100.0f, gs.lordSavedWeaponDur));
    lord.armorDurability = fmaxf(0.0f, fminf(100.0f, gs.lordSavedArmorDur));
    lord.morale = GetEffectiveMaxMorale(gs, lord);
    lord.stamina = 100.0f;
    lord.isIdle = false;
    lord.hasManualOrder = false;

    gs.npcs.push_back(lord);
    gs.lordDeployed = true;

    Vector2 pos = GetIsometricPos((float)sx, (float)sy);
    gs.floatTexts.push_back(FloatingText{ TR("영주 출정!", "Lord Deployed!"), pos, 2.5f, COLOR_GOLD });
    std::string bMsg = (GetLanguage() == LANG_KO)
        ? (std::string("영주 전장 출정 [") + GetLordOriginName(gs.lordOrigin) + "] — 반경 5타일 지휘 오라 활성")
        : (std::string("LORD DEPLOYED [") + GetLordOriginName(gs.lordOrigin) + "] — 5-tile Command Aura active");
    ShowBanner(gs, bMsg, COLOR_GOLD, 3.5f);
    UpdateOnboardingProgress(gs);
    return true;
}

bool RecallLordToHall(GameState& gs) {
    if (!gs.lordDeployed) return false;
    int lIdx = FindLordNpcIndex(gs);
    if (lIdx >= 0) {
        const NPC& lord = gs.npcs[lIdx];
        gs.lordSavedHp = fmaxf(20.0f, fminf(GetConfig().combat.lord.maxHp, lord.health));
        gs.lordSavedWeaponDur = lord.weaponDurability;
        gs.lordSavedArmorDur = lord.armorDurability;
        gs.lordWeaponTier = lord.weaponTier;
        gs.lordArmorTier = lord.armorTier;
        gs.lordEnhanceLevel = lord.enhanceLevel;
        gs.lordEnchantType = lord.enchantType;
        gs.lordNamedTrait = lord.namedTrait;
        gs.lordNamedTitle = lord.namedWeaponTitle;
        gs.lordWeaponKills = lord.weaponKills;
        gs.npcs.erase(gs.npcs.begin() + lIdx);
    }
    gs.lordDeployed = false;
    gs.lordSkillBuffTimer = 0.0f;
    gs.lordActiveBuffOrigin = -1;
    ShowBanner(gs, TR("영주 시청 귀환 — 행정 집무 복귀", "Lord recalled to Town Hall — Governance resumed"), COLOR_SURPLUS, 2.8f);
    return true;
}

bool TriggerLordCommandSkill(GameState& gs) {
    if (!gs.lordDeployed || gs.lordWoundedDays > 0) {
        ShowBanner(gs, TR("지휘 스킬은 영주가 전장에 출정한 상태에서만 발동할 수 있습니다.", "Deploy the Lord to the field to use Command Skills."), COLOR_HEALTH, 2.4f);
        return false;
    }
    if (gs.lordSkillCooldown > 0.0f) {
        std::string cdMsg = (GetLanguage() == LANG_KO)
            ? ("지휘 스킬 재사용 대기 중 (" + std::to_string((int)ceilf(gs.lordSkillCooldown)) + "초)")
            : ("Command Skill on cooldown (" + std::to_string((int)ceilf(gs.lordSkillCooldown)) + "s)");
        ShowBanner(gs, cdMsg, COLOR_TEXT_MUTED, 2.0f);
        return false;
    }
    int lIdx = FindLordNpcIndex(gs);
    if (lIdx < 0) return false;
    Vector2 lPos = gs.npcs[lIdx].gridPos;

    gs.lordSkillCooldown = GetConfig().combat.lord.skillCooldown;
    gs.lordActiveBuffOrigin = (int)gs.lordOrigin;

    if (gs.lordOrigin == LORD_KNIGHT) {
        gs.lordSkillBuffTimer = 12.0f;
        SpawnWorldEffect(gs, lPos, 6.0f, COLOR_GOLD, 0, 0.85f);
        for (auto& ally : gs.npcs) {
            if (GridDist(ally.gridPos.x, ally.gridPos.y, lPos.x, lPos.y) <= 6.0f) {
                ally.isRouting = false;
                ally.morale = fminf(GetEffectiveMaxMorale(gs, ally), ally.morale + 25.0f);
            }
        }
        // Taunt & stagger nearby monsters onto the Knight Lord
        int lordId = gs.npcs[lIdx].id;
        for (auto& mon : gs.monsters) {
            if (GridDist(mon.gridPos.x, mon.gridPos.y, lPos.x, lPos.y) <= 5.0f) {
                mon.hasTarget = true;
                mon.targetNpcId = lordId;
                mon.roamTarget = lPos;
                mon.attackTimer = -1.5f;
            }
        }
    } else if (gs.lordOrigin == LORD_SCHOLAR) {
        gs.lordSkillBuffTimer = 10.0f;
        SpawnWorldEffect(gs, lPos, 5.5f, COLOR_DARK_CORE, 0, 0.85f);
        for (auto& ally : gs.npcs) {
            if (GridDist(ally.gridPos.x, ally.gridPos.y, lPos.x, lPos.y) <= 6.0f) {
                ally.warmth = fminf(100.0f, ally.warmth + 20.0f);
                ally.hasFrostbite = false;
            }
        }
        // Runic Nova damage + slow + recharge nearby Ward Pylons (+1.0 fuel)!
        for (int mi = (int)gs.monsters.size() - 1; mi >= 0; --mi) {
            if (GridDist(gs.monsters[mi].gridPos.x, gs.monsters[mi].gridPos.y, lPos.x, lPos.y) <= 5.5f) {
                gs.monsters[mi].health -= 35.0f;
                gs.monsters[mi].attackTimer = -1.5f;
                if (gs.monsters[mi].health <= 0.0f) HandleMonsterKilled(gs, mi, gs.npcs[lIdx].id);
            }
        }
        for (int wy = 0; wy < GRID_SIZE; ++wy) {
            for (int wx = 0; wx < GRID_SIZE; ++wx) {
                if (gs.grid[wy][wx].type == WARD_PYLON && !gs.grid[wy][wx].isRuined &&
                    GridDist((float)wx, (float)wy, lPos.x, lPos.y) <= 8.0f) {
                    gs.grid[wy][wx].wardFuel += 1.0f;
                }
            }
        }
    } else if (gs.lordOrigin == LORD_CAPTAIN) {
        gs.lordSkillBuffTimer = 15.0f;
        SpawnWorldEffect(gs, lPos, 6.0f, COLOR_GOLD, 2, 0.80f);
        // Bounty Mark strongest hostile on map so patrolling adventurers & troops focus-fire it!
        int bestMonId = -1;
        float bestHp = -1.0f;
        for (const auto& mon : gs.monsters) {
            if (mon.health > bestHp) { bestHp = mon.health; bestMonId = mon.id; }
        }
        gs.bountyMarkedMonsterId = bestMonId;
    } else { // LORD_SMITH
        gs.lordSkillBuffTimer = 12.0f;
        SpawnWorldEffect(gs, lPos, 5.0f, COLOR_HUNGER, 2, 0.80f);
        for (auto& ally : gs.npcs) {
            if (GridDist(ally.gridPos.x, ally.gridPos.y, lPos.x, lPos.y) <= 5.0f) {
                if (ally.weaponTier >= 1) ally.weaponDurability = fminf(100.0f, ally.weaponDurability + 35.0f);
                if (ally.armorTier >= 1) ally.armorDurability = fminf(100.0f, ally.armorDurability + 35.0f);
            }
        }
    }

    Vector2 wp = GetIsometricPos(lPos.x, lPos.y);
    gs.floatTexts.push_back(FloatingText{ std::string("★ ") + GetLordOriginSkillName(gs.lordOrigin), wp, 3.0f, COLOR_GOLD });
    std::string sMsg = (GetLanguage() == LANG_KO)
        ? (std::string("영주 지휘 스킬 발동: ") + GetLordOriginSkillName(gs.lordOrigin) + "!")
        : (std::string("LORD COMMAND SKILL: ") + GetLordOriginSkillName(gs.lordOrigin) + "!");
    ShowBanner(gs, sMsg, COLOR_GOLD, 3.2f);
    PlayUiSfx(SFX_WARHORN, 0.90f);
    TriggerCameraShake(3.6f);
    return true;
}

FormationStats GetFormationStats(FormationType f) {
    switch (f) {
        case FORM_LINE:        return FormationStats{ 1.00f, 1.10f, 0.90f, 1.00f, false };
        case FORM_WEDGE:       return FormationStats{ 1.15f, 1.35f, 1.15f, 0.90f, false };
        case FORM_SQUARE:      return FormationStats{ 0.65f, 0.85f, 0.60f, 0.55f, true };
        case FORM_SKIRMISH:    return FormationStats{ 1.10f, 1.15f, 1.10f, 1.05f, false };
        case FORM_SHIELD_WALL: return FormationStats{ 0.45f, 0.85f, 0.55f, 0.75f, false };
        default:               return FormationStats{};
    }
}

int RallyMilitia(GameState& gs) {
    if (gs.ruleset.challenge == CHALLENGE_GUILD_ONLY) {
        ShowBanner(gs, TR("무징집 길드 도시 챌린지: 민병대 징집이 영구 비활성화되어 있습니다!",
                          "Guild-Only Challenge: Militia Rally is permanently disabled!"), COLOR_HEALTH, 3.5f);
        return 0;
    }

    // Gather eligible civilians (M6-1: blocks Children & Elders via CanNpcConscript)
    std::vector<int> candidates;
    for (int i = 0; i < (int)gs.npcs.size(); ++i) {
        const NPC& npc = gs.npcs[i];
        if (CanNpcConscript(npc) &&
            (!npc.isSleeping || gs.invasionActive) && npc.health > 25.0f) {
            candidates.push_back(i);
        }
    }

    // Essential Worker protection when food or firewood is critical (preserve 1 key farmer/woodcutter if >2 candidates)
    int reservedFarmer = -1;
    int reservedWoodcutter = -1;
    int pop = std::max(1, (int)gs.npcs.size());
    bool foodLow = ((gs.townMeat + gs.townPlant) < pop * 8);
    bool woodLow = (gs.townFirewood < (gs.currentSeason == WINTER ? 45 : 25));
    if (candidates.size() > 2) {
        for (int idx : candidates) {
            const NPC& n = gs.npcs[idx];
            if (foodLow && reservedFarmer < 0 && n.isWorking && n.workplaceType == 1) {
                reservedFarmer = idx;
            } else if (woodLow && reservedWoodcutter < 0 && n.isWorking && n.workplaceType == 2) {
                reservedWoodcutter = idx;
            }
        }
    }

    int count = 0;
    int armedCount = 0;
    int reservedCount = (reservedFarmer >= 0 ? 1 : 0) + (reservedWoodcutter >= 0 ? 1 : 0);
    for (int idx : candidates) {
        if (idx == reservedFarmer || idx == reservedWoodcutter) continue;
        NPC& npc = gs.npcs[idx];
        ClearCivilianFlags(npc);
        npc.isMilitia = true;
        npc.isSelected = true;
        if (gs.townRareWeapons > 0) {
            gs.townRareWeapons--;
            npc.weaponTier = 2;
        } else if (gs.townWeapons > 0) {
            gs.townWeapons--;
            npc.weaponTier = 1;
        } else {
            npc.weaponTier = 0;
        }
        if (npc.weaponTier >= 1) {
            armedCount++;
            npc.weaponDurability = 100.0f;
        }
        if (gs.townRunicArmor > 0) {
            gs.townRunicArmor--;
            npc.armorTier = 2;
        } else if (gs.townIronArmor > 0) {
            gs.townIronArmor--;
            npc.armorTier = 1;
        } else {
            npc.armorTier = 0;
        }
        if (npc.armorTier >= 1) npc.armorDurability = 100.0f;
        npc.hasManualOrder = true;
        npc.morale = GetEffectiveMaxMorale(gs, npc);
        npc.stamina = 100.0f;
        npc.isRouting = false;
        npc.isRetreating = false;
        npc.orderPos = Vector2{ 20.0f + (float)(count % 3 - 1) * 0.8f, 20.0f + (float)(count / 3) * 0.8f };
        npc.orderTargetMonsterId = -1;
        npc.orderTargetDungeonId = -1;
        npc.path = FindPathBFS((int)floor(npc.gridPos.x + 0.5f), (int)floor(npc.gridPos.y + 0.5f),
                               ClampGridCoord((int)floor(npc.orderPos.x + 0.5f)),
                               ClampGridCoord((int)floor(npc.orderPos.y + 0.5f)), gs.grid);
        npc.targetNodeIndex = 0;
        count++;
    }
    if (count > 0) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("징집병 소집 완료: " + std::to_string(count) + "명 (무장 " + std::to_string(armedCount) + "명" +
               (reservedCount > 0 ? (", 필수 인력 " + std::to_string(reservedCount) + "명 보호)") : ")"))
            : ("MILITIA RALLIED: " + std::to_string(count) + " Levy (" + std::to_string(armedCount) + " Armed" +
               (reservedCount > 0 ? (", " + std::to_string(reservedCount) + " Essential Kept)") : ")"));
        ShowBanner(gs, msg, COLOR_MILITIA, 3.0f);
        PlayUiSfx(SFX_WARHORN, 0.78f);
        UpdateOnboardingProgress(gs);
    } else {
        ShowBanner(gs, TR("소집 가능한 건강한 주민이 없습니다 (야간 취침 중이거나 전원 징집됨).",
                          "No eligible healthy civilians available to rally."), COLOR_TEXT_MUTED, 2.5f);
    }
    return count;
}

void DisbandMilitia(GameState& gs) {
    int count = 0;
    int repairBill = 0;
    for (auto& npc : gs.npcs) {
        if (npc.isMilitia) {
            // Proportional refit cost for worn militia gear (<85%) to prevent free durability reset
            if ((npc.weaponTier >= 1 && npc.weaponDurability < 85.0f) ||
                (npc.armorTier >= 1 && npc.armorDurability < 85.0f)) {
                int rCost = ComputeNpcTotalRepairCost(npc) / 2;
                int pay = std::min(gs.gold, rCost);
                if (pay > 0) {
                    gs.gold -= pay;
                    gs.econ.dailyWagesPaid += pay;
                    repairBill += pay;
                }
            }
            if (npc.weaponTier >= 1 && npc.namedTrait > 0) {
                RecoverNamedWeaponToVault(gs, npc);
            } else {
                if (npc.weaponTier == 2) gs.townRareWeapons++;
                else if (npc.weaponTier == 1) gs.townWeapons++;
                npc.weaponTier = 0;
                npc.enhanceLevel = 0;
                npc.enchantType = 0;
                npc.weaponKills = 0;
            }
            if (npc.armorTier == 2) gs.townRunicArmor++;
            else if (npc.armorTier == 1) gs.townIronArmor++;
            npc.armorTier = 0;
            npc.weaponDurability = 100.0f;
            npc.armorDurability = 100.0f;
            npc.isMilitia = false;
            npc.isSelected = false;
            npc.hasManualOrder = false;
            npc.morale = 100.0f;
            npc.stamina = 100.0f;
            npc.isRouting = false;
            npc.isRetreating = false;
            npc.orderTargetMonsterId = -1;
            npc.orderTargetDungeonId = -1;
            npc.path.clear();
            npc.isIdle = true;
            npc.idleTimer = 0.5f;
            count++;
        }
    }
    if (count > 0) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("징집 해제: " + std::to_string(count) + "명의 주민 복귀" +
               (repairBill > 0 ? (" (장비 정비비 -" + std::to_string(repairBill) + "g)") : ""))
            : ("MILITIA DISBANDED: " + std::to_string(count) + " Citizens Returned" +
               (repairBill > 0 ? (" (Gear Refit -" + std::to_string(repairBill) + "g)") : ""));
        ShowBanner(gs, msg, COLOR_MOOD, 3.0f);
    }
}

bool HireAdventurerMerc(GameState& gs, int npcIdx) {
    if (npcIdx < 0 || npcIdx >= (int)gs.npcs.size()) return false;
    NPC& npc = gs.npcs[npcIdx];
    if (!npc.isAdventurer || npc.isHiredMerc) return false;
    const EconomyConfig& ec = GetConfig().economy;
    const int fee = GetEffectiveMercFee(gs);
    if (gs.gold < fee) {
        std::string err = (GetLanguage() == LANG_KO)
            ? ("금고 부족: 용병 고용에는 " + std::to_string(fee) + "g가 필요합니다!")
            : ("NOT ENOUGH GOLD: Hiring a Mercenary costs " + std::to_string(fee) + "g!");
        ShowBanner(gs, err, COLOR_HEALTH, 2.5f);
        return false;
    }

    gs.gold -= fee;
    gs.econ.dailyWagesPaid += fee;
    int share = fee;
    if (npc.npcDebt > 0.0f) {
        int pay = (int)fminf((float)share, npc.npcDebt);
        npc.npcDebt -= (float)pay;
        gs.gold += pay;
        gs.econ.dailyServiceIncome += pay;
        share -= pay;
    }
    npc.npcGold += (float)share;

    ClearCivilianFlags(npc);
    npc.isHiredMerc = true;
    npc.mercTimer = ec.mercDuration;
    npc.isSelected = true;
    npc.hasManualOrder = false;

    Vector2 tPos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
    std::string fMsg = std::string(TR("용병 계약 (+", "Hired Merc (+")) + std::to_string(fee) + "g)";
    gs.floatTexts.push_back(FloatingText{ fMsg, tPos, 2.5f, COLOR_GOLD });
    std::string msg = (GetLanguage() == LANG_KO)
        ? ("용병 고용: " + npc.name + "이(가) 지휘에 합류했습니다 (" + std::to_string((int)ec.mercDuration) + "초)!")
        : ("MERCENARY HIRED: " + npc.name + " joined your command (" + std::to_string((int)ec.mercDuration) + "s)!");
    ShowBanner(gs, msg, COLOR_GOLD, 3.0f);
    return true;
}

void ClearTroopSelection(GameState& gs) {
    for (auto& npc : gs.npcs) {
        npc.isSelected = false;
    }
}

int SelectAllTroops(GameState& gs) {
    int count = 0;
    for (auto& npc : gs.npcs) {
        if (IsControllableTroop(npc)) {
            npc.isSelected = true;
            count++;
        } else {
            npc.isSelected = false;
        }
    }
    return count;
}

int SelectTroopsInRect(GameState& gs, Rectangle screenRect, Camera2D camera) {
    int count = 0;
    for (auto& npc : gs.npcs) {
        if (!IsControllableTroop(npc)) {
            npc.isSelected = false;
            continue;
        }
        Vector2 worldPos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
        Vector2 scrPos = GetWorldToScreen2D(worldPos, camera);
        if (CheckCollisionPointRec(scrPos, screenRect)) {
            npc.isSelected = true;
            count++;
        } else {
            npc.isSelected = false;
        }
    }
    return count;
}

void IssueFormationMoveOrder(GameState& gs, Vector2 targetGridPos) {
    std::vector<int> selIdx;
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
        if (gs.npcs[i].isSelected && IsControllableTroop(gs.npcs[i]) && !gs.npcs[i].isRouting) {
            selIdx.push_back((int)i);
        }
    }
    if (selIdx.empty()) return;

    int N = (int)selIdx.size();
    int cols = (int)ceilf(sqrtf((float)N));
    int rows = (N + cols - 1) / cols;

    // Directional formation orientation: face the march vector from troop centroid -> targetGridPos
    float cx = 0.0f, cy = 0.0f;
    for (int idx : selIdx) { cx += gs.npcs[idx].gridPos.x; cy += gs.npcs[idx].gridPos.y; }
    cx /= (float)N; cy /= (float)N;
    float fx = targetGridPos.x - cx, fy = targetGridPos.y - cy;
    float flen = sqrtf(fx * fx + fy * fy);
    if (flen > 0.25f) { fx /= flen; fy /= flen; }
    else { fx = 0.0f; fy = -1.0f; } // Default North when re-forming in place
    float rx = -fy, ry = fx;        // Right perpendicular vector

    for (int k = 0; k < N; ++k) {
        float localRight = 0.0f, localBack = 0.0f;
        if (gs.formation == FORM_LINE) {
            localRight = ((float)k - (float)(N - 1) * 0.5f) * 0.9f;
            localBack = 0.0f;
        } else if (gs.formation == FORM_WEDGE) {
            if (k > 0) {
                int rank = (k + 1) / 2;
                float side = (k % 2 == 1) ? -1.0f : 1.0f;
                localRight = side * (float)rank * 0.85f;
                localBack = (float)rank * 0.85f;
            }
        } else if (gs.formation == FORM_SKIRMISH) {
            int r = k / cols;
            int c = k % cols;
            localRight = ((float)c - (float)(cols - 1) * 0.5f) * 1.45f + ((r % 2) ? 0.35f : -0.35f);
            localBack = ((float)r - (float)(rows - 1) * 0.5f) * 1.45f;
        } else if (gs.formation == FORM_SHIELD_WALL) {
            int frontCols = std::max(1, (N + 1) / 2);
            int r = k / frontCols;
            int c = k % frontCols;
            localRight = ((float)c - (float)(frontCols - 1) * 0.5f) * 0.68f;
            localBack = (float)r * 0.65f;
        } else { // FORM_SQUARE
            int r = k / cols;
            int c = k % cols;
            localRight = ((float)c - (float)(cols - 1) * 0.5f) * 0.9f;
            localBack = ((float)r - (float)(rows - 1) * 0.5f) * 0.9f;
        }

        float dx = localRight * rx - localBack * fx;
        float dy = localRight * ry - localBack * fy;
        float fxOrd = fmaxf(0.5f, fminf((float)(GRID_SIZE - 1) - 0.5f, targetGridPos.x + dx));
        float fyOrd = fmaxf(0.5f, fminf((float)(GRID_SIZE - 1) - 0.5f, targetGridPos.y + dy));
        int tx = ClampGridCoord((int)floor(fxOrd + 0.5f));
        int ty = ClampGridCoord((int)floor(fyOrd + 0.5f));

        NPC& troop = gs.npcs[selIdx[k]];
        ClearCivilianFlags(troop);
        troop.isRetreating = false;
        troop.hasManualOrder = true;
        troop.orderPos = Vector2{ fxOrd, fyOrd };
        troop.orderTargetMonsterId = -1;
        troop.orderTargetDungeonId = -1;
        troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), tx, ty, gs.grid);
        troop.targetNodeIndex = 0;
    }

    Vector2 markPos = GetIsometricPos(targetGridPos.x, targetGridPos.y);
    gs.floatTexts.push_back(FloatingText{ TR("이동 명령!", "Move Order!"), markPos, 1.2f, COLOR_SELECT });
    PlayUiSfx(SFX_UI_CLICK, 0.85f);
}

void ReFormTroopsInPlace(GameState& gs) {
    float cx = 0.0f, cy = 0.0f;
    int cnt = 0;
    for (const auto& n : gs.npcs) {
        if (n.isSelected && IsControllableTroop(n) && !n.isRouting) {
            cx += n.gridPos.x; cy += n.gridPos.y; cnt++;
        }
    }
    if (cnt == 0) return;
    IssueFormationMoveOrder(gs, Vector2{ cx / (float)cnt, cy / (float)cnt });
}

void IssueAttackMonsterOrder(GameState& gs, int monsterId) {
    int mIdx = FindMonsterById(gs, monsterId);
    if (mIdx < 0) return;
    const Monster& m = gs.monsters[mIdx];

    for (auto& troop : gs.npcs) {
        if (troop.isSelected && IsControllableTroop(troop) && !troop.isRouting) {
            ClearCivilianFlags(troop);
            troop.isRetreating = false;
            troop.hasManualOrder = true;
            troop.orderTargetMonsterId = monsterId;
            troop.orderTargetDungeonId = -1;
            troop.orderPos = m.gridPos;
            troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f),
                                     ClampGridCoord((int)floor(m.gridPos.x + 0.5f)),
                                     ClampGridCoord((int)floor(m.gridPos.y + 0.5f)), gs.grid);
            troop.targetNodeIndex = 0;
        }
    }
    gs.floatTexts.push_back(FloatingText{ TR("목표 공격!", "Attack Target!"), GetIsometricPos(m.gridPos.x, m.gridPos.y), 1.4f, COLOR_MILITIA });
    PlayUiSfx(SFX_SWORD, 0.72f);
}

void IssueAttackDungeonOrder(GameState& gs, int dungeonId) {
    int dIdx = FindDungeonById(gs, dungeonId);
    if (dIdx < 0 || gs.dungeons[dIdx].cleared) return;
    const Dungeon& d = gs.dungeons[dIdx];

    for (auto& troop : gs.npcs) {
        if (troop.isSelected && IsControllableTroop(troop) && !troop.isRouting) {
            ClearCivilianFlags(troop);
            troop.isRetreating = false;
            troop.hasManualOrder = true;
            troop.orderTargetDungeonId = dungeonId;
            troop.orderTargetMonsterId = -1;
            troop.orderPos = Vector2{ (float)d.x, (float)d.y };
            troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f),
                                     d.x, d.y, gs.grid);
            troop.targetNodeIndex = 0;
        }
    }
    gs.floatTexts.push_back(FloatingText{ TR("던전 공성!", "Assault Dungeon!"), GetIsometricPos((float)d.x, (float)d.y), 1.6f, COLOR_DARK_CORE });
    PlayUiSfx(SFX_WARHORN, 0.75f);
}

void IssueRetreatOrder(GameState& gs) {
    int ordered = 0;
    bool hasSel = false;
    for (const auto& n : gs.npcs) {
        if (n.isSelected && IsControllableTroop(n)) { hasSel = true; break; }
    }
    for (auto& troop : gs.npcs) {
        if (IsControllableTroop(troop) && (!hasSel || troop.isSelected)) {
            ClearCivilianFlags(troop);
            troop.isRetreating = true;
            troop.hasManualOrder = true;
            troop.orderTargetMonsterId = -1;
            troop.orderTargetDungeonId = -1;
            troop.orderPos = Vector2{ 20.0f, 20.0f };
            troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), 20, 20, gs.grid);
            troop.targetNodeIndex = 0;
            ordered++;
        }
    }
    if (ordered > 0) {
        gs.floatTexts.push_back(FloatingText{ TR("전술 후퇴!", "Tactical Retreat!"), GetIsometricPos(20.0f, 20.0f), 1.8f, COLOR_GOLD });
        PlayUiSfx(SFX_WARHORN, 0.65f);
    }
}

bool EnchantNpcWeapon(GameState& gs, int npcIdx, int forcedEnchant) {
    if (npcIdx < 0 || npcIdx >= (int)gs.npcs.size()) return false;
    NPC& npc = gs.npcs[npcIdx];
    if (npc.weaponTier < 1 || npc.enchantType != 0) return false;

    int chosen = 0;
    if (forcedEnchant == 4 && gs.townDarkCore >= 1) chosen = 4;
    else if (forcedEnchant == 3 && gs.townBone >= 3) chosen = 3;
    else if (forcedEnchant == 2 && gs.townLeather >= 3) chosen = 2;
    else if (forcedEnchant == 1 && gs.townSlimeball >= 3) chosen = 1;
    else if (forcedEnchant == 0) {
        if (gs.townDarkCore >= 1) chosen = 4;
        else if (gs.townBone >= 3) chosen = 3;
        else if (gs.townLeather >= 3) chosen = 2;
        else if (gs.townSlimeball >= 3) chosen = 1;
    }
    if (chosen == 0) return false;

    const int cost = GetEffectiveEnchantCost(gs);
    float availGold = GetNpcAvailableGold(gs, npc);
    if (npc.isAdventurer || availGold >= (float)cost) {
        if (availGold < (float)cost) return false;
        AddNpcGold(gs, npc, -(float)cost);
        gs.gold += cost;
        gs.econ.dailyServiceIncome += cost;
    } else {
        if (gs.gold < cost) return false;
        gs.gold -= cost;
        gs.econ.dailyWagesPaid += cost;
    }

    if (chosen == 4) gs.townDarkCore -= 1;
    else if (chosen == 3) gs.townBone -= 3;
    else if (chosen == 2) gs.townLeather -= 3;
    else gs.townSlimeball -= 3;

    npc.enchantType = chosen;
    if (npc.isLord) gs.lordEnchantType = chosen;
    Vector2 sp = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
    gs.floatTexts.push_back(FloatingText{ GetEnchantName(chosen), sp, 2.4f, COLOR_DARK_CORE });
    return true;
}

int TriggerDemonInvasion(GameState& gs, int gateDir) {
    gs.invasionWave++;
    gs.invasionActive = true;
    gs.invasionTelegraphDays = 0;

    const int gates[4][2] = { {20, 4}, {36, 20}, {20, 36}, {4, 20} };
    int gi = (gateDir >= 0 && gateDir < 4) ? gateDir : ((gs.invasionWave - 1) % 4);
    gs.invasionGateDir = gi;
    int baseX = gates[gi][0];
    int baseY = gates[gi][1];

    int count = std::min(7, 2 + gs.invasionWave);
    if (gs.ruleset.invasionIntensity >= 1.45f) count = std::min(8, count + 1);
    else if (gs.ruleset.invasionIntensity <= 0.65f) count = std::max(1, count - 1);
    for (int m = 0; m < count; ++m) {
        MonsterType mt = WOLF;
        if (gs.invasionWave == 1) {
            mt = (m == 0) ? ORC : WOLF;
        } else {
            mt = (m == 0) ? DEMON_KNIGHT : ORC;
        }
        int ox = ClampGridCoord(baseX + (m % 3) - 1);
        int oy = ClampGridCoord(baseY + (m / 3));
        Monster raider = SpawnMonster(gs, mt, gs.territoryLevel, ox, oy, -1);
        raider.isInvasionRaider = true;
        raider.hasTarget = false;
        raider.roamTarget = Vector2{ 20.0f, 20.0f };
        raider.roamTimer = 15.0f;
        gs.monsters.push_back(raider);
    }

    // Multi-phase Wave 2+: schedule staggered flank Demon Knight wave 16s later!
    if (gs.invasionWave >= 2) {
        gs.invasionSubWave = 1;
        gs.invasionSubWaveTimer = 16.0f;
    }

    const char* dirNm = (gi == 0) ? TR("북문", "North Gate")
                      : (gi == 1 ? TR("동문", "East Gate") : (gi == 2 ? TR("남문", "South Gate") : TR("서문", "West Gate")));
    std::string bMsg = (GetLanguage() == LANG_KO)
        ? ("경고: 마왕군 제" + std::to_string(gs.invasionWave) + "파 [" + dirNm + "] 침공 개시! (" + std::to_string(count) + "체)")
        : ("INVASION ALERT: Demon Wave " + std::to_string(gs.invasionWave) + " at " + dirNm + " (" + std::to_string(count) + " Raiders)!");
    ShowBanner(gs, bMsg, COLOR_HEALTH, 5.0f);
    PlayUiSfx(SFX_WARHORN, 1.0f);
    TriggerCameraShake(5.5f);
    NotifyCombatAudioActivity(1.0f);
    return count;
}

void TriggerDungeonPhaseWave(GameState& gs, Dungeon& dng, int newPhase) {
    if (dng.cleared || newPhase <= dng.phaseTriggered) return;
    dng.phaseTriggered = newPhase;
    SpawnWorldEffect(gs, Vector2{ (float)dng.x, (float)dng.y }, 3.2f, COLOR_DARK_CORE, 0, 0.90f);

    MonsterType bossType = (dng.tier == 1) ? WOLF : (dng.tier == 2 ? ORC : DEMON_KNIGHT);
    Monster boss = SpawnMonster(gs, bossType, gs.territoryLevel, dng.x, dng.y, dng.id);
    boss.isBoss = true;
    float mult = (newPhase >= 2) ? 2.15f : 1.75f;
    boss.maxHealth *= mult;
    boss.health = boss.maxHealth;
    gs.monsters.push_back(boss);

    // Spawn 1 escort alongside Boss Warden
    Monster esc = SpawnMonster(gs, (dng.tier == 1 ? SLIME : ORC), gs.territoryLevel,
                               ClampGridCoord(dng.x + 1), dng.y, dng.id);
    gs.monsters.push_back(esc);

    std::string msg = (GetLanguage() == LANG_KO)
        ? (GetDungeonDisplayName(dng) + " 수호자 보스 출현! (페이즈 " + std::to_string(newPhase) + ")")
        : (dng.name + " Warden Boss Emerged! (Phase " + std::to_string(newPhase) + ")");
    ShowBanner(gs, msg, COLOR_DARK_CORE, 3.8f);
    PlayWorldSfx(SFX_WARHORN, Vector2{ (float)dng.x, (float)dng.y }, 0.90f);
    TriggerCameraShake(4.5f);
}

int PostQuest(GameState& gs, QuestType type, float bountyMult) {
    const EconomyConfig& ec = GetConfig().economy;
    int baseCost = ec.questSweepCost;
    if (type == QUEST_SLAY_MONSTERS) baseCost = ec.questSlayCost;
    else if (type == QUEST_DUNGEON_CORE) baseCost = ec.questDungeonCost;
    else if (type == QUEST_RARE_LOOT) baseCost = ec.questLootCost;
    else if (type == QUEST_DEFEND_INVASION) baseCost = ec.questDefendCost;
    int cost = std::max(20, (int)roundf((float)baseCost * fmaxf(0.5f, bountyMult)));
    if (gs.gold < cost) {
        std::string msg = (GetLanguage() == LANG_KO)
            ? ("금고 부족: 의뢰 발주에 " + std::to_string(cost) + "g가 필요합니다!")
            : ("NOT ENOUGH GOLD: Posting this Quest costs " + std::to_string(cost) + "g!");
        ShowBanner(gs, msg, COLOR_HEALTH, 2.5f);
        return -1;
    }

    Quest q;
    q.id = gs.nextQuestId++;
    q.type = type;
    q.rewardGold = cost;
    q.assignedNpcId = -1;
    q.completed = false;
    q.active = true;

    if (type == QUEST_SLAY_MONSTERS) {
        q.title = TR("야생 몬스터 2체 토벌", "Slay 2 Wild Monsters");
        q.targetCount = 2;
    } else if (type == QUEST_DUNGEON_CORE) {
        int targetId = -1;
        std::string dName = TR("던전", "Dungeon");
        // Prefer an already-explored uncleared dungeon; fall back to unexplored without spoiling its name
        for (const auto& d : gs.dungeons) {
            if (!d.cleared && (!gs.fogEnabled || IsTileExplored(gs, d.x, d.y))) {
                targetId = d.id;
                dName = GetDungeonDisplayName(d);
                break;
            }
        }
        if (targetId == -1) {
            for (const auto& d : gs.dungeons) {
                if (!d.cleared) {
                    targetId = d.id;
                    dName = TR("미탐색 접경 던전", "Unexplored Frontier Dungeon");
                    break;
                }
            }
        }
        if (targetId == -1) {
            ShowBanner(gs, TR("모든 던전 정복 완료: 남은 공략 대상이 없습니다!", "ALL DUNGEONS CLEARED: No active dungeons left to raid!"), COLOR_MOOD, 2.5f);
            return -1;
        }
        q.title = std::string(TR("어둠의 핵 탈환: ", "Raid Dark Core: ")) + dName;
        q.targetCount = 1;
        q.targetDungeonId = targetId;
    } else if (type == QUEST_RARE_LOOT) {
        q.title = TR("희귀 전리품(가죽·뼈) 조달", "Rare Loot Procurement (3 Kills)");
        q.targetCount = 3;
    } else if (type == QUEST_DEFEND_INVASION) {
        q.title = TR("긴급 마왕군 침공 방어 지원", "Emergency Invasion Defense");
        q.targetCount = 2;
    } else {
        q.title = TR("접경 외곽 수색 토벌", "Frontier Perimeter Sweep");
        q.targetCount = 1;
    }

    gs.gold -= cost;
    gs.econ.dailyQuestSpent += cost;
    gs.quests.push_back(q);
    if (bountyMult >= 1.25f) {
        AdjustFactionRep(gs, FACTION_ADVENTURERS, 3);
    }
    std::string pMsg = (GetLanguage() == LANG_KO)
        ? ("퀘스트 발주: " + q.title + " (보상 " + std::to_string(cost) + "g)")
        : ("QUEST POSTED: " + q.title + " (" + std::to_string(cost) + "g Reward)");
    ShowBanner(gs, pMsg, COLOR_GOLD, 3.0f);
    return q.id;
}

static void CompleteQuestForNpc(GameState& gs, Quest& q, NPC& npc) {
    q.completed = true;
    q.active = false;
    if (q.type == QUEST_RARE_LOOT) {
        gs.townLeather += 3;
        gs.townBone += 3;
    } else if (q.type == QUEST_DEFEND_INVASION) {
        npc.morale = fminf(100.0f, npc.morale + 15.0f);
        for (auto& c : gs.npcs) {
            if (!c.isAdventurer) c.mood = fminf(100.0f, c.mood + 10.0f);
        }
    }
    int reward = q.rewardGold;
    if (npc.npcDebt > 0.0f) {
        int pay = (int)fminf((float)reward, npc.npcDebt);
        npc.npcDebt -= (float)pay;
        gs.gold += pay;
        gs.econ.dailyServiceIncome += pay;
        reward -= pay;
    }
    npc.npcGold += (float)reward;
    npc.adventurerExp += 50.0f;
    if (npc.adventurerExp >= 100.0f) {
        npc.adventurerLevel++;
        npc.adventurerExp -= 100.0f;
        TryPromoteAdventurerArchetype(gs, npc);
        TriggerNpcAttackAnim(npc, Vector2{ npc.gridPos.x + 1.0f, npc.gridPos.y + 1.0f }, 4, 0.90f);
        TriggerNpcEmote(npc, 7, 3.2f);
        SpawnLevelUpBurst(gs, npc.gridPos);
    }
    int completedQuestId = q.id;
    npc.activeQuestId = -1;
    npc.questWorkTimer = 0.0f;
    AddGuildReputation(gs, 15);
    if (AdventurerParty* p = FindPartyById(gs, npc.partyId)) {
        p->questsCleared++;
        if (p->mission == PARTY_HUNT) {
            p->mission = PARTY_IDLE;
            p->focusMonsterId = -1;
        }
        for (int mid : p->memberIds) {
            if (mid == npc.id) continue;
            int oIdx = FindNpcById(gs, mid);
            if (oIdx >= 0) {
                NPC& mate = gs.npcs[oIdx];
                ChangeOpinion(npc, mate.name, 10);
                ChangeOpinion(mate, npc.name, 10);
                if (mate.activeQuestId == completedQuestId) {
                    mate.activeQuestId = -1;
                    mate.questWorkTimer = 0.0f;
                }
                mate.adventurerExp += 25.0f;
                if (mate.adventurerExp >= 100.0f) {
                    mate.adventurerLevel++;
                    mate.adventurerExp -= 100.0f;
                    TryPromoteAdventurerArchetype(gs, mate);
                    TriggerNpcAttackAnim(mate, Vector2{ mate.gridPos.x + 1.0f, mate.gridPos.y + 1.0f }, 4, 0.90f);
                    TriggerNpcEmote(mate, 7, 3.2f);
                    SpawnLevelUpBurst(gs, mate.gridPos);
                }
            }
        }
    }
    Vector2 pos = GetIsometricPos(npc.gridPos.x, npc.gridPos.y);
    gs.floatTexts.push_back(FloatingText{ "Quest Complete! +" + std::to_string(q.rewardGold) + "g", pos, 3.0f, COLOR_GOLD });
}

void HandleMonsterKilled(GameState& gs, int monIdx, int killerNpcId) {
    if (monIdx < 0 || monIdx >= (int)gs.monsters.size()) return;
    Monster enemy = gs.monsters[monIdx];
    gs.totalMonstersKilled++;
    Color deathSparkCol = (enemy.type == SLIME) ? Color{ 66, 224, 128, 255 }
                        : ((enemy.type == DEMON_KNIGHT || enemy.isBoss) ? COLOR_DARK_CORE : COLOR_GOLD);
    SpawnImpactSparks(gs, enemy.gridPos, deathSparkCol, enemy.isBoss ? 16 : 10, 2);
    PlayWorldSfx(SFX_KILL, enemy.gridPos, enemy.isBoss ? 1.0f : 0.78f);
    if (enemy.isBoss) TriggerCameraShake(4.6f);

    const CombatConfig& cb = GetConfig().combat;
    const MonsterSpec& ms = (enemy.type == SLIME) ? cb.slime
                          : (enemy.type == WOLF ? cb.wolf : (enemy.type == ORC ? cb.orc : cb.demonKnight));
    int bounty = ms.bounty;
    if (gs.currentBiome == BIOME_TUNDRA) {
        bounty = (int)roundf((float)bounty * 1.40f);
    }
    if ((gs.lordSkillBuffTimer > 0.0f && gs.lordActiveBuffOrigin == (int)LORD_CAPTAIN) ||
        enemy.id == gs.bountyMarkedMonsterId) {
        bounty *= 2;
    }
    if (enemy.id == gs.bountyMarkedMonsterId) gs.bountyMarkedMonsterId = -1;

    // Slime Corrosive Ooze Burst on death (extra armor wear on adjacent melee + split if Boss!)
    if (enemy.type == SLIME && enemy.maxHealth >= 35.0f) {
        SpawnWorldEffect(gs, enemy.gridPos, 1.8f, Color{ 46, 204, 113, 255 }, 0, 0.55f);
        for (auto& nearNpc : gs.npcs) {
            if (GridDist(nearNpc.gridPos.x, nearNpc.gridPos.y, enemy.gridPos.x, enemy.gridPos.y) <= 1.8f) {
                ApplyEquipmentWear(gs, nearNpc, 0.0f, 3.0f);
            }
        }
    }

    Vector2 hw = GetIsometricPos(enemy.gridPos.x, enemy.gridPos.y);
    int marshDropMult = (gs.currentBiome == BIOME_MARSH) ? 2 : 1;
    int darkCoreMult = (gs.currentBiome == BIOME_ASHLANDS || HasEdict(gs, EDICT_ARCANE_MINING)) ? 2 : 1;

    if (enemy.type == SLIME) {
        gs.droppedItems.push_back(DroppedItem{ ITEM_SLIMEBALL, enemy.gridPos, 2 * marshDropMult, true });
    } else if (enemy.type == WOLF) {
        gs.droppedItems.push_back(DroppedItem{ ITEM_BONE, enemy.gridPos, 1, true });
        gs.droppedItems.push_back(DroppedItem{ ITEM_LEATHER, { enemy.gridPos.x + 0.35f, enemy.gridPos.y + 0.35f }, 1 * marshDropMult, true });
        gs.droppedItems.push_back(DroppedItem{ ITEM_MEAT, { enemy.gridPos.x - 0.35f, enemy.gridPos.y - 0.35f }, 10, true });
    } else if (enemy.type == ORC) {
        gs.droppedItems.push_back(DroppedItem{ ITEM_BONE, enemy.gridPos, 2, true });
        gs.droppedItems.push_back(DroppedItem{ ITEM_LEATHER, { enemy.gridPos.x + 0.35f, enemy.gridPos.y + 0.35f }, 2 * marshDropMult, true });
        gs.droppedItems.push_back(DroppedItem{ ITEM_MEAT, { enemy.gridPos.x - 0.35f, enemy.gridPos.y - 0.35f }, 10, true });
        if (gs.currentBiome == BIOME_ASHLANDS) {
            gs.droppedItems.push_back(DroppedItem{ ITEM_DARK_CORE, enemy.gridPos, 1, true });
        }
    } else {
        gs.droppedItems.push_back(DroppedItem{ ITEM_DARK_CORE, enemy.gridPos, 1 * darkCoreMult, true });
        gs.droppedItems.push_back(DroppedItem{ ITEM_BONE, { enemy.gridPos.x + 0.3f, enemy.gridPos.y + 0.3f }, 2, true });
        gs.droppedItems.push_back(DroppedItem{ ITEM_LEATHER, { enemy.gridPos.x - 0.3f, enemy.gridPos.y - 0.3f }, 2 * marshDropMult, true });
    }

    int kIdx = FindNpcById(gs, killerNpcId);
    if (kIdx >= 0) {
        NPC& killer = gs.npcs[kIdx];
        float wWear = (enemy.type == DEMON_KNIGHT || enemy.isInvasionRaider)
            ? cb.durability.wearHeavy : cb.durability.wearNormal;
        ApplyEquipmentWear(gs, killer, wWear, 0.0f);
        if (killer.weaponTier >= 1) {
            killer.weaponKills++;
            if (killer.namedTrait == 1) {
                killer.health = fminf(GetAdventurerMaxHp(killer), killer.health + 5.0f); // Bloodforged lifesteal on kill!
            }
            if (enemy.type == DEMON_KNIGHT) {
                TryEngraveNamedWeapon(gs, killer, 3);
            } else if (killer.weaponKills >= cb.durability.slayerKills) {
                TryEngraveNamedWeapon(gs, killer, 1);
            }
            if (killer.isLord) {
                gs.lordWeaponKills = killer.weaponKills;
                gs.lordNamedTrait = killer.namedTrait;
                gs.lordNamedTitle = killer.namedWeaponTitle;
            }
        }
    }
    if (kIdx >= 0 && gs.npcs[kIdx].isAdventurer) {
        NPC& adv = gs.npcs[kIdx];
        // M5-1 Shadow Archetype bonus trophy drop
        if (adv.archetype == ARCH_SHADOW) {
            ItemType bonusDrop = (enemy.type == SLIME) ? ITEM_SLIMEBALL
                               : (enemy.type == DEMON_KNIGHT ? ITEM_DARK_CORE : ITEM_LEATHER);
            gs.droppedItems.push_back(DroppedItem{ bonusDrop, enemy.gridPos, 1, true });
        }
        int cutPct = HasEdict(gs, EDICT_GUILD_CHARTER) ? 20 : 15;
        int cut = std::max(1, (bounty * cutPct) / 100);
        gs.gold += cut;
        gs.econ.dailyTax += cut;

        int share = bounty - cut;
        if (adv.npcDebt > 0.0f) {
            int pay = (int)fminf((float)share, adv.npcDebt);
            adv.npcDebt -= (float)pay;
            gs.gold += pay;
            gs.econ.dailyServiceIncome += pay;
            share -= pay;
            gs.floatTexts.push_back(FloatingText{ "Debt repaid: -" + std::to_string(pay) + "g", hw, 2.0f, COLOR_HUNGER });
        }
        adv.npcGold += (float)share;
        gs.floatTexts.push_back(FloatingText{ "+" + std::to_string(bounty - cut) + "g (Adv) +" + std::to_string(cut) + "g (Town)", hw, 2.5f, COLOR_GOLD });

        float xpGain = ms.xp * ((gs.festivalDaysLeft > 0 && gs.activeFestival == FESTIVAL_SUMMER_TOURNEY) ? 1.40f : 1.0f);
        adv.adventurerExp += xpGain;
        if (adv.adventurerExp >= 100.0f) {
            adv.adventurerLevel++;
            adv.adventurerExp -= 100.0f;
            gs.floatTexts.push_back(FloatingText{ "LEVEL UP!", GetIsometricPos(adv.gridPos.x, adv.gridPos.y), 3.0f, COLOR_GOLD });
            TryPromoteAdventurerArchetype(gs, adv);
            TriggerNpcAttackAnim(adv, Vector2{ adv.gridPos.x + 1.0f, adv.gridPos.y + 1.0f }, 4, 0.95f);
            TriggerNpcEmote(adv, 7, 3.2f);
            SpawnLevelUpBurst(gs, adv.gridPos);
            PlayWorldSfx(SFX_LEVELUP, adv.gridPos, 0.88f);
        }

        // Share 35% combat XP with nearby party squadmates & clear focus target
        if (AdventurerParty* kp = FindPartyById(gs, adv.partyId)) {
            if (kp->focusMonsterId == enemy.id) kp->focusMonsterId = -1;
            for (int mid : kp->memberIds) {
                if (mid == adv.id) continue;
                int mIdx2 = FindNpcById(gs, mid);
                if (mIdx2 >= 0 && GridDist(adv.gridPos.x, adv.gridPos.y,
                                           gs.npcs[mIdx2].gridPos.x, gs.npcs[mIdx2].gridPos.y) <= 7.0f) {
                    NPC& mate = gs.npcs[mIdx2];
                    mate.adventurerExp += xpGain * 0.35f;
                    if (mate.adventurerExp >= 100.0f) {
                        mate.adventurerLevel++;
                        mate.adventurerExp -= 100.0f;
                        TryPromoteAdventurerArchetype(gs, mate);
                    }
                }
            }
        }

        // Advance Quest if killer OR a party mate holds a matching slay/sweep/loot/defend quest
        auto tryAdvanceQuestFor = [&](NPC& holder) -> bool {
            if (holder.activeQuestId == -1) return false;
            for (auto& q : gs.quests) {
                if (q.id == holder.activeQuestId && q.active && !q.completed &&
                    (q.type == QUEST_SLAY_MONSTERS || q.type == QUEST_PERIMETER_SWEEP ||
                     q.type == QUEST_RARE_LOOT || (q.type == QUEST_DEFEND_INVASION && (enemy.isInvasionRaider || !gs.invasionActive)))) {
                    q.progress++;
                    if (q.progress >= q.targetCount) {
                        CompleteQuestForNpc(gs, q, holder);
                    }
                    return true;
                }
            }
            return false;
        };
        if (!tryAdvanceQuestFor(adv) && adv.partyId > 0) {
            if (const AdventurerParty* ap = FindPartyById(gs, adv.partyId)) {
                for (int mid : ap->memberIds) {
                    if (mid == adv.id) continue;
                    int mIdx2 = FindNpcById(gs, mid);
                    if (mIdx2 >= 0 && tryAdvanceQuestFor(gs.npcs[mIdx2])) break;
                }
            }
        }
    } else {
        // Non-adventurer kills (Watchtower/Guard/Militia/Lord): curb wild-mob helicopter gold;
        // real value comes from meat/loot drops & trade, while Bosses/Demon Knights pay full Crown bounty!
        int townBounty = bounty;
        if (!enemy.isBoss && enemy.type != DEMON_KNIGHT) {
            if (!enemy.isInvasionRaider && (enemy.type == SLIME || enemy.type == WOLF)) {
                townBounty = std::max(3, bounty / 4);
                if (enemy.type == WOLF) {
                    gs.droppedItems.push_back(DroppedItem{ ITEM_MEAT, enemy.gridPos, 10, true });
                }
            } else {
                townBounty = std::max(10, (bounty * 45) / 100);
            }
        }
        gs.gold += townBounty;
        gs.econ.dailyTax += townBounty;
        gs.floatTexts.push_back(FloatingText{ "+" + std::to_string(townBounty) + "g Bounty", hw, 2.5f, COLOR_GOLD });

        // Advance active perimeter sweep or invasion defense quest if Militia/Guard handled it
        for (auto& q : gs.quests) {
            if (q.active && !q.completed &&
                (q.type == QUEST_PERIMETER_SWEEP || (q.type == QUEST_DEFEND_INVASION && enemy.isInvasionRaider))) {
                q.progress++;
                if (q.progress >= q.targetCount) {
                    q.completed = true;
                    q.active = false;
                    gs.gold += q.rewardGold;
                    ShowBanner(gs, TR("방어 및 토벌 임무 완료!", "DEFENSE / SWEEP QUEST COMPLETE!"), COLOR_MOOD, 2.5f);
                }
                break;
            }
        }
    }

    // Grant morale boost to nearby allied troops on kill
    for (auto& ally : gs.npcs) {
        if (IsControllableTroop(ally) &&
            GridDist(ally.gridPos.x, ally.gridPos.y, enemy.gridPos.x, enemy.gridPos.y) <= 5.0f) {
            ally.morale = fminf(GetEffectiveMaxMorale(gs, ally), ally.morale + 6.0f);
        }
    }

    gs.monsters.erase(gs.monsters.begin() + monIdx);
}

static void AdvanceTroopPath(GameState& gs, NPC& troop, float dt, float timeScale, float speedMult) {
    float rem = troop.moveSpeed * speedMult * dt * timeScale;
    troop.walkTimer += dt;
    while (rem > 0.0001f && troop.targetNodeIndex < (int)troop.path.size()) {
        Vector2 nd = troop.path[troop.targetNodeIndex];
        float ndx = nd.x - troop.gridPos.x, ndy = nd.y - troop.gridPos.y;
        float ndist = sqrtf(ndx * ndx + ndy * ndy);
        if (ndist > 0.002f) {
            troop.facingDir = ComputeIsoFacing4(ndx, ndy, troop.facingDir);
        }
        if (ndist <= rem || ndist < 0.06f) {
            troop.gridPos = nd;
            troop.targetNodeIndex++;
            rem -= ndist;
        } else {
            troop.gridPos.x += (ndx / ndist) * rem;
            troop.gridPos.y += (ndy / ndist) * rem;
            rem = 0.0f;
        }
    }
    if (troop.dustTimer <= 0.0f) {
        troop.dustTimer = 0.36f;
        SpawnFootstepDust(gs, troop.gridPos);
    }
}

void UpdateMilitaryAndDungeons(GameState& gs, float dt, float timeScale) {
    // 0. Lord Command Skill Cooldown, Active Buff & Hall Recovery
    if (gs.lordSkillCooldown > 0.0f) {
        gs.lordSkillCooldown = fmaxf(0.0f, gs.lordSkillCooldown - dt * timeScale);
    }
    if (gs.lordSkillBuffTimer > 0.0f) {
        gs.lordSkillBuffTimer = fmaxf(0.0f, gs.lordSkillBuffTimer - dt * timeScale);
        if (gs.lordSkillBuffTimer <= 0.0f) gs.lordActiveBuffOrigin = -1;
    }
    if (!gs.lordDeployed && gs.lordWoundedDays <= 0) {
        gs.lordSavedHp = fminf(GetConfig().combat.lord.maxHp, gs.lordSavedHp + 2.0f * dt * timeScale);
    }

    // 1. Dungeon Spawning (Spring Day 3+ / any later season or sector)
    if (gs.currentSeason != SPRING || gs.currentDay >= 3 || gs.frontierSector > 1) {
        int maxMonsters = 10 + gs.frontierSector * 2;
        for (auto& d : gs.dungeons) {
            if (d.cleared) continue;
            if (d.tier == 2 && gs.territoryLevel < 2 && gs.frontierSector < 2) continue;
            if (d.tier >= 3 && gs.territoryLevel < 3 && gs.frontierSector < 2) continue;
            float frenziedMult = (d.modifier == 2) ? 1.35f : 1.0f;
            d.spawnTimer -= dt * timeScale * frenziedMult;
            if (d.modifier == 3) { // Cursed Miasma drains stamina of troops near dungeon
                for (auto& tr : gs.npcs) {
                    if ((tr.isMilitia || tr.isHiredMerc || tr.isLord) &&
                        GridDist(tr.gridPos.x, tr.gridPos.y, (float)d.x, (float)d.y) <= 4.0f) {
                        tr.stamina = fmaxf(0.0f, tr.stamina - 3.5f * dt * timeScale);
                    }
                }
            }
            if (d.spawnTimer <= 0.0f) {
                d.spawnTimer = (d.tier == 1) ? 24.0f : (d.tier == 2 ? 28.0f : 34.0f);
                if ((int)gs.monsters.size() < maxMonsters) {
                    MonsterType mt = SLIME;
                    if (d.tier == 1) mt = (GetRandomValue(0, 1) == 0) ? SLIME : WOLF;
                    else if (d.tier == 2) mt = ORC;
                    else mt = (GetRandomValue(0, 2) == 0) ? DEMON_KNIGHT : ORC;
                    gs.monsters.push_back(SpawnMonster(gs, mt, gs.territoryLevel, d.x, d.y, d.id));
                }
            }
        }
    }

    // 2. Mercenary Contract Countdown & Troop RTS Movement/Combat
    FormationStats fStats = GetFormationStats(gs.formation);
    for (size_t i = 0; i < gs.npcs.size(); ++i) {
        NPC& troop = gs.npcs[i];
        if (troop.isHiredMerc) {
            troop.mercTimer -= dt * timeScale;
            if (troop.mercTimer <= 0.0f) {
                troop.isHiredMerc = false;
                troop.mercTimer = 0.0f;
                troop.isSelected = false;
                troop.hasManualOrder = false;
                troop.isRouting = false;
                troop.isRetreating = false;
                troop.orderTargetMonsterId = -1;
                troop.orderTargetDungeonId = -1;
                troop.path.clear();
                troop.isIdle = true;
                gs.floatTexts.push_back(FloatingText{ "Merc Contract Ended", GetIsometricPos(troop.gridPos.x, troop.gridPos.y), 2.5f, COLOR_TEXT_MUTED });
                continue;
            }
        }

        if (!troop.isLord && !troop.isMilitia && !(troop.isHiredMerc && troop.hasManualOrder)) continue;
        if (troop.isSleeping) continue;

        float maxMor = GetEffectiveMaxMorale(gs, troop);

        // Routing check (Morale collapse < 25; deployed Lord holds the line)
        if (!troop.isLord && troop.morale < 25.0f && !troop.isRouting) {
            troop.isRouting = true;
            troop.isRetreating = false;
            troop.orderTargetMonsterId = -1;
            troop.orderTargetDungeonId = -1;
            troop.orderPos = Vector2{ 20.0f, 20.0f };
            troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), 20, 20, gs.grid);
            troop.targetNodeIndex = 0;
            const DurabilitySpec& ds = GetConfig().combat.durability;
            ApplyEquipmentWear(gs, troop, ds.wearRout, ds.wearRout);
            gs.floatTexts.push_back(FloatingText{ TR("사기 붕괴! 패주!", "ROUTING!"), GetIsometricPos(troop.gridPos.x, troop.gridPos.y), 2.0f, COLOR_HEALTH });
        }
        if (troop.isRouting) {
            float dHome = GridDist(troop.gridPos.x, troop.gridPos.y, 20.0f, 20.0f);
            if (dHome > 1.5f) {
                if (troop.targetNodeIndex < (int)troop.path.size()) AdvanceTroopPath(gs, troop, dt, timeScale, 1.5f);
                else {
                    troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), 20, 20, gs.grid);
                    troop.targetNodeIndex = 0;
                }
            } else {
                troop.morale = fminf(maxMor, troop.morale + 5.0f * dt * timeScale);
                troop.stamina = fminf(100.0f, troop.stamina + 8.0f * dt * timeScale);
                if (troop.morale >= 50.0f) troop.isRouting = false;
            }
            continue;
        }
        if (troop.isRetreating) {
            float dHome = GridDist(troop.gridPos.x, troop.gridPos.y, 20.0f, 20.0f);
            troop.morale = fminf(maxMor, troop.morale + 3.5f * dt * timeScale);
            troop.stamina = fminf(100.0f, troop.stamina + 8.0f * dt * timeScale);
            if (dHome > 1.8f) {
                if (troop.targetNodeIndex < (int)troop.path.size()) AdvanceTroopPath(gs, troop, dt, timeScale, 1.4f);
                else {
                    troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), 20, 20, gs.grid);
                    troop.targetNodeIndex = 0;
                }
            } else {
                troop.isRetreating = false;
                troop.walkTimer = 0.0f;
            }
            continue;
        }

        // Determine active combat target
        int mIdx = FindMonsterById(gs, troop.orderTargetMonsterId);
        int dIdx = FindDungeonById(gs, troop.orderTargetDungeonId);
        if (mIdx < 0 && troop.orderTargetMonsterId != -1) troop.orderTargetMonsterId = -1;
        if ((dIdx < 0 || gs.dungeons[dIdx].cleared) && troop.orderTargetDungeonId != -1) troop.orderTargetDungeonId = -1;

        // Auto-acquire nearby threat (Hold-the-Line leash 1.4t in Shield Wall / Square; don't hijack active march unless <1.6t!)
        if (mIdx < 0 && dIdx < 0) {
            bool holdLine = (gs.formation == FORM_SHIELD_WALL || gs.formation == FORM_SQUARE);
            bool marching = (troop.hasManualOrder && GridDist(troop.gridPos.x, troop.gridPos.y, troop.orderPos.x, troop.orderPos.y) > 0.6f);
            float baseLeash = (holdLine || marching) ? 1.5f : 3.8f;
            float bestD = (holdLine || marching) ? baseLeash : 6.0f;
            for (size_t m = 0; m < gs.monsters.size(); ++m) {
                float d = GridDist(troop.gridPos.x, troop.gridPos.y, gs.monsters[m].gridPos.x, gs.monsters[m].gridPos.y);
                float maxR = (gs.monsters[m].isInvasionRaider && !holdLine && !marching) ? 6.0f : baseLeash;
                if (d < bestD && d <= maxR) { bestD = d; mIdx = (int)m; }
            }
        }

        // Tick hired mercenary class skill cooldown & allow Cleric mercs to heal wounded nearby troops!
        if (troop.isAdventurer && troop.classSkillCooldown > 0.0f) {
            troop.classSkillCooldown = fmaxf(0.0f, troop.classSkillCooldown - dt * timeScale);
        }
        if (troop.isAdventurer && troop.advClass == ADV_CLERIC && troop.classSkillCooldown <= 0.0f) {
            int hurtAlly = -1;
            float lowestPct = 0.72f;
            for (int a = 0; a < (int)gs.npcs.size(); ++a) {
                if (!gs.npcs[a].isMilitia && !gs.npcs[a].isHiredMerc && !gs.npcs[a].isLord && !gs.npcs[a].isAdventurer) continue;
                float aMax = GetAdventurerMaxHp(gs.npcs[a]);
                float pct = gs.npcs[a].health / fmaxf(1.0f, aMax);
                if (pct < lowestPct && GridDist(troop.gridPos.x, troop.gridPos.y, gs.npcs[a].gridPos.x, gs.npcs[a].gridPos.y) <= 4.5f) {
                    lowestPct = pct;
                    hurtAlly = a;
                }
            }
            if (hurtAlly >= 0) {
                float healAmt = (troop.archetype == ARCH_HIGH_PRIEST) ? 34.0f : 24.0f;
                for (auto& ally : gs.npcs) {
                    if (GridDist(troop.gridPos.x, troop.gridPos.y, ally.gridPos.x, ally.gridPos.y) <= 4.0f) {
                        ally.health = fminf(GetAdventurerMaxHp(ally), ally.health + healAmt);
                        ally.hasFrostbite = false;
                    }
                }
                troop.classSkillCooldown = 8.0f;
                TriggerNpcAttackAnim(troop, gs.npcs[hurtAlly].gridPos, 2, 0.48f);
                SpawnWorldEffect(gs, troop.gridPos, 3.8f, COLOR_GOLD, 1, 0.75f);
                PlayWorldSfx(SFX_HEAL, troop.gridPos, 0.85f);
                gs.floatTexts.push_back(FloatingText{ TR("★성역 치유!", "★Sanctuary!"), GetIsometricPos(troop.gridPos.x, troop.gridPos.y), 1.6f, COLOR_GOLD });
            }
        }

        float speedBonus = (troop.enchantType == 2) ? 1.12f : 1.0f;
        if (gs.lordSkillBuffTimer > 0.0f && gs.lordActiveBuffOrigin == (int)LORD_CAPTAIN && IsWithinLordAura(gs, troop.gridPos)) {
            speedBonus *= 1.25f;
        }
        float effSpeedMult = fStats.speedMult * speedBonus;
        float wDurMult = GetWeaponDurabilityMult(troop);
        float baseAtk = troop.isLord ? 16.0f : 10.0f;
        float gearAtk = (troop.weaponTier * (troop.isLord ? 8.0f : 7.0f) + troop.enhanceLevel * 4.0f) * wDurMult;
        if (gs.lordSkillBuffTimer > 0.0f && gs.lordActiveBuffOrigin == (int)LORD_SMITH && IsWithinLordAura(gs, troop.gridPos)) {
            gearAtk += 8.0f; // Field Temper forged bonus!
        }
        float dmg = baseAtk + gearAtk;
        if (troop.isAdventurer) dmg += 4.0f + 3.0f * (troop.adventurerLevel - 1);
        dmg *= fStats.atkMult;
        if (gs.veteranDrillmasters > 0 && (troop.isMilitia || troop.isGuard || troop.isLord)) {
            dmg *= (1.0f + 0.10f * (float)gs.veteranDrillmasters);
        }
        if (gs.activeLegacyPerk == ENDING_IRON_CITADEL && (troop.isMilitia || troop.isGuard || troop.isLord)) {
            dmg *= 1.20f;
        }
        if (troop.vengeanceTimer > 0.0f) dmg *= 1.25f;
        if (troop.enchantType == 1) dmg *= 1.15f;
        else if (troop.enchantType == 2) dmg *= 1.10f;
        else if (troop.enchantType == 3) dmg *= 1.25f;
        else if (troop.enchantType == 4) dmg *= 1.20f;
        bool bloodCrit = false;
        if (troop.namedTrait == 1) {
            dmg *= 1.10f;
            if (GetRandomValue(1, 100) <= 15) { dmg *= 1.50f; bloodCrit = true; }
        }
        if (gs.lordSkillBuffTimer > 0.0f && gs.lordActiveBuffOrigin == (int)LORD_SMITH && IsWithinLordAura(gs, troop.gridPos)) {
            dmg *= 1.15f;
        }
        if (troop.stamina < 30.0f) dmg *= 0.75f;

        if (mIdx >= 0) {
            Monster& enemy = gs.monsters[mIdx];
            float dist = GridDist(troop.gridPos.x, troop.gridPos.y, enemy.gridPos.x, enemy.gridPos.y);
            float atkReach = 0.9f;
            if (troop.isLord && gs.lordOrigin == LORD_SCHOLAR) atkReach = 3.5f;
            else if (troop.isAdventurer && troop.advClass == ADV_ARCHER) atkReach = (troop.archetype == ARCH_MARKSMAN) ? 6.0f : 4.5f;
            else if (troop.isAdventurer && troop.advClass == ADV_MAGE) atkReach = 4.0f;
            else if (troop.isAdventurer && troop.advClass == ADV_CLERIC) atkReach = 3.5f;
            if (dist > atkReach) {
                troop.stamina = fmaxf(0.0f, troop.stamina - 1.2f * dt * timeScale);
                int tx = ClampGridCoord((int)floor(enemy.gridPos.x + 0.5f));
                int ty = ClampGridCoord((int)floor(enemy.gridPos.y + 0.5f));
                if (troop.path.empty() || (int)troop.path.back().x != tx || (int)troop.path.back().y != ty) {
                    troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), tx, ty, gs.grid);
                    troop.targetNodeIndex = 0;
                }
                if (troop.targetNodeIndex < (int)troop.path.size()) {
                    AdvanceTroopPath(gs, troop, dt, timeScale, 1.45f * effSpeedMult);
                } else {
                    float mdx = enemy.gridPos.x - troop.gridPos.x, mdy = enemy.gridPos.y - troop.gridPos.y;
                    float md = sqrtf(mdx * mdx + mdy * mdy);
                    float step = fminf(md, troop.moveSpeed * 1.25f * effSpeedMult * dt * timeScale);
                    if (md > 0.01f) {
                        troop.facingDir = ComputeIsoFacing4(mdx, mdy, troop.facingDir);
                        troop.walkTimer += dt;
                        troop.gridPos.x += (mdx / md) * step;
                        troop.gridPos.y += (mdy / md) * step;
                    }
                }
            } else {
                troop.walkTimer += dt;
                troop.forageTimer += dt * timeScale;
                if (troop.forageTimer >= 1.0f) {
                    troop.forageTimer = (troop.namedTrait == 4) ? 0.12f : 0.0f; // Masterwork +12% attack speed!
                    troop.stamina = fmaxf(0.0f, troop.stamina - ((gs.formation == FORM_WEDGE) ? 1.8f : 1.0f));
                    bool flanked = (enemy.hasTarget && enemy.targetNpcId != troop.id && enemy.targetNpcId != -1);
                    float finalDmg = flanked ? (dmg * 1.30f) : dmg;
                    if (troop.enchantType == 1) {
                        enemy.poisonTimer = 3.0f; // Venom Poison DoT!
                        enemy.lastPoisonerNpcId = troop.id;
                    }
                    else if (troop.enchantType == 2 && (enemy.type == SLIME || enemy.type == WOLF)) finalDmg *= 1.20f;
                    else if (troop.enchantType == 3 && (enemy.type == ORC || enemy.type == DEMON_KNIGHT)) {
                        finalDmg *= 1.35f;
                        if (GetRandomValue(1, 100) <= 25) enemy.attackTimer -= 0.7f; // Crushing Stagger!
                    }
                    if (troop.namedTrait == 2 && enemy.type == DEMON_KNIGHT) {
                        finalDmg *= 1.25f;
                        SpawnWorldEffect(gs, enemy.gridPos, 1.3f, COLOR_DARK_CORE, 2, 0.40f);
                    }
                    if (HasEdict(gs, EDICT_WAR_CONSCRIPTION) && (troop.isMilitia || troop.isGuard)) {
                        finalDmg *= 1.20f;
                    }
                    if (troop.isAdventurer) {
                        if (troop.advClass == ADV_MAGE) finalDmg *= 1.15f;
                        else if (troop.advClass == ADV_CLERIC && (enemy.type == ORC || enemy.type == DEMON_KNIGHT)) {
                            finalDmg *= (troop.archetype == ARCH_INQUISITOR) ? 1.50f : 1.25f;
                        }
                        if (troop.archetype == ARCH_BERSERKER && troop.health < GetAdventurerMaxHp(troop) * 0.60f) {
                            finalDmg *= 1.35f;
                        }
                        if (IsPartyGoldenSynergyActive(gs, troop)) finalDmg *= 1.20f;
                    }
                    if (gs.factionRep[FACTION_CLERGY] >= 75) {
                        finalDmg *= 1.15f;
                    }
                    if (IsTileUnderWard(gs, enemy.gridPos.x, enemy.gridPos.y, WARD_SANCTIFIED)) {
                        finalDmg *= GetConfig().combat.ward.sanctifiedDmgMult;
                    }
                    finalDmg *= GetTraitCombatAtkMult(troop.personalTrait);
                    enemy.health -= finalDmg;
                    bool isMercArcher = (troop.isAdventurer && troop.advClass == ADV_ARCHER);
                    bool isMercMage   = (troop.isAdventurer && troop.advClass == ADV_MAGE);
                    bool isMercCleric = (troop.isAdventurer && troop.advClass == ADV_CLERIC);
                    bool isScholarLord = (troop.isLord && gs.lordOrigin == LORD_SCHOLAR);
                    int tAtkKind = isMercArcher ? 1 : ((isScholarLord || isMercMage || isMercCleric) ? 2 : 0);
                    TriggerNpcAttackAnim(troop, enemy.gridPos, tAtkKind, 0.42f);
                    TriggerMonsterHitReaction(enemy, troop.gridPos);
                    if (troop.enchantType == 4) {
                        troop.health = fminf(GetAdventurerMaxHp(troop), troop.health + 8.0f);
                    }
                    Vector2 hw = GetIsometricPos(enemy.gridPos.x, enemy.gridPos.y);
                    if (isScholarLord || isMercMage || isMercCleric) {
                        Color boltCol = isMercCleric ? COLOR_GOLD : (isMercMage ? GetAdventurerClassColor(ADV_MAGE) : COLOR_DARK_CORE);
                        Arrow mBolt;
                        mBolt.currentPos = GetIsometricPos(troop.gridPos.x, troop.gridPos.y);
                        mBolt.currentPos.y -= 18.0f;
                        mBolt.targetWorldPos = hw;
                        mBolt.speed = GetConfig().combat.watchtower.arrowSpeed;
                        mBolt.damage = 0.0f;
                        mBolt.active = true;
                        mBolt.isMagic = true;
                        mBolt.tint = boltCol;
                        gs.arrows.push_back(mBolt);
                        if (isMercMage) {
                            float splashR = (troop.classSkillCooldown <= 0.0f) ? ((troop.archetype == ARCH_ARCHMAGE) ? 3.2f : 2.5f) : 1.6f;
                            float splashMult = (troop.classSkillCooldown <= 0.0f) ? 0.65f : 0.35f;
                            if (troop.classSkillCooldown <= 0.0f) troop.classSkillCooldown = 10.0f;
                            for (size_t sm = 0; sm < gs.monsters.size(); ++sm) {
                                if ((int)sm == mIdx) continue;
                                if (GridDist(enemy.gridPos.x, enemy.gridPos.y, gs.monsters[sm].gridPos.x, gs.monsters[sm].gridPos.y) <= splashR) {
                                    gs.monsters[sm].health -= finalDmg * splashMult;
                                }
                            }
                            SpawnWorldEffect(gs, enemy.gridPos, splashR, boltCol, 0, 0.45f);
                        } else {
                            SpawnWorldEffect(gs, enemy.gridPos, 1.0f, boltCol, 2, 0.35f);
                        }
                        SpawnImpactSparks(gs, enemy.gridPos, boltCol, 8, 2);
                        PlayWorldSfx(SFX_MAGIC, troop.gridPos, 0.85f);
                        NotifyCombatAudioActivity(0.85f);
                    } else if (isMercArcher) {
                        Arrow arr;
                        arr.currentPos = GetIsometricPos(troop.gridPos.x, troop.gridPos.y);
                        arr.currentPos.y -= 16.0f;
                        arr.targetWorldPos = hw;
                        arr.speed = GetConfig().combat.watchtower.arrowSpeed;
                        arr.damage = 0.0f;
                        arr.active = true;
                        gs.arrows.push_back(arr);
                        if (troop.classSkillCooldown <= 0.0f) {
                            troop.classSkillCooldown = 9.0f;
                            int extraHits = 0;
                            for (size_t sm = 0; sm < gs.monsters.size() && extraHits < 2; ++sm) {
                                if ((int)sm == mIdx) continue;
                                if (GridDist(troop.gridPos.x, troop.gridPos.y, gs.monsters[sm].gridPos.x, gs.monsters[sm].gridPos.y) <= atkReach + 1.0f) {
                                    gs.monsters[sm].health -= finalDmg * 0.70f;
                                    extraHits++;
                                }
                            }
                            SpawnWorldEffect(gs, enemy.gridPos, 1.8f, COLOR_SURPLUS, 2, 0.40f);
                        }
                        PlayWorldSfx(SFX_BOW, troop.gridPos, 0.82f);
                        NotifyCombatAudioActivity(0.80f);
                    } else {
                        Color slCol = troop.isLord ? COLOR_GOLD : (bloodCrit ? COLOR_HEALTH : COLOR_MILITIA);
                        SpawnCombatSlash(gs, troop.gridPos, enemy.gridPos, slCol, troop.isLord ? 23.0f : 19.0f);
                        SpawnImpactSparks(gs, enemy.gridPos, slCol, bloodCrit ? 10 : 6, 1);
                        PlayWorldSfx(SFX_SWORD, troop.gridPos, bloodCrit ? 0.92f : 0.76f);
                        if (bloodCrit) TriggerCameraShake(2.8f);
                        NotifyCombatAudioActivity(0.85f);
                    }
                    std::string tag = troop.isLord ? TR("영주", "Lord") : (troop.isMilitia ? "Militia" : "Merc");
                    if (bloodCrit) tag += TR(" ★혈전!", " ★CRIT!");
                    else if (flanked) tag += TR(" 측면!", " Flank!");
                    gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)finalDmg) + " (" + tag + ")", hw, 1.1f, troop.isLord ? COLOR_GOLD : COLOR_MILITIA });
                    enemy.hasTarget = true;
                    enemy.targetNpcId = troop.id;
                    enemy.roamTarget = troop.gridPos;
                    if (enemy.health <= 0.0f) {
                        HandleMonsterKilled(gs, mIdx, troop.id);
                    }
                }
            }
        } else if (dIdx >= 0 && !gs.dungeons[dIdx].cleared) {
            Dungeon& dng = gs.dungeons[dIdx];
            float dist = GridDist(troop.gridPos.x, troop.gridPos.y, (float)dng.x, (float)dng.y);
            if (dist > 1.1f) {
                if (troop.path.empty() || (int)troop.path.back().x != dng.x || (int)troop.path.back().y != dng.y) {
                    troop.path = FindPathBFS((int)floor(troop.gridPos.x + 0.5f), (int)floor(troop.gridPos.y + 0.5f), dng.x, dng.y, gs.grid);
                    troop.targetNodeIndex = 0;
                }
                if (troop.targetNodeIndex < (int)troop.path.size()) {
                    AdvanceTroopPath(gs, troop, dt, timeScale, 1.45f * effSpeedMult);
                }
            } else {
                troop.walkTimer += dt;
                troop.forageTimer += dt * timeScale;
                if (troop.forageTimer >= 1.0f) {
                    troop.forageTimer = (troop.namedTrait == 4) ? 0.12f : 0.0f;
                    float siegeDmg = (troop.namedTrait == 2) ? (dmg * 1.25f) : dmg;
                    if (dng.modifier == 1 && troop.namedTrait != 2) siegeDmg *= 0.75f; // Fortified Gate!
                    if (troop.isAdventurer && troop.archetype == ARCH_INQUISITOR) siegeDmg *= 1.40f;
                    dng.health -= siegeDmg;
                    ApplyEquipmentWear(gs, troop, 1.5f, 0.0f);
                    TriggerNpcAttackAnim(troop, Vector2{ (float)dng.x, (float)dng.y }, 0, 0.42f);
                    SpawnCombatSlash(gs, troop.gridPos, Vector2{ (float)dng.x, (float)dng.y }, troop.isLord ? COLOR_GOLD : COLOR_MILITIA, 20.0f);
                    SpawnImpactSparks(gs, Vector2{ (float)dng.x, (float)dng.y }, COLOR_DARK_CORE, 6, 1);
                    Vector2 dw = GetIsometricPos((float)dng.x, (float)dng.y);
                    gs.floatTexts.push_back(FloatingText{ "-" + std::to_string((int)siegeDmg) + " Siege", dw, 1.1f, COLOR_DARK_CORE });
                    // Trigger Dungeon HP-Threshold Warden Boss Waves (66% & 33%)
                    if (dng.health > 0.0f) {
                        if (dng.phaseTriggered < 1 && dng.health <= dng.maxHealth * 0.66f) TriggerDungeonPhaseWave(gs, dng, 1);
                        else if (dng.phaseTriggered < 2 && dng.health <= dng.maxHealth * 0.33f) TriggerDungeonPhaseWave(gs, dng, 2);
                    }
                    if (dng.health <= 0.0f) {
                        dng.health = 0.0f;
                        dng.cleared = true;
                        ApplyEquipmentWear(gs, troop, GetConfig().combat.durability.wearHeavy, 0.0f);
                        TryEngraveNamedWeapon(gs, troop, 2);
                        int bonus = GetConfig().combat.dungeons.clearBountyPerTier * dng.tier;
                        if (dng.modifier == 4) bonus = (int)roundf((float)bonus * 1.50f); // Treasure Vault!
                        gs.gold += bonus;
                        gs.econ.dailyTax += bonus;
                        gs.droppedItems.push_back(DroppedItem{ ITEM_DARK_CORE, Vector2{ (float)dng.x, (float)dng.y },
                                                               (dng.modifier == 4 ? 3 : 2), true });
                        std::string clrMsg = (GetLanguage() == LANG_KO)
                            ? ("던전 정복: " + GetDungeonDisplayName(dng) + "! (제국 포상금 +" + std::to_string(bonus) + "g)")
                            : ("DUNGEON CLEARED: " + dng.name + "! (+" + std::to_string(bonus) + "g Empire Bounty)");
                        ShowBanner(gs, clrMsg, COLOR_DARK_CORE, 4.5f);
                        PlayUiSfx(SFX_LEVELUP, 1.0f);
                        TriggerCameraShake(4.2f);
                        AddChronicleEntry(gs, 1, clrMsg, dng.x, dng.y);
                        gs.dungeonsClearedTotal++;
                        int gRepGain = 35 * dng.tier;
                        if (gs.ruleset.challenge == CHALLENGE_GUILD_ONLY) gRepGain = (int)roundf((float)gRepGain * 1.20f);
                        AddGuildReputation(gs, gRepGain);
                        AdjustFactionRep(gs, FACTION_CROWN, 6);
                        AdjustFactionRep(gs, FACTION_ADVENTURERS, 5);
                        EvaluateChallengeAndEnding(gs);
                        troop.orderTargetDungeonId = -1;
                        troop.hasManualOrder = false;
                    }
                }
            }
        } else if (troop.hasManualOrder) {
            float dist = GridDist(troop.gridPos.x, troop.gridPos.y, troop.orderPos.x, troop.orderPos.y);
            if (dist > 0.12f) {
                troop.stamina = fmaxf(0.0f, troop.stamina - 0.8f * dt * timeScale);
                if (troop.targetNodeIndex < (int)troop.path.size()) {
                    AdvanceTroopPath(gs, troop, dt, timeScale, 1.35f * effSpeedMult);
                } else {
                    float mdx = troop.orderPos.x - troop.gridPos.x, mdy = troop.orderPos.y - troop.gridPos.y;
                    float md = sqrtf(mdx * mdx + mdy * mdy);
                    float step = fminf(md, troop.moveSpeed * effSpeedMult * dt * timeScale);
                    if (md > 0.05f) {
                        troop.facingDir = ComputeIsoFacing4(mdx, mdy, troop.facingDir);
                        troop.walkTimer += dt;
                        troop.gridPos.x += (mdx / md) * step;
                        troop.gridPos.y += (mdy / md) * step;
                    }
                }
            } else {
                troop.walkTimer = 0.0f;
                troop.stamina = fminf(100.0f, troop.stamina + 4.5f * dt * timeScale);
                troop.morale = fminf(maxMor, troop.morale + 2.5f * dt * timeScale);
                // Hired Mercs hold formation after reaching orderPos instead of abandoning formation to tavern/slimes!
                if (troop.isLord) {
                    troop.hasManualOrder = false;
                }
            }
        } else {
            troop.stamina = fminf(100.0f, troop.stamina + 4.5f * dt * timeScale);
            troop.morale = fminf(maxMor, troop.morale + 2.5f * dt * timeScale);
        }
    }

    // 3. Check Demon Army Invasion Resolution
    if (gs.invasionActive) {
        int raidersLeft = 0;
        for (const auto& m : gs.monsters) {
            if (m.isInvasionRaider) raidersLeft++;
        }
        if (raidersLeft == 0 && gs.invasionSubWave == 0) {
            gs.invasionActive = false;
            gs.invasionsRepelled++;
            int bonus = GetConfig().combat.invasion.bountyBase * gs.invasionWave;
            gs.gold += bonus;
            gs.econ.dailyTax += bonus;
            if (gs.invasionWave >= 2) gs.townDarkCore += 1;
            bool engravedDefender = false;
            for (auto& n : gs.npcs) {
                n.morale = fminf(GetEffectiveMaxMorale(gs, n), n.morale + 25.0f);
                n.mood = fminf(100.0f, n.mood + 15.0f);
                if (!n.isSleeping && (n.isLord || n.isMilitia || n.isAdventurer || n.isGuard)) {
                    TriggerNpcAttackAnim(n, Vector2{ n.gridPos.x + 1.0f, n.gridPos.y + 1.0f }, 4, 0.95f);
                    TriggerNpcEmote(n, 7, 3.0f);
                }
                if (!engravedDefender && (n.isLord || n.isMilitia || n.isAdventurer) &&
                    n.weaponTier >= 1 && n.namedTrait == 0) {
                    engravedDefender = TryEngraveNamedWeapon(gs, n, 3);
                }
            }
            std::string repMsg = (GetLanguage() == LANG_KO)
                ? ("마왕군 제" + std::to_string(gs.invasionWave) + "파 격퇴! (포상 +" + std::to_string(bonus) + "g)")
                : ("DEMON WAVE " + std::to_string(gs.invasionWave) + " REPELLED! (+" + std::to_string(bonus) + "g Bounty)");
            ShowBanner(gs, repMsg, COLOR_GOLD, 5.0f);
            PlayUiSfx(SFX_LEVELUP, 1.0f);
            TriggerCameraShake(3.8f);
            AddChronicleEntry(gs, 1, repMsg, 20, 20);
            AddGuildReputation(gs, 30);
            EvaluateChallengeAndEnding(gs);
        }
    }

    UpdateCampaign(gs);
}

void UpdateCampaign(GameState& gs) {
    int woodcutters = 0, farmlands = 0, inns = 0, blacksmiths = 0, upgradedHouses = 0;
    for (int y = 0; y < GRID_SIZE; ++y) {
        for (int x = 0; x < GRID_SIZE; ++x) {
            const Building& b = gs.grid[y][x];
            if (b.isRuined) continue;
            if (b.type == WOODCUTTER) woodcutters++;
            else if (b.type == FARMLAND) farmlands++;
            else if (b.type == ADVENTURER_LODGING) inns++;
            else if (b.type == BLACKSMITH) blacksmiths++;
            else if (b.type == PEASANT_HUT && b.level >= 2) upgradedHouses++;
        }
    }

    int totalPop = (int)gs.npcs.size();
    bool anyAdvHasRunic = false;
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer && n.weaponTier >= 2) anyAdvHasRunic = true;
    }
    int completedQuests = 0;
    for (const auto& q : gs.quests) {
        if (q.completed) completedQuests++;
    }
    bool allDungeonsCleared = !gs.dungeons.empty();
    for (const auto& d : gs.dungeons) {
        if (!d.cleared) allDungeonsCleared = false;
    }

    const CampaignSpec& cp = GetConfig().combat.campaign;
    if (gs.campaignStage == 1) {
        if (woodcutters >= 1 && farmlands >= 1 && inns >= 1 && (totalPop >= 7 || upgradedHouses >= 1)) {
            gs.campaignStage = 2;
            gs.gold += cp.stage1Grant;
            gs.econ.dailyTax += cp.stage1Grant;
            std::string bMsg = (GetLanguage() == LANG_KO)
                ? ("1단계 완료! 제국 지원금 +" + std::to_string(cp.stage1Grant) + "g. 대장간·영토 확장을 진행하세요!")
                : ("STAGE 1 COMPLETE! Empire Grant +" + std::to_string(cp.stage1Grant) + "g. Forge Weapons & Expand Border!");
            ShowBanner(gs, bMsg, COLOR_GOLD, 5.0f);
        }
    } else if (gs.campaignStage == 2) {
        if (gs.territoryLevel >= 2 && blacksmiths >= 1 && (gs.townRareWeapons >= 1 || anyAdvHasRunic || completedQuests >= 1)) {
            gs.campaignStage = 3;
            gs.gold += cp.stage2Grant;
            gs.econ.dailyTax += cp.stage2Grant;
            std::string bMsg = (GetLanguage() == LANG_KO)
                ? ("2단계 완료! 제국 지원금 +" + std::to_string(cp.stage2Grant) + "g. 접경의 모든 던전을 정복하세요!")
                : ("STAGE 2 COMPLETE! Empire Grant +" + std::to_string(cp.stage2Grant) + "g. Conquer All Frontier Dungeons!");
            ShowBanner(gs, bMsg, COLOR_GOLD, 5.0f);
        }
    } else if (gs.campaignStage == 3) {
        if (gs.territoryLevel >= 3 && allDungeonsCleared) {
            gs.campaignStage = 4;
            gs.gold += cp.stage3Grant;
            gs.econ.dailyTax += cp.stage3Grant;
            std::string bMsg = (GetLanguage() == LANG_KO)
                ? ("접경 구역 완전 제압! (+" + std::to_string(cp.stage3Grant) + "g) 시청에서 다음 개척 구역으로 진출하세요!")
                : ("FRONTIER SECTOR SECURED! (+" + std::to_string(cp.stage3Grant) + "g) Advance Sector via Town Hall!");
            ShowBanner(gs, bMsg, COLOR_MOOD, 6.0f);
            EvaluateChallengeAndEnding(gs);
        }
    }
}
