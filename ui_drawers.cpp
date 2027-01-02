#include "ui_drawers.h"
#include "assets.h"
#include "audio.h"
#include "config.h"
#include "loc.h"
#include "military.h"
#include "renderer.h"
#include "rlgl.h"
#include "settlement_systems.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static const int PANEL_X = UI_PANEL_X;
static const int PANEL_Y = UI_PANEL_Y;
static const int PANEL_W = UI_PANEL_W;
static const int PANEL_H = UI_PANEL_H;

static const Color COL_HAIRLINE     = UI_COL_HAIRLINE;
static const Color COL_HAIRLINE_HOV = UI_COL_HAIRLINE_HOV;

static void DrawCheckTag(float x, float y, bool ok, const char* lbl, float fontSize) {
    Color col = ok ? GetSemanticGoodColor() : GetSemanticBadColor();
    float cy = y + fontSize * 0.56f;
    if (ok) {
        DrawLineEx(Vector2{ x + 1.0f, cy - 0.5f }, Vector2{ x + 3.6f, cy + 2.4f }, 1.6f, col);
        DrawLineEx(Vector2{ x + 3.6f, cy + 2.4f }, Vector2{ x + 8.4f, cy - 3.4f }, 1.6f, col);
    } else {
        DrawLineEx(Vector2{ x + 1.5f, cy - 3.0f }, Vector2{ x + 7.5f, cy + 3.0f }, 1.6f, col);
        DrawLineEx(Vector2{ x + 7.5f, cy - 3.0f }, Vector2{ x + 1.5f, cy + 3.0f }, 1.6f, col);
    }
    DrawTextUI(lbl, x + 12.0f, y, fontSize, col);
}

static const char* GetMonsterName(MonsterType mt) {
    switch (mt) {
        case SLIME:        return TR("슬라임", "Slime");
        case WOLF:         return TR("늑대", "Wolf");
        case ORC:          return TR("오크", "Orc");
        case DEMON_KNIGHT: return TR("마왕기사", "Demon Knight");
        default:           return TR("몬스터", "Monster");
    }
}

static const MonsterSpec& GetMonsterSpec(MonsterType mt) {
    const CombatConfig& cc = GetConfig().combat;
    switch (mt) {
        case SLIME:        return cc.slime;
        case WOLF:         return cc.wolf;
        case ORC:          return cc.orc;
        case DEMON_KNIGHT: return cc.demonKnight;
        default:           return cc.slime;
    }
}


static const char* GetEnchantChoiceShort(int choice) {
    switch (choice) {
        case 1: return TR("맹독", "Venom");
        case 2: return TR("야수", "Beast");
        case 3: return TR("분쇄", "Crush");
        case 4: return TR("흡혈", "Vamp");
        default: return TR("자동", "Auto");
    }
}

static const char* GetFactionPenaltyDesc(FactionId f) {
    switch (f) {
        case FACTION_CROWN:       return TR("30미만 패널티: 세수 -20% · 영토 확장비 +25%", "<30 Penalty: Tax -20% · Expansion +25%");
        case FACTION_MERCHANTS:   return TR("30미만 패널티: 상단 금수 (수출 -20% · 수입 +20%)", "<30 Penalty: Embargo (Exp -20% · Imp +20%)");
        case FACTION_ADVENTURERS: return TR("30미만 패널티: 길드 보이콧 (용병비 +30%)", "<30 Penalty: Boycott (Merc fee +30%)");
        case FACTION_CLERGY:      return TR("30미만 패널티: 성무정지 (기분 -10 · 소요↑)", "<30 Penalty: Interdict (Mood -10 · Unrest↑)");
        default:                  return "";
    }
}

static int FindReadyPartyForDungeon(const GameState& gs, int dungeonId) {
    int fallbackId = -1;
    for (const auto& p : gs.parties) {
        if (p.memberIds.empty()) continue;
        if (p.mission == PARTY_IDLE) return p.id;
        if (fallbackId < 0 && !(p.mission == PARTY_RAID_DUNGEON && p.targetDungeonId == dungeonId)) {
            fallbackId = p.id;
        }
    }
    return fallbackId;
}

// ============================================================================
// LEFT SIDE DRAWER CLICK INTERACTIONS (13 PANELS)
// ============================================================================
void HandleDrawerInteractions(GameState& gs, UIState& ui, Vector2 mousePos) {
    mousePos = MapUiToDrawerLocal(mousePos);
    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)(PANEL_X + PANEL_W - 34), (float)(PANEL_Y + 8), 26.0f, 26.0f })) {
        ClearInspectSelection(ui);
        PlayUiSfx(SFX_UI_CLICK, 0.75f);
        return;
    }

    if (ui.activePanel == PANEL_NPC && ui.selectedNpcIndex >= 0 && ui.selectedNpcIndex < (int)gs.npcs.size()) {
        NPC& npc = gs.npcs[ui.selectedNpcIndex];
        if (npc.isLord) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 464, 182.0f, 36.0f })) {
                RecallLordToHall(gs);
                ClearInspectSelection(ui);
                PlayUiSfx(SFX_UI_CLICK);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 464, 182.0f, 36.0f })) {
                TriggerLordCommandSkill(gs);
            }
        } else {
            int repCost = ComputeNpcTotalRepairCost(npc);
            bool canHire = (npc.isAdventurer && !npc.isHiredMerc);
            bool canEnchant = (npc.weaponTier >= 1 && npc.enchantType == 0);
            if (canHire && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 216, (float)PANEL_Y + 464, 174.0f, 36.0f })) {
                HireAdventurerMerc(gs, ui.selectedNpcIndex);
                PlayUiSfx(SFX_GOLD, 0.75f);
            } else if (repCost > 0 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 464, 168.0f, 36.0f })) {
                RepairNpcEquipment(gs, ui.selectedNpcIndex, npc.isMilitia);
                PlayUiSfx(SFX_WORK_SMITH, 0.78f);
            } else if (canEnchant) {
                Rectangle cycEncR{}, doEncR{};
                if (canHire && repCost == 0) {
                    cycEncR = { (float)PANEL_X + 18,  (float)PANEL_Y + 464, 88.0f, 36.0f };
                    doEncR  = { (float)PANEL_X + 110, (float)PANEL_Y + 464, 100.0f, 36.0f };
                } else if (repCost > 0 || npc.isMilitia || npc.isHiredMerc) {
                    cycEncR = { (float)PANEL_X + 192, (float)PANEL_Y + 464, 86.0f, 36.0f };
                    doEncR  = { (float)PANEL_X + 282, (float)PANEL_Y + 464, 108.0f, 36.0f };
                } else {
                    cycEncR = { (float)PANEL_X + 18,  (float)PANEL_Y + 464, 168.0f, 36.0f };
                    doEncR  = { (float)PANEL_X + 194, (float)PANEL_Y + 464, 196.0f, 36.0f };
                }
                if (CheckCollisionPointRec(mousePos, cycEncR)) {
                    ui.selectedEnchantChoice = (ui.selectedEnchantChoice + 1) % 5;
                    PlayUiSfx(SFX_UI_CLICK, 0.8f);
                } else if (CheckCollisionPointRec(mousePos, doEncR)) {
                    if (EnchantNpcWeapon(gs, ui.selectedNpcIndex, ui.selectedEnchantChoice)) {
                        PlayUiSfx(SFX_MAGIC, 0.8f);
                    }
                }
            }
        }
    } else if (ui.activePanel == PANEL_HOUSE && ui.selectedTileX >= 0 && ui.selectedTileY >= 0) {
        Building& hb = gs.grid[ui.selectedTileY][ui.selectedTileX];
        if (hb.level >= 2) {
            BackyardType bts[3] = { BACKYARD_VEGETABLE, BACKYARD_COOP, BACKYARD_HEARTH };
            for (int idx = 0; idx < 3; ++idx) {
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + idx * 126, (float)PANEL_Y + 388, 120.0f, 36.0f })) {
                    if (InstallHouseBackyard(gs, ui.selectedTileX, ui.selectedTileY, bts[idx])) PlayUiSfx(SFX_BUILD, 0.8f);
                }
            }
        }
        if (hb.level < 3 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 464, 240.0f, 36.0f })) {
            UpgradePeasantHut(gs, ui.selectedTileX, ui.selectedTileY);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 266, (float)PANEL_Y + 464, 124.0f, 36.0f })) {
            hb.autoUpgradeAllowed = !hb.autoUpgradeAllowed;
            PlayUiSfx(SFX_UI_CLICK);
        }
    } else if (ui.activePanel == PANEL_WORKPLACE && ui.selectedTileX >= 0 && ui.selectedTileY >= 0) {
        Building& wp = gs.grid[ui.selectedTileY][ui.selectedTileX];
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 104, 184.0f, 34.0f })) {
            std::vector<int> fams = GetUniqueFamilyIds(gs);
            if (fams.empty()) {
                wp.assignedFamilyId = 0;
            } else {
                auto it = std::find(fams.begin(), fams.end(), wp.assignedFamilyId);
                if (it == fams.end() || (it + 1) == fams.end()) wp.assignedFamilyId = fams[0];
                else wp.assignedFamilyId = *(it + 1);
            }
            PlayUiSfx(SFX_UI_CLICK);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 210, (float)PANEL_Y + 104, 180.0f, 34.0f })) {
            wp.assignedFamilyId = 0;
            PlayUiSfx(SFX_UI_CLICK);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 202, (float)PANEL_Y + 150, 32.0f, 28.0f })) {
            wp.maxWorkers = std::max(0, GetBuildingMaxWorkers(wp) - 1);
            PlayUiSfx(SFX_UI_CLICK, 0.8f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 240, (float)PANEL_Y + 150, 32.0f, 28.0f })) {
            wp.maxWorkers = std::min(6, GetBuildingMaxWorkers(wp) + 1);
            PlayUiSfx(SFX_UI_CLICK, 0.8f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 278, (float)PANEL_Y + 150, 52.0f, 28.0f })) {
            wp.maxWorkers = -1;
            PlayUiSfx(SFX_UI_CLICK, 0.8f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 336, (float)PANEL_Y + 150, 54.0f, 28.0f })) {
            wp.rosterPinned = !wp.rosterPinned;
            PlayUiSfx(SFX_UI_CLICK, 0.8f);
        }
        if (wp.type == BLACKSMITH) {
            auto tryDirectEnhance = [&]() {
                int lIdx = FindLordNpcIndex(gs);
                int targetEnh = (lIdx >= 0 && gs.npcs[lIdx].weaponTier >= 1 && gs.npcs[lIdx].enhanceLevel < 5) ? lIdx : -1;
                if (targetEnh < 0) {
                    for (size_t ni = 0; ni < gs.npcs.size(); ++ni) {
                        if ((gs.npcs[ni].isMilitia || gs.npcs[ni].isAdventurer) && gs.npcs[ni].weaponTier >= 1 && gs.npcs[ni].enhanceLevel < 5) {
                            targetEnh = (int)ni; break;
                        }
                    }
                }
                if (targetEnh >= 0) {
                    if (EnhanceNpcWeaponDirect(gs, targetEnh, true)) PlayUiSfx(SFX_LEVELUP, 0.8f);
                    else PlayUiSfx(SFX_WORK_SMITH, 0.7f);
                } else {
                    ShowBanner(gs, TR("강화 가능한 무기를 장비한 영주·병력이 없습니다.", "No Lord or combatant with an enhanceable weapon."), COLOR_TEXT_MUTED, 2.2f);
                }
            };
            if (wp.craftQueueIron > 0 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 172, (float)PANEL_Y + 294, 28.0f, 36.0f })) {
                wp.craftQueueIron--;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 294, wp.craftQueueIron > 0 ? 150.0f : 182.0f, 36.0f })) {
                wp.craftQueueIron++;
                PlayUiSfx(SFX_UI_CLICK, 0.8f);
            } else if (wp.craftQueueRunic > 0 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 362, (float)PANEL_Y + 294, 28.0f, 36.0f })) {
                wp.craftQueueRunic--;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 294, wp.craftQueueRunic > 0 ? 150.0f : 182.0f, 36.0f })) {
                wp.craftQueueRunic++;
                PlayUiSfx(SFX_UI_CLICK, 0.8f);
            } else if (wp.craftQueueIronArmor > 0 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 172, (float)PANEL_Y + 338, 28.0f, 36.0f })) {
                wp.craftQueueIronArmor--;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 338, wp.craftQueueIronArmor > 0 ? 150.0f : 182.0f, 36.0f })) {
                wp.craftQueueIronArmor++;
                PlayUiSfx(SFX_UI_CLICK, 0.8f);
            } else if (wp.craftQueueRunicArmor > 0 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 362, (float)PANEL_Y + 338, 28.0f, 36.0f })) {
                wp.craftQueueRunicArmor--;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 338, wp.craftQueueRunicArmor > 0 ? 150.0f : 182.0f, 36.0f })) {
                wp.craftQueueRunicArmor++;
                PlayUiSfx(SFX_UI_CLICK, 0.8f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 382, 182.0f, 32.0f })) {
                wp.autoCraftIron = !wp.autoCraftIron;
                PlayUiSfx(SFX_UI_CLICK);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 382, 182.0f, 32.0f })) {
                if (RepairAllGarrisonGear(gs) > 0) PlayUiSfx(SFX_WORK_SMITH, 0.85f);
            } else if (!gs.heirlooms.empty() && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 332, (float)PANEL_Y + 444, 26.0f, 22.0f })) {
                ui.selectedHeirloomIdx = (ui.selectedHeirloomIdx - 1 + (int)gs.heirlooms.size()) % (int)gs.heirlooms.size();
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
            } else if (!gs.heirlooms.empty() && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 362, (float)PANEL_Y + 444, 26.0f, 22.0f })) {
                ui.selectedHeirloomIdx = (ui.selectedHeirloomIdx + 1) % (int)gs.heirlooms.size();
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
            } else if (!gs.heirlooms.empty() && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 472, 118.0f, 32.0f })) {
                int hIdx = std::max(0, std::min((int)gs.heirlooms.size() - 1, ui.selectedHeirloomIdx));
                if (BestowHeirloom(gs, gs.heirlooms[hIdx].id)) PlayUiSfx(SFX_LEVELUP, 0.82f);
                ui.selectedHeirloomIdx = 0;
            } else if (!gs.heirlooms.empty() && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 142, (float)PANEL_Y + 472, 134.0f, 32.0f })) {
                int hIdx = std::max(0, std::min((int)gs.heirlooms.size() - 1, ui.selectedHeirloomIdx));
                AuctionHeirloom(gs, gs.heirlooms[hIdx].id);
                ui.selectedHeirloomIdx = 0;
            } else if (!gs.heirlooms.empty() && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 282, (float)PANEL_Y + 472, 108.0f, 32.0f })) {
                tryDirectEnhance();
            } else if (gs.heirlooms.empty() && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 472, 372.0f, 32.0f })) {
                tryDirectEnhance();
            }
        }
    } else if (ui.activePanel == PANEL_TOWNHALL) {
        const EconomyConfig& ec = GetConfig().economy;
        int costs[4] = {
            GetEffectiveResearchCost(gs, ec.researchSowingCost),
            GetEffectiveResearchCost(gs, ec.researchTaxCost),
            GetEffectiveResearchCost(gs, ec.researchPlowCost),
            GetEffectiveResearchCost(gs, ec.researchInsulationCost)
        };
        bool* flags[4] = { &gs.researchSowing, &gs.researchTax, &gs.researchPlow, &gs.researchInsulation };
        for (int u = 0; u < 4; ++u) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 64 + u * 62.0f, 372.0f, 52.0f })) {
                if (!(*flags[u])) {
                    if (gs.gold >= costs[u]) { gs.gold -= costs[u]; *flags[u] = true; PlayUiSfx(SFX_LEVELUP, 0.85f); }
                    else ShowBanner(gs, TR("연구를 위한 골드가 부족합니다!", "Not enough gold for research!"), GetSemanticBadColor(), 2.5f);
                }
            }
        }
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 182.0f, 36.0f })) {
            if (gs.lordWoundedDays > 0) TriageWoundedLord(gs);
            else if (gs.lordDeployed) { RecallLordToHall(gs); PlayUiSfx(SFX_UI_CLICK); }
            else if (DeployLordToField(gs)) { ui.commandMode = true; UpdateFogOfWar(gs); PlayUiSfx(SFX_WARHORN, 0.82f); }
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 462, 182.0f, 36.0f })) {
            if (gs.campaignStage >= 4) {
                AdvanceToNextFrontierSector(gs);
                ResetSessionTransientUI(ui);
                PlayUiSfx(SFX_LEVELUP, 0.9f);
            } else {
                TriggerLordCommandSkill(gs);
            }
        }
    } else if (ui.activePanel == PANEL_PLAZA) {
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 46, 182.0f, 26.0f })) {
            ui.plazaTab = 0; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 46, 182.0f, 26.0f })) {
            ui.plazaTab = 1; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (ui.plazaTab == 0) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 258, (float)PANEL_Y + 78, 132.0f, 26.0f })) {
                gs.autoTradeEnabled = !gs.autoTradeEnabled;
                PlayUiSfx(SFX_UI_CLICK);
            } else {
                for (int r = 0; r < 5; ++r) {
                    int ry = PANEL_Y + 122 + r * 58;
                    if (r <= 2) {
                        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 226, (float)ry + 11, 78.0f, 30.0f })) {
                            ExecuteImperialTrade(gs, r, true, false);
                            break;
                        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 310, (float)ry + 11, 78.0f, 30.0f })) {
                            ExecuteImperialTrade(gs, r, false, false);
                            break;
                        }
                    } else {
                        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 278, (float)ry + 11, 110.0f, 30.0f })) {
                            ExecuteImperialTrade(gs, r, false, false);
                            break;
                        }
                    }
                }
            }
        } else {
            int* ptrs[10] = {
                &gs.marketBuyMeatLimit, &gs.marketSellMeatLimit,
                &gs.marketBuyPlantLimit, &gs.marketSellPlantLimit,
                &gs.marketBuyFirewoodLimit, &gs.marketSellFirewoodLimit,
                &gs.marketBuySlimeballLimit, &gs.marketBuyBoneLimit,
                &gs.marketBuyLeatherLimit, &gs.marketBuyDarkCoreLimit
            };
            for (int r = 0; r < 10; ++r) {
                int ry = PANEL_Y + 80 + r * 41;
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 318, (float)ry, 32.0f, 26.0f })) {
                    *ptrs[r] = std::max(0, *ptrs[r] - 5); PlayUiSfx(SFX_UI_CLICK, 0.7f);
                } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 356, (float)ry, 32.0f, 26.0f })) {
                    *ptrs[r] = std::min(100, *ptrs[r] + 5); PlayUiSfx(SFX_UI_CLICK, 0.7f);
                }
            }
        }
    } else if (ui.activePanel == PANEL_QUESTS) {
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 48, 182.0f, 28.0f })) {
            ui.questsTab = 0; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 48, 182.0f, 28.0f })) {
            ui.questsTab = 1; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (ui.questsTab == 0) {
            for (int b = 0; b < 3; ++b) {
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + b * 126, (float)PANEL_Y + 84, 120.0f, 26.0f })) {
                    gs.questBountyLevel = b; PlayUiSfx(SFX_UI_CLICK, 0.75f);
                }
            }
            float bMult = GetBountyLevelMultiplier(gs.questBountyLevel);
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 118, 120.0f, 34.0f })) {
                if (PostQuest(gs, QUEST_SLAY_MONSTERS, bMult) > 0) PlayUiSfx(SFX_GOLD, 0.72f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 144, (float)PANEL_Y + 118, 120.0f, 34.0f })) {
                if (PostQuest(gs, QUEST_DUNGEON_CORE, bMult) > 0) PlayUiSfx(SFX_GOLD, 0.72f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 270, (float)PANEL_Y + 118, 120.0f, 34.0f })) {
                if (PostQuest(gs, QUEST_PERIMETER_SWEEP, bMult) > 0) PlayUiSfx(SFX_GOLD, 0.72f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 160, 182.0f, 34.0f })) {
                if (PostQuest(gs, QUEST_RARE_LOOT, bMult) > 0) PlayUiSfx(SFX_GOLD, 0.72f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 160, 182.0f, 34.0f })) {
                if (PostQuest(gs, QUEST_DEFEND_INVASION, bMult) > 0) PlayUiSfx(SFX_GOLD, 0.72f);
            }
        } else {
            int totalPages = std::max(1, ((int)gs.parties.size() + 2) / 3);
            ui.partyPage = std::max(0, std::min(totalPages - 1, ui.partyPage));
            if (totalPages > 1 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 204, (float)PANEL_Y + 174, 24.0f, 24.0f })) {
                ui.partyPage = (ui.partyPage - 1 + totalPages) % totalPages;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
            if (totalPages > 1 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 232, (float)PANEL_Y + 174, 24.0f, 24.0f })) {
                ui.partyPage = (ui.partyPage + 1) % totalPages;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 264, (float)PANEL_Y + 174, 126.0f, 24.0f })) {
                int formed = UpdateAdventurerParties(gs);
                PlayUiSfx(formed > 0 ? SFX_LEVELUP : SFX_UI_CLICK, 0.75f);
                if (formed == 0) {
                    ShowBanner(gs, TR("현재 새로 편성할 단독 모험가가 부족합니다 (최소 2명).",
                                      "Need at least 2 solo adventurers to form a new party."), COLOR_TEXT_MUTED, 2.5f);
                }
            }
            int startIdx = ui.partyPage * 3;
            int endIdx = std::min((int)gs.parties.size(), startIdx + 3);
            float plx = (float)PANEL_X + 18.0f;
            float pcw = (float)PANEL_W - 36.0f;
            for (int pi = startIdx; pi < endIdx; ++pi) {
                int slotRow = pi - startIdx;
                float py = (float)PANEL_Y + 206.0f + slotRow * 80.0f;
                Rectangle raidBtn   = { plx + pcw - 154.0f, py + 48.0f, 86.0f, 22.0f };
                Rectangle recallBtn = { plx + pcw - 62.0f,  py + 48.0f, 52.0f, 22.0f };
                if (CheckCollisionPointRec(mousePos, raidBtn)) {
                    DispatchPartyToDungeon(gs, gs.parties[pi].id);
                    break;
                } else if (CheckCollisionPointRec(mousePos, recallBtn)) {
                    RecallPartyToTown(gs, gs.parties[pi].id);
                    PlayUiSfx(SFX_UI_CLICK, 0.8f);
                    break;
                }
            }
        }
    } else if (ui.activePanel == PANEL_MILITARY) {
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 104, 120.0f, 34.0f })) {
            RallyMilitia(gs);
            ui.commandMode = true;
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 144, (float)PANEL_Y + 104, 120.0f, 34.0f })) {
            DisbandMilitia(gs);
            PlayUiSfx(SFX_UI_CLICK);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 270, (float)PANEL_Y + 104, 120.0f, 34.0f })) {
            SelectAllTroops(gs);
            ui.commandMode = true;
            PlayUiSfx(SFX_UI_CLICK);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 146, 232.0f, 34.0f })) {
            gs.formation = (FormationType)(((int)gs.formation + 1) % 5);
            ReFormTroopsInPlace(gs);
            PlayUiSfx(SFX_UI_CLICK);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 258, (float)PANEL_Y + 146, 132.0f, 34.0f })) {
            IssueRetreatOrder(gs);
            PlayUiSfx(SFX_UI_CLICK);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 220, 182.0f, 34.0f })) {
            if (gs.lordDeployed) { RecallLordToHall(gs); PlayUiSfx(SFX_UI_CLICK); }
            else if (DeployLordToField(gs)) { ui.commandMode = true; UpdateFogOfWar(gs); PlayUiSfx(SFX_WARHORN, 0.82f); }
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 220, 182.0f, 34.0f })) {
            TriggerLordCommandSkill(gs);
        } else if (!gs.invasionActive && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 372.0f, 36.0f })) {
            TriggerDemonInvasion(gs);
            PlayUiSfx(SFX_WARHORN, 0.92f);
        }
        int row = 0;
        for (size_t i = 0; i < gs.npcs.size() && row < 3; ++i) {
            if (gs.npcs[i].isAdventurer && !gs.npcs[i].isHiredMerc) {
                int ry = PANEL_Y + 294 + row * 36;
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 286, (float)ry, 104.0f, 28.0f })) {
                    if (HireAdventurerMerc(gs, (int)i)) PlayUiSfx(SFX_GOLD, 0.78f);
                    ui.commandMode = true;
                    break;
                }
                row++;
            }
        }
    } else if (ui.activePanel == PANEL_ECONOMY) {
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 178, (float)PANEL_Y + 9, 88.0f, 24.0f })) {
            ui.econTab = 0; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 272, (float)PANEL_Y + 9, 88.0f, 24.0f })) {
            ui.econTab = 1; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (ui.econTab == 0) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 214, (float)PANEL_Y + 109, 86.0f, 24.0f })) {
                if (IssueImperialBond(gs)) PlayUiSfx(SFX_GOLD, 0.75f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 306, (float)PANEL_Y + 109, 84.0f, 24.0f })) {
                if (RepayImperialLoan(gs, 100)) PlayUiSfx(SFX_GOLD, 0.75f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 266, (float)PANEL_Y + 142, 124.0f, 24.0f })) {
                gs.globalAutoHouseUpgrade = !gs.globalAutoHouseUpgrade; PlayUiSfx(SFX_UI_CLICK);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 266, (float)PANEL_Y + 210, 124.0f, 24.0f })) {
                gs.autoTradeEnabled = !gs.autoTradeEnabled; PlayUiSfx(SFX_UI_CLICK);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 278, (float)PANEL_Y + 260, 112.0f, 24.0f })) {
                gs.autoSeasonalRoster = !gs.autoSeasonalRoster; PlayUiSfx(SFX_UI_CLICK);
            } else {
                for (int p = 0; p < 4; ++p) {
                    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + p * 95, (float)PANEL_Y + 289, 88.0f, 28.0f })) {
                        ApplySeasonalRosterPreset(gs, p); PlayUiSfx(SFX_UI_CLICK);
                        break;
                    }
                }
                // Interactive 0..200% Tax Rate Slider + -5%/+5% fine nudge buttons
                Rectangle taxMinusR = { (float)PANEL_X + 18,  (float)PANEL_Y + 350, 26.0f, 24.0f };
                Rectangle taxPlusR  = { (float)PANEL_X + 364, (float)PANEL_Y + 350, 26.0f, 24.0f };
                Rectangle taxTrackR = { (float)PANEL_X + 52,  (float)PANEL_Y + 348, 304.0f, 28.0f };
                if (CheckCollisionPointRec(mousePos, taxMinusR)) {
                    SetTaxRatePct(gs, GetEffectiveTaxRatePct(gs) - 5); PlayUiSfx(SFX_UI_CLICK, 0.7f);
                } else if (CheckCollisionPointRec(mousePos, taxPlusR)) {
                    SetTaxRatePct(gs, GetEffectiveTaxRatePct(gs) + 5); PlayUiSfx(SFX_UI_CLICK, 0.7f);
                } else if (CheckCollisionPointRec(mousePos, taxTrackR)) {
                    float t = fmaxf(0.0f, fminf(1.0f, (mousePos.x - taxTrackR.x) / taxTrackR.width));
                    SetTaxRatePct(gs, ((int)roundf(t * 40.0f)) * 5);
                    ui.isDraggingTaxSlider = true;
                }
                for (int w = 0; w < 3; ++w) {
                    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + w * 126, (float)PANEL_Y + 400, 120.0f, 28.0f })) {
                        gs.wagePolicy = w; PlayUiSfx(SFX_UI_CLICK, 0.75f);
                    }
                }
                for (int pr = 0; pr < 3; ++pr) {
                    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + pr * 126, (float)PANEL_Y + 452, 120.0f, 28.0f })) {
                        gs.pricePolicy = pr; PlayUiSfx(SFX_UI_CLICK, 0.75f);
                    }
                }
            }
        }
    } else if (ui.activePanel == PANEL_MONSTER) {
        int mIdx = FindMonsterById(gs, ui.selectedMonsterId);
        if (mIdx >= 0 && HasMobilizedTroops(gs) &&
            CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 220.0f, 36.0f })) {
            SelectAllTroops(gs);
            IssueAttackMonsterOrder(gs, gs.monsters[mIdx].id);
            ui.commandMode = true;
            PlayUiSfx(SFX_WARHORN, 0.75f);
        }
    } else if (ui.activePanel == PANEL_DUNGEON) {
        int dIdx = FindDungeonById(gs, ui.selectedDungeonId);
        if (dIdx >= 0 && !gs.dungeons[dIdx].cleared) {
            int readyPartyId = FindReadyPartyForDungeon(gs, gs.dungeons[dIdx].id);
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 120.0f, 36.0f })) {
                int qid = PostQuest(gs, QUEST_DUNGEON_CORE, GetBountyLevelMultiplier(gs.questBountyLevel));
                if (qid > 0) {
                    PlayUiSfx(SFX_GOLD, 0.75f);
                    for (auto& q : gs.quests) {
                        if (q.id == qid) {
                            q.targetDungeonId = gs.dungeons[dIdx].id;
                            q.title = std::string(TR("어둠의 핵 탈환: ", "Raid Dark Core: ")) + GetDungeonDisplayName(gs.dungeons[dIdx]);
                            break;
                        }
                    }
                }
            } else if (readyPartyId > 0 &&
                       CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 144, (float)PANEL_Y + 462, 120.0f, 36.0f })) {
                DispatchPartyToDungeon(gs, readyPartyId, gs.dungeons[dIdx].id);
            } else if (HasMobilizedTroops(gs) &&
                       CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 270, (float)PANEL_Y + 462, 120.0f, 36.0f })) {
                SelectAllTroops(gs);
                IssueAttackDungeonOrder(gs, gs.dungeons[dIdx].id);
                ui.commandMode = true;
                PlayUiSfx(SFX_WARHORN, 0.8f);
            }
        }
    } else if (ui.activePanel == PANEL_TILE &&
               ui.selectedTileX >= 0 && ui.selectedTileX < GRID_SIZE &&
               ui.selectedTileY >= 0 && ui.selectedTileY < GRID_SIZE) {
        Building& b = gs.grid[ui.selectedTileY][ui.selectedTileX];
        if (b.isRuined && b.type != NONE) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f })) {
                if (RestoreRuinedBuilding(gs, ui.selectedTileX, ui.selectedTileY)) {
                    BuildingType rbt = b.type;
                    if (rbt == FARMLAND || rbt == WOODCUTTER || rbt == BLACKSMITH) {
                        ui.activePanel = PANEL_WORKPLACE;
                    }
                }
            }
        } else if (b.type == WARD_PYLON) {
            for (int m = 0; m < 3; ++m) {
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + m * 126, (float)PANEL_Y + 306, 120.0f, 34.0f })) {
                    b.wardMode = (WardMode)m; PlayUiSfx(SFX_UI_CLICK);
                }
            }
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 224.0f, 36.0f })) {
                if (RefuelWardPylon(gs, ui.selectedTileX, ui.selectedTileY)) PlayUiSfx(SFX_MAGIC, 0.8f);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 250, (float)PANEL_Y + 462, 140.0f, 36.0f })) {
                b.wardEnabled = !b.wardEnabled; PlayUiSfx(SFX_UI_CLICK);
            }
        } else if (b.type == WATCHTOWER) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f })) {
                b.wtPriority = (b.wtPriority + 1) % 3; PlayUiSfx(SFX_UI_CLICK);
            }
        } else if (b.type == FENCE && b.hp < b.maxHp) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 210.0f, 36.0f }) && gs.gold >= 15) {
                gs.gold -= 15;
                b.hp = b.maxHp;
                PlayUiSfx(SFX_BUILD, 0.8f);
                ShowBanner(gs, TR("성벽 울타리 보수 완료 (-15g)", "Fence Repaired (-15g)"), GetSemanticGoodColor(), 2.0f);
            }
        } else if (b.type == MEMORIAL) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f })) {
                gs.bereavementPension = !gs.bereavementPension; PlayUiSfx(SFX_UI_CLICK);
            }
        } else if (b.type == INFIRMARY) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f })) {
                TriggerEmergencySanitation(gs);
            }
        } else if (b.type == NONE && IsWithinSafeTerritory(ui.selectedTileX, ui.selectedTileY, gs.territoryLevel) &&
            CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 196.0f, 36.0f })) {
            ClearInspectSelection(ui);
            ui.showBuildMenu = true;
            ui.commandMode = false;
            ClearTroopSelection(gs);
            PlayUiSfx(SFX_UI_PANEL, 0.8f);
        }
    } else if (ui.activePanel == PANEL_CHRONICLE) {
        if (gs.activeDrama.active) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 132, 182.0f, 34.0f })) {
                ResolveDramaEvent(gs, true); PlayUiSfx(SFX_UI_PANEL, 0.8f);
                return;
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 132, 182.0f, 34.0f })) {
                ResolveDramaEvent(gs, false); PlayUiSfx(SFX_UI_PANEL, 0.8f);
                return;
            }
        }
        // Click any chronicle row to jump camera straight to (focusX, focusY)!
        int row = 0;
        for (int ci = (int)gs.chronicle.size() - 1; ci >= 0 && row < 10; --ci) {
            Rectangle rHit = { (float)PANEL_X + 18, (float)PANEL_Y + 218.0f + row * 28.0f, (float)PANEL_W - 36.0f, 24.0f };
            if (CheckCollisionPointRec(mousePos, rHit)) {
                if (gs.chronicle[ci].focusX >= 0 && gs.chronicle[ci].focusY >= 0) {
                    ui.minimapJumpTarget = Vector2{ (float)gs.chronicle[ci].focusX, (float)gs.chronicle[ci].focusY };
                    PlayUiSfx(SFX_UI_CLICK, 0.75f);
                }
                break;
            }
            row++;
        }
    } else if (ui.activePanel == PANEL_CAMPAIGN) {
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 48, 182.0f, 28.0f })) {
            ui.campaignTab = 0; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 48, 182.0f, 28.0f })) {
            ui.campaignTab = 1; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (ui.campaignTab == 0) {
            for (int f = 0; f < 4; ++f) {
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18 + f * 95, (float)PANEL_Y + 212, 88.0f, 28.0f })) {
                    gs.supplyFocus = (SupplyFocus)f; PlayUiSfx(SFX_UI_CLICK, 0.75f);
                }
            }
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 248, 372.0f, 30.0f })) {
                gs.caravanEscort = !gs.caravanEscort; PlayUiSfx(SFX_UI_CLICK);
            } else if (!gs.holdings.empty()) {
                int maxShow = std::min(gs.imperialLoanDebt > 0 ? 2 : 3, (int)gs.holdings.size());
                for (int hi = 0; hi < maxShow; ++hi) {
                    float hy = (float)PANEL_Y + 318.0f + hi * 40.0f;
                    if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 304, hy, 86.0f, 26.0f })) {
                        if (InvestInHolding(gs, hi)) PlayUiSfx(SFX_GOLD, 0.78f);
                        return;
                    }
                }
            }
            if (gs.imperialLoanDebt > 0 &&
                CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 422, 372.0f, 32.0f })) {
                if (RepayImperialLoan(gs, 100)) PlayUiSfx(SFX_GOLD, 0.78f);
            } else if (gs.campaignStage >= 4 &&
                       CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 462, 372.0f, 36.0f })) {
                AdvanceToNextFrontierSector(gs);
                ResetSessionTransientUI(ui);
                PlayUiSfx(SFX_LEVELUP, 0.9f);
            }
        } else {
            for (int e = 0; e < (int)EDICT_COUNT; ++e) {
                if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 276 + e * 36.0f, 372.0f, 33.0f })) {
                    ToggleEdict(gs, (EdictType)e); PlayUiSfx(SFX_UI_CLICK);
                    break;
                }
            }
        }
    } else if (ui.activePanel == PANEL_POPULATION) {
        if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 48, 182.0f, 26.0f })) {
            ui.popTab = 0; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 48, 182.0f, 26.0f })) {
            ui.popTab = 1; PlayUiSfx(SFX_UI_CLICK, 0.75f);
        } else if (ui.popTab == 0) {
            if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 274, 182.0f, 34.0f })) {
                ActivateSettlerCharter(gs);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 274, 182.0f, 34.0f })) {
                ToggleBirthSubsidy(gs);
                PlayUiSfx(SFX_UI_CLICK);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 18, (float)PANEL_Y + 314, 182.0f, 34.0f })) {
                HostSeasonalFestival(gs);
            } else if (CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 208, (float)PANEL_Y + 314, 182.0f, 34.0f })) {
                TriggerEmergencySanitation(gs);
            }
        } else {
            // Collect living families for pagination and click-to-inspect hut
            std::vector<int> liveFamIds;
            for (const auto& fa : gs.families) {
                FamilyBirthStatus st = EvaluateFamilyBirthStatus(gs, fa.familyId);
                if (st.totalMembers > 0) liveFamIds.push_back(fa.familyId);
            }
            int totalPages = std::max(1, ((int)liveFamIds.size() + 3) / 4);
            ui.popFamilyPage = std::max(0, std::min(totalPages - 1, ui.popFamilyPage));
            if (totalPages > 1 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 336, (float)PANEL_Y + 130, 24.0f, 22.0f })) {
                ui.popFamilyPage = (ui.popFamilyPage - 1 + totalPages) % totalPages;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
            if (totalPages > 1 && CheckCollisionPointRec(mousePos, Rectangle{ (float)PANEL_X + 366, (float)PANEL_Y + 130, 24.0f, 22.0f })) {
                ui.popFamilyPage = (ui.popFamilyPage + 1) % totalPages;
                PlayUiSfx(SFX_UI_CLICK, 0.75f);
                return;
            }
            int startIdx = ui.popFamilyPage * 4;
            for (int r = 0; r < 4 && (startIdx + r) < (int)liveFamIds.size(); ++r) {
                Rectangle cardR = { (float)PANEL_X + 18, (float)PANEL_Y + 158.0f + r * 86.0f, 372.0f, 80.0f };
                if (CheckCollisionPointRec(mousePos, cardR)) {
                    FamilyBirthStatus st = EvaluateFamilyBirthStatus(gs, liveFamIds[startIdx + r]);
                    if (st.homeX >= 0 && st.homeY >= 0) {
                        ui.selectedTileX = st.homeX;
                        ui.selectedTileY = st.homeY;
                        ui.activePanel = PANEL_HOUSE;
                        ui.minimapJumpTarget = Vector2{ (float)st.homeX, (float)st.homeY };
                        PlayUiSfx(SFX_UI_CLICK, 0.8f);
                    }
                    return;
                }
            }
        }
    }
}

