#include "core_api.h"
#include <cstdio>
#include <vector>

int main() {
    int32_t abi = Core_GetAbiVersion();
    if (abi != MEDIEVAL_CORE_ABI_VERSION) {
        std::printf("[FAIL] ABI mismatch: %d\n", abi);
        return 1;
    }

    void* ctx = Core_Create(".");
    if (!ctx) {
        std::printf("[FAIL] Core_Create returned null\n");
        return 1;
    }

    CoreHudSnap hud{};
    if (!Core_GetHudSnap(ctx, &hud)) {
        std::printf("[FAIL] Core_GetHudSnap failed\n");
        Core_Destroy(ctx);
        return 1;
    }

    std::vector<CoreTileSnap> tiles(CORE_GRID_SIZE * CORE_GRID_SIZE);
    int32_t tileCount = Core_GetGridTiles(ctx, tiles.data(), static_cast<int32_t>(tiles.size()));
    std::vector<CoreColorRgba> hm(CORE_GRID_SIZE * CORE_GRID_SIZE);
    int32_t hmCount = Core_GetHeatmapOverlay(ctx, 2, hm.data(), static_cast<int32_t>(hm.size()));

    // Smart Pick Town Hall + inspect JSON
    CorePickResult pick{};
    int thX = -1, thY = -1;
    for (int y = 0; y < CORE_GRID_SIZE && thX < 0; ++y) {
        for (int x = 0; x < CORE_GRID_SIZE && thX < 0; ++x) {
            if (tiles[y * CORE_GRID_SIZE + x].buildingType == 6) { thX = x; thY = y; }
        }
    }
    int32_t picked = Core_PickWorld(ctx, 0.0f, 0.0f, thX, thY, 0, -1, -1, &pick);
    char inspectBuf[1024]{};
    Core_GetInspectJson(ctx, pick.kind, pick.idOrX, pick.tileY, inspectBuf, static_cast<int32_t>(sizeof(inspectBuf)));

    // RTS: Deploy Lord + Rally Militia + Issue Move Order
    int32_t lordDep = Core_ToggleLordDeploy(ctx);
    int32_t rallied = Core_ToggleMilitiaRally(ctx);
    int32_t form = Core_SetFormation(ctx, 2); // SQUARE
    int32_t orderRc = Core_IssueAttackOrMoveAtWorld(ctx, 0.0f, 840.0f, 22, 22);

    // Place an Infirmary & step simulation
    int32_t placed = 0;
    for (int y = 17; y <= 23 && !placed; ++y) {
        for (int x = 17; x <= 23 && !placed; ++x) {
            if (tiles[y * CORE_GRID_SIZE + x].buildingType == 0) {
                placed = Core_PlaceBuilding(ctx, x, y, 15);
            }
        }
    }
    for (int i = 0; i < 600; ++i) {
        Core_Step(ctx, 0.05f, 15.0f, 0);
    }

    CoreHudSnap after{};
    Core_GetHudSnap(ctx, &after);

    // ABI v3 panel JSON & unified action tests
    char panelBuf[16384]{};
    int32_t popLen = Core_GetPanelJson(ctx, "population", 0, 0, panelBuf, static_cast<int32_t>(sizeof(panelBuf)));
    int32_t ecoLen = Core_GetPanelJson(ctx, "economy", 0, 0, panelBuf, static_cast<int32_t>(sizeof(panelBuf)));
    int32_t camLen = Core_GetPanelJson(ctx, "campaign", 0, 0, panelBuf, static_cast<int32_t>(sizeof(panelBuf)));
    int32_t savLen = Core_GetPanelJson(ctx, "saves", 0, 0, panelBuf, static_cast<int32_t>(sizeof(panelBuf)));
    int32_t resBought = Core_ExecAction(ctx, "buy_research", 0, 0, 0);
    int32_t questPosted = Core_ExecAction(ctx, "post_quest", 0, 0, 0);

    std::printf("[PASS] medieval_core.dll ABI=%d tiles=%d hm=%d picked=%d lord=%d rallied=%d form=%d order=%d infirmary=%d day=%d popJson=%d ecoJson=%d camJson=%d savJson=%d research=%d quest=%d\n",
                abi, tileCount, hmCount, picked, lordDep, rallied, form, orderRc, placed, after.currentDay,
                popLen, ecoLen, camLen, savLen, resBought, questPosted);
    std::printf("[INFO] sizeof: Hud=%zu Tile=%zu Npc=%zu Mon=%zu Dng=%zu Arr=%zu Fx=%zu Pt=%zu Sl=%zu Ft=%zu\n",
                sizeof(CoreHudSnap), sizeof(CoreTileSnap), sizeof(CoreNpcSnap), sizeof(CoreMonsterSnap),
                sizeof(CoreDungeonSnap), sizeof(CoreArrowSnap), sizeof(CoreWorldEffectSnap),
                sizeof(CoreParticleSnap), sizeof(CoreSlashSnap), sizeof(CoreFloatTextSnap));
    std::printf("[INFO] inspect=%s\n", inspectBuf);

    Core_Destroy(ctx);
    return (picked == 1 && lordDep == 1 && rallied > 0 && orderRc >= 1 && placed == 1 && after.currentDay >= 2 &&
            popLen > 100 && ecoLen > 100 && camLen > 100 && savLen > 50 && resBought == 1 && questPosted == 1) ? 0 : 1;
}
