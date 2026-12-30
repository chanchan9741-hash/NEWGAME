#ifndef SAVE_SYSTEM_H
#define SAVE_SYSTEM_H

#include "types.h"
#include <cstdint>
#include <string>
#include <vector>

// M5-4: Multi-Slot Save Manager & 3-Slot Rolling AutoSave (T-33)
// Slot IDs: 0 = Quick/Ironman (savegame.dat), 1..3 = Manual Slots (saves/slot1..3.dat),
//           4..6 = Rolling AutoSaves (saves/auto1..3.dat)
static const int SAVE_SLOT_COUNT = 7;

struct SaveSlotInfo {
    int slotId = 0;            // 0=Quick, 1..3=Manual, 4..6=Auto
    bool isAuto = false;
    bool exists = false;
    bool ironman = false;
    int schemaVersion = 0;
    int year = 1;
    int season = 0;
    int day = 1;
    int sector = 1;
    int biome = 0;
    int gold = 0;
    int population = 0;
    int exploredPct = 0;
    int lordOrigin = 0;
    long long savedEpoch = 0;
    std::string path;
    std::string timestampStr;
};

// GameState persistence (MEDIEVAL_KEEP_SAVE_V18; backward-compatible with V2-V17)
bool SaveGame(const GameState& gs, const std::string& path);
bool LoadGame(GameState& gs, const std::string& path);

std::string GetSaveSlotPath(int slotId, const std::string& baseDir = "");
bool SaveGameToSlot(const GameState& gs, int slotId, const std::string& baseDir = "");
bool RotateAutoSave(const GameState& gs, const std::string& baseDir = "");
SaveSlotInfo InspectSaveFile(const std::string& path, int slotId = 0);
std::vector<SaveSlotInfo> ListAllSaveSlots(const std::string& baseDir = "");
bool HasAnySaveSlot(const std::string& baseDir = "");
std::string GetLatestSaveSlotPath(const std::string& baseDir = "");
bool DeleteSaveSlot(int slotId, const std::string& baseDir = "");

#endif // SAVE_SYSTEM_H