// ============================================================================
// LEFT SIDE DRAWER PANEL RENDERERS (12 PANELS)
// ============================================================================
static void DrawNpcDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const NPC& npc = gs.npcs[ui.selectedNpcIndex];
    std::string title;
    if (npc.isLord) {
        title = std::string(TR("영주 (주인공) · ", "Lord · ")) + GetLordOriginShortName(gs.lordOrigin);
    } else {
        std::string gStr = (npc.gender == "Male") ? TR("남", "M") : TR("여", "F");
        title = npc.name + " (" + gStr + ")";
        if (npc.isAdventurer) title += " · Lv" + std::to_string(npc.adventurerLevel);
    }
    DrawTextBold(title.c_str(), lx, (float)PANEL_Y + 12.0f, 15.5f, npc.isLord ? COLOR_GOLD : COLOR_TEXT_LIGHT);
    if (const Texture2D* np = npc.isLord ? GetLordOriginPortraitTex(gs.lordOrigin) : GetNpcPortraitTex(npc)) {
        if (np->id > 0) {
            Rectangle pr = { lx + cw - 54.0f, (float)PANEL_Y + 6.0f, 34.0f, 34.0f };
            DrawTexturePro(*np, Rectangle{ 0, 0, (float)np->width, (float)np->height }, pr, Vector2{ 0, 0 }, 0.0f, WHITE);
            DrawRectangleLinesEx(pr, 1.0f, npc.isLord ? COLOR_GOLD : UI_COL_HAIRLINE_HOV);
        }
    }

    const char* roleStr = npc.isLord ? TR("전장 지휘 (오라 5칸)", "Field Command (5t Aura)")
                        : (npc.isAdventurer ? (npc.isHiredMerc ? TR("용병", "Mercenary") : TR("모험가", "Adventurer"))
                                            : (npc.isMilitia ? TR("징집병", "Militia")
                                                             : (npc.isGuard ? TR("경비병", "Guard") : TR("주민", "Citizen"))));
    if (npc.isLord) {
        DrawKVRow(TR("출신 / 역할", "Origin / Role"),
                  std::string(GetLordOriginName(gs.lordOrigin)) + " · " + roleStr,
                  lx, (float)PANEL_Y + 52.0f, cw);
    } else if (npc.isAdventurer) {
        const AdventurerParty* ap = FindPartyById(gs, npc.partyId);
        std::string clsLabel = std::string(GetAdventurerClassName(npc.advClass));
        if (npc.archetype != ARCH_NONE) {
            clsLabel += " (" + std::string(GetArchetypeName(npc.archetype)) + ")";
        }
        std::string clsParty = clsLabel + " · " + (ap ? ap->name : std::string(TR("단독", "Solo")));
        DrawKVRow(TR("직군 / 파티", "Class / Party"), FitTextToWidth(clsParty, cw - 92.0f, 12.5f),
                  lx, (float)PANEL_Y + 52.0f, cw, GetAdventurerClassColor(npc.advClass), 12.5f, true);
    } else {
        std::string famRole = npc.familyName + " · " + roleStr + " · " +
                              GetAgeStageName(npc.ageStage) + " (" + std::to_string((int)floorf(npc.ageDays)) + TR("일", "d") + ")";
        DrawKVRow(TR("가문 / 연령", "Family / Age"), FitTextToWidth(famRole, cw - 82.0f, 12.2f),
                  lx, (float)PANEL_Y + 52.0f, cw,
                  (npc.ageStage == AGE_CHILD) ? COLOR_SURPLUS : (npc.ageStage == AGE_ELDER ? COLOR_GOLD : COLOR_TEXT_LIGHT), 12.2f);
    }

    if (npc.isLord) {
        DrawKVRow(TR("지휘 스킬", "Command Skill"),
                  std::string(GetLordOriginSkillName(gs.lordOrigin)) +
                  (gs.lordSkillCooldown > 0.0f ? (" (" + std::to_string((int)ceilf(gs.lordSkillCooldown)) + "s)") : TR(" · 준비", " · Ready")),
                  lx, (float)PANEL_Y + 74.0f, cw, COLOR_GOLD);
    } else {
        float dispGold = GetNpcAvailableGold(gs, npc);
        float dispDebt = GetNpcDebt(gs, npc);
        std::string wStr = std::to_string((int)dispGold) + "g" +
                           (dispDebt > 0.0f ? (" (" + std::string(TR("외상 ", "Debt ")) + std::to_string((int)dispDebt) + "g)") : "");
        DrawKVRow(npc.isAdventurer ? TR("소지금", "Wallet") : TR("가문 금고", "Family Gold"), wStr, lx, (float)PANEL_Y + 74.0f, cw, COLOR_GOLD);
    }

    const char* wpnName = (npc.weaponTier == 2) ? TR("룬 블레이드", "Runic Blade")
                        : (npc.weaponTier == 1 ? TR("철제 무기", "Iron Weapon") : TR("없음", "None"));
    const char* armName = (npc.armorTier >= 2) ? TR("룬 갑옷", "Runic Armor")
                        : (npc.armorTier == 1 ? TR("철제 갑옷", "Iron Armor") : TR("없음", "None"));
    std::string wpnDisp = (npc.namedTrait > 0 && !npc.namedWeaponTitle.empty())
        ? (std::string("★ ") + npc.namedWeaponTitle + " +" + std::to_string(npc.enhanceLevel))
        : (std::string(wpnName) + " +" + std::to_string(npc.enhanceLevel) + " · " + armName);
    DrawKVRow(TR("무기 / 방어구", "Weapon / Armor"), wpnDisp, lx, (float)PANEL_Y + 96.0f, cw,
              npc.namedTrait > 0 ? COLOR_GOLD : COLOR_TEXT_LIGHT);

    if (npc.weaponTier >= 1 || npc.armorTier >= 1) {
        std::string durStr;
        if (npc.weaponTier >= 1) durStr += std::string(TR("무기 ", "Wpn ")) + std::to_string((int)npc.weaponDurability) + "%";
        if (npc.weaponTier >= 1 && npc.armorTier >= 1) durStr += " · ";
        if (npc.armorTier >= 1) durStr += std::string(TR("갑옷 ", "Arm ")) + std::to_string((int)npc.armorDurability) + "%";
        if (npc.weaponKills > 0) durStr += " · " + std::to_string(npc.weaponKills) + TR("처치", "K");
        bool isBroken = (npc.weaponTier >= 1 && npc.weaponDurability <= 0.0f) || (npc.armorTier >= 1 && npc.armorDurability <= 0.0f);
        bool isWorn = (npc.weaponTier >= 1 && npc.weaponDurability < 30.0f) || (npc.armorTier >= 1 && npc.armorDurability < 30.0f);
        DrawKVRow(TR("장비 내구도", "Durability"), durStr, lx, (float)PANEL_Y + 118.0f, cw,
                  isBroken ? COLOR_HEALTH : (isWorn ? COLOR_HUNGER : COLOR_SURPLUS), 12.5f);
    } else {
        std::string extra = std::string(TR("고기 ", "M:")) + std::to_string(npc.inventory.meat) +
                            TR(" · 작물 ", " P:") + std::to_string(npc.inventory.plant) +
                            TR(" · 땔감 ", " W:") + std::to_string(npc.inventory.firewood) +
                            TR(" · 전리품 ", " L:") + std::to_string(npc.inventory.slimeball + npc.inventory.bone + npc.inventory.leather) +
                            TR(" · 핵 ", " C:") + std::to_string(npc.inventory.darkCore);
        DrawKVRow(TR("소지품", "Pocket"), extra, lx, (float)PANEL_Y + 118.0f, cw, COLOR_TEXT_MUTED, 12.0f);
    }

    if (npc.namedTrait > 0) {
        DrawKVRow(TR("명명 각인", "Engraving"), GetNamedTraitName(npc.namedTrait), lx, (float)PANEL_Y + 138.0f, cw, COLOR_GOLD, 12.0f);
    } else if (npc.hasFrostbite) {
        DrawTextBold(TR("동상 상태", "Frostbite"), lx, (float)PANEL_Y + 138.0f, 12.0f, COLOR_WARMTH);
    } else if (npc.isAdventurer) {
        const AdventurerParty* ap = FindPartyById(gs, npc.partyId);
        std::string skState = (npc.classSkillCooldown > 0.0f)
            ? (std::string(GetClassSkillName(npc.advClass)) + " (" + std::to_string((int)ceilf(npc.classSkillCooldown)) + "s)")
            : (std::string(GetClassSkillName(npc.advClass)) + TR(" · 준비", " · Ready"));
        if (ap && ap->hasGoldenSynergy) skState += TR(" · 황금+20%", " · Gold+20%");
        DrawKVRow(TR("고유 스킬", "Class Skill"), FitTextToWidth(skState, cw - 78.0f, 11.5f),
                  lx, (float)PANEL_Y + 138.0f, cw,
                  (npc.classSkillCooldown <= 0.0f) ? COLOR_GOLD : COLOR_TEXT_MUTED, 11.5f);
    } else if (!npc.isAdventurer && !npc.isLord) {
        const SimulationConfig& scAge = GetConfig().sim;
        int masteryPct = std::min(25, npc.familyWorkDone * 2);
        std::string stageHint;
        if (npc.ageStage == AGE_CHILD) {
            int left = std::max(1, (int)ceilf(scAge.childEndDay - npc.ageDays));
            stageHint = std::string(TR("비노동 · 가족 기분+5 · ", "Non-work · +5 Mood · ")) + std::to_string(left) + TR("일 후 청년", "d to Youth");
        } else if (npc.ageStage == AGE_YOUTH) {
            int left = std::max(1, (int)ceilf(scAge.youthEndDay - npc.ageDays));
            stageHint = "+" + std::to_string(masteryPct) + "% · " + std::to_string(left) + TR("일 후 장년", "d to Adult");
        } else if (npc.ageStage == AGE_ADULT) {
            int left = std::max(1, (int)ceilf(scAge.elderStartDay - npc.ageDays));
            stageHint = "+" + std::to_string(masteryPct) + "% · " + std::to_string(left) + TR("일 후 노년", "d to Elder");
        } else {
            stageHint = "+" + std::to_string(masteryPct) + TR("% · 제작 1.2x · 전수 2x", "% · Craft 1.2x · 2x Mentor");
        }
        DrawKVRow(TR("숙련 / 성장", "Mastery / Age"), FitTextToWidth(stageHint, cw - 86.0f, 11.8f),
                  lx, (float)PANEL_Y + 138.0f, cw, COLOR_SURPLUS, 11.8f);
    }

    // M6-2: Personal Trait & Health/Illness Strip
    DrawDivider(lx, (float)PANEL_Y + 155.0f, cw);
    if (!npc.isLord) {
        std::string trStr = std::string(GetPersonalTraitName(npc.personalTrait)) + " · " + GetPersonalTraitDesc(npc.personalTrait);
        Color trCol = (npc.personalTrait == PTRAIT_NONE) ? COLOR_TEXT_MUTED
                    : (IsPersonalTraitPositive(npc.personalTrait) ? GetSemanticGoodColor() : COLOR_HUNGER);
        DrawKVRow(TR("개인 특성", "Trait"), FitTextToWidth(trStr, cw - 72.0f, 11.2f),
                  lx, (float)PANEL_Y + 161.0f, cw, trCol, 11.2f, npc.personalTrait != PTRAIT_NONE);

        std::string ilStr = (npc.illness == ILLNESS_NONE)
            ? std::string(TR("건강 (질병 없음)", "Healthy"))
            : (std::string(GetIllnessName(npc.illness)) + " (" + std::to_string(npc.illnessDays) + TR("일 · ", "d · ") + GetIllnessEffectDesc(npc.illness) + ")");
        DrawKVRow(TR("건강 상태", "Health"), FitTextToWidth(ilStr, cw - 72.0f, 11.2f),
                  lx, (float)PANEL_Y + 179.0f, cw,
                  (npc.illness == ILLNESS_NONE) ? GetSemanticGoodColor() : GetSemanticBadColor(), 11.2f, npc.illness != ILLNESS_NONE);
    } else {
        DrawKVRow(TR("출신 패시브", "Origin Passive"), FitTextToWidth(GetLordOriginPassiveDesc(gs.lordOrigin), cw - 86.0f, 11.2f),
                  lx, (float)PANEL_Y + 168.0f, cw, COLOR_GOLD, 11.2f);
    }

    DrawDivider(lx, (float)PANEL_Y + 198.0f, cw);
    const char* sLbl[6] = { TR("체력", "Health"), TR("허기", "Hunger"), TR("체온", "Warmth"), TR("수면", "Sleep"), TR("기분", "Mood"), TR("스트레스", "Stress") };
    float maxHpVal = npc.isLord ? GetConfig().combat.lord.maxHp : GetAdventurerMaxHp(npc);
    float sVal[6] = { npc.health, npc.hunger, npc.warmth, npc.sleep, npc.mood, npc.isLord ? 0.0f : npc.stress };
    float sMax[6] = { maxHpVal, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f };
    Color stressCol = (npc.stress >= 92.0f) ? GetSemanticBadColor()
                    : ((npc.stress >= 70.0f) ? COLOR_HUNGER : COLOR_GOLD);
    Color sCol[6] = { COLOR_HEALTH, COLOR_HUNGER, COLOR_WARMTH, COLOR_SLEEP, COLOR_MOOD, stressCol };
    for (int k = 0; k < 6; ++k) {
        float sy = (float)PANEL_Y + 204.0f + k * 25.0f;
        std::string sv;
        if (k == 0 && (npc.isLord || npc.isAdventurer || maxHpVal > 101.0f)) {
            sv = std::to_string((int)sVal[k]) + " / " + std::to_string((int)sMax[k]);
        } else if (k == 5) {
            sv = std::to_string((int)sVal[k]) + "%";
            if (!npc.isLord && npc.stress >= 92.0f) sv += TR(" [번아웃!]", " [Burnout!]");
            else if (!npc.isLord && npc.stress >= 70.0f) sv += TR(" [과로 -20%]", " [Overwork]");
        } else {
            sv = std::to_string((int)sVal[k]) + "%";
        }
        DrawKVRow(sLbl[k], sv, lx, sy, cw, (k == 5 && npc.stress >= 70.0f) ? stressCol : COLOR_TEXT_LIGHT, 11.5f);
        DrawThinBar(Rectangle{ lx, sy + 14.5f, cw, 4.5f }, sVal[k] / sMax[k], sCol[k]);
    }

    DrawDivider(lx, (float)PANEL_Y + 357.0f, cw);
    DrawTextUI(TR("사회적 관계", "Social Bonds"), lx, (float)PANEL_Y + 363.0f, 12.0f, COLOR_TEXT_MUTED);
    int shown = 0;
    for (const auto& rel : npc.relations) {
        if (shown >= 4) break;
        DrawKVRow(rel.targetName.c_str(), std::to_string(rel.opinion) + " · " + GetRelationType(rel.opinion),
                  lx, (float)PANEL_Y + 382.0f + shown * 19.0f, cw, COLOR_TEXT_MUTED, 11.8f, false, COLOR_TEXT_LIGHT);
        shown++;
    }
    if (shown == 0) DrawTextUI(TR("아직 형성된 관계가 없습니다.", "No bonds yet."), lx, (float)PANEL_Y + 384.0f, 12.0f, COLOR_TEXT_MUTED);

    if (npc.isLord) {
        Rectangle recBtn = { (float)PANEL_X + 18,  (float)PANEL_Y + 464, 182.0f, 36.0f };
        Rectangle skBtn  = { (float)PANEL_X + 208, (float)PANEL_Y + 464, 182.0f, 36.0f };
        DrawFlatButton(recBtn, TR("시청 귀환", "Recall to Hall"), CheckCollisionPointRec(mousePos, recBtn));
        std::string skLbl = (gs.lordSkillCooldown > 0.0f)
            ? (std::string(TR("스킬 대기 ", "Cooldown ")) + std::to_string((int)ceilf(gs.lordSkillCooldown)) + "s")
            : (std::string("[V] ") + GetLordOriginSkillName(gs.lordOrigin));
        DrawFlatButton(skBtn, skLbl.c_str(), CheckCollisionPointRec(mousePos, skBtn),
                       gs.lordSkillBuffTimer > 0.0f, false, gs.lordSkillCooldown > 0.0f, 12.0f, COLOR_GOLD);
    } else {
        int repCost = ComputeNpcTotalRepairCost(npc);
        bool canHire = (npc.isAdventurer && !npc.isHiredMerc);
        bool canEnchant = (npc.weaponTier >= 1 && npc.enchantType == 0);
        if (repCost > 0) {
            Rectangle repBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 464, 168.0f, 36.0f };
            std::string repTxt = std::string(TR("장비 수리 · ", "Repair · ")) + std::to_string(repCost) + "g";
            DrawFlatButton(repBtn, repTxt.c_str(), CheckCollisionPointRec(mousePos, repBtn), false, false, false, 12.0f, GetSemanticGoodColor());
        }
        if (canHire) {
            Rectangle hBtn = { (float)PANEL_X + 216, (float)PANEL_Y + 464, 174.0f, 36.0f };
            std::string mercTxt = std::string(TR("용병 고용 · ", "Hire Merc · ")) + std::to_string(GetEffectiveMercFee(gs)) + "g";
            DrawFlatButton(hBtn, mercTxt.c_str(), CheckCollisionPointRec(mousePos, hBtn), false, false, false, 12.5f, COLOR_GOLD);
        }
        if (npc.enchantType > 0 && !canHire) {
            DrawTextUI((std::string(TR("부여: ", "Enchant: ")) + GetEnchantName(npc.enchantType)).c_str(),
                       repCost > 0 ? ((float)PANEL_X + 194.0f) : lx, (float)PANEL_Y + 474.0f, 12.0f, COLOR_DARK_CORE);
        } else if (canEnchant && !(canHire && repCost > 0)) {
            Rectangle cycEncR{}, doEncR{};
            if (canHire && repCost == 0) {
                cycEncR = { (float)PANEL_X + 18,  (float)PANEL_Y + 464, 88.0f, 36.0f };
                doEncR  = { (float)PANEL_X + 110, (float)PANEL_Y + 464, 100.0f, 36.0f };
            } else if (repCost > 0 || npc.isMilitia || npc.isHiredMerc) {
                cycEncR = { (float)PANEL_X + 192, (float)PANEL_Y + 464, 86.0f, 36.0f };
                doEncR  = { (float)PANEL_X + 282, (float)PANEL_Y + 464, 108.0f, 36.0f };
            } else {
                cycEncR = { (float)PANEL_X + 18,  (float)PANEL_Y + 464, 168.0f, 36.0f };
                doEncR  = { (float)PANEL_X + 194, (float)PANEL_Y + 464, 196.0f, 36.0f };
            }
            std::string cycTxt = std::string(TR("속성:", "Type:")) + GetEnchantChoiceShort(ui.selectedEnchantChoice);
            std::string eTxt = std::string(TR("부여 ", "Enc ")) + std::to_string(GetEffectiveEnchantCost(gs)) + "g";
            DrawFlatButton(cycEncR, cycTxt.c_str(), CheckCollisionPointRec(mousePos, cycEncR), ui.selectedEnchantChoice > 0, false, false, 11.0f, COLOR_GOLD);
            DrawFlatButton(doEncR, eTxt.c_str(), CheckCollisionPointRec(mousePos, doEncR), false, false, false, 11.5f, COLOR_DARK_CORE);
        }
        if ((npc.isMilitia || npc.isHiredMerc) && repCost == 0 && !canHire) {
            std::string milLine = std::string(TR("사기 ", "Mor ")) + std::to_string((int)npc.morale) + "% · " +
                                  TR("기력 ", "Sta ") + std::to_string((int)npc.stamina) + "%";
            if (npc.isRouting) milLine += TR(" [패주]", " [Rout]");
            else if (npc.isRetreating) milLine += TR(" [후퇴]", " [Ret]");
            DrawTextUI(milLine.c_str(), lx, (float)PANEL_Y + 474.0f, 11.5f, npc.isRouting ? GetSemanticBadColor() : GetSemanticAllyColor());
        }
    }
}

static void DrawHouseDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const Building& b = gs.grid[ui.selectedTileY][ui.selectedTileX];
    const BuildingConfig& bc = GetConfig().buildings;
    std::string hTitle = std::string(TR("민가 · Lv ", "House · Lv ")) + std::to_string(b.level) + " / 3";
    DrawTextBold(hTitle.c_str(), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

    std::string capVal = std::to_string(GetHouseFamilyCapacity(b.level)) + TR("가족 / ", " fam / ") +
                         std::to_string(GetHousePopCapacity(b.level)) + TR("명", " pop");
    DrawKVRow(TR("수용 규모", "Capacity"), capVal, lx, (float)PANEL_Y + 54.0f, cw);

    float houseSurplus = 0.0f;
    float houseGold = GetHouseFamiliesGold(gs, ui.selectedTileX, ui.selectedTileY, &houseSurplus);
    std::string famVal = std::to_string((int)houseGold) + "g (" + TR("여유 ", "Surplus ") + std::to_string((int)houseSurplus) + "g)";
    DrawKVRow(TR("거주 가문 자산", "Family Wealth"), famVal, lx, (float)PANEL_Y + 76.0f, cw, COLOR_GOLD);

    DrawDivider(lx, (float)PANEL_Y + 98.0f, cw);
    DrawTextUI(TR("거주 주민", "Residents"), lx, (float)PANEL_Y + 104.0f, 12.0f, COLOR_TEXT_MUTED);
    int row = 0;
    int primaryFamId = 0;
    for (const auto& n : gs.npcs) {
        if (n.homeX == ui.selectedTileX && n.homeY == ui.selectedTileY) {
            if (primaryFamId == 0 && !n.isAdventurer && n.familyId > 0) primaryFamId = n.familyId;
            if (row < 6) {
                std::string leftLbl = n.name + " [" + GetAgeStageName(n.ageStage) + "]";
                std::string stat = std::string(TR("허기 ", "H ")) + std::to_string((int)n.hunger) + "% · " +
                                   TR("체온 ", "W ") + std::to_string((int)n.warmth) + "%";
                DrawKVRow(FitTextToWidth(leftLbl, cw - 116.0f, 11.5f).c_str(), stat,
                          lx, (float)PANEL_Y + 122.0f + row * 18.0f, cw, COLOR_TEXT_MUTED, 11.5f, false, COLOR_TEXT_LIGHT);
                row++;
            }
        }
    }
    if (row == 0) DrawTextUI(TR("입주한 가족이 없습니다.", "No residents assigned."), lx, (float)PANEL_Y + 124.0f, 12.0f, COLOR_TEXT_MUTED);

    // M6-1: Resident Family Natural Birth Progress & 4-Condition Checklist
    DrawDivider(lx, (float)PANEL_Y + 234.0f, cw);
    if (primaryFamId > 0) {
        FamilyBirthStatus bst = EvaluateFamilyBirthStatus(gs, primaryFamId);
        std::string bHead = std::string(TR("가문 출산 (", "Family Birth (")) + bst.surname + ")";
        char rateBuf[48];
        if (bst.canProgress) {
            float eta = fmaxf(0.1f, (100.0f - bst.birthProgress) / fmaxf(1.0f, bst.dailyRate));
            std::snprintf(rateBuf, sizeof(rateBuf), "%d%% · +%.0f%%/%s (~%.1f%s)",
                          (int)bst.birthProgress, (double)bst.dailyRate, TR("일", "d"), (double)eta, TR("일", "d"));
        } else {
            std::snprintf(rateBuf, sizeof(rateBuf), "%d%% · %s", (int)bst.birthProgress, TR("대기", "Paused"));
        }
        DrawKVRow(bHead.c_str(), rateBuf, lx, (float)PANEL_Y + 240.0f, cw,
                  bst.canProgress ? GetSemanticGoodColor() : COLOR_TEXT_MUTED, 11.5f, bst.canProgress);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 257.0f, cw, 5.0f },
                    bst.birthProgress / 100.0f, bst.canProgress ? GetSemanticGoodColor() : COLOR_TEXT_MUTED);
        DrawCheckTag(lx,          (float)PANEL_Y + 267.0f, bst.condHasBed,       TR("빈침대", "Bed"),       11.0f);
        DrawCheckTag(lx + 82.0f,  (float)PANEL_Y + 267.0f, bst.condHasCouple,    TR("성인2+", "2+Adult"),   11.0f);
        DrawCheckTag(lx + 168.0f, (float)PANEL_Y + 267.0f, bst.condSurvivalOk,   TR("식량·체온", "Food/Warm"), 11.0f);
        DrawCheckTag(lx + 270.0f, (float)PANEL_Y + 267.0f, bst.condMoodWealthOk, TR("기분·20g+", "Mood/20g"), 11.0f);
    } else {
        DrawTextUI(TR("가문 입주 시 출산 조건과 진행률이 이곳에 표시됩니다.", "Family birth conditions & progress appear once occupied."),
                   lx, (float)PANEL_Y + 252.0f, 11.5f, COLOR_TEXT_MUTED);
    }

    DrawDivider(lx, (float)PANEL_Y + 290.0f, cw);
    DrawKVRow(TR("뒤뜰 확장", "Backyard"), GetBackyardName(b.backyard), lx, (float)PANEL_Y + 302.0f, cw, COLOR_GOLD, 13.0f, true);
    if (b.level < 2) {
        DrawTextUI(TR("Lv 2 이상에서 뒤뜰 확장을 설치할 수 있습니다.", "Upgrade to Lv 2+ to unlock backyard plots."),
                   lx, (float)PANEL_Y + 328.0f, 12.5f, COLOR_TEXT_MUTED);
    } else if (b.backyard == BACKYARD_NONE) {
        std::string costStr = std::to_string(bc.backyardCostGold) + "g + " + TR("땔감 ", "Wood ") +
                              std::to_string(bc.backyardCostWood) + TR(" (여유 시 가문 자율 투자)", " (or Family Auto)");
        DrawTextUI(costStr.c_str(), lx, (float)PANEL_Y + 328.0f, 12.5f, COLOR_TEXT_MUTED);
    } else {
        const char* desc = (b.backyard == BACKYARD_VEGETABLE)
            ? TR("계절 작물을 주기적으로 자가 생산합니다.", "Periodically yields seasonal crops.")
            : (b.backyard == BACKYARD_COOP
                   ? TR("사계절 내내 고기를 생산합니다.", "Produces meat year-round.")
                   : TR("겨울 체온 감소 40% 완화 및 수면 보온 2배", "40% less winter chill & 2x sleep warmth."));
        DrawTextUI(desc, lx, (float)PANEL_Y + 328.0f, 12.5f, GetSemanticGoodColor());
    }

    // Autonomous upgrade readiness diagnostic (1 concise line)
    {
        bool hasMason = false;
        float moodSum = 0.0f;
        int resCnt = 0;
        for (const auto& n : gs.npcs) {
            if (!n.isAdventurer && n.homeX == ui.selectedTileX && n.homeY == ui.selectedTileY) {
                resCnt++;
                moodSum += n.mood;
                if (const FamilyAccount* fa = FindFamilyAccount(gs, n.familyId)) {
                    if (fa->trait == TRAIT_MASON) hasMason = true;
                }
            }
        }
        float avgMood = (resCnt > 0) ? (moodSum / (float)resCnt) : 0.0f;
        const SimulationConfig& scH = GetConfig().sim;
        int needG = (b.level < 3) ? ((b.level == 1) ? bc.houseUpgradeLv2Gold : bc.houseUpgradeLv3Gold) : bc.backyardCostGold;
        int needW = (b.level < 3) ? ((b.level == 1) ? bc.houseUpgradeLv2Wood : bc.houseUpgradeLv3Wood) : bc.backyardCostWood;
        if (b.level < 3 && hasMason) needW = std::max(5, (int)roundf((float)needW * 0.80f));
        int needWoodTot = needW + scH.autonomousWoodMinReserve;
        std::string rdyStr;
        Color rdyCol = COLOR_TEXT_MUTED;
        if (b.level >= 3 && b.backyard != BACKYARD_NONE) {
            rdyStr = TR("자율 발전 완료 (최고 등급 · 뒤뜰 완비)", "Autonomous development complete (Max Lv + Yard)");
            rdyCol = COLOR_GOLD;
        } else if (!gs.globalAutoHouseUpgrade || !b.autoUpgradeAllowed) {
            rdyStr = TR("자율 증축 비활성화됨", "Autonomous self-upgrade paused");
        } else if (resCnt == 0) {
            rdyStr = TR("자율 증축 대기: 거주 가족 필요", "Auto-upgrade waiting: needs resident family");
        } else if (houseSurplus >= (float)needG && gs.townFirewood >= needWoodTot && avgMood >= scH.autonomousMinMood) {
            rdyStr = TR("자율 증축 조건 충족 — 일과 종료 시 자동 진행!", "Auto-upgrade ready — triggers at day end!");
            rdyCol = GetSemanticGoodColor();
        } else {
            rdyStr = std::string(TR("자율 대기: 여유 ", "Auto need: ")) + std::to_string((int)houseSurplus) + "/" + std::to_string(needG) + "g" +
                     TR(" · 땔감 ", " · W ") + std::to_string(gs.townFirewood) + "/" + std::to_string(needWoodTot) +
                     TR(" · 기분 ", " · Mood ") + std::to_string((int)avgMood) + "/" + std::to_string((int)scH.autonomousMinMood);
        }
        DrawTextUI(FitTextToWidth(rdyStr, cw, 11.2f).c_str(), lx, (float)PANEL_Y + 354.0f, 11.2f, rdyCol);
    }

    BackyardType bts[3] = { BACKYARD_VEGETABLE, BACKYARD_COOP, BACKYARD_HEARTH };
    for (int idx = 0; idx < 3; ++idx) {
        Rectangle bR = { (float)PANEL_X + 18 + idx * 126, (float)PANEL_Y + 388, 120.0f, 36.0f };
        bool isSel = (b.backyard == bts[idx]);
        DrawFlatButton(bR, GetBackyardName(bts[idx]), (b.level >= 2) && CheckCollisionPointRec(mousePos, bR),
                       isSel, false, b.level < 2, 12.5f);
    }

    DrawDivider(lx, (float)PANEL_Y + 448.0f, cw);
    if (b.level < 3) {
        int gc = (b.level == 1) ? bc.houseUpgradeLv2Gold : bc.houseUpgradeLv3Gold;
        int wc = (b.level == 1) ? bc.houseUpgradeLv2Wood : bc.houseUpgradeLv3Wood;
        bool hasMasonDisp = false;
        for (const auto& n : gs.npcs) {
            if (!n.isAdventurer && n.homeX == ui.selectedTileX && n.homeY == ui.selectedTileY && n.familyId > 0) {
                if (const FamilyAccount* fa = FindFamilyAccount(gs, n.familyId)) {
                    if (fa->trait == TRAIT_MASON) { hasMasonDisp = true; break; }
                }
            }
        }
        if (hasMasonDisp) wc = std::max(5, (int)roundf((float)wc * 0.80f));
        Rectangle upgR = { (float)PANEL_X + 18, (float)PANEL_Y + 464, 240.0f, 36.0f };
        std::string upgTxt = std::string(TR("보조금 Lv", "Subsidize Lv")) + std::to_string(b.level + 1) +
                             " · " + std::to_string(gc) + "g/" + std::to_string(wc) + TR("땔", "W") +
                             (hasMasonDisp ? TR("(-20%)", "(-20%)") : "");
        DrawFlatButton(upgR, upgTxt.c_str(), CheckCollisionPointRec(mousePos, upgR), false, false, false, 12.0f, GetSemanticGoodColor());
    } else {
        DrawTextUI(TR("최대 주택 레벨 (Lv 3)", "Max House Level (Lv 3)"), lx, (float)PANEL_Y + 474.0f, 12.5f, COLOR_GOLD);
    }

    Rectangle autoR = { (float)PANEL_X + 266, (float)PANEL_Y + 464, 124.0f, 36.0f };
    bool autoOn = (b.autoUpgradeAllowed && gs.globalAutoHouseUpgrade);
    const char* autoLbl = b.autoUpgradeAllowed
        ? (gs.globalAutoHouseUpgrade ? TR("자율증축 ON", "Auto ON") : TR("전체 중지", "Global OFF"))
        : TR("자율 잠금", "Auto LOCK");
    DrawFlatButton(autoR, autoLbl, CheckCollisionPointRec(mousePos, autoR), autoOn, !b.autoUpgradeAllowed, false, 12.0f);
}

static void DrawWorkplaceDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const Building& wp = gs.grid[ui.selectedTileY][ui.selectedTileX];
    DrawTextBold(GetBuildingName(wp.type), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

    std::string famVal = (wp.assignedFamilyId > 0)
        ? (GetFamilyNameById(gs, wp.assignedFamilyId) + " (#" + std::to_string(wp.assignedFamilyId) + ")")
        : TR("자동 배정", "Auto");
    DrawKVRow(TR("전담 가문 (+25% 속도)", "Assigned Family (+25%)"), famVal, lx, (float)PANEL_Y + 54.0f, cw,
              wp.assignedFamilyId > 0 ? COLOR_GOLD : COLOR_TEXT_LIGHT);
    DrawTextUI(TR("특정 가문을 지정하면 작업 효율이 25% 빨라집니다.", "Assigning a family grants +25% work speed."),
               lx, (float)PANEL_Y + 76.0f, 12.5f, COLOR_TEXT_MUTED);

    Rectangle cycR = { (float)PANEL_X + 18, (float)PANEL_Y + 104, 184.0f, 34.0f };
    Rectangle autoR = { (float)PANEL_X + 210, (float)PANEL_Y + 104, 180.0f, 34.0f };
    DrawFlatButton(cycR, TR("배정 가문 전환", "Cycle Family"), CheckCollisionPointRec(mousePos, cycR));
    DrawFlatButton(autoR, TR("자동 해제", "Set Auto"), CheckCollisionPointRec(mousePos, autoR));

    int curW = CountAssignedWorkers(gs, ui.selectedTileX, ui.selectedTileY);
    int maxW = GetBuildingMaxWorkers(wp);
    std::string wCapStr = std::to_string(curW) + " / " + std::to_string(maxW) + (maxW == 0 ? TR(" (중지)", " (Off)") : "");
    Color wCol = (maxW == 0) ? GetSemanticBadColor() : ((curW >= maxW) ? COLOR_GOLD : (curW > 0 ? GetSemanticGoodColor() : COLOR_TEXT_MUTED));
    DrawTextUI(TR("노동 인원", "Workers"), lx, (float)PANEL_Y + 157.0f, 12.5f, COLOR_TEXT_MUTED);
    DrawTextBold(wCapStr.c_str(), lx + 72.0f, (float)PANEL_Y + 156.0f, 13.0f, wCol);

    Rectangle wmR  = { (float)PANEL_X + 202, (float)PANEL_Y + 150, 32.0f, 28.0f };
    Rectangle wpR  = { (float)PANEL_X + 240, (float)PANEL_Y + 150, 32.0f, 28.0f };
    Rectangle wdR  = { (float)PANEL_X + 278, (float)PANEL_Y + 150, 52.0f, 28.0f };
    Rectangle pinR = { (float)PANEL_X + 336, (float)PANEL_Y + 150, 54.0f, 28.0f };
    DrawFlatButton(wmR, "-", CheckCollisionPointRec(mousePos, wmR));
    DrawFlatButton(wpR, "+", CheckCollisionPointRec(mousePos, wpR));
    DrawFlatButton(wdR, TR("기본", "Def"), CheckCollisionPointRec(mousePos, wdR), wp.maxWorkers < 0, false, false, 11.5f);
    DrawFlatButton(pinR, TR("고정", "Pin"), CheckCollisionPointRec(mousePos, pinR), wp.rosterPinned, false, false, 11.5f);

    float farmDenom = (wp.type == FARMLAND && wp.farmState == 1)
        ? (gs.researchPlow ? GetConfig().sim.cropGrowthPlow : GetConfig().sim.cropGrowthBase)
        : 50.0f;
    float prog = (wp.type == FARMLAND) ? (wp.farmProgress / fmaxf(1.0f, farmDenom)) : (wp.workProgress / 50.0f);
    prog = fmaxf(0.0f, fminf(1.0f, prog));

    // Live color-coded Workplace Status Diagnostic (replaces generic "Progress" label!)
    const SimulationConfig& scW = GetConfig().sim;
    const char* wpStatus = TR("작업 대기", "Idle / Waiting");
    Color wpStCol = COLOR_TEXT_MUTED;
    bool famHasAvail = true;
    if (wp.assignedFamilyId > 0) {
        famHasAvail = false;
        for (const auto& fn : gs.npcs) {
            if (!fn.isAdventurer && !fn.isLord && !fn.isGuard && !fn.isMilitia && fn.familyId == wp.assignedFamilyId && fn.health > 0.0f) {
                famHasAvail = true; break;
            }
        }
    }
    if (maxW == 0) {
        wpStatus = TR("작업 중지 (인원 상한 0)", "Paused (Worker Cap 0)");
        wpStCol = GetSemanticBadColor();
    } else if (!famHasAvail) {
        wpStatus = TR("전담 가문 가용 인원 없음", "No Available Family Workers");
        wpStCol = GetSemanticBadColor();
    } else if (wp.type == FARMLAND) {
        if (wp.farmState == 1) {
            wpStatus = TR("작물 생장 중", "Crops Growing");
            wpStCol = GetSemanticGoodColor();
        } else if (wp.farmState == 2) {
            wpStatus = (curW > 0) ? TR("수확 진행 중", "Harvesting") : TR("수확 대기", "Ready to Harvest");
            wpStCol = COLOR_GOLD;
        } else if (gs.currentSeason == WINTER && !IsTileUnderWard(gs, (float)ui.selectedTileX, (float)ui.selectedTileY, WARD_THERMAL)) {
            wpStatus = TR("동계 결빙 — 보온 결계 필요", "Winter Frozen — Need Thermal Ward");
            wpStCol = COLOR_WARMTH;
        } else {
            wpStatus = (curW > 0) ? TR("파종 가동 중", "Sowing Active") : TR("파종 대기", "Ready to Sow");
            wpStCol = (curW > 0) ? GetSemanticGoodColor() : COLOR_TEXT_LIGHT;
        }
    } else if (wp.type == WOODCUTTER) {
        if (gs.townFirewood >= 400) {
            wpStatus = TR("땔감 비축 상한(400) 도달", "Firewood Stock Cap (400) Reached");
            wpStCol = COLOR_GOLD;
        } else {
            wpStatus = (curW > 0) ? TR("벌목 가동 중", "Chopping Active") : TR("일손 배정 대기", "Waiting for Worker");
            wpStCol = (curW > 0) ? GetSemanticGoodColor() : COLOR_TEXT_LIGHT;
        }
    } else if (wp.type == BLACKSMITH) {
        bool hasAnyJob = (wp.craftQueueIron > 0 || wp.craftQueueRunic > 0 || wp.craftQueueIronArmor > 0 || wp.craftQueueRunicArmor > 0 ||
                          (wp.autoCraftIron && (gs.townWeapons < scW.autoCraftWeaponCap || (gs.townWeapons >= 2 && gs.townIronArmor < 4))));
        if (!hasAnyJob) {
            wpStatus = TR("자동 제작 상한 도달 (대기)", "Auto-Craft Cap Reached");
            wpStCol = COLOR_GOLD;
        } else if (gs.townFirewood < scW.craftWoodCost) {
            wpStatus = TR("땔감 부족 — 제작 대기", "Need Firewood to Forge");
            wpStCol = GetSemanticBadColor();
        } else if (curW > 0) {
            wpStatus = TR("단조 가동 중", "Forging Active");
            wpStCol = GetSemanticGoodColor();
        } else {
            wpStatus = TR("대장장이 배정 대기", "Waiting for Smith");
            wpStCol = COLOR_TEXT_LIGHT;
        }
    }

    DrawKVRow(wpStatus, std::to_string((int)(prog * 100)) + "%", lx, (float)PANEL_Y + 194.0f, cw, COLOR_TEXT_LIGHT, 12.0f, false, wpStCol);
    Color barColWp = (maxW == 0 || !famHasAvail || (wp.type == BLACKSMITH && gs.townFirewood < scW.craftWoodCost))
        ? GetSemanticBadColor()
        : GetSemanticGoodColor();
    DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 214.0f, cw, 6.0f }, prog, barColWp);

    if (wp.type == BLACKSMITH) {
        DrawDivider(lx, (float)PANEL_Y + 234.0f, cw);
        DrawKVRow(TR("무기 대기열 / 보유", "Weapon Queue / Stock"),
                  std::to_string(wp.craftQueueIron) + "/" + std::to_string(wp.craftQueueRunic) + " · " +
                  std::to_string(gs.townWeapons) + "/" + std::to_string(gs.townRareWeapons),
                  lx, (float)PANEL_Y + 244.0f, cw, COLOR_GOLD, 12.0f);
        DrawKVRow(TR("갑옷 대기열 / 보유", "Armor Queue / Stock"),
                  std::to_string(wp.craftQueueIronArmor) + "/" + std::to_string(wp.craftQueueRunicArmor) + " · " +
                  std::to_string(gs.townIronArmor) + "/" + std::to_string(gs.townRunicArmor),
                  lx, (float)PANEL_Y + 266.0f, cw, GetSemanticGoodColor(), 12.0f);

        int cWood = GetConfig().sim.craftWoodCost;
        Rectangle ironR     = { (float)PANEL_X + 18,  (float)PANEL_Y + 294, wp.craftQueueIron > 0 ? 150.0f : 182.0f, 36.0f };
        Rectangle runicR    = { (float)PANEL_X + 208, (float)PANEL_Y + 294, wp.craftQueueRunic > 0 ? 150.0f : 182.0f, 36.0f };
        Rectangle ironArmR  = { (float)PANEL_X + 18,  (float)PANEL_Y + 338, wp.craftQueueIronArmor > 0 ? 150.0f : 182.0f, 36.0f };
        Rectangle runicArmR = { (float)PANEL_X + 208, (float)PANEL_Y + 338, wp.craftQueueRunicArmor > 0 ? 150.0f : 182.0f, 36.0f };
        Rectangle autoCraftR = { (float)PANEL_X + 18,  (float)PANEL_Y + 382, 182.0f, 32.0f };
        Rectangle repAllR    = { (float)PANEL_X + 208, (float)PANEL_Y + 382, 182.0f, 32.0f };

        std::string iBtn = std::string(TR("+1 철무기 (", "+1 Iron (")) + std::to_string(cWood) + (GetLanguage() == LANG_KO ? "땔)" : "W)");
        std::string iaBtn = std::string(TR("+1 철갑옷 (", "+1 IArm (")) + std::to_string(cWood) + (GetLanguage() == LANG_KO ? "+가)" : "W+L)");
        DrawFlatButton(ironR, iBtn.c_str(), CheckCollisionPointRec(mousePos, ironR), false, false, false, 11.5f);
        if (wp.craftQueueIron > 0) {
            Rectangle cR = { (float)PANEL_X + 172, (float)PANEL_Y + 294, 28.0f, 36.0f };
            DrawFlatButton(cR, "-", CheckCollisionPointRec(mousePos, cR), false, true, false, 13.0f);
        }
        DrawFlatButton(runicR, TR("+1 룬 무기 (핵/전리)", "+1 Runic Blade"), CheckCollisionPointRec(mousePos, runicR), false, false, false, 11.5f, COLOR_DARK_CORE);
        if (wp.craftQueueRunic > 0) {
            Rectangle cR = { (float)PANEL_X + 362, (float)PANEL_Y + 294, 28.0f, 36.0f };
            DrawFlatButton(cR, "-", CheckCollisionPointRec(mousePos, cR), false, true, false, 13.0f);
        }
        DrawFlatButton(ironArmR, iaBtn.c_str(), CheckCollisionPointRec(mousePos, ironArmR), false, false, false, 11.5f);
        if (wp.craftQueueIronArmor > 0) {
            Rectangle cR = { (float)PANEL_X + 172, (float)PANEL_Y + 338, 28.0f, 36.0f };
            DrawFlatButton(cR, "-", CheckCollisionPointRec(mousePos, cR), false, true, false, 13.0f);
        }
        DrawFlatButton(runicArmR, TR("+1 룬 갑옷 (핵1/전)", "+1 Runic Armor"), CheckCollisionPointRec(mousePos, runicArmR), false, false, false, 11.5f, COLOR_GOLD);
        if (wp.craftQueueRunicArmor > 0) {
            Rectangle cR = { (float)PANEL_X + 362, (float)PANEL_Y + 338, 28.0f, 36.0f };
            DrawFlatButton(cR, "-", CheckCollisionPointRec(mousePos, cR), false, true, false, 13.0f);
        }
        DrawFlatButton(autoCraftR, wp.autoCraftIron ? TR("철무기 자동제작 ON", "Auto Iron ON") : TR("철무기 자동제작 OFF", "Auto Iron OFF"),
                       CheckCollisionPointRec(mousePos, autoCraftR), wp.autoCraftIron, false, false, 12.0f);

        int garRepCost = 0;
        for (const auto& n : gs.npcs) {
            if (n.isMilitia || n.isLord) garRepCost += ComputeNpcTotalRepairCost(n);
        }
        std::string garRepLbl = (garRepCost > 0)
            ? (std::string(TR("군비 수리 · ", "Repair Gear · ")) + std::to_string(garRepCost) + "g")
            : TR("군비 내구 양호", "Gear Intact");
        DrawFlatButton(repAllR, garRepLbl.c_str(), CheckCollisionPointRec(mousePos, repAllR),
                       false, false, garRepCost <= 0, 12.0f, GetSemanticGoodColor());

        std::string matStr = std::string(TR("슬라임 ", "Slime ")) + std::to_string(gs.townSlimeball) +
                             TR(" · 뼈 ", " · Bone ") + std::to_string(gs.townBone) +
                             TR(" · 가죽 ", " · Leather ") + std::to_string(gs.townLeather) +
                             TR(" · 핵 ", " · Core ") + std::to_string(gs.townDarkCore);
        DrawKVRow(TR("제작 재료", "Materials"), matStr, lx, (float)PANEL_Y + 422.0f, cw, COLOR_TEXT_MUTED, 12.0f);

        DrawDivider(lx, (float)PANEL_Y + 440.0f, cw);
        if (!gs.heirlooms.empty()) {
            int hIdx = std::max(0, std::min((int)gs.heirlooms.size() - 1, ui.selectedHeirloomIdx));
            const HeirloomItem& topH = gs.heirlooms[hIdx];
            int aucPrice = GetHeirloomAuctionPrice(topH);
            std::string hHdr = std::string("★ ") + topH.title + " (" + std::to_string(hIdx + 1) + "/" + std::to_string(gs.heirlooms.size()) + ")";
            DrawTextBold(FitTextToWidth(hHdr, 304.0f, 12.0f).c_str(), lx, (float)PANEL_Y + 446.0f, 12.0f, COLOR_GOLD);
            Rectangle prevH = { (float)PANEL_X + 332, (float)PANEL_Y + 444, 26.0f, 22.0f };
            Rectangle nextH = { (float)PANEL_X + 362, (float)PANEL_Y + 444, 26.0f, 22.0f };
            DrawFlatButton(prevH, "<", CheckCollisionPointRec(mousePos, prevH), false, false, gs.heirlooms.size() <= 1, 11.0f);
            DrawFlatButton(nextH, ">", CheckCollisionPointRec(mousePos, nextH), false, false, gs.heirlooms.size() <= 1, 11.0f);
            Rectangle bestR = { (float)PANEL_X + 18,  (float)PANEL_Y + 472, 118.0f, 32.0f };
            Rectangle aucR  = { (float)PANEL_X + 142, (float)PANEL_Y + 472, 134.0f, 32.0f };
            Rectangle enhR  = { (float)PANEL_X + 282, (float)PANEL_Y + 472, 108.0f, 32.0f };
            DrawFlatButton(bestR, TR("유품 전승", "Bestow"), CheckCollisionPointRec(mousePos, bestR), false, false, false, 11.5f, GetSemanticGoodColor());
            DrawFlatButton(aucR, (std::string(TR("경매 +", "Sell +")) + std::to_string(aucPrice) + "g").c_str(),
                           CheckCollisionPointRec(mousePos, aucR), false, false, false, 11.5f, COLOR_GOLD);
            DrawFlatButton(enhR, TR("무기 강화", "Enhance"), CheckCollisionPointRec(mousePos, enhR), false, false, false, 11.5f, COLOR_DARK_CORE);
        } else {
            DrawKVRow(TR("유품 보관함 · 누적 수리", "Heirlooms · Repairs"),
                      std::to_string(gs.totalRepairsDone) + TR("회 수리 · 경매 ", " rep · ") +
                      std::to_string(gs.totalHeirloomsAuctioned) + TR("건", " sold"),
                      lx, (float)PANEL_Y + 448.0f, cw, COLOR_TEXT_MUTED, 12.0f);
            Rectangle enhGarR = { (float)PANEL_X + 18, (float)PANEL_Y + 472, 372.0f, 32.0f };
            DrawFlatButton(enhGarR, TR("영주·수비대 무기 직접 강화 시도", "Directly Enhance Lord/Garrison Weapon"),
                           CheckCollisionPointRec(mousePos, enhGarR), false, false, false, 12.0f, COLOR_GOLD);
        }
    }
}

static void DrawTownHallDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    (void)ui;
    const EconomyConfig& ec = GetConfig().economy;
    DrawTextBold(TR("시청 · 연구 및 개척", "Town Hall · Research"), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);
    bool states[4] = { gs.researchSowing, gs.researchTax, gs.researchPlow, gs.researchInsulation };
    std::string names[4] = {
        std::string(TR("파종 도구 개량 · ", "Sowing Tools · ")) + std::to_string(GetEffectiveResearchCost(gs, ec.researchSowingCost)) + "g",
        std::string(TR("왕실 세법 공포 · ", "Tax Decrees · ")) + std::to_string(GetEffectiveResearchCost(gs, ec.researchTaxCost)) + "g",
        std::string(TR("비옥한 쟁기질 · ", "Rich Plow · ")) + std::to_string(GetEffectiveResearchCost(gs, ec.researchPlowCost)) + "g",
        std::string(TR("동계 방한 단열 · ", "Winter Insulation · ")) + std::to_string(GetEffectiveResearchCost(gs, ec.researchInsulationCost)) + "g"
    };
    const char* descs[4] = {
        TR("밭 파종 속도 1.5배 가속", "Farmers sow 1.5x faster"),
        TR("일일 징수 세수 1.2배 증가", "Daily tax yields 1.2x"),
        TR("작물 자가 성장 시간 20% 단축", "Crops grow 20% faster"),
        TR("겨울 체온 -30% · 식량 부패 -60%", "Winter chill -30% · Food spoilage -60%")
    };
    for (int u = 0; u < 4; ++u) {
        Rectangle ur = { (float)PANEL_X + 18, (float)PANEL_Y + 64 + u * 62.0f, 372.0f, 52.0f };
        bool hov = CheckCollisionPointRec(mousePos, ur);
        DrawRectangleRounded(ur, 0.14f, 4, states[u] ? Color{ 24, 34, 28, 244 } : (hov ? COLOR_CARD_HOVER : COLOR_CARD));
        Color uBd = states[u] ? Color{ COLOR_SURPLUS.r, COLOR_SURPLUS.g, COLOR_SURPLUS.b, 95 }
                              : (hov ? COL_HAIRLINE_HOV : COL_HAIRLINE);
        DrawRectangleRoundedLinesEx(ur, 0.14f, 4, 1.0f, uBd);
        DrawTextBold(names[u].c_str(), ur.x + 12.0f, ur.y + 8.0f, 13.5f, COLOR_TEXT_LIGHT);
        DrawTextUI(descs[u], ur.x + 12.0f, ur.y + 29.0f, 12.0f, COLOR_TEXT_MUTED);
        DrawTextRight(states[u] ? TR("완료", "Done") : TR("연구", "Buy"), ur.x + ur.width - 12.0f, ur.y + 18.0f, 12.5f,
                      states[u] ? COLOR_SURPLUS : COLOR_GOLD, true);
    }
    DrawDivider(lx, (float)PANEL_Y + 322.0f, cw);
    DrawTextUI(TR("현재 캠페인 목표", "Campaign Objective"), lx, (float)PANEL_Y + 330.0f, 12.0f, COLOR_TEXT_MUTED);
    DrawTextUI(GetCampaignObjectiveText(gs).c_str(), lx, (float)PANEL_Y + 350.0f, 13.0f, COLOR_GOLD);

    DrawDivider(lx, (float)PANEL_Y + 378.0f, cw);
    std::string lordStat = (gs.lordWoundedDays > 0)
        ? (std::string(TR("중상 회복 (", "Wounded (")) + std::to_string(gs.lordWoundedDays) + TR("일)", "d)"))
        : (gs.lordDeployed ? TR("전장 지휘 중", "Deployed") : TR("시청 집무 중", "Governing"));
    Color lStatCol = (gs.lordWoundedDays > 0) ? COLOR_HEALTH : (gs.lordDeployed ? COLOR_GOLD : COLOR_SURPLUS);
    DrawKVRow(TR("주인공 영주", "Protagonist Lord"), GetLordOriginName(gs.lordOrigin), lx, (float)PANEL_Y + 388.0f, cw, COLOR_TEXT_LIGHT, 13.0f, true);
    DrawKVRow(TR("현재 상태", "Status"), lordStat, lx, (float)PANEL_Y + 410.0f, cw, lStatCol, 12.5f, true);
    DrawTextUI(GetLordOriginPassiveDesc(gs.lordOrigin), lx, (float)PANEL_Y + 432.0f, 12.0f,
               IsLordPassiveActive(gs) ? COLOR_TEXT_MUTED : COLOR_HEALTH);

    Rectangle lDepR = { (float)PANEL_X + 18,  (float)PANEL_Y + 462, 182.0f, 36.0f };
    Rectangle rActR = { (float)PANEL_X + 208, (float)PANEL_Y + 462, 182.0f, 36.0f };
    std::string depLbl = (gs.lordWoundedDays > 0)
        ? (std::string(TR("긴급 치료 (-2일 · ", "Triage (-2d · ")) + std::to_string(gs.lordWoundedDays) + TR("일)", "d)"))
        : (gs.lordDeployed ? TR("영주 시청 귀환", "Recall Lord") : TR("영주 전장 출정", "Deploy Lord"));
    DrawFlatButton(lDepR, depLbl.c_str(), CheckCollisionPointRec(mousePos, lDepR),
                   gs.lordDeployed, false, false, 12.0f, (gs.lordWoundedDays > 0) ? COLOR_SURPLUS : COLOR_GOLD);
    if (gs.campaignStage >= 4) {
        std::string advTxt = (GetLanguage() == LANG_KO)
            ? (std::to_string(gs.frontierSector + 1) + "구역 개척 진출")
            : ("Advance Sector " + std::to_string(gs.frontierSector + 1));
        DrawFlatButton(rActR, advTxt.c_str(), CheckCollisionPointRec(mousePos, rActR), true, false, false, 12.5f, COLOR_SURPLUS);
    } else {
        std::string skLbl = (gs.lordSkillCooldown > 0.0f)
            ? (std::string(TR("스킬 ", "CD ")) + std::to_string((int)ceilf(gs.lordSkillCooldown)) + "s")
            : (std::string("[V] ") + GetLordOriginSkillName(gs.lordOrigin));
        DrawFlatButton(rActR, skLbl.c_str(), CheckCollisionPointRec(mousePos, rActR),
                       gs.lordSkillBuffTimer > 0.0f, false, (!gs.lordDeployed || gs.lordSkillCooldown > 0.0f), 12.0f, COLOR_GOLD);
    }
}

static void DrawPlazaDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const EconomyConfig& ec = GetConfig().economy;
    DrawTextBold(TR("광장 시장 · 제국 교역소", "Plaza Market & Exchange"), lx, (float)PANEL_Y + 12.0f, 15.0f, COLOR_TEXT_LIGHT);

    Rectangle tab0 = { (float)PANEL_X + 18,  (float)PANEL_Y + 46, 182.0f, 26.0f };
    Rectangle tab1 = { (float)PANEL_X + 208, (float)PANEL_Y + 46, 182.0f, 26.0f };
    DrawFlatButton(tab0, TR("제국 교역소", "Imperial Exchange"), CheckCollisionPointRec(mousePos, tab0), ui.plazaTab == 0, false, false, 12.0f);
    DrawFlatButton(tab1, TR("주민 할당량", "Citizen Quotas"), CheckCollisionPointRec(mousePos, tab1), ui.plazaTab == 1, false, false, 12.0f);

    if (ui.plazaTab == 0) {
        int liqCap = GetDailyTradeLiquidityCap(gs);
        int liqRem = std::max(0, liqCap - gs.dailyTradeGoldUsed);
        std::string capTxt = std::string(TR("일일 교역 한도: ", "Daily Cap: ")) +
                             std::to_string(gs.dailyTradeGoldUsed) + " / " + std::to_string(liqCap) + "g";
        DrawTextUI(capTxt.c_str(), lx, (float)PANEL_Y + 84.0f, 11.5f, (liqRem < 60) ? COLOR_WARMTH : COLOR_TEXT_LIGHT);
        Rectangle atBtn = { (float)PANEL_X + 258, (float)PANEL_Y + 78, 132.0f, 26.0f };
        DrawFlatButton(atBtn, gs.autoTradeEnabled ? TR("자동 교역 ON", "Auto-Trade ON") : TR("자동 교역 OFF", "Auto-Trade OFF"),
                       CheckCollisionPointRec(mousePos, atBtn), gs.autoTradeEnabled, false, false, 11.5f, COLOR_SURPLUS);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 109.0f, cw, 5.0f },
                    (float)gs.dailyTradeGoldUsed / (float)std::max(1, liqCap),
                    (liqRem < 60) ? COLOR_WARMTH : COLOR_GOLD);

        int totalLoot = gs.townSlimeball + gs.townBone + gs.townLeather;
        const char* names[5] = {
            TR("고기 (20)", "Meat (20)"),
            TR("작물 (20)", "Plant (20)"),
            TR("땔감 (20)", "Wood (20)"),
            TR("철무기 수출 (1)", "Iron Wpn (1)"),
            TR("전리품 묶음 (5)", "Loot Pack (5)")
        };
        int stocks[5] = { gs.townMeat, gs.townPlant, gs.townFirewood, gs.townWeapons, totalLoot };
        int minSell[5] = { 20, 20, 20, 1, 5 };

        for (int r = 0; r < 5; ++r) {
            int ry = PANEL_Y + 122 + r * 58;
            int buyP = 0, sellP = 0, trend = 0;
            GetImperialExchangePrices(gs, r, buyP, sellP, trend);
            Rectangle card = { (float)PANEL_X + 14, (float)ry, (float)PANEL_W - 28.0f, 52.0f };
            DrawRectangleRounded(card, 0.12f, 4, Color{ 255, 255, 255, (unsigned char)(r % 2 == 0 ? 10 : 5) });
            DrawRectangleRoundedLinesEx(card, 0.12f, 4, 1.0f, COL_HAIRLINE);

            const char* trLbl = (trend > 0) ? TR("고가", "High") : (trend < 0 ? TR("저가", "Low") : TR("적정", "Fair"));
            Color trCol = (trend > 0) ? COLOR_GOLD : (trend < 0 ? COLOR_SURPLUS : COLOR_TEXT_MUTED);
            std::string topLine = std::string(names[r]) + " · " + TR("보유 ", "Stk ") + std::to_string(stocks[r]);
            DrawTextBold(topLine.c_str(), lx + 2.0f, (float)ry + 7.0f, 12.0f, COLOR_TEXT_LIGHT);
            DrawTextUI(trLbl, lx + 174.0f, (float)ry + 8.0f, 11.0f, trCol);

            std::string subLine = (r <= 2)
                ? (std::string(TR("수입 ", "Buy ")) + std::to_string(buyP) + "g · " + TR("수출 ", "Sell ") + std::to_string(sellP) + "g")
                : (std::string(TR("수출 단가: +", "Export: +")) + std::to_string(sellP) + "g");
            DrawTextUI(subLine.c_str(), lx + 2.0f, (float)ry + 28.0f, 11.5f, COLOR_TEXT_MUTED);

            if (r <= 2) {
                Rectangle bR = { (float)PANEL_X + 226, (float)ry + 11, 78.0f, 30.0f };
                Rectangle sR = { (float)PANEL_X + 310, (float)ry + 11, 78.0f, 30.0f };
                bool cantBuy = (gs.gold < buyP || liqRem < buyP);
                bool cantSell = (stocks[r] < minSell[r] || liqRem < sellP);
                DrawFlatButton(bR, TR("수입 20", "Buy 20"), CheckCollisionPointRec(mousePos, bR), false, false, cantBuy, 11.5f, COLOR_WARMTH);
                DrawFlatButton(sR, TR("수출 20", "Sell 20"), CheckCollisionPointRec(mousePos, sR), false, false, cantSell, 11.5f, COLOR_SURPLUS);
            } else {
                Rectangle sR = { (float)PANEL_X + 278, (float)ry + 11, 110.0f, 30.0f };
                bool cantSell = (stocks[r] < minSell[r] || liqRem < sellP);
                DrawFlatButton(sR, (r == 3) ? TR("무기 수출 1", "Export 1 Wpn") : TR("전리품 5 수출", "Export 5 Loot"),
                               CheckCollisionPointRec(mousePos, sR), false, false, cantSell, 11.5f, COLOR_GOLD);
            }
        }

        DrawDivider(lx, (float)PANEL_Y + 418.0f, cw);
        Color regCol = (gs.marketRegime == MARKET_TRADE_SLUMP) ? COLOR_HEALTH
                     : ((gs.marketRegime == MARKET_NORMAL) ? COLOR_TEXT_LIGHT : COLOR_GOLD);
        DrawKVRow((std::string(TR("시황: ", "Market: ")) + GetMarketRegimeName(gs.marketRegime)).c_str(),
                  GetMarketRegimeDesc(gs.marketRegime), lx, (float)PANEL_Y + 426.0f, cw, regCol, 11.0f, true);
        DrawKVRow(TR("소매 시세 · 상단 관계", "Retail · Merchant Guild"),
                  std::to_string(GetEffectiveLocalFoodPrice(gs)) + "g/" + std::to_string(GetEffectiveLocalWoodPrice(gs)) + "g · " +
                  ((gs.factionRep[FACTION_MERCHANTS] >= 75) ? TR("우호", "Friendly")
                   : (gs.factionRep[FACTION_MERCHANTS] < 30 ? TR("금수", "Embargo") : TR("보통", "Neutral"))),
                  lx, (float)PANEL_Y + 448.0f, cw,
                  (gs.factionRep[FACTION_MERCHANTS] < 30) ? COLOR_HEALTH : COLOR_SURPLUS, 11.5f);
        DrawTextUI(TR("자동 교역: 시황 연동 잉여 수출(침체 시 비축) · 위기 시 긴급 수입",
                      "Auto-Trade times exports by Market Regime & imports emergency stock."),
                   lx, (float)PANEL_Y + 474.0f, 10.5f, COLOR_TEXT_MUTED);
        return;
    }

    int dynTarget  = std::max(20, (int)gs.npcs.size() * 8);
    int pMeatBuy   = GetEffectiveMarketPrice(gs, ec.marketMeatBuy, gs.townMeat, dynTarget, true, false, true);
    int pMeatSell  = GetEffectiveMarketPrice(gs, ec.marketMeatSell, gs.townMeat, dynTarget, true, false, false);
    int pPlantBuy  = GetEffectiveMarketPrice(gs, ec.marketPlantBuy, gs.townPlant, dynTarget, true, false, true);
    int pPlantSell = GetEffectiveMarketPrice(gs, ec.marketPlantSell, gs.townPlant, dynTarget, true, false, false);
    int pWoodBuy   = GetEffectiveMarketPrice(gs, ec.marketWoodBuy, gs.townFirewood, dynTarget, false, true, true);
    int pWoodSell  = GetEffectiveMarketPrice(gs, ec.marketWoodSell, gs.townFirewood, dynTarget, false, true, false);
    std::string lbls[10] = {
        std::string(TR("고기 매입 · ", "Meat Buy · ")) + std::to_string(pMeatBuy) + "g",
        std::string(TR("고기 판매 · ", "Meat Sell · ")) + std::to_string(pMeatSell) + "g",
        std::string(TR("작물 매입 · ", "Plant Buy · ")) + std::to_string(pPlantBuy) + "g",
        std::string(TR("작물 판매 · ", "Plant Sell · ")) + std::to_string(pPlantSell) + "g",
        std::string(TR("땔감 매입 · ", "Wood Buy · ")) + std::to_string(pWoodBuy) + "g",
        std::string(TR("땔감 판매 · ", "Wood Sell · ")) + std::to_string(pWoodSell) + "g",
        std::string(TR("슬라임볼 · ", "Slimeball · ")) + std::to_string(ec.marketSlimeBuy) + "g",
        std::string(TR("뼈 · ", "Bone · ")) + std::to_string(ec.marketBoneBuy) + "g",
        std::string(TR("가죽 · ", "Leather · ")) + std::to_string(ec.marketLeatherBuy) + "g",
        std::string(TR("어둠의 핵 · ", "Dark Core · ")) + std::to_string(ec.marketDarkCoreBuy) + "g"
    };
    int vals[10] = {
        gs.marketBuyMeatLimit, gs.marketSellMeatLimit, gs.marketBuyPlantLimit, gs.marketSellPlantLimit,
        gs.marketBuyFirewoodLimit, gs.marketSellFirewoodLimit, gs.marketBuySlimeballLimit,
        gs.marketBuyBoneLimit, gs.marketBuyLeatherLimit, gs.marketBuyDarkCoreLimit
    };
    for (int r = 0; r < 10; ++r) {
        int ry = PANEL_Y + 80 + r * 41;
        if (r % 2 == 0) DrawRectangle(PANEL_X + 12, ry - 4, PANEL_W - 24, 34, Color{ 255, 255, 255, 6 });
        DrawTextUI(lbls[r].c_str(), lx, (float)ry + 5.0f, 12.0f, COLOR_TEXT_LIGHT);
        DrawTextRight(std::to_string(vals[r]).c_str(), (float)PANEL_X + 306.0f, (float)ry + 5.0f, 12.0f, COLOR_GOLD, true);
        Rectangle mR = { (float)PANEL_X + 318, (float)ry, 32.0f, 26.0f };
        Rectangle pR = { (float)PANEL_X + 356, (float)ry, 32.0f, 26.0f };
        DrawFlatButton(mR, "-", CheckCollisionPointRec(mousePos, mR));
        DrawFlatButton(pR, "+", CheckCollisionPointRec(mousePos, pR));
    }
}

static void DrawQuestsDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const EconomyConfig& ec = GetConfig().economy;
    int gRank = GetGuildRankIndex(gs);
    std::string hdr = std::string(TR("모험가 길드 · ", "Adventurer Guild · ")) + GetGuildRankLabel(gRank);
    DrawTextBold(FitTextToWidth(hdr, cw - 24.0f, 15.0f).c_str(), lx, (float)PANEL_Y + 12.0f, 15.0f, COLOR_TEXT_LIGHT);

    Rectangle tab0 = { (float)PANEL_X + 18,  (float)PANEL_Y + 48, 182.0f, 28.0f };
    Rectangle tab1 = { (float)PANEL_X + 208, (float)PANEL_Y + 48, 182.0f, 28.0f };
    std::string t1Lbl = std::string(TR("파티 · 등급 (", "Parties & Rank (")) +
                        std::to_string(gs.parties.size()) + TR("팀)", ")");
    DrawFlatButton(tab0, TR("의뢰 게시판", "Quest Board"),
                   CheckCollisionPointRec(mousePos, tab0), ui.questsTab == 0, false, false, 12.0f);
    DrawFlatButton(tab1, t1Lbl.c_str(),
                   CheckCollisionPointRec(mousePos, tab1), ui.questsTab == 1, false, false, 12.0f);

    if (ui.questsTab == 0) {
        const char* bLbls[3] = { TR("표준 100%", "Std 100%"), TR("후함 130%", "High 130%"), TR("긴급 160%", "Urgent 160%") };
        for (int b = 0; b < 3; ++b) {
            Rectangle bR = { (float)PANEL_X + 18 + b * 126, (float)PANEL_Y + 84, 120.0f, 26.0f };
            DrawFlatButton(bR, bLbls[b], CheckCollisionPointRec(mousePos, bR), gs.questBountyLevel == b, false, false, 11.5f);
        }

        float bMult = GetBountyLevelMultiplier(gs.questBountyLevel);
        auto qCost = [&](int base) { return std::max(20, (int)roundf((float)base * bMult)); };

        Rectangle q1 = { (float)PANEL_X + 18,  (float)PANEL_Y + 118, 120.0f, 34.0f };
        Rectangle q2 = { (float)PANEL_X + 144, (float)PANEL_Y + 118, 120.0f, 34.0f };
        Rectangle q3 = { (float)PANEL_X + 270, (float)PANEL_Y + 118, 120.0f, 34.0f };
        Rectangle q4 = { (float)PANEL_X + 18,  (float)PANEL_Y + 160, 182.0f, 34.0f };
        Rectangle q5 = { (float)PANEL_X + 208, (float)PANEL_Y + 160, 182.0f, 34.0f };

        DrawFlatButton(q1, (std::string(TR("토벌 2체 · ", "Slay 2 · ")) + std::to_string(qCost(ec.questSlayCost)) + "g").c_str(),
                       CheckCollisionPointRec(mousePos, q1), false, false, false, 11.5f);
        DrawFlatButton(q2, (std::string(TR("던전 핵 · ", "Core · ")) + std::to_string(qCost(ec.questDungeonCost)) + "g").c_str(),
                       CheckCollisionPointRec(mousePos, q2), false, false, false, 11.5f, COLOR_DARK_CORE);
        DrawFlatButton(q3, (std::string(TR("수색 · ", "Sweep · ")) + std::to_string(qCost(ec.questSweepCost)) + "g").c_str(),
                       CheckCollisionPointRec(mousePos, q3), false, false, false, 11.5f, COLOR_SURPLUS);
        DrawFlatButton(q4, (std::string(TR("전리품 조달 · ", "Loot · ")) + std::to_string(qCost(ec.questLootCost)) + "g").c_str(),
                       CheckCollisionPointRec(mousePos, q4), false, false, false, 11.5f, COLOR_GOLD);
        DrawFlatButton(q5, (std::string(TR("침공 방어 · ", "Defend · ")) + std::to_string(qCost(ec.questDefendCost)) + "g").c_str(),
                       CheckCollisionPointRec(mousePos, q5), false, true, false, 11.5f);

        DrawDivider(lx, (float)PANEL_Y + 204.0f, cw);
        DrawTextUI(TR("진행 중 및 최근 의뢰", "Active & Recent Quests"), lx, (float)PANEL_Y + 212.0f, 12.5f, COLOR_TEXT_MUTED);
        int row = 0;
        for (int qi = (int)gs.quests.size() - 1; qi >= 0 && row < 9; --qi) {
            const Quest& q = gs.quests[qi];
            const char* st = q.completed ? TR("완료", "Done") : (q.assignedNpcId != -1 ? TR("수행 중", "Active") : TR("모집", "Open"));
            Color stCol = q.completed ? COLOR_SURPLUS : (q.assignedNpcId != -1 ? COLOR_GOLD : COLOR_TEXT_MUTED);
            std::string progTxt = std::string(st) + " " + std::to_string(q.progress) + "/" + std::to_string(q.targetCount);
            DrawKVRow(q.title.c_str(), progTxt, lx, (float)PANEL_Y + 238.0f + row * 28.0f, cw, stCol, 12.5f, false, COLOR_TEXT_LIGHT);
            row++;
        }
        if (row == 0) DrawTextUI(TR("등록된 의뢰가 없습니다.", "No quests posted yet."), lx, (float)PANEL_Y + 240.0f, 13.0f, COLOR_TEXT_MUTED);
    } else {
        // Tab 1: Guild Rank (F -> S), 4-Class Roster & 4-Member Parties
        int nextThr = GetGuildNextRankThreshold(gRank);
        std::string repVal = (gRank >= 6)
            ? (std::to_string(gs.guildReputation) + TR(" (최고 등급)", " (MAX)"))
            : (std::to_string(gs.guildReputation) + " / " + std::to_string(nextThr));
        DrawKVRow(TR("길드 명성", "Guild Renown"), repVal, lx, (float)PANEL_Y + 86.0f, cw, COLOR_GOLD, 12.5f, true);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 104.0f, cw, 5.0f },
                    (gRank >= 6) ? 1.0f : ((float)gs.guildReputation / (float)std::max(1, nextThr)), COLOR_GOLD);
        DrawTextUI(GetGuildRankPerkDesc(gRank), lx, (float)PANEL_Y + 114.0f, 11.0f, COLOR_TEXT_LIGHT);

        int clsCnt[ADV_CLASS_COUNT] = { 0, 0, 0, 0 };
        for (const auto& n : gs.npcs) {
            if (n.isAdventurer) clsCnt[(int)n.advClass]++;
        }
        for (int c = 0; c < (int)ADV_CLASS_COUNT; ++c) {
            Rectangle cr = { (float)PANEL_X + 18 + c * 95, (float)PANEL_Y + 136, 88.0f, 24.0f };
            DrawRectangleRounded(cr, 0.2f, 4, COLOR_CARD);
            DrawRectangleRoundedLinesEx(cr, 0.2f, 4, 1.0f, COL_HAIRLINE);
            DrawCircle((int)cr.x + 10, (int)cr.y + 12, 3.0f, GetAdventurerClassColor((AdventurerClass)c));
            std::string cLbl = std::string(GetAdventurerClassShortName((AdventurerClass)c)) + " " + std::to_string(clsCnt[c]);
            DrawTextUI(cLbl.c_str(), cr.x + 18.0f, cr.y + 5.0f, 11.5f, COLOR_TEXT_LIGHT);
        }

        DrawDivider(lx, (float)PANEL_Y + 168.0f, cw);
        int totalPages = std::max(1, ((int)gs.parties.size() + 2) / 3);
        int curPage = std::max(0, std::min(totalPages - 1, ui.partyPage));
        std::string pSecHdr = (totalPages > 1)
            ? (std::string(TR("원정 파티 (", "Parties (")) + std::to_string(curPage + 1) + "/" + std::to_string(totalPages) + ")")
            : std::string(TR("결성된 원정 파티 (최대 4인)", "Active Expedition Parties (Max 4)"));
        DrawTextUI(pSecHdr.c_str(), lx, (float)PANEL_Y + 178.0f, 12.0f, COLOR_TEXT_MUTED);
        if (totalPages > 1) {
            Rectangle pPrev = { (float)PANEL_X + 204, (float)PANEL_Y + 174, 24.0f, 24.0f };
            Rectangle pNext = { (float)PANEL_X + 232, (float)PANEL_Y + 174, 24.0f, 24.0f };
            DrawFlatButton(pPrev, "<", CheckCollisionPointRec(mousePos, pPrev), false, false, false, 11.5f);
            DrawFlatButton(pNext, ">", CheckCollisionPointRec(mousePos, pNext), false, false, false, 11.5f);
        }
        Rectangle formBtn = { (float)PANEL_X + 264, (float)PANEL_Y + 174, 126.0f, 24.0f };
        DrawFlatButton(formBtn, TR("자동 파티 편성", "Form Parties"),
                       CheckCollisionPointRec(mousePos, formBtn), false, false, false, 11.0f, COLOR_GOLD);

        if (gs.parties.empty()) {
            DrawTextUI(TR("여관에 2명 이상의 모험가가 합류하면 자동으로\n전사·성직자·궁수·마법사 파티를 결성합니다.",
                          "Once 2+ adventurers arrive at the Inn, they\nauto-form balanced Warrior/Cleric/DPS parties."),
                       lx, (float)PANEL_Y + 216.0f, 12.0f, COLOR_TEXT_MUTED);
        } else {
            int startIdx = curPage * 3;
            int endIdx = std::min((int)gs.parties.size(), startIdx + 3);
            for (int pi = startIdx; pi < endIdx; ++pi) {
                int slotRow = pi - startIdx;
                const AdventurerParty& p = gs.parties[pi];
                Rectangle pr = { lx, (float)PANEL_Y + 206.0f + slotRow * 80.0f, cw, 74.0f };
                DrawRectangleRounded(pr, 0.12f, 4, COLOR_CARD);
                DrawRectangleRoundedLinesEx(pr, 0.12f, 4, 1.0f,
                                            p.hasGoldenSynergy ? Color{ 214, 184, 122, 130 } : COL_HAIRLINE);
                if (p.hasGoldenSynergy) {
                    DrawRectangle((int)pr.x + 10, (int)(pr.y + pr.height - 2.0f), (int)pr.width - 20, 2, COLOR_GOLD);
                }
                std::string pHdr = p.name + (p.hasGoldenSynergy ? TR(" ★황금", " ★Gold") : "");
                DrawTextBold(FitTextToWidth(pHdr, 195.0f, 12.5f).c_str(), pr.x + 10.0f, pr.y + 6.0f, 12.5f,
                             p.hasGoldenSynergy ? COLOR_GOLD : COLOR_TEXT_LIGHT);
                const char* mLbl = GetPartyMissionLabel(gs, p);
                Color mCol = (p.mission == PARTY_RAID_DUNGEON) ? COLOR_DARK_CORE
                           : (p.mission == PARTY_HUNT ? COLOR_GOLD
                           : (p.mission == PARTY_RECALL ? COLOR_SURPLUS : COLOR_TEXT_MUTED));
                DrawTextRight(mLbl, pr.x + pr.width - 10.0f, pr.y + 7.0f, 11.0f, mCol, p.mission != PARTY_IDLE);

                std::string mStr;
                float hpSum = 0.0f, hpMaxSum = 0.0f;
                for (size_t mi = 0; mi < p.memberIds.size(); ++mi) {
                    int mIdx = FindNpcById(gs, p.memberIds[mi]);
                    if (mIdx < 0) continue;
                    const NPC& mn = gs.npcs[mIdx];
                    hpSum += mn.health;
                    hpMaxSum += fmaxf(1.0f, GetAdventurerMaxHp(mn));
                    if (!mStr.empty()) mStr += " · ";
                    const char* roleNm = (mn.archetype != ARCH_NONE) ? GetArchetypeName(mn.archetype)
                                                                     : GetAdventurerClassShortName(mn.advClass);
                    mStr += std::string(roleNm) + " Lv" + std::to_string(mn.adventurerLevel);
                }
                DrawTextUI(FitTextToWidth(mStr, pr.width - 20.0f, 11.0f).c_str(),
                           pr.x + 10.0f, pr.y + 25.0f, 11.0f, COLOR_TEXT_LIGHT);

                float avgHpR = (hpMaxSum > 0.0f) ? fmaxf(0.0f, fminf(1.0f, hpSum / hpMaxSum)) : 1.0f;
                DrawThinBar(Rectangle{ pr.x + 10.0f, pr.y + 42.0f, 180.0f, 4.0f }, avgHpR,
                            (avgHpR < 0.40f) ? COLOR_HEALTH : COLOR_SURPLUS);

                std::string qDone = std::string(TR("의뢰 ", "Q:")) + std::to_string(p.questsCleared) +
                                    TR(" · 던전 ", " · D:") + std::to_string(p.dungeonsCleared);
                DrawTextUI(qDone.c_str(), pr.x + 10.0f, pr.y + 52.0f, 11.0f, COLOR_TEXT_MUTED);

                Rectangle raidBtn   = { pr.x + pr.width - 154.0f, pr.y + 48.0f, 86.0f, 22.0f };
                Rectangle recallBtn = { pr.x + pr.width - 62.0f,  pr.y + 48.0f, 52.0f, 22.0f };
                DrawFlatButton(raidBtn, TR("던전 원정", "Raid Dng"),
                               CheckCollisionPointRec(mousePos, raidBtn),
                               p.mission == PARTY_RAID_DUNGEON, false, false, 10.5f, COLOR_DARK_CORE);
                DrawFlatButton(recallBtn, TR("귀환", "Recall"),
                               CheckCollisionPointRec(mousePos, recallBtn),
                               p.mission == PARTY_RECALL, false, false, 10.5f, COLOR_SURPLUS);
            }
        }

        DrawDivider(lx, (float)PANEL_Y + 452.0f, cw);
        if (HasTownRunecasterBonus(gs)) {
            DrawTextUI(TR("룬술사 체류 보너스: 룬 장비 제작 +20% · 마법부여 -15%",
                          "Runecaster Bonus: Runic Forge +20% · Enchant -15%"),
                       lx, (float)PANEL_Y + 462.0f, 11.5f, GetAdventurerClassColor(ADV_MAGE));
        } else if (HasTownMageBonus(gs)) {
            DrawTextUI(TR("마법사 체류 보너스 활성: 대장간 마법부여 비용 -15%",
                          "Town Mage Bonus Active: Blacksmith Enchant Cost -15%"),
                       lx, (float)PANEL_Y + 462.0f, 11.5f, GetAdventurerClassColor(ADV_MAGE));
        } else {
            DrawTextUI(TR("황금 조합(전사+성직자+딜러): 공+20% · 피감-15% · 아군 치유",
                          "Golden Synergy (Tank+Healer+DPS): +20% ATK · -15% DMG"),
                       lx, (float)PANEL_Y + 462.0f, 11.5f, COLOR_TEXT_MUTED);
        }
        DrawTextUI(TR("Lv5+ 자동 2차 전직(8종) · 파티 단위 던전 공성/전술 후퇴 지원",
                      "Auto Lv5+ Archetypes (8) · Squad Dungeon Raid & Tactical Retreat"),
                   lx, (float)PANEL_Y + 482.0f, 11.0f, COLOR_TEXT_MUTED);
    }
}

static void DrawMilitaryDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    (void)ui;
    const EconomyConfig& ec = GetConfig().economy;
    int mil = 0, mrc = 0;
    for (const auto& n : gs.npcs) { if (n.isMilitia) mil++; if (n.isHiredMerc) mrc++; }
    DrawTextBold(TR("군사 및 전술 지휘", "Military Command"), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

    std::string fSummary = std::string(TR("징집 ", "Militia ")) + std::to_string(mil) +
                           TR(" · 용병 ", " · Merc ") + std::to_string(mrc) +
                           TR(" · 무기 ", " · Arms ") + std::to_string(gs.townWeapons) + "/" + std::to_string(gs.townRareWeapons);
    DrawKVRow(TR("가용 병력", "Forces"), fSummary, lx, (float)PANEL_Y + 54.0f, cw);
    DrawTextUI(TR("징집 중인 주민은 해제 전까지 민간 노동을 중단합니다.", "Mobilized militia pause civilian labor."),
               lx, (float)PANEL_Y + 76.0f, 12.5f, COLOR_TEXT_MUTED);

    Rectangle rBtn = { (float)PANEL_X + 18,  (float)PANEL_Y + 104, 120.0f, 34.0f };
    Rectangle dBtn = { (float)PANEL_X + 144, (float)PANEL_Y + 104, 120.0f, 34.0f };
    Rectangle sBtn = { (float)PANEL_X + 270, (float)PANEL_Y + 104, 120.0f, 34.0f };
    bool guildOnlyLocked = (gs.ruleset.challenge == CHALLENGE_GUILD_ONLY);
    DrawFlatButton(rBtn, guildOnlyLocked ? TR("징집 금지", "No Levy") : TR("징집 소집", "Rally"),
                   !guildOnlyLocked && CheckCollisionPointRec(mousePos, rBtn), false, !guildOnlyLocked, guildOnlyLocked, 12.5f);
    DrawFlatButton(dBtn, TR("징집 해제", "Disband"), CheckCollisionPointRec(mousePos, dBtn));
    DrawFlatButton(sBtn, TR("전부 선택", "Select All"), CheckCollisionPointRec(mousePos, sBtn), false, false, false, 12.5f, COLOR_SELECT);

    Rectangle fBtn   = { (float)PANEL_X + 18,  (float)PANEL_Y + 146, 232.0f, 34.0f };
    Rectangle retBtn = { (float)PANEL_X + 258, (float)PANEL_Y + 146, 132.0f, 34.0f };
    DrawFlatButton(fBtn, (std::string(TR("[F] ", "[F] ")) + GetFormationName(gs.formation)).c_str(),
                   CheckCollisionPointRec(mousePos, fBtn), false, false, false, 12.0f, COLOR_GOLD);
    DrawFlatButton(retBtn, TR("[R] 전술 후퇴", "[R] Retreat"), CheckCollisionPointRec(mousePos, retBtn), false, false, false, 12.0f);

    FormationStats fsDisp = GetFormationStats(gs.formation);
    int spdPct = (int)roundf(fsDisp.speedMult * 100.0f);
    int atkPct = (int)roundf((fsDisp.atkMult - 1.0f) * 100.0f);
    int defPct = (int)roundf((1.0f - fsDisp.dmgTakenMult) * 100.0f);
    std::string fStatLine = std::string(TR("이속 ", "Spd ")) + std::to_string(spdPct) + "% · " +
                            TR("공격 ", "Atk ") + (atkPct >= 0 ? "+" : "") + std::to_string(atkPct) + "% · " +
                            TR("방어 ", "Def ") + (defPct >= 0 ? "+" : "") + std::to_string(defPct) + "%" +
                            (fsDisp.flankImmune ? TR(" · 측면 면역", " · Flank Immune") : "");
    DrawTextUI(fStatLine.c_str(), lx, (float)PANEL_Y + 188.0f, 12.5f, COLOR_TEXT_MUTED);

    DrawDivider(lx, (float)PANEL_Y + 210.0f, cw);
    Rectangle lDepBtn = { (float)PANEL_X + 18,  (float)PANEL_Y + 220, 182.0f, 34.0f };
    Rectangle lSkBtn  = { (float)PANEL_X + 208, (float)PANEL_Y + 220, 182.0f, 34.0f };
    std::string depTxt = (gs.lordWoundedDays > 0)
        ? (std::string(TR("영주 중상 (", "Wounded (")) + std::to_string(gs.lordWoundedDays) + TR("일)", "d)"))
        : (gs.lordDeployed ? TR("영주 귀환", "Recall Lord") : (std::string(TR("영주 출정 · ", "Deploy · ")) + GetLordOriginShortName(gs.lordOrigin)));
    std::string skTxt = (gs.lordSkillCooldown > 0.0f)
        ? (std::string(TR("스킬 대기 ", "Skill ")) + std::to_string((int)ceilf(gs.lordSkillCooldown)) + "s")
        : (std::string("[V] ") + GetLordOriginSkillName(gs.lordOrigin));
    DrawFlatButton(lDepBtn, depTxt.c_str(), CheckCollisionPointRec(mousePos, lDepBtn),
                   gs.lordDeployed, false, gs.lordWoundedDays > 0, 12.0f, COLOR_GOLD);
    DrawFlatButton(lSkBtn, skTxt.c_str(), CheckCollisionPointRec(mousePos, lSkBtn),
                   gs.lordSkillBuffTimer > 0.0f, false, (!gs.lordDeployed || gs.lordSkillCooldown > 0.0f), 12.0f, COLOR_GOLD);

    DrawDivider(lx, (float)PANEL_Y + 264.0f, cw);
    int mercFee = GetEffectiveMercFee(gs);
    std::string mercHdr = std::string(TR("용병 고용 (", "Hire Mercs (")) + std::to_string(mercFee) + "g / " +
                          std::to_string((int)ec.mercDuration) + TR("초)", "s)");
    DrawTextUI(mercHdr.c_str(), lx, (float)PANEL_Y + 272.0f, 12.5f, COLOR_TEXT_MUTED);

    int row = 0;
    for (size_t i = 0; i < gs.npcs.size() && row < 3; ++i) {
        if (gs.npcs[i].isAdventurer && !gs.npcs[i].isHiredMerc) {
            int ry = PANEL_Y + 294 + row * 36;
            std::string aStr = "Lv" + std::to_string(gs.npcs[i].adventurerLevel) + " " + gs.npcs[i].name;
            DrawTextUI(aStr.c_str(), lx, (float)ry + 6.0f, 12.5f, COLOR_TEXT_LIGHT);
            Rectangle hb = { (float)PANEL_X + 286, (float)ry, 104.0f, 28.0f };
            DrawFlatButton(hb, (std::to_string(mercFee) + TR("g 고용", "g Hire")).c_str(),
                           CheckCollisionPointRec(mousePos, hb), false, false, false, 12.0f, COLOR_GOLD);
            row++;
        }
    }
    if (row == 0) DrawTextUI(TR("고용 가능한 모험가가 없습니다.", "No available adventurers."), lx, (float)PANEL_Y + 298.0f, 12.5f, COLOR_TEXT_MUTED);

    DrawDivider(lx, (float)PANEL_Y + 412.0f, cw);
    DrawKVRow(TR("마왕군 침공", "Demon Invasion"),
              std::string(gs.invasionActive ? TR("진행 중", "ACTIVE") : TR("평온", "Calm")) + " · " +
              TR("격퇴 ", "Repelled ") + std::to_string(gs.invasionsRepelled),
              lx, (float)PANEL_Y + 424.0f, cw, gs.invasionActive ? COLOR_HEALTH : COLOR_TEXT_LIGHT, 12.5f, gs.invasionActive);

    Rectangle invBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 372.0f, 36.0f };
    if (!gs.invasionActive) {
        DrawFlatButton(invBtn, TR("마왕군 방어전 개시 (포상금)", "Provoke Demon Wave (Bounty)"),
                       CheckCollisionPointRec(mousePos, invBtn), false, true, false, 12.5f);
    } else {
        DrawFlatButton(invBtn, TR("침공 격퇴 진행 중 — 성문 사수", "Invasion Active — Defend Gates"),
                       false, true, true, true, 12.5f);
    }
}

static void DrawPolylineSeries(Rectangle box, const std::vector<float>& vals, float minV, float maxV, Color col) {
    if (vals.empty()) return;
    float span = fmaxf(1.0f, maxV - minV);
    if (vals.size() == 1) {
        float ny = (vals[0] - minV) / span;
        float py = box.y + box.height - ny * box.height;
        DrawCircle((int)(box.x + box.width * 0.5f), (int)py, 2.5f, col);
        return;
    }
    for (size_t i = 1; i < vals.size(); ++i) {
        float x0 = box.x + ((float)(i - 1) / (float)(vals.size() - 1)) * box.width;
        float x1 = box.x + ((float)i / (float)(vals.size() - 1)) * box.width;
        float y0 = box.y + box.height - ((vals[i - 1] - minV) / span) * box.height;
        float y1 = box.y + box.height - ((vals[i] - minV) / span) * box.height;
        DrawLineEx(Vector2{ x0, y0 }, Vector2{ x1, y1 }, 2.0f, col);
    }
}

static void DrawEconomyDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    DrawTextBold(TR("경제 대시보드", "Economy"), lx, (float)PANEL_Y + 12.0f, 15.0f, COLOR_TEXT_LIGHT);

    Rectangle eTab0 = { (float)PANEL_X + 178, (float)PANEL_Y + 9, 88.0f, 24.0f };
    Rectangle eTab1 = { (float)PANEL_X + 272, (float)PANEL_Y + 9, 88.0f, 24.0f };
    DrawFlatButton(eTab0, TR("재정·근무", "Finance"), CheckCollisionPointRec(mousePos, eTab0), ui.econTab == 0, false, false, 11.0f);
    DrawFlatButton(eTab1, TR("30일 추이", "30d Chart"), CheckCollisionPointRec(mousePos, eTab1), ui.econTab == 1, false, false, 11.0f);

    if (ui.econTab == 1) {
        const auto& hist = gs.econHistory;
        if (hist.empty()) {
            DrawTextUI(TR("기록된 일일 통계가 아직 없습니다.", "No daily history recorded yet."), lx, (float)PANEL_Y + 64.0f, 12.5f, COLOR_TEXT_MUTED);
            return;
        }
        std::vector<float> vGold, vFood, vWood, vNet;
        float maxGold = 100.0f, minGold = (float)hist[0].gold;
        float maxRes = 50.0f;
        float maxAbsNet = 50.0f;
        int sumNet = 0;
        int totTax = 0, totSvc = 0, totWage = 0, totQuest = 0;
        for (const auto& s : hist) {
            vGold.push_back((float)s.gold);
            vFood.push_back((float)s.food);
            vWood.push_back((float)s.firewood);
            vNet.push_back((float)s.netIncome);
            if ((float)s.gold > maxGold) maxGold = (float)s.gold;
            if ((float)s.gold < minGold) minGold = (float)s.gold;
            if ((float)s.food > maxRes) maxRes = (float)s.food;
            if ((float)s.firewood > maxRes) maxRes = (float)s.firewood;
            if (fabsf((float)s.netIncome) > maxAbsNet) maxAbsNet = fabsf((float)s.netIncome);
            sumNet += s.netIncome;
            totTax += s.taxIncome;
            totSvc += s.serviceIncome;
            totWage += s.wagesExpense;
            totQuest += s.questExpense;
        }
        float goldLo = fmaxf(0.0f, minGold * 0.85f);
        float goldHi = fmaxf(goldLo + 100.0f, maxGold * 1.08f);

        Rectangle c1 = { lx, (float)PANEL_Y + 66.0f, cw, 78.0f };
        Rectangle c2 = { lx, (float)PANEL_Y + 164.0f, cw, 78.0f };
        Rectangle c3 = { lx, (float)PANEL_Y + 262.0f, cw, 72.0f };

        // Synchronized mouse-hover index across all 3 time-series charts (44px Y-axis gutter prevents 5-digit clipping)
        int hoverIdx = -1;
        if (CheckCollisionPointRec(mousePos, c1) || CheckCollisionPointRec(mousePos, c2) || CheckCollisionPointRec(mousePos, c3)) {
            float innerX = lx + 46.0f;
            float innerW = fmaxf(1.0f, cw - 54.0f);
            float t = fmaxf(0.0f, fminf(1.0f, (mousePos.x - innerX) / innerW));
            hoverIdx = (hist.size() <= 1) ? 0 : (int)roundf(t * (float)(hist.size() - 1));
            hoverIdx = std::max(0, std::min((int)hist.size() - 1, hoverIdx));
        }

        auto drawChartFrame = [&](Rectangle r, const std::string& hiLbl, const std::string& loLbl) {
            DrawRectangleRounded(r, 0.08f, 4, Color{ 18, 20, 24, 240 });
            DrawRectangleRoundedLinesEx(r, 0.08f, 4, 1.0f, COL_HAIRLINE);
            DrawLineEx(Vector2{ r.x + 44.0f, r.y + r.height * 0.5f }, Vector2{ r.x + r.width - 6.0f, r.y + r.height * 0.5f },
                       1.0f, Color{ 255, 255, 255, 16 });
            DrawLineEx(Vector2{ r.x + 44.0f, r.y + 6.0f }, Vector2{ r.x + 44.0f, r.y + r.height - 6.0f },
                       1.0f, Color{ 255, 255, 255, 18 });
            DrawTextRight(hiLbl.c_str(), r.x + 41.0f, r.y + 5.0f, 9.5f, COLOR_TEXT_MUTED);
            DrawTextRight(loLbl.c_str(), r.x + 41.0f, r.y + r.height - 15.0f, 9.5f, COLOR_TEXT_MUTED);
        };

        auto drawHoverCrosshair = [&](Rectangle r, float val, float minV, float maxV, Color dotCol) {
            if (hoverIdx < 0) return;
            Rectangle inner = { r.x + 46.0f, r.y + 8.0f, r.width - 54.0f, r.height - 16.0f };
            float hx = (hist.size() <= 1)
                ? (inner.x + inner.width * 0.5f)
                : (inner.x + ((float)hoverIdx / (float)(hist.size() - 1)) * inner.width);
            DrawLineEx(Vector2{ hx, r.y + 4.0f }, Vector2{ hx, r.y + r.height - 4.0f }, 1.0f, Color{ 214, 184, 122, 165 });
            float span = fmaxf(1.0f, maxV - minV);
            float hy = inner.y + inner.height - fmaxf(0.0f, fminf(1.0f, (val - minV) / span)) * inner.height;
            DrawCircle((int)hx, (int)hy, 3.4f, dotCol);
            DrawCircleLines((int)hx, (int)hy, 5.0f, COLOR_TEXT_LIGHT);
        };

        // Chart 1: Gold Treasury (30d)
        DrawKVRow(TR("영지 금고 추이", "Gold Treasury"),
                  std::to_string(hist.back().gold) + "g (" + TR("최고 ", "Max ") + std::to_string((int)maxGold) + "g)",
                  lx, (float)PANEL_Y + 48.0f, cw, COLOR_GOLD, 11.5f, true);
        drawChartFrame(c1, std::to_string((int)goldHi), std::to_string((int)goldLo));
        Rectangle c1In = { c1.x + 46.0f, c1.y + 8.0f, c1.width - 54.0f, c1.height - 16.0f };
        DrawPolylineSeries(c1In, vGold, goldLo, goldHi, COLOR_GOLD);
        if (hoverIdx >= 0) drawHoverCrosshair(c1, vGold[hoverIdx], goldLo, goldHi, COLOR_GOLD);

        // Chart 2: Food & Firewood Stock (colorblind-safe swatches)
        Color goodCol = GetSemanticGoodColor();
        Color badCol  = GetSemanticBadColor();
        DrawRectangle((int)lx, (int)((float)PANEL_Y + 151.0f), 8, 8, goodCol);
        DrawTextUI(TR("식량", "Food"), lx + 12.0f, (float)PANEL_Y + 148.0f, 11.5f, COLOR_TEXT_MUTED);
        DrawRectangle((int)(lx + 46.0f), (int)((float)PANEL_Y + 151.0f), 8, 8, COLOR_FIREWOOD);
        DrawTextUI(TR("땔감 비축", "Wood Stock"), lx + 58.0f, (float)PANEL_Y + 148.0f, 11.5f, COLOR_TEXT_MUTED);
        DrawTextRight((std::to_string(hist.back().food) + " / " + std::to_string(hist.back().firewood)).c_str(),
                      lx + cw, (float)PANEL_Y + 148.0f, 11.5f, goodCol, false);
        float resHi = maxRes * 1.1f;
        drawChartFrame(c2, std::to_string((int)resHi), "0");
        Rectangle c2In = { c2.x + 46.0f, c2.y + 8.0f, c2.width - 54.0f, c2.height - 16.0f };
        DrawPolylineSeries(c2In, vFood, 0.0f, resHi, goodCol);
        DrawPolylineSeries(c2In, vWood, 0.0f, resHi, COLOR_FIREWOOD);
        if (hoverIdx >= 0) {
            drawHoverCrosshair(c2, vFood[hoverIdx], 0.0f, resHi, goodCol);
            drawHoverCrosshair(c2, vWood[hoverIdx], 0.0f, resHi, COLOR_FIREWOOD);
        }

        // Chart 3: Daily Net Income Bars
        int avgNet = sumNet / std::max(1, (int)hist.size());
        DrawKVRow(TR("일일 순수지", "Daily Net Income"),
                  std::string(TR("평균 ", "Avg ")) + (avgNet >= 0 ? "+" : "") + std::to_string(avgNet) + "g/d",
                  lx, (float)PANEL_Y + 246.0f, cw, avgNet >= 0 ? goodCol : badCol, 11.5f, true);
        drawChartFrame(c3, "+" + std::to_string((int)maxAbsNet), "-" + std::to_string((int)maxAbsNet));
        float midY = c3.y + c3.height * 0.5f;
        float barAreaW = c3.width - 54.0f;
        float barW = fmaxf(3.0f, barAreaW / (float)std::max<size_t>(1, hist.size()) - 2.0f);
        for (size_t i = 0; i < hist.size(); ++i) {
            float bx = c3.x + 46.0f + ((float)i / (float)std::max<size_t>(1, hist.size())) * barAreaW;
            float ratio = fmaxf(-1.0f, fminf(1.0f, (float)hist[i].netIncome / maxAbsNet));
            float bh = fabsf(ratio) * (c3.height * 0.40f);
            if (bh < 2.0f) bh = 2.0f;
            Color bCol = (hist[i].netIncome >= 0) ? goodCol : badCol;
            if ((int)i == hoverIdx) bCol = COLOR_GOLD;
            float by = (hist[i].netIncome >= 0) ? (midY - bh) : midY;
            DrawRectangle((int)bx, (int)by, (int)barW, (int)bh, bCol);
        }
        if (hoverIdx >= 0) {
            float hx = c3.x + 46.0f + ((float)hoverIdx / (float)std::max<size_t>(1, hist.size())) * barAreaW + barW * 0.5f;
            DrawLineEx(Vector2{ hx, c3.y + 4.0f }, Vector2{ hx, c3.y + c3.height - 4.0f }, 1.0f, Color{ 214, 184, 122, 165 });
        }

        // Interactive Hover Day Readout Strip
        Rectangle infoR = { lx, (float)PANEL_Y + 342.0f, cw, 28.0f };
        DrawRectangleRounded(infoR, 0.16f, 4, (hoverIdx >= 0) ? COLOR_CARD_ACTIVE : COLOR_CARD);
        DrawRectangleRoundedLinesEx(infoR, 0.16f, 4, 1.0f,
                                    (hoverIdx >= 0) ? Color{ 214, 184, 122, 130 } : COL_HAIRLINE);
        if (hoverIdx >= 0) {
            const DailySnapshot& hs = hist[hoverIdx];
            std::string hStr = std::string(TR("D", "Day ")) + std::to_string(hs.day) + ": " +
                               std::to_string(hs.gold) + "g (" + (hs.netIncome >= 0 ? "+" : "") + std::to_string(hs.netIncome) + ") · " +
                               TR("식 ", "F:") + std::to_string(hs.food) + " · " +
                               TR("땔 ", "W:") + std::to_string(hs.firewood) + " · " +
                               std::to_string(hs.population) + TR("명", "p");
            DrawTextCentered(FitTextToWidth(hStr, cw - 12.0f, 11.5f).c_str(), infoR, 11.5f, COLOR_GOLD, true, false);
        } else {
            DrawTextCentered(TR("차트 위에 마우스를 올리면 일자별 상세 수치를 확인합니다",
                                "Hover over any chart to inspect exact daily metrics"),
                             infoR, 11.0f, COLOR_TEXT_MUTED, false, false);
        }

        // 30-Day Cashflow Breakdown Stacked Bars (Income: Tax+Svc+Exports vs Expense: Wage+Quest+Upkeep+Imports)
        int totMktIn = 0, totMktOut = 0, totUpk = 0;
        for (const auto& s : hist) {
            if (s.marketNet >= 0) totMktIn += s.marketNet;
            else totMktOut += -s.marketNet;
            totUpk += s.upkeepExpense;
        }
        int totIn = totTax + totSvc + totMktIn;
        int totOut = totWage + totQuest + totUpk + totMktOut;
        float maxFlow = (float)std::max(1, std::max(totIn, totOut));
        DrawKVRow(TR("기간 누적 수입 (세수 · 서비스 · 교역)", "Total Income (Tax · Svc · Trade)"),
                  "+" + std::to_string(totIn) + "g", lx, (float)PANEL_Y + 378.0f, cw, goodCol, 11.5f, true);
        Rectangle inBar = { lx, (float)PANEL_Y + 395.0f, cw, 10.0f };
        DrawRectangleRounded(inBar, 0.4f, 4, Color{ 28, 32, 36, 255 });
        float taxW = cw * ((float)totTax / maxFlow);
        float svcW = cw * ((float)totSvc / maxFlow);
        float mktW = cw * ((float)totMktIn / maxFlow);
        if (taxW > 0.5f) DrawRectangle((int)inBar.x, (int)inBar.y, (int)taxW, (int)inBar.height, COLOR_GOLD);
        if (svcW > 0.5f) DrawRectangle((int)(inBar.x + taxW), (int)inBar.y, (int)svcW, (int)inBar.height, goodCol);
        if (mktW > 0.5f) DrawRectangle((int)(inBar.x + taxW + svcW), (int)inBar.y, (int)mktW, (int)inBar.height, COLOR_INN);

        DrawKVRow(TR("기간 누적 지출 (임금 · 의뢰 · 유지비)", "Total Expense (Wage · Qst · Upk)"),
                  "-" + std::to_string(totOut) + "g", lx, (float)PANEL_Y + 412.0f, cw, badCol, 11.5f, true);
        Rectangle outBar = { lx, (float)PANEL_Y + 429.0f, cw, 10.0f };
        DrawRectangleRounded(outBar, 0.4f, 4, Color{ 28, 32, 36, 255 });
        float wageW = cw * ((float)totWage / maxFlow);
        float questW = cw * ((float)totQuest / maxFlow);
        float upkW = cw * ((float)(totUpk + totMktOut) / maxFlow);
        if (wageW > 0.5f) DrawRectangle((int)outBar.x, (int)outBar.y, (int)wageW, (int)outBar.height, badCol);
        if (questW > 0.5f) DrawRectangle((int)(outBar.x + wageW), (int)outBar.y, (int)questW, (int)outBar.height, COLOR_DARK_CORE);
        if (upkW > 0.5f) DrawRectangle((int)(outBar.x + wageW + questW), (int)outBar.y, (int)upkW, (int)outBar.height, COLOR_WARMTH);

        // Compact legend + Bottom summary
        std::string cfDet = std::string(TR("세 ", "Tx ")) + std::to_string(totTax) +
                            TR(" · 업 ", " · Sv ") + std::to_string(totSvc) +
                            TR(" · 교 ", " · Tr ") + std::to_string(totMktIn - totMktOut) +
                            TR(" · 임 ", " · Wg ") + std::to_string(totWage) +
                            TR(" · 유 ", " · Up ") + std::to_string(totUpk);
        DrawTextUI(FitTextToWidth(cfDet, cw, 10.5f).c_str(), lx, (float)PANEL_Y + 444.0f, 10.5f, COLOR_TEXT_MUTED);

        DrawDivider(lx, (float)PANEL_Y + 462.0f, cw);
        DrawKVRow(TR("인구 추이 / 자율 성장", "Pop Trend / Auto Growth"),
                  std::to_string(hist.front().population) + " → " + std::to_string(hist.back().population) + TR("명 · 증축 ", "p · Upg ") +
                  std::to_string(gs.autonomousUpgradesCount) + "/" + std::to_string(gs.autonomousBackyardsCount),
                  lx, (float)PANEL_Y + 472.0f, cw, COLOR_TEXT_LIGHT, 11.5f);
        return;
    }

    int projTax = ComputeProjectedDailyTax(gs);
    int fixedExp = ComputeDailyFixedExpenses(gs);
    int bUpkeep = ComputeDailyBuildingUpkeep(gs);
    int prosp = ComputeSettlementProsperity(gs);
    Color regCol = (gs.marketRegime == MARKET_TRADE_SLUMP) ? COLOR_HEALTH
                 : ((gs.marketRegime == MARKET_NORMAL) ? COLOR_TEXT_MUTED : COLOR_GOLD);
    DrawKVRow((std::string(TR("번영 ", "Prosperity ")) + std::to_string(prosp) + " · " + GetProsperityTierName(prosp)).c_str(),
              std::string(TR("시황: ", "Mkt: ")) + GetMarketRegimeName(gs.marketRegime),
              lx, (float)PANEL_Y + 45.0f, cw, regCol, 11.5f, true);
    DrawKVRow(TR("일일 예산 (예상 세수 · 고정)", "Daily Budget (Est Tax · Fixed)"),
              "+" + std::to_string(projTax) + "g · -" + std::to_string(fixedExp) + "g",
              lx, (float)PANEL_Y + 65.0f, cw, (projTax >= fixedExp) ? COLOR_SURPLUS : COLOR_WARMTH, 11.5f, true);
    DrawKVRow(TR("당일 세·업·교 / 임·유·전일순", "Today Tx·Sv·Tr / Wg·Up·Net"),
              "+" + std::to_string(gs.econ.dailyTax + gs.econ.dailyServiceIncome) + "/" +
              (gs.econ.dailyMarketNet >= 0 ? "+" : "") + std::to_string(gs.econ.dailyMarketNet) + " · -" +
              std::to_string(gs.econ.dailyWagesPaid + bUpkeep) + " (" +
              (gs.econ.lastDayNet >= 0 ? "+" : "") + std::to_string(gs.econ.lastDayNet) + ")",
              lx, (float)PANEL_Y + 84.0f, cw, (gs.econ.lastDayNet >= 0) ? COLOR_TEXT_LIGHT : COLOR_HEALTH, 11.0f);

    std::string debtLbl = std::string(TR("제국 부채: ", "Imperial Debt: ")) + std::to_string(gs.imperialLoanDebt) + "g";
    DrawTextUI(debtLbl.c_str(), lx, (float)PANEL_Y + 114.0f, 11.5f,
               (gs.imperialLoanDebt > 0) ? COLOR_WARMTH : COLOR_TEXT_MUTED);
    Rectangle bondBtn = { (float)PANEL_X + 214, (float)PANEL_Y + 109, 86.0f, 24.0f };
    Rectangle repBtn  = { (float)PANEL_X + 306, (float)PANEL_Y + 109, 84.0f, 24.0f };
    DrawFlatButton(bondBtn, TR("공채 +300g", "Bond +300g"), CheckCollisionPointRec(mousePos, bondBtn),
                   false, false, gs.imperialLoanDebt >= 900, 10.5f, COLOR_GOLD);
    DrawFlatButton(repBtn, TR("상환 -100g", "Pay -100g"), CheckCollisionPointRec(mousePos, repBtn),
                   false, false, (gs.imperialLoanDebt <= 0 || gs.gold < std::min(100, gs.imperialLoanDebt)), 10.5f, COLOR_SURPLUS);

    int civCnt = 0, advN = 0;
    float advGold = 0.f, civWarm = 0.f, civMood = 0.f;
    for (const auto& n : gs.npcs) {
        if (n.isAdventurer) { advN++; advGold += n.npcGold; }
        else if (!n.isLord) { civCnt++; civWarm += n.warmth; civMood += n.mood; }
    }
    if (civCnt > 0) { civWarm /= civCnt; civMood /= civCnt; }
    float famGold = 0.0f;
    int richF = 0, midF = 0, poorF = 0;
    for (const auto& fa : gs.families) {
        famGold += fa.gold;
        if (fa.gold >= 200.0f) richF++;
        else if (fa.gold >= 80.0f) midF++;
        else poorF++;
    }

    DrawDivider(lx, (float)PANEL_Y + 138.0f, cw);
    DrawTextUI(TR("가문 공동 경제", "Family Economy"), lx, (float)PANEL_Y + 146.0f, 11.5f, COLOR_TEXT_MUTED);
    Rectangle gAutoR = { (float)PANEL_X + 266, (float)PANEL_Y + 142, 124.0f, 24.0f };
    DrawFlatButton(gAutoR, gs.globalAutoHouseUpgrade ? TR("자율증축 ON", "Auto-Upg ON") : TR("자율증축 OFF", "Auto-Upg OFF"),
                   CheckCollisionPointRec(mousePos, gAutoR), gs.globalAutoHouseUpgrade, !gs.globalAutoHouseUpgrade, false, 11.0f);

    std::string fGVal = std::to_string((int)famGold) + "g (" + TR("부", "R") + std::to_string(richF) +
                        "/" + TR("평", "M") + std::to_string(midF) + "/" + TR("빈", "P") + std::to_string(poorF) + ")";
    DrawKVRow((std::to_string(civCnt) + TR("명 · ", "p · ") + std::to_string((int)gs.families.size()) + TR("가문", " fam")).c_str(),
              fGVal, lx, (float)PANEL_Y + 170.0f, cw, COLOR_GOLD, 11.5f);
    DrawKVRow(TR("체온 · 기분 · 소요", "Warmth · Mood · Unrest"),
              std::to_string((int)civWarm) + "% · " + std::to_string((int)civMood) + "% · " +
              TR("소요 ", "Unrest ") + std::to_string((int)gs.settlementUnrest) + "%",
              lx, (float)PANEL_Y + 188.0f, cw,
              (gs.settlementUnrest >= 40.0f) ? COLOR_HEALTH : COLOR_TEXT_MUTED, 11.5f);

    DrawDivider(lx, (float)PANEL_Y + 207.0f, cw);
    DrawTextUI((std::string(TR("길드 ", "Guild ")) + std::to_string(advN) + TR("명(", " (") + std::to_string((int)advGold) + "g)").c_str(),
               lx, (float)PANEL_Y + 214.0f, 11.5f, COLOR_TEXT_MUTED);
    Rectangle atEcoR = { (float)PANEL_X + 266, (float)PANEL_Y + 210, 124.0f, 24.0f };
    DrawFlatButton(atEcoR, gs.autoTradeEnabled ? TR("자동교역 ON", "Auto-Trd ON") : TR("자동교역 OFF", "Auto-Trd OFF"),
                   CheckCollisionPointRec(mousePos, atEcoR), gs.autoTradeEnabled, false, false, 11.0f, COLOR_SURPLUS);

    DrawKVRow(TR("고기·작물·땔감 / 무기·핵", "M·P·W / Wpn·Core"),
              std::to_string(gs.townMeat) + "·" + std::to_string(gs.townPlant) + "·" + std::to_string(gs.townFirewood) +
              " / " + std::to_string(gs.townWeapons) + "+" + std::to_string(gs.townRareWeapons) + "·" + std::to_string(gs.townDarkCore),
              lx, (float)PANEL_Y + 238.0f, cw, COLOR_TEXT_LIGHT, 11.5f);

    DrawDivider(lx, (float)PANEL_Y + 257.0f, cw);
    DrawTextUI(TR("계절 근무표 (밭/벌목/대장간)", "Seasonal Roster (F/W/B)"), lx, (float)PANEL_Y + 264.0f, 11.5f, COLOR_TEXT_MUTED);
    Rectangle aRosR = { (float)PANEL_X + 278, (float)PANEL_Y + 260, 112.0f, 24.0f };
    DrawFlatButton(aRosR, gs.autoSeasonalRoster ? TR("자동전환 ON", "Auto ON") : TR("자동전환 OFF", "Auto OFF"),
                   CheckCollisionPointRec(mousePos, aRosR), gs.autoSeasonalRoster, false, false, 11.0f);

    const SimulationConfig& sc = GetConfig().sim;
    std::string rosLbls[4] = {
        std::string(TR("봄 ", "Spr ")) + std::to_string(sc.rosterSpringFarm) + "/" + std::to_string(sc.rosterSpringWood) + "/" + std::to_string(sc.rosterSpringSmith),
        std::string(TR("여름 ", "Sum ")) + std::to_string(sc.rosterSummerFarm) + "/" + std::to_string(sc.rosterSummerWood) + "/" + std::to_string(sc.rosterSummerSmith),
        std::string(TR("가을 ", "Aut ")) + std::to_string(sc.rosterAutumnFarm) + "/" + std::to_string(sc.rosterAutumnWood) + "/" + std::to_string(sc.rosterAutumnSmith),
        std::string(TR("겨울 ", "Win ")) + std::to_string(sc.rosterWinterFarm) + "/" + std::to_string(sc.rosterWinterWood) + "/" + std::to_string(sc.rosterWinterSmith)
    };
    for (int p = 0; p < 4; ++p) {
        Rectangle pR = { (float)PANEL_X + 18 + p * 95, (float)PANEL_Y + 289, 88.0f, 28.0f };
        DrawFlatButton(pR, rosLbls[p].c_str(), CheckCollisionPointRec(mousePos, pR), gs.activeRosterPreset == p, false, false, 11.0f);
    }

    DrawDivider(lx, (float)PANEL_Y + 324.0f, cw);
    int curTaxPct = GetEffectiveTaxRatePct(gs);
    Color taxCol = (curTaxPct <= 70) ? COLOR_SURPLUS : (curTaxPct <= 125 ? COLOR_GOLD : COLOR_HEALTH);
    const char* taxBand = (curTaxPct == 0) ? TR("면세 (성장↑)", "Tax-Free")
                        : (curTaxPct <= 70 ? TR("저세율 (증축↑)", "Low (Growth↑)")
                        : (curTaxPct <= 125 ? TR("보통 (균형)", "Normal")
                                            : TR("중세율 (소요↑)", "High (Unrest↑)")));
    std::string taxValStr = std::to_string(curTaxPct) + "% · " + taxBand;
    DrawKVRow(TR("세율 (0~200% 슬라이드)", "Tax Rate (0–200% Slider)"), taxValStr,
              lx, (float)PANEL_Y + 330.0f, cw, taxCol, 11.0f, true);

    Rectangle taxMinusR = { (float)PANEL_X + 18,  (float)PANEL_Y + 350, 26.0f, 24.0f };
    Rectangle taxPlusR  = { (float)PANEL_X + 364, (float)PANEL_Y + 350, 26.0f, 24.0f };
    Rectangle taxTrackR = { (float)PANEL_X + 52,  (float)PANEL_Y + 348, 304.0f, 28.0f };
    DrawFlatButton(taxMinusR, "-", CheckCollisionPointRec(mousePos, taxMinusR), false, false, curTaxPct <= 0, 12.0f);
    DrawFlatButton(taxPlusR,  "+", CheckCollisionPointRec(mousePos, taxPlusR),  false, false, curTaxPct >= 200, 12.0f);

    // Matte slider rail, tick marks (0 / 50 / 100 / 150 / 200%), filled progress & draggable knob
    float railY = (float)PANEL_Y + 359.0f;
    Rectangle railBg = { taxTrackR.x, railY, taxTrackR.width, 6.0f };
    DrawRectangleRounded(railBg, 0.5f, 4, Color{ 28, 32, 38, 255 });
    DrawRectangleRoundedLinesEx(railBg, 0.5f, 4, 1.0f, COL_HAIRLINE);
    float frac = fmaxf(0.0f, fminf(1.0f, (float)curTaxPct / 200.0f));
    if (frac > 0.005f) {
        DrawRectangleRounded(Rectangle{ taxTrackR.x, railY, taxTrackR.width * frac, 6.0f }, 0.5f, 4, taxCol);
    }
    for (int tick = 0; tick <= 4; ++tick) {
        float tx = taxTrackR.x + taxTrackR.width * ((float)tick * 0.25f);
        float th = (tick == 2) ? 7.0f : 4.0f;
        DrawLineEx(Vector2{ tx, railY + 7.5f }, Vector2{ tx, railY + 7.5f + th }, 1.0f,
                   (tick == 2) ? Color{ 214, 184, 122, 145 } : Color{ 130, 136, 146, 95 });
    }
    float knobX = taxTrackR.x + taxTrackR.width * frac;
    float knobY = railY + 3.0f;
    bool hoverKnob = ui.isDraggingTaxSlider || CheckCollisionPointRec(mousePos, taxTrackR);
    DrawCircle((int)knobX, (int)knobY, hoverKnob ? 8.5f : 7.0f, Color{ 28, 32, 38, 255 });
    DrawCircleLines((int)knobX, (int)knobY, hoverKnob ? 8.5f : 7.0f, taxCol);
    DrawCircle((int)knobX, (int)knobY, 3.2f, hoverKnob ? COLOR_TEXT_LIGHT : taxCol);

    DrawKVRow(TR("임금 정책 (작업속도·소득)", "Wage Policy"), TR("장려 → 작업속도 +18%", "Stimulus → +18% speed"),
              lx, (float)PANEL_Y + 382.0f, cw, COLOR_TEXT_MUTED, 11.0f);
    const char* wageLbls[3] = { TR("긴축 80%", "Cut 80%"), TR("표준 100%", "Std 100%"), TR("장려 125%", "Boost 125%") };
    for (int w = 0; w < 3; ++w) {
        Rectangle wR = { (float)PANEL_X + 18 + w * 126, (float)PANEL_Y + 400, 120.0f, 28.0f };
        DrawFlatButton(wR, wageLbls[w], CheckCollisionPointRec(mousePos, wR), gs.wagePolicy == w, (w == 0 && gs.wagePolicy == 0), false, 11.5f, COLOR_SURPLUS);
    }

    std::string prInfo = std::string(TR("식량 ", "Food ")) + std::to_string(GetEffectiveLocalFoodPrice(gs)) + "g · " +
                         TR("땔감 ", "Wood ") + std::to_string(GetEffectiveLocalWoodPrice(gs)) + "g";
    DrawKVRow(TR("생필품 물가 · 배급", "Retail Price & Ration"), prInfo,
              lx, (float)PANEL_Y + 434.0f, cw, COLOR_GOLD, 11.0f, true);
    const char* prLbls[3] = { TR("배급 80%", "Ration 80%"), TR("시장 100%", "Market 100%"), TR("할증 125%", "Markup 125%") };
    for (int pr = 0; pr < 3; ++pr) {
        Rectangle prR = { (float)PANEL_X + 18 + pr * 126, (float)PANEL_Y + 452, 120.0f, 28.0f };
        DrawFlatButton(prR, prLbls[pr], CheckCollisionPointRec(mousePos, prR), gs.pricePolicy == pr, (pr == 2 && gs.pricePolicy == 2), false, 11.5f);
    }
}

static void DrawMonsterDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    int mIdx = FindMonsterById(gs, ui.selectedMonsterId);
    if (mIdx >= 0) {
        const Monster& m = gs.monsters[mIdx];
        const MonsterSpec& ms = GetMonsterSpec(m.type);
        std::string mTitle = std::string(GetMonsterName(m.type)) + " #" + std::to_string(m.id);
        DrawTextBold(mTitle.c_str(), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

        DrawKVRow(TR("분류", "Class"),
                  m.isInvasionRaider ? TR("마왕군 침공군", "Demon Raider") : TR("적대 몬스터", "Hostile Monster"),
                  lx, (float)PANEL_Y + 54.0f, cw, COLOR_HEALTH, 12.5f, m.isInvasionRaider);
        DrawKVRow(TR("위치", "Position"),
                  "(" + std::to_string((int)floor(m.gridPos.x + 0.5f)) + ", " + std::to_string((int)floor(m.gridPos.y + 0.5f)) + ")",
                  lx, (float)PANEL_Y + 76.0f, cw);

        std::string originStr = TR("야생 황무지", "Wild Frontier");
        if (m.isInvasionRaider) originStr = TR("마왕군 침공", "Demon Invasion");
        else if (m.sourceDungeonId > 0) {
            int odIdx = FindDungeonById(gs, m.sourceDungeonId);
            if (odIdx >= 0) originStr = GetDungeonDisplayName(gs.dungeons[odIdx]);
        }
        DrawKVRow(TR("출몰지", "Origin"), originStr, lx, (float)PANEL_Y + 98.0f, cw);

        float hpRatio = (m.maxHealth > 0.0f) ? fmaxf(0.0f, fminf(1.0f, m.health / m.maxHealth)) : 0.0f;
        DrawKVRow(TR("체력", "Health"),
                  std::to_string((int)ceilf(fmaxf(0.0f, m.health))) + " / " + std::to_string((int)m.maxHealth),
                  lx, (float)PANEL_Y + 128.0f, cw, COLOR_TEXT_LIGHT, 12.0f);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 148.0f, cw, 6.0f }, hpRatio, COLOR_HEALTH);

        DrawDivider(lx, (float)PANEL_Y + 170.0f, cw);
        DrawTextUI(TR("전투 능력치", "Combat Stats"), lx, (float)PANEL_Y + 179.0f, 12.5f, COLOR_TEXT_MUTED);
        char spdBuf[32];
        std::snprintf(spdBuf, sizeof(spdBuf), "%.2f", (double)m.moveSpeed);
        DrawKVRow(TR("공격력 / 이동 속도", "Attack / Speed"),
                  std::to_string((int)ms.damage) + " · " + spdBuf, lx, (float)PANEL_Y + 202.0f, cw);
        DrawKVRow(TR("처치 현상금 / 경험치", "Bounty / XP"),
                  std::to_string(ms.bounty) + "g · +" + std::to_string((int)ms.xp) + " XP", lx, (float)PANEL_Y + 224.0f, cw, COLOR_GOLD);

        int tNpcIdx = m.hasTarget ? FindNpcById(gs, m.targetNpcId) : -1;
        DrawKVRow(TR("현재 상태", "State"),
                  (tNpcIdx >= 0) ? (std::string(TR("교전 중 (", "Engaging (")) + gs.npcs[tNpcIdx].name + ")") : TR("주변 배회 중", "Roaming"),
                  lx, (float)PANEL_Y + 246.0f, cw, (tNpcIdx >= 0) ? COLOR_HEALTH : COLOR_TEXT_MUTED);

        DrawDivider(lx, (float)PANEL_Y + 280.0f, cw);
        DrawTextUI(TR("처치 드랍 전리품", "Loot Drops"), lx, (float)PANEL_Y + 289.0f, 12.5f, COLOR_TEXT_MUTED);
        const char* dropTxt = TR("슬라임볼 ×2", "Slimeball ×2");
        if (m.type == WOLF) dropTxt = TR("뼈 ×1, 가죽 ×1", "Bone ×1, Leather ×1");
        else if (m.type == ORC) dropTxt = TR("뼈 ×2, 가죽 ×2", "Bone ×2, Leather ×2");
        else if (m.type == DEMON_KNIGHT) dropTxt = TR("어둠의 핵 ×1, 뼈 ×2, 가죽 ×2", "Dark Core ×1, Bone ×2, Leather ×2");
        DrawTextUI(dropTxt, lx, (float)PANEL_Y + 312.0f, 13.5f, COLOR_SURPLUS);
        DrawTextUI(TR("전리품은 광장 판매나 대장간 마법부여에 사용됩니다.", "Used for Plaza trade or Blacksmith enchanting."),
                   lx, (float)PANEL_Y + 338.0f, 12.5f, COLOR_TEXT_MUTED);

        if (HasMobilizedTroops(gs)) {
            Rectangle atkBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 220.0f, 36.0f };
            DrawFlatButton(atkBtn, TR("부대 공격 지시", "Order Troops to Attack"),
                           CheckCollisionPointRec(mousePos, atkBtn), false, true, false, 13.0f);
        } else {
            DrawTextUI(TR("소집 병력 없음 · [M]에서 징집·용병 고용", "No mobilized troops · Press [M] to rally"),
                       lx, (float)PANEL_Y + 473.0f, 12.5f, COLOR_TEXT_MUTED);
        }
    }
}

static void DrawDungeonDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const EconomyConfig& ec = GetConfig().economy;
    int dIdx = FindDungeonById(gs, ui.selectedDungeonId);
    if (dIdx >= 0) {
        const Dungeon& d = gs.dungeons[dIdx];
        const CombatConfig& cc = GetConfig().combat;
        std::string dTitle = GetDungeonDisplayName(d) + " · T" + std::to_string(d.tier);
        DrawTextBold(dTitle.c_str(), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

        bool sealedLv2 = (!d.cleared && d.tier == 2 && gs.territoryLevel < 2 && gs.frontierSector < 2);
        bool sealedLv3 = (!d.cleared && d.tier >= 3 && gs.territoryLevel < 3 && gs.frontierSector < 2);
        bool grace = (!d.cleared && !sealedLv2 && !sealedLv3 && gs.currentSeason == SPRING && gs.currentDay < 3 && gs.frontierSector <= 1);
        const char* stLbl = TR("활성 (출몰 중)", "Active");
        Color stCol = COLOR_HEALTH;
        if (d.cleared) { stLbl = TR("정복 완료", "Cleared"); stCol = COLOR_SURPLUS; }
        else if (sealedLv2) { stLbl = TR("봉인됨 (영토 Lv2 필요)", "Sealed (Land Lv2)"); stCol = COLOR_WARMTH; }
        else if (sealedLv3) { stLbl = TR("봉인됨 (영토 Lv3 필요)", "Sealed (Land Lv3)"); stCol = COLOR_WARMTH; }
        else if (grace) { stLbl = TR("휴면 (봄 3일차 활성)", "Dormant (Spring D3)"); stCol = COLOR_TEXT_MUTED; }

        DrawKVRow(TR("상태", "Status"), stLbl, lx, (float)PANEL_Y + 54.0f, cw, stCol, 12.5f, true);
        DrawKVRow(TR("위치 / 등급", "Pos / Tier"),
                  "(" + std::to_string(d.x) + ", " + std::to_string(d.y) + ") · T" + std::to_string(d.tier),
                  lx, (float)PANEL_Y + 76.0f, cw);

        float hpRatio = (d.maxHealth > 0.0f) ? fmaxf(0.0f, fminf(1.0f, d.health / d.maxHealth)) : 0.0f;
        DrawKVRow(TR("내구도", "HP"),
                  std::to_string((int)ceilf(fmaxf(0.0f, d.health))) + " / " + std::to_string((int)d.maxHealth),
                  lx, (float)PANEL_Y + 106.0f, cw, COLOR_TEXT_LIGHT, 12.0f);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 126.0f, cw, 6.0f }, hpRatio, d.cleared ? COLOR_SURPLUS : COLOR_DARK_CORE);

        DrawDivider(lx, (float)PANEL_Y + 148.0f, cw);
        DrawTextUI(TR("정복 보상", "Clear Rewards"), lx, (float)PANEL_Y + 157.0f, 12.5f, COLOR_TEXT_MUTED);
        int clearBounty = cc.dungeons.clearBountyPerTier * d.tier;
        DrawKVRow(TR("현상금 / 전리품", "Bounty / Drops"),
                  std::to_string(clearBounty) + "g · " + TR("어둠의 핵 ×2", "Dark Core ×2"),
                  lx, (float)PANEL_Y + 180.0f, cw, COLOR_GOLD);
        DrawTextUI(TR("모든 던전을 정복하면 다음 개척 구역으로 진출합니다.", "Clear all dungeons to unlock the next sector."),
                   lx, (float)PANEL_Y + 206.0f, 12.5f, COLOR_TEXT_MUTED);

        DrawDivider(lx, (float)PANEL_Y + 238.0f, cw);
        DrawTextUI(TR("출몰 적 및 전리품", "Spawns & Loot"), lx, (float)PANEL_Y + 247.0f, 12.5f, COLOR_TEXT_MUTED);
        const char* spawnTxt = TR("슬라임, 늑대 (24초 주기)", "Slime, Wolf (24s)");
        const char* lootTxt  = TR("슬라임볼, 뼈, 가죽", "Slimeball, Bone, Leather");
        if (d.tier == 2) {
            spawnTxt = TR("오크 (28초 주기)", "Orc (28s)");
            lootTxt  = TR("뼈, 가죽", "Bone, Leather");
        } else if (d.tier >= 3) {
            spawnTxt = TR("오크, 마왕기사 (34초 주기)", "Orc, Demon Knight (34s)");
            lootTxt  = TR("어둠의 핵, 뼈, 가죽", "Dark Core, Bone, Leather");
        }
        DrawKVRow(TR("출몰 적", "Enemies"), spawnTxt, lx, (float)PANEL_Y + 270.0f, cw);
        DrawKVRow(TR("주요 전리품", "Drops"), lootTxt, lx, (float)PANEL_Y + 294.0f, cw, COLOR_SURPLUS);

        DrawKVRow(TR("던전 특성 / 페이즈", "Modifier / Phase"),
                  std::string(GetDungeonModifierName(d.modifier)) + " · P" + std::to_string(d.phaseTriggered) + "/2",
                  lx, (float)PANEL_Y + 318.0f, cw, COLOR_GOLD, 11.5f);
        if (!d.cleared) {
            int spawnedCnt = 0;
            for (const auto& mon : gs.monsters) if (mon.sourceDungeonId == d.id) spawnedCnt++;
            DrawKVRow(TR("소속 활동 몬스터", "Active Spawns"), std::to_string(spawnedCnt) + TR("체", ""),
                      lx, (float)PANEL_Y + 340.0f, cw, COLOR_TEXT_MUTED);

            int qCost = std::max(20, (int)roundf((float)ec.questDungeonCost * fmaxf(0.5f, GetBountyLevelMultiplier(gs.questBountyLevel))));
            int readyPartyId = FindReadyPartyForDungeon(gs, d.id);
            bool hasTroops = HasMobilizedTroops(gs);
            Rectangle qBtn = { (float)PANEL_X + 18,  (float)PANEL_Y + 462, 120.0f, 36.0f };
            Rectangle pBtn = { (float)PANEL_X + 144, (float)PANEL_Y + 462, 120.0f, 36.0f };
            Rectangle sBtn = { (float)PANEL_X + 270, (float)PANEL_Y + 462, 120.0f, 36.0f };
            std::string qLbl = std::string(TR("핵 의뢰 ", "Core ")) + std::to_string(qCost) + "g";
            DrawFlatButton(qBtn, qLbl.c_str(), CheckCollisionPointRec(mousePos, qBtn), false, false, false, 11.5f, COLOR_DARK_CORE);
            DrawFlatButton(pBtn, TR("원정 파티 파견", "Send Party"),
                           readyPartyId > 0 && CheckCollisionPointRec(mousePos, pBtn),
                           false, false, readyPartyId <= 0, 11.5f, COLOR_GOLD);
            DrawFlatButton(sBtn, TR("부대 공성 지시", "Order Siege"),
                           hasTroops && CheckCollisionPointRec(mousePos, sBtn),
                           false, hasTroops, !hasTroops, 11.5f);
        } else {
            DrawTextUI(TR("정복 완료 — 더 이상 적이 출몰하지 않습니다.", "Cleared — no longer spawns enemies."),
                       lx, (float)PANEL_Y + 474.0f, 12.0f, GetSemanticGoodColor());
        }
    }
}

static void DrawTileDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    const EconomyConfig& ec = GetConfig().economy;
    int tx = ui.selectedTileX, ty = ui.selectedTileY;
    const Building& b = gs.grid[ty][tx];
    bool safe = IsWithinSafeTerritory(tx, ty, gs.territoryLevel);

    const char* tTitle = (b.type == NONE) ? TR("빈 대지", "Empty Ground")
                       : (b.isRuined ? GetRuinsDisplayName(b.type) : GetBuildingNameSafe(b.type));
    DrawTextBold(tTitle, lx, (float)PANEL_Y + 12.0f, 15.5f, b.isRuined ? COLOR_GOLD : COLOR_TEXT_LIGHT);

    DrawKVRow(TR("좌표 / 계절", "Coords / Season"),
              "(" + std::to_string(tx) + ", " + std::to_string(ty) + ") · " + GetSeasonName(gs.currentSeason),
              lx, (float)PANEL_Y + 54.0f, cw);
    DrawKVRow(TR("영토 상태", "Territory"),
              safe ? TR("안전 영토 (건설 가능)", "Safe (Buildable)") : TR("위험 황무지 (확장 필요)", "Wilderness"),
              lx, (float)PANEL_Y + 76.0f, cw, safe ? COLOR_SURPLUS : COLOR_HEALTH, 12.5f, true);

    DrawDivider(lx, (float)PANEL_Y + 104.0f, cw);
    DrawTextUI(TR("시설 / 지형 정보", "Details"), lx, (float)PANEL_Y + 113.0f, 12.5f, COLOR_TEXT_MUTED);

    if (b.isRuined && b.type != NONE) {
        int rCost = GetRestoreRuinsCost(b.type);
        DrawKVRow(TR("원본 시설", "Original Facility"), GetBuildingName(b.type), lx, (float)PANEL_Y + 138.0f, cw, COLOR_TEXT_LIGHT);
        DrawKVRow(TR("복구 비용 (50% 할인)", "Restore Cost (50% Off)"),
                  std::to_string(rCost) + "g", lx, (float)PANEL_Y + 162.0f, cw,
                  (gs.gold >= rCost) ? COLOR_GOLD : COLOR_HEALTH, 13.0f, true);
        DrawTextUI(TR("마왕군 습격으로 파괴된 고향 시설입니다.", "Hometown facility damaged in the demon raid."),
                   lx, (float)PANEL_Y + 194.0f, 12.5f, COLOR_TEXT_MUTED);
        DrawTextUI(TR("절반 비용으로 복구하면 즉시 생산·운영이 재개됩니다.", "Restore at 50% cost to resume production immediately."),
                   lx, (float)PANEL_Y + 218.0f, 12.5f, COLOR_SURPLUS);
        if (gs.onboardingStage > 0) {
            DrawKVRow(TR("재건 목표", "Step"), GetOnboardingStageText(gs.onboardingStage),
                      lx, (float)PANEL_Y + 252.0f, cw, COLOR_GOLD, 12.0f);
        }
        Rectangle restBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f };
        std::string rLbl = std::string(TR("폐허 복구 · ", "Restore Ruins · ")) + std::to_string(rCost) + "g";
        DrawFlatButton(restBtn, rLbl.c_str(), CheckCollisionPointRec(mousePos, restBtn),
                       true, false, gs.gold < rCost, 12.5f, COLOR_SURPLUS);
    } else if (b.type == WARD_PYLON) {
        const WardSpec& ws = GetConfig().combat.ward;
        bool active = (b.wardEnabled && b.wardFuel > 0.0f);
        float effR = GetWardEffectiveRadius(gs, b.wardMode);
        char rBuf[24], fBuf[32];
        std::snprintf(rBuf, sizeof(rBuf), "%.1f", (double)effR);
        std::snprintf(fBuf, sizeof(fBuf), "%.1f / %.1f", (double)b.wardFuel, (double)ws.fuelPerCore);

        const char* stPrefix = active ? TR("가동 중 · ", "Active · ")
                             : (!b.wardEnabled ? TR("대기 중 · ", "Standby · ") : TR("연료 고갈 · ", "Depleted · "));
        Color stCol = active ? COLOR_DARK_CORE : (!b.wardEnabled ? COLOR_GOLD : GetSemanticBadColor());
        DrawKVRow(TR("결계 상태 / 모드", "Status / Mode"),
                  std::string(stPrefix) + GetWardModeName(b.wardMode),
                  lx, (float)PANEL_Y + 138.0f, cw, stCol, 12.5f, true);
        DrawKVRow(TR("유효 반경", "Effective Radius"),
                  std::string(rBuf) + TR("칸", " tiles") +
                  ((IsLordPassiveActive(gs) && gs.lordOrigin == LORD_SCHOLAR) ? TR(" (마도사 +20%)", " (Scholar +20%)") : ""),
                  lx, (float)PANEL_Y + 162.0f, cw, COLOR_GOLD);
        DrawKVRow(TR("마력 연료 (어둠의 핵)", "Arcane Fuel"), fBuf, lx, (float)PANEL_Y + 190.0f, cw, active ? COLOR_TEXT_LIGHT : COLOR_HEALTH, 12.5f);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 210.0f, cw, 6.0f }, b.wardFuel / fmaxf(1.0f, ws.fuelPerCore),
                    active ? ((b.wardMode == WARD_THERMAL) ? COLOR_WARMTH : (b.wardMode == WARD_SNARE ? COLOR_GOLD : COLOR_DARK_CORE)) : COLOR_HEALTH);
        DrawTextUI(GetWardModeDesc(b.wardMode), lx, (float)PANEL_Y + 230.0f, 12.0f, COLOR_TEXT_MUTED);

        DrawDivider(lx, (float)PANEL_Y + 266.0f, cw);
        DrawTextUI(TR("결계 모드 전환", "Switch Ward Mode"), lx, (float)PANEL_Y + 278.0f, 12.5f, COLOR_TEXT_MUTED);
        for (int m = 0; m < 3; ++m) {
            Rectangle mR = { (float)PANEL_X + 18 + m * 126, (float)PANEL_Y + 306, 120.0f, 34.0f };
            Color mAcc = (m == 0) ? COLOR_WARMTH : (m == 1 ? COLOR_GOLD : COLOR_DARK_CORE);
            DrawFlatButton(mR, GetWardModeName((WardMode)m), CheckCollisionPointRec(mousePos, mR),
                           (int)b.wardMode == m, false, false, 12.0f, mAcc);
        }
        Rectangle refBtn = { (float)PANEL_X + 18,  (float)PANEL_Y + 462, 224.0f, 36.0f };
        Rectangle stbyBtn = { (float)PANEL_X + 250, (float)PANEL_Y + 462, 140.0f, 36.0f };
        std::string refLbl = std::string(TR("핵 충전 (+4 · 보유 ", "Refuel (+4 · ")) + std::to_string(gs.townDarkCore) + ")";
        DrawFlatButton(refBtn, refLbl.c_str(), CheckCollisionPointRec(mousePos, refBtn),
                       false, false, gs.townDarkCore < 1, 12.0f, COLOR_DARK_CORE);
        DrawFlatButton(stbyBtn, b.wardEnabled ? TR("가동 중 ON", "Active ON") : TR("대기 모드 OFF", "Standby OFF"),
                       CheckCollisionPointRec(mousePos, stbyBtn), b.wardEnabled, !b.wardEnabled, false, 11.5f, COLOR_GOLD);
    } else if (b.type == MEMORIAL) {
        DrawKVRow(TR("기록된 전사자 / 희생자", "Recorded Fallen"),
                  std::to_string(gs.fallenHeroesCount) + TR("명", ""), lx, (float)PANEL_Y + 138.0f, cw, COLOR_GOLD);
        DrawKVRow(TR("추모 방어 효과", "Memorial Aura"),
                  gs.bereavementPension ? TR("사기 감소 -15% · 일일 민심 +4", "Morale Drain -15% · Mood +4/d")
                                        : TR("사기 감소 -10%", "Morale Drain -10%"),
                  lx, (float)PANEL_Y + 162.0f, cw, COLOR_SURPLUS, 12.5f);
        DrawDivider(lx, (float)PANEL_Y + 186.0f, cw);
        DrawTextUI(TR("위령비 명예 명단 (최근 전사자)", "Fallen Heroes Honor Roll"), lx, (float)PANEL_Y + 194.0f, 12.0f, COLOR_TEXT_MUTED);
        if (gs.fallenHeroes.empty()) {
            DrawTextUI(TR("아직 기록된 전사자가 없습니다.", "No fallen heroes recorded yet."), lx, (float)PANEL_Y + 218.0f, 12.0f, COLOR_TEXT_MUTED);
        } else {
            int fRow = 0;
            for (int fi = (int)gs.fallenHeroes.size() - 1; fi >= 0 && fRow < 5; --fi) {
                const FallenHeroRecord& fr = gs.fallenHeroes[fi];
                std::string fLeft = fr.name + " (" + fr.roleLabel + " Lv" + std::to_string(fr.level) + ")";
                std::string fRight = std::to_string(fr.year) + TR("년 ", "Y ") + GetSeasonName((Season)fr.season) + " " + std::to_string(fr.day) + TR("일", "d");
                DrawKVRow(fLeft.c_str(), fRight, lx, (float)PANEL_Y + 216.0f + fRow * 24.0f, cw, COLOR_TEXT_MUTED, 11.5f, false, COLOR_TEXT_LIGHT);
                fRow++;
            }
        }
        Rectangle penBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f };
        DrawFlatButton(penBtn, gs.bereavementPension ? TR("유족 연금 ON (5g/일)", "Pension ON (5g/d)") : TR("유족 연금 OFF (5g/일)", "Pension OFF (5g/d)"),
                       CheckCollisionPointRec(mousePos, penBtn), gs.bereavementPension, false, false, 12.5f, COLOR_SURPLUS);
    } else if (b.type == INFIRMARY) {
        const SimulationConfig& scInf = GetConfig().sim;
        int curPat = CountInfirmaryPatients(gs, tx, ty);
        int townSick = CountSickCitizens(gs);
        DrawKVRow(TR("치료 병상 (수용)", "Patient Beds"),
                  std::to_string(curPat) + " / 4" + TR("명", ""), lx, (float)PANEL_Y + 138.0f, cw, COLOR_SURPLUS, 12.5f, true);
        DrawKVRow(TR("영지 현재 환자 / 누적 완치", "Active Sick / Cured"),
                  std::to_string(townSick) + TR("명 / ", " / ") + std::to_string(gs.totalPatientsCured) + TR("명", ""),
                  lx, (float)PANEL_Y + 162.0f, cw, (townSick > 0) ? GetSemanticBadColor() : COLOR_GOLD);
        DrawKVRow(TR("위생 방어 효과", "Hygiene Aura"),
                  gs.sanitationDays > 0
                      ? (std::string(TR("긴급 방역 중 (전염 -92% · ", "Quarantine (-92% · ")) + std::to_string(gs.sanitationDays) + TR("일)", "d)"))
                      : std::string(TR("전염률 -60% · 정착 매력도 +8", "Contagion -60% · Attraction +8")),
                  lx, (float)PANEL_Y + 186.0f, cw, COLOR_SURPLUS, 12.0f);
        DrawKVRow(TR("치료 비용 (빈민 구호 시 무료)", "Treatment Fee"),
                  std::to_string(scInf.infirmaryHealFee) + TR("g (치유·스트레스 -25)", "g (Cures & Stress -25)"),
                  lx, (float)PANEL_Y + 210.0f, cw, COLOR_TEXT_MUTED, 11.8f);
        DrawDivider(lx, (float)PANEL_Y + 236.0f, cw);
        DrawTextUI(TR("감염 환자 목록", "Infected Citizens"), lx, (float)PANEL_Y + 244.0f, 12.0f, COLOR_TEXT_MUTED);
        int sRow = 0;
        for (const auto& sn : gs.npcs) {
            if (sn.illness == ILLNESS_NONE || sRow >= 4) continue;
            DrawKVRow(sn.name.c_str(),
                      std::string(GetIllnessName(sn.illness)) + " (" + std::to_string(sn.illnessDays) + TR("일", "d") + ")",
                      lx, (float)PANEL_Y + 266.0f + sRow * 22.0f, cw, GetSemanticBadColor(), 11.8f, false, COLOR_TEXT_LIGHT);
            sRow++;
        }
        if (sRow == 0) DrawTextUI(TR("현재 영지에 질병 환자가 없습니다.", "No infected citizens in your settlement."),
                                  lx, (float)PANEL_Y + 268.0f, 12.0f, COLOR_SURPLUS);
        Rectangle sanBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f };
        std::string sanLbl = (gs.sanitationDays > 0)
            ? (std::string(TR("긴급 방역 중 (", "Quarantine (")) + std::to_string(gs.sanitationDays) + TR("일 남음)", "d left)"))
            : (std::string(TR("긴급 방역 · ", "Sanitation · ")) + std::to_string(scInf.sanitationCostGold) + "g");
        DrawFlatButton(sanBtn, sanLbl.c_str(), CheckCollisionPointRec(mousePos, sanBtn),
                       gs.sanitationDays > 0, false, (gs.sanitationDays <= 0 && gs.gold < scInf.sanitationCostGold),
                       12.2f, COLOR_SURPLUS);
    } else if (b.type == WATCHTOWER) {
        const WatchtowerSpec& wt = GetConfig().combat.watchtower;
        std::string guardStr = TR("대기 중 (미배치)", "Unassigned");
        Color gCol = COLOR_TEXT_MUTED;
        for (const auto& n : gs.npcs) {
            if (n.isGuard && n.guardTargetX == tx && n.guardTargetY == ty) {
                float d = sqrtf((n.gridPos.x - (float)tx) * (n.gridPos.x - (float)tx) +
                                (n.gridPos.y - (float)ty) * (n.gridPos.y - (float)ty));
                bool onPost = (n.isGuarding && d < 0.25f);
                guardStr = n.name + " (" + (onPost ? TR("경계 중", "On Post") : TR("이동 중", "En Route")) + ")";
                gCol = onPost ? COLOR_SURPLUS : COLOR_GOLD;
                break;
            }
        }
        char cdBuf[32];
        std::snprintf(cdBuf, sizeof(cdBuf), "%.1f", (double)wt.arrowCooldown);
        DrawKVRow(TR("배치 경비병", "Guard"), guardStr, lx, (float)PANEL_Y + 138.0f, cw, gCol);
        DrawKVRow(TR("사거리 / 화살 공격력", "Range / Damage"),
                  std::to_string((int)wt.range) + TR("칸 · ", "t · ") + std::to_string((int)wt.arrowDamage),
                  lx, (float)PANEL_Y + 162.0f, cw);
        DrawKVRow(TR("발사 주기 / 경비 일급", "Cooldown / Wage"),
                  std::string(cdBuf) + TR("초 · ", "s · ") + std::to_string(ec.guardDailyWage) + "g",
                  lx, (float)PANEL_Y + 186.0f, cw, COLOR_GOLD);
        DrawKVRow(TR("사격 우선순위", "Targeting"), GetWatchtowerPriorityName(b.wtPriority),
                  lx, (float)PANEL_Y + 210.0f, cw, COLOR_SURPLUS, 12.5f, true);
        Rectangle prioBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 232.0f, 36.0f };
        DrawFlatButton(prioBtn, (std::string(TR("사격 우선순위: ", "Target: ")) + GetWatchtowerPriorityName(b.wtPriority)).c_str(),
                       CheckCollisionPointRec(mousePos, prioBtn), false, false, false, 12.0f, COLOR_GOLD);
    } else if (b.type == ADVENTURER_LODGING) {
        int lodgingsCount = 0;
        for (int gy = 0; gy < GRID_SIZE; ++gy)
            for (int gx = 0; gx < GRID_SIZE; ++gx)
                if (gs.grid[gy][gx].type == ADVENTURER_LODGING && !gs.grid[gy][gx].isRuined) lodgingsCount++;
        int advCount = 0;
        for (const auto& n : gs.npcs) if (n.isAdventurer) advCount++;
        DrawKVRow(TR("영지 모험가 수용", "Town Capacity"),
                  std::to_string(advCount) + " / " + std::to_string(lodgingsCount * 4) + TR("명 (채당 4명)", " (4/inn)"),
                  lx, (float)PANEL_Y + 138.0f, cw);
        DrawKVRow(TR("숙박 요금 / 침상", "Fee / Beds"),
                  std::to_string(ec.innLodgingFee) + TR("g · 채당 4침상", "g · 4 beds"),
                  lx, (float)PANEL_Y + 162.0f, cw, COLOR_GOLD);
        DrawTextUI(TR("등록 모험가", "Adventurers"), lx, (float)PANEL_Y + 194.0f, 11.5f, COLOR_TEXT_MUTED);
        int row = 0;
        for (const auto& n : gs.npcs) {
            if (!n.isAdventurer) continue;
            if (row >= 5) break;
            std::string val = std::to_string((int)n.npcGold) + "g" +
                              (n.npcDebt > 0.0f ? (" (" + std::string(TR("외상 ", "Debt ")) + std::to_string((int)n.npcDebt) + "g)") : "");
            DrawKVRow(("Lv" + std::to_string(n.adventurerLevel) + " " + n.name).c_str(), val,
                      lx, (float)PANEL_Y + 216.0f + row * 22.0f, cw, COLOR_TEXT_LIGHT, 12.0f);
            row++;
        }
        if (advCount == 0) DrawTextUI(TR("아직 도착한 모험가가 없습니다.", "No adventurers yet."), lx, (float)PANEL_Y + 218.0f, 12.0f, COLOR_TEXT_MUTED);
    } else if (b.type == TAVERN) {
        int visiting = 0;
        for (const auto& n : gs.npcs) if (n.headingToTavern && n.tavernTargetX == tx && n.tavernTargetY == ty) visiting++;
        DrawKVRow(TR("이용 요금", "Visit Fee"), std::to_string(ec.tavernFee) + TR("g / 회", "g / visit"), lx, (float)PANEL_Y + 138.0f, cw, COLOR_GOLD);
        DrawKVRow(TR("회복 효과", "Recovery"), TR("허기 100% · 수면 +25 · 체온 +20", "H 100% · S +25 · W +20"), lx, (float)PANEL_Y + 162.0f, cw, COLOR_SURPLUS, 12.0f);
        DrawKVRow(TR("방문 이동 중", "En Route"), std::to_string(visiting) + TR("명", ""), lx, (float)PANEL_Y + 186.0f, cw);
    } else if (b.type == FENCE) {
        DrawKVRow(TR("성벽 내구도", "Wall Integrity"),
                  std::to_string((int)b.hp) + " / " + std::to_string((int)b.maxHp),
                  lx, (float)PANEL_Y + 138.0f, cw, (b.hp < b.maxHp) ? COLOR_HEALTH : COLOR_SURPLUS, 12.5f, true);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 158.0f, cw, 5.0f }, b.hp / fmaxf(1.0f, b.maxHp), (b.hp < b.maxHp * 0.5f) ? COLOR_HEALTH : COLOR_SURPLUS);
        DrawTextUI(TR("오크·마왕기사는 막힌 울타리를 공성 돌파합니다.", "Orcs & Demon Knights can besiege and breach blocking fences."),
                   lx, (float)PANEL_Y + 174.0f, 12.0f, COLOR_TEXT_MUTED);
        if (b.hp < b.maxHp) {
            Rectangle fixF = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 210.0f, 36.0f };
            DrawFlatButton(fixF, TR("성벽 보수 · 15g", "Repair Wall · 15g"),
                           CheckCollisionPointRec(mousePos, fixF), false, false, gs.gold < 15, 12.5f, COLOR_SURPLUS);
        }
    } else if (b.type == ROAD) {
        DrawKVRow(TR("경로 탐색 비용", "Path Cost"), TR("도로 1 (일반 지형 3)", "1 (vs. 3 plain)"), lx, (float)PANEL_Y + 138.0f, cw);
        DrawTextUI(TR("주민과 모험가가 도로를 우선 선택해 이동합니다.", "Citizens and adventurers prefer routing on roads."),
                   lx, (float)PANEL_Y + 166.0f, 12.0f, COLOR_TEXT_MUTED);
    } else if (b.type == FOREST) {
        DrawTextUI(TR("천연 숲 — 사냥·채집 및 벌목 자원", "Natural forest — foraging & timber."), lx, (float)PANEL_Y + 140.0f, 12.5f, COLOR_SURPLUS);
        DrawTextUI(TR("[B] 건설 창에서 우클릭으로 벌목하면 땔감 +15를 얻습니다.", "R-Click in Build Menu [B] for +15 firewood."),
                   lx, (float)PANEL_Y + 166.0f, 12.0f, COLOR_TEXT_MUTED);
    } else {
        DrawTextUI(safe ? TR("건물을 건설할 수 있는 빈 대지입니다.", "Open ground available for building.")
                        : TR("영토 확장([E]) 후 이곳에 건설할 수 있습니다.", "Expand territory ([E]) before building here."),
                   lx, (float)PANEL_Y + 140.0f, 12.5f, COLOR_TEXT_LIGHT);
        DrawTextUI(TR("일반 화면에서는 클릭해도 건설되지 않으며 상세정보만 열립니다.", "Normal screen clicks inspect instead of building."),
                   lx, (float)PANEL_Y + 168.0f, 11.5f, COLOR_TEXT_MUTED);
    }

    if (!b.isRuined && b.type != NONE && b.type != FOREST && b.type != TOWN_HALL) {
        int bCost = GetBuildingCostSafe(b.type);
        DrawDivider(lx, (float)PANEL_Y + 364.0f, cw);
        DrawTextUI(TR("건설 및 철거", "Build & Demolish"), lx, (float)PANEL_Y + 373.0f, 12.5f, COLOR_TEXT_MUTED);
        DrawKVRow(TR("건설 비용 / 철거 환급(50%)", "Cost / Refund (50%)"),
                  std::to_string(bCost) + "g / " + std::to_string(bCost / 2) + "g",
                  lx, (float)PANEL_Y + 396.0f, cw, COLOR_GOLD);
        DrawTextUI(TR("[B] 건설 창을 연 상태에서 우클릭으로 철거할 수 있습니다.", "R-Click while Build Menu [B] is open to demolish."),
                   lx, (float)PANEL_Y + 422.0f, 12.5f, COLOR_TEXT_MUTED);
    }

    if (b.type == NONE && safe) {
        Rectangle bBtn = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 196.0f, 36.0f };
        DrawFlatButton(bBtn, TR("건설 창 열기 [B]", "Open Build Menu [B]"),
                       CheckCollisionPointRec(mousePos, bBtn), true, false, false, 12.5f);
    }
}

static void DrawChronicleDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    (void)ui;
    std::string cTitle = (GetLanguage() == LANG_KO)
        ? ("영지 연대기 · 제" + std::to_string(gs.currentYear) + "년")
        : ("Chronicle · Year " + std::to_string(gs.currentYear));
    DrawTextBold(cTitle.c_str(), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

    // Top: Emergent Citizen-Adventurer Drama Card (or Calm Status)
    if (gs.activeDrama.active) {
        Rectangle dCard = { lx, (float)PANEL_Y + 52.0f, cw, 124.0f };
        DrawRectangleRounded(dCard, 0.08f, 4, COLOR_CARD_ACTIVE);
        DrawRectangleRoundedLinesEx(dCard, 0.08f, 4, 1.0f, Color{ COLOR_GOLD.r, COLOR_GOLD.g, COLOR_GOLD.b, 100 });
        DrawTextBold(gs.activeDrama.title.c_str(), lx + 12.0f, (float)PANEL_Y + 62.0f, 13.5f, COLOR_GOLD);
        std::string fitDesc = FitTextToWidth(gs.activeDrama.desc, cw - 24.0f, 12.0f);
        DrawTextUI(fitDesc.c_str(), lx + 12.0f, (float)PANEL_Y + 86.0f, 12.0f, COLOR_TEXT_LIGHT);
        Rectangle optA = { (float)PANEL_X + 18,  (float)PANEL_Y + 132, 182.0f, 34.0f };
        Rectangle optB = { (float)PANEL_X + 208, (float)PANEL_Y + 132, 182.0f, 34.0f };
        DrawFlatButton(optA, gs.activeDrama.optALabel.c_str(), CheckCollisionPointRec(mousePos, optA), false, false, false, 11.5f, COLOR_SURPLUS);
        DrawFlatButton(optB, gs.activeDrama.optBLabel.c_str(), CheckCollisionPointRec(mousePos, optB), false, false, false, 11.5f);
    } else {
        DrawKVRow(TR("대기 사건", "Active Event"), TR("평온 (사건 없음)", "Calm (None)"), lx, (float)PANEL_Y + 56.0f, cw, COLOR_TEXT_MUTED);
        std::string boomVal = (gs.pilgrimBoomDays > 0)
            ? (std::string(TR("순례자 호황 +50% (", "Pilgrim +50% (")) + std::to_string(gs.pilgrimBoomDays) + TR("일)", "d)"))
            : TR("일반 운영", "Normal");
        DrawKVRow(TR("여관·주점 경기", "Hospitality"), boomVal, lx, (float)PANEL_Y + 80.0f, cw, gs.pilgrimBoomDays > 0 ? COLOR_GOLD : COLOR_TEXT_LIGHT);
        DrawKVRow(TR("전사자 / 위령비", "Fallen / Memorial"),
                  std::to_string(gs.fallenHeroesCount) + TR("명 · ", " · ") +
                  (HasActiveMemorial(gs) ? TR("건립됨", "Built") : TR("미건립", "None")),
                  lx, (float)PANEL_Y + 104.0f, cw, HasActiveMemorial(gs) ? COLOR_SURPLUS : COLOR_TEXT_MUTED);
        DrawTextUI(TR("주점·여관·명명 장비가 갖춰지면 영지 사회 사건이 발생합니다.",
                      "Events emerge from tavern tales, renown, debt, and bonds."),
                   lx, (float)PANEL_Y + 134.0f, 12.0f, COLOR_TEXT_MUTED);
    }

    DrawDivider(lx, (float)PANEL_Y + 186.0f, cw);
    DrawTextUI(TR("최근 영지 역사", "Recent History"), lx, (float)PANEL_Y + 196.0f, 12.5f, COLOR_TEXT_MUTED);

    int row = 0;
    for (int ci = (int)gs.chronicle.size() - 1; ci >= 0 && row < 10; --ci) {
        const ChronicleEntry& ce = gs.chronicle[ci];
        float ry = (float)PANEL_Y + 220.0f + row * 28.0f;
        Rectangle rHit = { lx, ry - 2.0f, cw, 24.0f };
        if (ce.focusX >= 0 && ce.focusY >= 0 && CheckCollisionPointRec(mousePos, rHit)) {
            DrawRectangleRounded(rHit, 0.14f, 4, Color{ 255, 255, 255, 14 });
        }
        Color dotCol = (ce.category == 0) ? COLOR_GOLD
                     : (ce.category == 1 ? COLOR_MILITIA
                                         : (ce.category == 2 ? COLOR_DARK_CORE
                                                             : (ce.category == 3 ? COLOR_HEALTH : COLOR_SURPLUS)));
        DrawCircle((int)lx + 4, (int)ry + 8, 2.8f, dotCol);
        std::string dtStr = std::to_string(ce.year) + TR("년 ", "Y ") +
                            GetSeasonName((Season)ce.season) + " " + std::to_string(ce.day) + TR("일", "d");
        DrawTextUI(dtStr.c_str(), lx + 14.0f, ry + 1.0f, 11.5f, COLOR_TEXT_MUTED);
        std::string fitEntry = FitTextToWidth(ce.text, cw - 88.0f, 12.0f);
        DrawTextUI(fitEntry.c_str(), lx + 86.0f, ry + 1.0f, 12.0f, COLOR_TEXT_LIGHT);
        row++;
    }
    if (row == 0) {
        DrawTextUI(TR("아직 기록된 역사가 없습니다.", "No chronicle entries yet."), lx, (float)PANEL_Y + 224.0f, 12.5f, COLOR_TEXT_MUTED);
    }
}

static void DrawCampaignDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    DrawTextBold(TR("제국 개척 & 외교", "Empire & Diplomacy"), lx, (float)PANEL_Y + 12.0f, 15.5f, COLOR_TEXT_LIGHT);

    Rectangle tab0 = { (float)PANEL_X + 18,  (float)PANEL_Y + 48, 182.0f, 28.0f };
    Rectangle tab1 = { (float)PANEL_X + 208, (float)PANEL_Y + 48, 182.0f, 28.0f };
    std::string t1Lbl = std::string(TR("파벌 · 칙령 (", "Factions & Edicts (")) +
                        std::to_string(CountActiveEdicts(gs)) + "/3)";
    DrawFlatButton(tab0, TR("보급 · 개척지", "Holdings & Supply"),
                   CheckCollisionPointRec(mousePos, tab0), ui.campaignTab == 0, false, false, 12.0f);
    DrawFlatButton(tab1, t1Lbl.c_str(),
                   CheckCollisionPointRec(mousePos, tab1), ui.campaignTab == 1, false, false, 12.0f);

    if (ui.campaignTab == 0) {
        std::string curSecVal = std::to_string(gs.frontierSector) + TR("구역 · ", " · ") +
                                GetBiomeName(gs.currentBiome);
        DrawKVRow(TR("현재 개척지", "Active Sector"), curSecVal, lx, (float)PANEL_Y + 86.0f, cw, COLOR_GOLD, 13.0f, true);
        DrawTextUI(GetBiomeEffectDesc(gs.currentBiome), lx, (float)PANEL_Y + 108.0f, 11.5f, COLOR_TEXT_LIGHT);
        DrawDivider(lx, (float)PANEL_Y + 130.0f, cw);

        std::string carStatus = gs.holdings.empty()
            ? TR("본진 없음 (구역 완료 후 개시)", "None yet (archive a sector)")
            : (std::string(TR("도착 ", "Arrived ")) + std::to_string(gs.totalCaravansArrived) +
               TR("회 · 피습 ", " · Raided ") + std::to_string(gs.totalCaravansRaided) + TR("회", ""));
        DrawKVRow(TR("보급 마차", "Supply Caravan"), carStatus, lx, (float)PANEL_Y + 140.0f, cw,
                  gs.holdings.empty() ? COLOR_TEXT_MUTED : COLOR_SURPLUS, 12.5f);

        int daysLeft = std::max(1, 3 - gs.caravanDayCounter);
        DrawKVRow(TR("다음 수송 도착", "Next Delivery"),
                  gs.holdings.empty() ? "-" : (std::to_string(daysLeft) + TR("일 남음 (3일 주기)", "d left (3d cycle)")),
                  lx, (float)PANEL_Y + 162.0f, cw, COLOR_TEXT_LIGHT, 12.0f);
        DrawThinBar(Rectangle{ lx, (float)PANEL_Y + 181.0f, cw, 5.0f },
                    gs.holdings.empty() ? 0.0f : ((float)gs.caravanDayCounter / 3.0f), COLOR_GOLD);

        DrawTextUI(TR("보급 우선 품목 (+50% 집중 수송)", "Supply Focus (+50% priority cargo)"),
                   lx, (float)PANEL_Y + 194.0f, 11.5f, COLOR_TEXT_MUTED);
        for (int f = 0; f < 4; ++f) {
            Rectangle fr = { (float)PANEL_X + 18 + f * 95, (float)PANEL_Y + 212, 88.0f, 28.0f };
            DrawFlatButton(fr, GetSupplyFocusName((SupplyFocus)f),
                           CheckCollisionPointRec(mousePos, fr), (int)gs.supplyFocus == f, false, false, 11.5f);
        }

        Rectangle escR = { (float)PANEL_X + 18, (float)PANEL_Y + 248, 372.0f, 30.0f };
        bool charterSafe = HasEdict(gs, EDICT_GUILD_CHARTER);
        const char* escLbl = charterSafe
            ? TR("상단 특허 보호 적용 중 (무료 · 약탈 0%)", "Protected by Guild Charter (Free · 0% raid)")
            : (gs.caravanEscort ? TR("마차 호위 ON (-25g/회 · 약탈 0%)", "Caravan Escort ON (-25g · 0% raid)")
                                : TR("마차 호위 OFF (약탈 25% 위험)", "Caravan Escort OFF (25% raid risk)"));
        DrawFlatButton(escR, escLbl, CheckCollisionPointRec(mousePos, escR),
                       charterSafe || gs.caravanEscort, (!charterSafe && !gs.caravanEscort), false, 11.5f,
                       charterSafe ? COLOR_SURPLUS : COLOR_GOLD);

        DrawDivider(lx, (float)PANEL_Y + 286.0f, cw);
        std::string holdHdr = std::string(TR("후방 보급 본진 (", "Archived Supply Holdings (")) +
                              std::to_string(gs.holdings.size()) + TR("곳)", ")");
        DrawTextUI(holdHdr.c_str(), lx, (float)PANEL_Y + 294.0f, 12.0f, COLOR_TEXT_MUTED);

        if (gs.holdings.empty()) {
            DrawTextUI(TR("1구역 개척 완료 후 다음 구역으로 진출하면\n고향 본진이 영속 보급 거점으로 전환됩니다.",
                          "Advance after clearing Sector 1 to archive your\nhometown as a permanent supply holding."),
                       lx, (float)PANEL_Y + 320.0f, 12.0f, COLOR_TEXT_MUTED);
        } else {
            int maxShow = std::min(gs.imperialLoanDebt > 0 ? 2 : 3, (int)gs.holdings.size());
            for (int hi = 0; hi < maxShow; ++hi) {
                const SectorHolding& h = gs.holdings[hi];
                float hy = (float)PANEL_Y + 318.0f + hi * 40.0f;
                std::string hTitle = std::to_string(h.sector) + TR("구역 · ", " · ") +
                                     GetBiomeShortName(h.biome) +
                                     " (" + TR("인구 ", "Pop ") + std::to_string(h.population) + ")";
                std::string hSub = (GetLanguage() == LANG_KO)
                    ? ("일일 순공급: 식량+" + std::to_string(h.dailyFood) +
                       " · 땔감+" + std::to_string(h.dailyWood) +
                       " · 무기+" + std::to_string(h.dailyWeapons) +
                       " · +" + std::to_string(h.dailyGold) + "g")
                    : ("Daily net: Food+" + std::to_string(h.dailyFood) +
                       " · Wood+" + std::to_string(h.dailyWood) +
                       " · Arms+" + std::to_string(h.dailyWeapons) +
                       " · +" + std::to_string(h.dailyGold) + "g");
                DrawTextBold(hTitle.c_str(), lx, hy, 12.5f, COLOR_TEXT_LIGHT);
                DrawTextUI(FitTextToWidth(hSub, 280.0f, 11.0f).c_str(), lx, hy + 16.0f, 11.0f, COLOR_SURPLUS);
                Rectangle invH = { (float)PANEL_X + 304, hy, 86.0f, 26.0f };
                DrawFlatButton(invH, TR("+25% 투자", "+25% 200g"),
                               CheckCollisionPointRec(mousePos, invH), false, false, gs.gold < 200, 10.5f, COLOR_GOLD);
            }
        }

        if (gs.imperialLoanDebt > 0) {
            Rectangle loanR = { (float)PANEL_X + 18, (float)PANEL_Y + 422, 372.0f, 32.0f };
            std::string lLbl = (GetLanguage() == LANG_KO)
                ? ("제국 차관 상환 -100g (잔여 부채 " + std::to_string(gs.imperialLoanDebt) + "g · " +
                   std::to_string(std::max(0, 40 - gs.totalDaysElapsed)) + "일 남음)")
                : ("Repay Imperial Loan -100g (" + std::to_string(gs.imperialLoanDebt) + "g left · " +
                   std::to_string(std::max(0, 40 - gs.totalDaysElapsed)) + "d)");
            DrawFlatButton(loanR, lLbl.c_str(), CheckCollisionPointRec(mousePos, loanR),
                           false, gs.gold < std::min(100, gs.imperialLoanDebt), false, 11.5f, COLOR_GOLD);
        } else {
            std::string metaLine = std::string(GetChallengeName(gs.ruleset.challenge)) +
                                   (gs.ruleset.ironman ? TR(" · 철인", " · Ironman") : "") +
                                   " · " + FormatRulesetSeedCode(gs.ruleset);
            DrawTextUI(FitTextToWidth(metaLine, cw, 10.5f).c_str(), lx, (float)PANEL_Y + 440.0f, 10.5f, COLOR_TEXT_MUTED);
        }

        Rectangle advR = { (float)PANEL_X + 18, (float)PANEL_Y + 462, 372.0f, 36.0f };
        BiomeType nextBiome = GetSectorBiome(gs.frontierSector + 1);
        std::string advLbl = (gs.campaignStage >= 4)
            ? (std::string(TR("본진 편입 → ", "Archive → S")) + std::to_string(gs.frontierSector + 1) +
               TR("구역 개척 (", " (") + GetBiomeShortName(nextBiome) + ")")
            : (std::string(TR("다음 구역: ", "Next Sector: ")) + GetBiomeName(nextBiome) +
               TR(" (3단계 완료 필요)", " (Clear Stage 3)"));
        DrawFlatButton(advR, advLbl.c_str(), CheckCollisionPointRec(mousePos, advR),
                       gs.campaignStage >= 4, false, gs.campaignStage < 4, 12.5f, COLOR_SURPLUS);
    } else {
        // Tab 1: 4 Imperial Factions + 6 Active Edicts (max 3)
        for (int fi = 0; fi < (int)FACTION_COUNT; ++fi) {
            float fy = (float)PANEL_Y + 86.0f + fi * 38.0f;
            int rep = gs.factionRep[fi];
            Color rCol = (rep >= 75) ? GetSemanticGoodColor() : (rep < 30 ? GetSemanticBadColor() : COLOR_TEXT_LIGHT);
            DrawKVRow(GetFactionName((FactionId)fi), std::to_string(rep) + " / 100",
                      lx, fy, cw, rCol, 12.5f, rep >= 75 || rep < 30);
            DrawThinBar(Rectangle{ lx, fy + 16.0f, cw, 4.0f }, (float)rep / 100.0f, rCol);
            const char* fDesc = (rep < 30) ? GetFactionPenaltyDesc((FactionId)fi) : GetFactionBonusDesc((FactionId)fi);
            DrawTextUI(fDesc, lx, fy + 22.0f, 10.5f,
                       rep < 30 ? GetSemanticBadColor() : (rep >= 75 ? COLOR_GOLD : COLOR_TEXT_MUTED));
        }

        DrawDivider(lx, (float)PANEL_Y + 244.0f, cw);
        std::string edHdr = std::string(TR("영지 칙령 (동시 최대 3개 · ", "Settlement Edicts (Max 3 · ")) +
                            std::to_string(CountActiveEdicts(gs)) + "/3)";
        DrawTextUI(edHdr.c_str(), lx, (float)PANEL_Y + 252.0f, 12.0f, COLOR_TEXT_MUTED);

        for (int e = 0; e < (int)EDICT_COUNT; ++e) {
            Rectangle er = { (float)PANEL_X + 18, (float)PANEL_Y + 276 + e * 36.0f, 372.0f, 33.0f };
            bool act = gs.activeEdicts[e];
            bool hov = CheckCollisionPointRec(mousePos, er);
            DrawRectangleRounded(er, 0.14f, 4, act ? COLOR_CARD_ACTIVE : (hov ? COLOR_CARD_HOVER : COLOR_CARD));
            DrawRectangleRoundedLinesEx(er, 0.14f, 4, 1.0f,
                                        act ? Color{ 214, 184, 122, 130 } : (hov ? COL_HAIRLINE_HOV : COL_HAIRLINE));
            if (act) DrawRectangle((int)er.x + 8, (int)(er.y + er.height - 2.0f), (int)er.width - 16, 2, COLOR_GOLD);
            DrawTextBold(GetEdictName((EdictType)e), er.x + 10.0f, er.y + 3.0f, 11.5f, act ? COLOR_GOLD : COLOR_TEXT_LIGHT);
            DrawTextRight(act ? TR("발효 중", "ACTIVE") : TR("비활성", "OFF"),
                          er.x + er.width - 10.0f, er.y + 3.0f, 10.5f, act ? COLOR_SURPLUS : COLOR_TEXT_MUTED, act);
            DrawTextUI(GetEdictDesc((EdictType)e), er.x + 10.0f, er.y + 17.5f, 10.5f, COLOR_TEXT_MUTED);
        }
    }
}

static void DrawPopulationDrawer(const GameState& gs, const UIState& ui, Vector2 mousePos, float lx, float cw) {
    int civs = GetCivilianCount(gs);
    int hutCap = GetTotalHousingCapacity(gs);
    int advs = GetAdventurerCount(gs);
    int innCap = GetInnCapacity(gs);
    int maxNpcs = GetTerritoryMaxNpcs(gs);

    std::string hdr = (GetLanguage() == LANG_KO)
        ? ("인구 · 이주 · 가문  (" + std::to_string(civs) + "/" + std::to_string(hutCap) + "명)")
        : ("Population & Families (" + std::to_string(civs) + "/" + std::to_string(hutCap) + ")");
    DrawTextBold(hdr.c_str(), lx, (float)PANEL_Y + 12.0f, 15.0f, COLOR_TEXT_LIGHT);

    // 2 Tabs
    Rectangle t0 = { (float)PANEL_X + 18,  (float)PANEL_Y + 48, 182.0f, 26.0f };
    Rectangle t1 = { (float)PANEL_X + 208, (float)PANEL_Y + 48, 182.0f, 26.0f };
    DrawFlatButton(t0, TR("외부 이주 · 정책", "Immigration"), CheckCollisionPointRec(mousePos, t0), ui.popTab == 0, false, false, 12.0f, COLOR_GOLD);
    DrawFlatButton(t1, TR("가문 번식 · 세대", "Families & Births"), CheckCollisionPointRec(mousePos, t1), ui.popTab == 1, false, false, 12.0f, COLOR_SURPLUS);

    if (ui.popTab == 0) {
        AttractionBreakdown ab = ComputeSettlementAttraction(gs);
        const SimulationConfig& sc = GetConfig().sim;

        // Card 1: External Immigration & Attraction Breakdown
        Rectangle c1 = { lx, (float)PANEL_Y + 82.0f, cw, 184.0f };
        DrawRectangleRounded(c1, 0.08f, 4, COLOR_CARD);
        DrawRectangleRoundedLinesEx(c1, 0.08f, 4, 1.0f,
                                    (gs.emigrationWarningDays >= 2) ? UI_COL_DANGER_LINE : COL_HAIRLINE);

        Color attCol = (ab.total >= 65) ? GetSemanticGoodColor()
                     : ((ab.total >= 35) ? COLOR_GOLD : GetSemanticBadColor());
        std::string attVal = std::to_string(ab.total) + " / 100 · " +
                             TR("빈 침대 ", "Free Beds ") + std::to_string(ab.freeBeds);
        DrawKVRow(TR("정착 매력도", "Settlement Attraction"), attVal,
                  lx + 10.0f, (float)PANEL_Y + 90.0f, cw - 20.0f, attCol, 12.5f, true);
        DrawThinBar(Rectangle{ lx + 10.0f, (float)PANEL_Y + 110.0f, cw - 20.0f, 6.0f },
                    (float)ab.total / 100.0f, attCol);

        // Itemized Positive & Negative Factors
        std::string posLine, negLine;
        auto addPos = [&](const char* lbl, int val) {
            if (val <= 0) return;
            if (!posLine.empty()) posLine += " · ";
            posLine += std::string(lbl) + "+" + std::to_string(val);
        };
        auto addNeg = [&](const char* lbl, int val) {
            if (val >= 0) return;
            if (!negLine.empty()) negLine += " · ";
            negLine += std::string(lbl) + std::to_string(val);
        };
        addPos(TR("빈집", "Beds"), ab.housingBonus);
        addPos(TR("비축", "Stock"), ab.supplyBonus);
        addPos(TR("저세율", "Tax"), ab.taxEffect);
        addPos(TR("장려임금", "Wage"), ab.wageEffect);
        addPos(TR("인프라", "Infra"), ab.infraBonus);
        addPos(TR("번영", "Prosp"), ab.prosperityBonus);
        addPos(TR("초청공고", "Charter"), ab.charterBonus);

        addNeg(TR("비축위기", "Crisis"), ab.supplyBonus);
        addNeg(TR("고세율", "HighTax"), ab.taxEffect);
        addNeg(TR("긴축임금", "LowWage"), ab.wageEffect);
        addNeg(TR("소요", "Unrest"), ab.unrestPenalty);
        addNeg(TR("혹한·침공", "Hazard"), ab.hazardPenalty);
        addNeg(TR("주민희생", "Deaths"), ab.tragedyPenalty);

        if (posLine.empty()) posLine = TR("가점 요인 없음 (기준 50)", "No bonuses (Base 50)");
        if (negLine.empty()) negLine = TR("감점 요인 없음 (안정)", "No penalties (Stable)");
        DrawTextUI(FitTextToWidth(posLine, cw - 20.0f, 11.0f).c_str(),
                   lx + 10.0f, (float)PANEL_Y + 122.0f, 11.0f, GetSemanticGoodColor());
        DrawTextUI(FitTextToWidth(negLine, cw - 20.0f, 11.0f).c_str(),
                   lx + 10.0f, (float)PANEL_Y + 139.0f, 11.0f,
                   (ab.supplyBonus < 0 || ab.taxEffect < 0 || ab.wageEffect < 0 || ab.unrestPenalty < 0 || ab.hazardPenalty < 0 || ab.tragedyPenalty < 0)
                       ? GetSemanticBadColor() : COLOR_TEXT_MUTED);

        // Live Immigration Progress & ETA
        char immBuf[64];
        if (ab.dailyProgressRate > 0.0f) {
            float eta = fmaxf(0.1f, (100.0f - gs.immigrantProgress) / ab.dailyProgressRate);
            std::snprintf(immBuf, sizeof(immBuf), "%d%% · %s %.1f%s",
                          (int)gs.immigrantProgress, TR("약", "~"), (double)eta, TR("일 후 관문 도착", "d to Gate"));
        } else {
            std::snprintf(immBuf, sizeof(immBuf), "%d%% · %s", (int)gs.immigrantProgress, TR("중단됨", "Paused"));
        }
        DrawKVRow(TR("외부 이주 게이지", "Immigration Gauge"), immBuf,
                  lx + 10.0f, (float)PANEL_Y + 162.0f, cw - 20.0f,
                  (ab.dailyProgressRate > 0.0f) ? COLOR_TEXT_LIGHT : GetSemanticBadColor(), 12.0f, true);
        DrawThinBar(Rectangle{ lx + 10.0f, (float)PANEL_Y + 181.0f, cw - 20.0f, 6.0f },
                    gs.immigrantProgress / 100.0f,
                    (ab.dailyProgressRate > 0.0f) ? GetSemanticGoodColor() : GetSemanticBadColor());

        if (!ab.blockerReason.empty()) {
            DrawCheckTag(lx + 10.0f, (float)PANEL_Y + 194.0f, false,
                         FitTextToWidth(ab.blockerReason, cw - 34.0f, 11.3f).c_str(), 11.3f);
        } else {
            DrawCheckTag(lx + 10.0f, (float)PANEL_Y + 194.0f, true,
                         TR("남문·동문 개척 도로로 부부 가문 또는 단신 입성", "Settler couples/singles march in via South/East Gate"), 11.2f);
        }

        if (gs.emigrationWarningDays >= 1) {
            std::string emWarn = (GetLanguage() == LANG_KO)
                ? ("이탈 경고 (" + std::to_string(gs.emigrationWarningDays) + "/3일): 매력도<25 & 민심<30 — 즉시 개선 필요!")
                : ("Emigration Risk (" + std::to_string(gs.emigrationWarningDays) + "/3d): Attraction<25 & Mood<30!");
            DrawTextBold(FitTextToWidth(emWarn, cw - 20.0f, 11.2f).c_str(),
                         lx + 10.0f, (float)PANEL_Y + 215.0f, 11.2f, GetSemanticBadColor());
        } else {
            std::string capLine = (GetLanguage() == LANG_KO)
                ? ("영토 인구 상한: " + std::to_string((int)gs.npcs.size()) + " / " + std::to_string(maxNpcs) +
                   "명 (Lv1:" + std::to_string(sc.maxNpcsLv1) + " · Lv2:" + std::to_string(sc.maxNpcsLv2) +
                   " · Lv3:" + std::to_string(sc.maxNpcsLv3) + ")")
                : ("Territory Pop Cap: " + std::to_string((int)gs.npcs.size()) + " / " + std::to_string(maxNpcs) +
                   " (Lv1:" + std::to_string(sc.maxNpcsLv1) + " Lv2:" + std::to_string(sc.maxNpcsLv2) +
                   " Lv3:" + std::to_string(sc.maxNpcsLv3) + ")");
            DrawTextUI(FitTextToWidth(capLine, cw - 20.0f, 11.0f).c_str(),
                       lx + 10.0f, (float)PANEL_Y + 215.0f, 11.0f, COLOR_TEXT_MUTED);
        }

        std::string cumStr = (GetLanguage() == LANG_KO)
            ? ("누적: 이주 " + std::to_string(gs.totalImmigrants) + " · 출산 " + std::to_string(gs.totalBirths) +
               " · 혼인 " + std::to_string(gs.totalMarriages) + " · 이탈 " + std::to_string(gs.totalEmigrants))
            : ("Total: Imm " + std::to_string(gs.totalImmigrants) + " · Birth " + std::to_string(gs.totalBirths) +
               " · Wed " + std::to_string(gs.totalMarriages) + " · Left " + std::to_string(gs.totalEmigrants));
        DrawTextUI(cumStr.c_str(), lx + 10.0f, (float)PANEL_Y + 239.0f, 11.2f, COLOR_GOLD);

        // Active Lord Policies, Seasonal Festival & Emergency Sanitation (2x2 clean grid)
        Rectangle chBtn  = { (float)PANEL_X + 18,  (float)PANEL_Y + 274, 182.0f, 34.0f };
        Rectangle subBtn = { (float)PANEL_X + 208, (float)PANEL_Y + 274, 182.0f, 34.0f };
        Rectangle fesBtn = { (float)PANEL_X + 18,  (float)PANEL_Y + 314, 182.0f, 34.0f };
        Rectangle sanBtn = { (float)PANEL_X + 208, (float)PANEL_Y + 314, 182.0f, 34.0f };

        std::string chLbl = (gs.settlerCharterDays > 0)
            ? ((GetLanguage() == LANG_KO)
                   ? ("초청 공고 (" + std::to_string(gs.settlerCharterDays) + "일 · +30/2x)")
                   : ("Charter (" + std::to_string(gs.settlerCharterDays) + "d · +30/2x)"))
            : ((GetLanguage() == LANG_KO)
                   ? ("정착민 공고 · " + std::to_string(sc.settlerCharterCost) + "g")
                   : ("Charter · " + std::to_string(sc.settlerCharterCost) + "g"));
        DrawFlatButton(chBtn, chLbl.c_str(), CheckCollisionPointRec(mousePos, chBtn),
                       gs.settlerCharterDays > 0, false, (gs.settlerCharterDays <= 0 && gs.gold < sc.settlerCharterCost),
                       11.4f, COLOR_SURPLUS);

        std::string subLbl = gs.birthSubsidyEnabled
            ? ((GetLanguage() == LANG_KO)
                   ? ("출산 보조금 ON (" + std::to_string(sc.birthSubsidyCost) + "g)")
                   : ("Birth Sub ON (" + std::to_string(sc.birthSubsidyCost) + "g)"))
            : ((GetLanguage() == LANG_KO)
                   ? ("출산 보조금 OFF (" + std::to_string(sc.birthSubsidyCost) + "g)")
                   : ("Birth Sub OFF (" + std::to_string(sc.birthSubsidyCost) + "g)"));
        DrawFlatButton(subBtn, subLbl.c_str(), CheckCollisionPointRec(mousePos, subBtn),
                       gs.birthSubsidyEnabled, false, false, 11.4f, COLOR_GOLD);

        FestivalType curSeasonFest = GetCurrentSeasonFestival(gs.currentSeason);
        bool canFest = CanHostSeasonalFestival(gs);
        std::string fesLbl;
        if (gs.festivalDaysLeft > 0) {
            fesLbl = std::string(GetFestivalName(gs.activeFestival)) + " (" + std::to_string(gs.festivalDaysLeft) + TR("일", "d") + ")";
        } else if (gs.festivalCooldownDays > 0) {
            fesLbl = std::string(TR("축제 대기 (", "Fest CD (")) + std::to_string(gs.festivalCooldownDays) + TR("일)", "d)");
        } else {
            fesLbl = std::string(GetFestivalName(curSeasonFest)) + " · " + std::to_string(sc.festivalCostGold) + "g";
        }
        DrawFlatButton(fesBtn, FitTextToWidth(fesLbl, 170.0f, 11.2f).c_str(), CheckCollisionPointRec(mousePos, fesBtn),
                       gs.festivalDaysLeft > 0, false, (gs.festivalDaysLeft <= 0 && !canFest),
                       11.2f, COLOR_GOLD);

        int sickN = CountSickCitizens(gs);
        std::string sanLbl = (gs.sanitationDays > 0)
            ? (std::string(TR("방역 중 (", "Quarantine (")) + std::to_string(gs.sanitationDays) + TR("일)", "d)"))
            : (std::string(TR("긴급 방역 · ", "Sanitize · ")) + std::to_string(sc.sanitationCostGold) + "g" +
               (sickN > 0 ? (" [" + std::to_string(sickN) + "]") : ""));
        DrawFlatButton(sanBtn, sanLbl.c_str(), CheckCollisionPointRec(mousePos, sanBtn),
                       gs.sanitationDays > 0, (sickN > 0 && gs.sanitationDays <= 0),
                       (gs.sanitationDays <= 0 && gs.gold < sc.sanitationCostGold),
                       11.2f, COLOR_SURPLUS);

        // Card 2: Adventurer Arrivals
        AdventurerArrivalInfo advInfo = ComputeAdventurerArrivalInfo(gs);
        Rectangle c2 = { lx, (float)PANEL_Y + 358.0f, cw, 140.0f };
        DrawRectangleRounded(c2, 0.08f, 4, COLOR_CARD);
        DrawRectangleRoundedLinesEx(c2, 0.08f, 4, 1.0f, COL_HAIRLINE);

        std::string innStr = std::to_string(advs) + " / " + std::to_string(innCap) + TR("명", "");
        DrawKVRow(TR("모험가 여관 수용 / 유입", "Adventurer Inn Capacity"), innStr,
                  lx + 10.0f, (float)PANEL_Y + 368.0f, cw - 20.0f, COLOR_INN, 12.5f, true);

        char advBuf[48];
        std::snprintf(advBuf, sizeof(advBuf), "%d%% · %s",
                      (int)advInfo.progress, advInfo.canProgress ? TR("합류 중", "Arriving") : TR("대기", "Waiting"));
        DrawKVRow(TR("모험가 합류 게이지", "Hero Arrival Gauge"), advBuf,
                  lx + 10.0f, (float)PANEL_Y + 390.0f, cw - 20.0f,
                  advInfo.canProgress ? COLOR_TEXT_LIGHT : COLOR_TEXT_MUTED, 11.8f);
        DrawThinBar(Rectangle{ lx + 10.0f, (float)PANEL_Y + 409.0f, cw - 20.0f, 6.0f },
                    advInfo.progress / 100.0f, advInfo.canProgress ? COLOR_INN : COLOR_TEXT_MUTED);

        Color advReasonCol = !advInfo.canProgress ? GetSemanticBadColor()
                           : ((gs.factionRep[FACTION_ADVENTURERS] < 30) ? COLOR_HUNGER : GetSemanticGoodColor());
        DrawTextBold(FitTextToWidth(advInfo.statusReason, cw - 20.0f, 11.8f).c_str(),
                     lx + 10.0f, (float)PANEL_Y + 424.0f, 11.8f, advReasonCol);
        DrawTextUI(TR("여관은 채당 4명(1파티)을 수용하며, 봄 3일차부터 개방됩니다.",
                      "Each Inn houses 4 heroes (1 party), unlocking on Spring Day 3."),
                   lx + 10.0f, (float)PANEL_Y + 448.0f, 11.0f, COLOR_TEXT_MUTED);
        DrawTextUI(TR("[Q] 의뢰소에서 4인 파티 편성 및 던전 원정을 지시할 수 있습니다.",
                      "Manage 4-hero parties & dungeon raids in Quests [Q]."),
                   lx + 10.0f, (float)PANEL_Y + 470.0f, 11.0f, COLOR_GOLD);
    } else {
        // Tab 1: Compressed Lifecycle Demographics & Per-Family Natural Birth Cards
        int cntC = 0, cntY = 0, cntA = 0, cntE = 0;
        for (const auto& n : gs.npcs) {
            if (n.isAdventurer || n.isLord || n.health <= 0.0f) continue;
            if (n.ageStage == AGE_CHILD) cntC++;
            else if (n.ageStage == AGE_YOUTH) cntY++;
            else if (n.ageStage == AGE_ADULT) cntA++;
            else cntE++;
        }
        Rectangle demoR = { lx, (float)PANEL_Y + 82.0f, cw, 44.0f };
        DrawRectangleRounded(demoR, 0.12f, 4, COLOR_CARD);
        DrawRectangleRoundedLinesEx(demoR, 0.12f, 4, 1.0f, COL_HAIRLINE);
        std::string ageRow = (GetLanguage() == LANG_KO)
            ? ("아동 " + std::to_string(cntC) + " · 청년 " + std::to_string(cntY) +
               " · 장년 " + std::to_string(cntA) + " · 노년 " + std::to_string(cntE))
            : ("Child " + std::to_string(cntC) + " · Youth " + std::to_string(cntY) +
               " · Adult " + std::to_string(cntA) + " · Elder " + std::to_string(cntE));
        DrawKVRow(TR("세대 구성", "Demographics"), ageRow, lx + 10.0f, (float)PANEL_Y + 87.0f, cw - 20.0f, COLOR_GOLD, 12.0f, true);
        DrawTextUI(TR("아동(0-8d 비노동) → 청년(8-20d 도제) → 장년(20-80d) → 노년(80d+ 장인)",
                      "Child(0-8d) → Youth(8-20d 0.85x) → Adult(20-80d) → Elder(80d+ 1.2x craft)"),
                   lx + 10.0f, (float)PANEL_Y + 107.0f, 10.6f, COLOR_TEXT_MUTED);

        std::vector<FamilyBirthStatus> liveFams;
        for (const auto& fa : gs.families) {
            FamilyBirthStatus st = EvaluateFamilyBirthStatus(gs, fa.familyId);
            if (st.totalMembers > 0) liveFams.push_back(st);
        }
        int totalPages = std::max(1, ((int)liveFams.size() + 3) / 4);
        int page = std::max(0, std::min(totalPages - 1, ui.popFamilyPage));

        std::string famHdr = (GetLanguage() == LANG_KO)
            ? ("가문별 자연 번식 (" + std::to_string((int)liveFams.size()) + "가문 · 클릭 시 민가)")
            : ("Family Reproduction (" + std::to_string((int)liveFams.size()) + " · Click for Hut)");
        DrawTextUI(famHdr.c_str(), lx, (float)PANEL_Y + 134.0f, 11.8f, COLOR_TEXT_MUTED);
        if (totalPages > 1) {
            Rectangle pPrev = { (float)PANEL_X + 336, (float)PANEL_Y + 130, 24.0f, 22.0f };
            Rectangle pNext = { (float)PANEL_X + 366, (float)PANEL_Y + 130, 24.0f, 22.0f };
            DrawFlatButton(pPrev, "◀", CheckCollisionPointRec(mousePos, pPrev), false, false, false, 11.0f);
            DrawFlatButton(pNext, "▶", CheckCollisionPointRec(mousePos, pNext), false, false, false, 11.0f);
        }

        if (liveFams.empty()) {
            DrawTextUI(TR("거주 중인 주민 가문이 없습니다.", "No settled citizen families yet."),
                       lx, (float)PANEL_Y + 166.0f, 12.5f, COLOR_TEXT_MUTED);
        } else {
            int startIdx = page * 4;
            for (int r = 0; r < 4 && (startIdx + r) < (int)liveFams.size(); ++r) {
                const FamilyBirthStatus& st = liveFams[startIdx + r];
                const FamilyAccount* fa = FindFamilyAccount(gs, st.familyId);
                Rectangle cr = { lx, (float)PANEL_Y + 158.0f + r * 86.0f, cw, 80.0f };
                bool hov = CheckCollisionPointRec(mousePos, cr);
                DrawRectangleRounded(cr, 0.10f, 4, hov ? COLOR_CARD_HOVER : COLOR_CARD);
                DrawRectangleRoundedLinesEx(cr, 0.10f, 4, 1.0f,
                                            st.canProgress ? Color{ 102, 212, 134, 95 } : (hov ? COL_HAIRLINE_HOV : COL_HAIRLINE));

                std::string fLeft = st.surname + TR(" 가문", "");
                if (fa && fa->trait != TRAIT_NONE) fLeft += std::string(" (") + GetFamilyTraitName(fa->trait) + ")";
                fLeft += " · " + std::to_string((int)st.treasuryGold) + "g";
                std::string fRight = (GetLanguage() == LANG_KO)
                    ? ("장" + std::to_string(st.adults) + " 청" + std::to_string(st.youths) +
                       " 아" + std::to_string(st.children) + " 노" + std::to_string(st.elders))
                    : ("A" + std::to_string(st.adults) + " Y" + std::to_string(st.youths) +
                       " C" + std::to_string(st.children) + " E" + std::to_string(st.elders));
                DrawKVRow(FitTextToWidth(fLeft, cw - 110.0f, 12.0f).c_str(), fRight,
                          cr.x + 10.0f, cr.y + 6.0f, cr.width - 20.0f, COLOR_TEXT_MUTED, 12.0f, false, COLOR_TEXT_LIGHT);

                DrawCheckTag(cr.x + 10.0f,  cr.y + 25.0f, st.condHasBed,       TR("빈침대", "Bed"),      10.8f);
                DrawCheckTag(cr.x + 92.0f,  cr.y + 25.0f, st.condHasCouple,    TR("성인2+", "2+Adl"),    10.8f);
                DrawCheckTag(cr.x + 178.0f, cr.y + 25.0f, st.condSurvivalOk,   TR("식량·체온", "Surv"),   10.8f);
                DrawCheckTag(cr.x + 270.0f, cr.y + 25.0f, st.condMoodWealthOk, TR("기분·20g", "Mood/g"), 10.8f);

                DrawThinBar(Rectangle{ cr.x + 10.0f, cr.y + 44.0f, cr.width - 20.0f, 5.0f },
                            st.birthProgress / 100.0f, st.canProgress ? GetSemanticGoodColor() : COLOR_TEXT_MUTED);

                std::string pLeft = std::string(TR("출산 ", "Birth ")) + std::to_string((int)st.birthProgress) + "%";
                std::string pRight;
                Color pCol = GetSemanticBadColor();
                if (st.canProgress) {
                    float eta = fmaxf(0.1f, (100.0f - st.birthProgress) / fmaxf(1.0f, st.dailyRate));
                    char eBuf[48];
                    std::snprintf(eBuf, sizeof(eBuf), "+%.0f%%/%s · %s %.1f%s",
                                  (double)st.dailyRate, TR("일", "d"), TR("약", "~"), (double)eta, TR("일", "d"));
                    pRight = eBuf;
                    pCol = GetSemanticGoodColor();
                } else {
                    pRight = st.missingReason;
                }
                DrawKVRow(pLeft.c_str(), FitTextToWidth(pRight, cr.width - 108.0f, 11.0f),
                          cr.x + 10.0f, cr.y + 56.0f, cr.width - 20.0f, pCol, 11.0f, st.canProgress, COLOR_TEXT_MUTED);
            }
        }
    }
}

void DrawActiveDrawerPanel(const GameState& gs, const UIState& ui, Vector2 mousePos) {
    if (ui.activePanel == PANEL_NONE) return;

    Vector2 localMouse = MapUiToDrawerLocal(mousePos);
    rlPushMatrix();
    rlTranslatef((float)PANEL_X, (float)PANEL_Y, 0.0f);
    rlScalef(UI_DRAWER_SCALE, UI_DRAWER_SCALE, 1.0f);
    rlTranslatef(-(float)PANEL_X, -(float)PANEL_Y, 0.0f);

    Rectangle panelR = { (float)PANEL_X, (float)PANEL_Y, (float)PANEL_W, (float)PANEL_H };
    DrawRectangleRounded(panelR, 0.03f, 6, COLOR_PANEL);
    DrawRectangleRoundedLinesEx(panelR, 0.03f, 6, 1.0f, COL_HAIRLINE);
    DrawDivider((float)PANEL_X + 16.0f, (float)PANEL_Y + 42.0f, (float)PANEL_W - 32.0f);

    Rectangle closeR = { (float)(PANEL_X + PANEL_W - 34), (float)(PANEL_Y + 8), 26.0f, 26.0f };
    bool cHov = CheckCollisionPointRec(localMouse, closeR);
    if (cHov) DrawRectangleRounded(closeR, 0.2f, 4, Color{ 255, 255, 255, 16 });
    DrawTextCentered("×", closeR, 17.0f, cHov ? COLOR_TEXT_LIGHT : COLOR_TEXT_MUTED, false, false);

    const float lx = (float)PANEL_X + 18.0f;
    const float cw = (float)PANEL_W - 36.0f;

    switch (ui.activePanel) {
        case PANEL_NPC:
            if (ui.selectedNpcIndex >= 0 && ui.selectedNpcIndex < (int)gs.npcs.size()) {
                DrawNpcDrawer(gs, ui, localMouse, lx, cw);
            }
            break;
        case PANEL_HOUSE:
            if (ui.selectedTileX >= 0 && ui.selectedTileY >= 0) {
                DrawHouseDrawer(gs, ui, localMouse, lx, cw);
            }
            break;
        case PANEL_WORKPLACE:
            if (ui.selectedTileX >= 0 && ui.selectedTileY >= 0) {
                DrawWorkplaceDrawer(gs, ui, localMouse, lx, cw);
            }
            break;
        case PANEL_TOWNHALL:  DrawTownHallDrawer(gs, ui, localMouse, lx, cw);  break;
        case PANEL_PLAZA:     DrawPlazaDrawer(gs, ui, localMouse, lx, cw);     break;
        case PANEL_QUESTS:    DrawQuestsDrawer(gs, ui, localMouse, lx, cw);    break;
        case PANEL_MILITARY:  DrawMilitaryDrawer(gs, ui, localMouse, lx, cw);  break;
        case PANEL_ECONOMY:   DrawEconomyDrawer(gs, ui, localMouse, lx, cw);   break;
        case PANEL_MONSTER:   DrawMonsterDrawer(gs, ui, localMouse, lx, cw);   break;
        case PANEL_DUNGEON:   DrawDungeonDrawer(gs, ui, localMouse, lx, cw);   break;
        case PANEL_TILE:
            if (ui.selectedTileX >= 0 && ui.selectedTileX < GRID_SIZE &&
                ui.selectedTileY >= 0 && ui.selectedTileY < GRID_SIZE) {
                DrawTileDrawer(gs, ui, localMouse, lx, cw);
            }
            break;
        case PANEL_CHRONICLE: DrawChronicleDrawer(gs, ui, localMouse, lx, cw); break;
        case PANEL_CAMPAIGN:  DrawCampaignDrawer(gs, ui, localMouse, lx, cw);  break;
        case PANEL_POPULATION: DrawPopulationDrawer(gs, ui, localMouse, lx, cw); break;
        default: break;
    }
    rlPopMatrix();
}
