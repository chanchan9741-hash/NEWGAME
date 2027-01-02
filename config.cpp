#include "config.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

static GameConfig g_config;
static std::string g_loadedDir = "data";
static std::vector<ModInfo> g_loadedMods;

const GameConfig& GetConfig() {
    return g_config;
}

void ResetDefaultConfig() {
    g_config = GameConfig();
    g_loadedDir = "data";
    g_loadedMods.clear();
}

const std::string& GetLoadedConfigDir() {
    return g_loadedDir;
}

const std::vector<ModInfo>& GetLoadedMods() {
    return g_loadedMods;
}

int GetActiveModCount() {
    int c = 0;
    for (const auto& m : g_loadedMods) {
        if (m.enabled) c++;
    }
    return c;
}

namespace {

enum class JType { Null, Bool, Number, String, Array, Object };

struct JsonValue {
    JType type = JType::Null;
    bool boolVal = false;
    double numVal = 0.0;
    std::string strVal;
    std::vector<JsonValue> arrVal;
    std::map<std::string, JsonValue> objVal;

    const JsonValue* Get(const std::string& key) const {
        if (type != JType::Object) return nullptr;
        auto it = objVal.find(key);
        return (it != objVal.end()) ? &it->second : nullptr;
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string src) : s_(std::move(src)), pos_(0) {
        // Strip UTF-8 BOM if present
        if (s_.size() >= 3 &&
            (unsigned char)s_[0] == 0xEF &&
            (unsigned char)s_[1] == 0xBB &&
            (unsigned char)s_[2] == 0xBF) {
            pos_ = 3;
        }
    }

    bool ParseRoot(JsonValue& out, std::string& err) {
        SkipWS();
        if (!ParseValue(out, err)) return false;
        SkipWS();
        if (pos_ != s_.size()) {
            err = "Unexpected trailing characters at byte " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    std::string s_;
    size_t pos_;

    void SkipWS() {
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                pos_++;
            } else {
                break;
            }
        }
    }

    bool ParseValue(JsonValue& out, std::string& err) {
        SkipWS();
        if (pos_ >= s_.size()) {
            err = "Unexpected end of JSON";
            return false;
        }
        char c = s_[pos_];
        if (c == '{') return ParseObject(out, err);
        if (c == '[') return ParseArray(out, err);
        if (c == '"') {
            out.type = JType::String;
            return ParseString(out.strVal, err);
        }
        if (c == 't' && s_.compare(pos_, 4, "true") == 0) {
            pos_ += 4;
            out.type = JType::Bool;
            out.boolVal = true;
            return true;
        }
        if (c == 'f' && s_.compare(pos_, 5, "false") == 0) {
            pos_ += 5;
            out.type = JType::Bool;
            out.boolVal = false;
            return true;
        }
        if (c == 'n' && s_.compare(pos_, 4, "null") == 0) {
            pos_ += 4;
            out.type = JType::Null;
            return true;
        }
        if (c == '-' || std::isdigit((unsigned char)c)) {
            return ParseNumber(out, err);
        }
        err = std::string("Unexpected character '") + c + "' at byte " + std::to_string(pos_);
        return false;
    }

    bool ParseObject(JsonValue& out, std::string& err) {
        out.type = JType::Object;
        out.objVal.clear();
        pos_++; // '{'
        SkipWS();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            pos_++;
            return true;
        }
        while (true) {
            SkipWS();
            if (pos_ >= s_.size() || s_[pos_] != '"') {
                err = "Expected object key string at byte " + std::to_string(pos_);
                return false;
            }
            std::string key;
            if (!ParseString(key, err)) return false;
            SkipWS();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                err = "Expected ':' after key '" + key + "'";
                return false;
            }
            pos_++;
            JsonValue val;
            if (!ParseValue(val, err)) return false;
            out.objVal[key] = std::move(val);
            SkipWS();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                pos_++;
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == '}') {
                pos_++;
                return true;
            }
            err = "Expected ',' or '}' in object at byte " + std::to_string(pos_);
            return false;
        }
    }

    bool ParseArray(JsonValue& out, std::string& err) {
        out.type = JType::Array;
        out.arrVal.clear();
        pos_++; // '['
        SkipWS();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            pos_++;
            return true;
        }
        while (true) {
            JsonValue elem;
            if (!ParseValue(elem, err)) return false;
            out.arrVal.push_back(std::move(elem));
            SkipWS();
            if (pos_ < s_.size() && s_[pos_] == ',') {
                pos_++;
                continue;
            }
            if (pos_ < s_.size() && s_[pos_] == ']') {
                pos_++;
                return true;
            }
            err = "Expected ',' or ']' in array at byte " + std::to_string(pos_);
            return false;
        }
    }

    bool ParseString(std::string& out, std::string& err) {
        pos_++; // '"'
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) {
                    err = "Unterminated escape in string";
                    return false;
                }
                char esc = s_[pos_++];
                switch (esc) {
                    case '"':  out.push_back('"');  break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/');  break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 > s_.size()) {
                            err = "Invalid \\u escape";
                            return false;
                        }
                        pos_ += 4;
                        break;
                    }
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated string literal";
        return false;
    }

    bool ParseNumber(JsonValue& out, std::string& err) {
        size_t start = pos_;
        if (s_[pos_] == '-') pos_++;
        while (pos_ < s_.size() && std::isdigit((unsigned char)s_[pos_])) pos_++;
        if (pos_ < s_.size() && s_[pos_] == '.') {
            pos_++;
            while (pos_ < s_.size() && std::isdigit((unsigned char)s_[pos_])) pos_++;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            pos_++;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) pos_++;
            while (pos_ < s_.size() && std::isdigit((unsigned char)s_[pos_])) pos_++;
        }
        std::string numStr = s_.substr(start, pos_ - start);
        char* endPtr = nullptr;
        double v = std::strtod(numStr.c_str(), &endPtr);
        if (endPtr == numStr.c_str()) {
            err = "Invalid number token: " + numStr;
            return false;
        }
        out.type = JType::Number;
        out.numVal = v;
        return true;
    }
};

static bool ReadJsonFile(const fs::path& path, JsonValue& out, std::string& err) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        err = "Cannot open " + path.string();
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    JsonParser parser(ss.str());
    return parser.ParseRoot(out, err);
}

static void ReadInt(const JsonValue& obj, const char* key, int& dst) {
    if (const JsonValue* v = obj.Get(key)) {
        if (v->type == JType::Number) dst = (int)(v->numVal >= 0.0 ? v->numVal + 0.5 : v->numVal - 0.5);
    }
}

static void ReadFloat(const JsonValue& obj, const char* key, float& dst) {
    if (const JsonValue* v = obj.Get(key)) {
        if (v->type == JType::Number) dst = (float)v->numVal;
    }
}

static void ReadString(const JsonValue& obj, const char* key, std::string& dst) {
    if (const JsonValue* v = obj.Get(key)) {
        if (v->type == JType::String) dst = v->strVal;
    }
}

static void ReadBool(const JsonValue& obj, const char* key, bool& dst) {
    if (const JsonValue* v = obj.Get(key)) {
        if (v->type == JType::Bool) dst = v->boolVal;
    }
}

static void ReadBuildingSpec(const JsonValue& obj, const char* key, BuildingSpec& dst) {
    if (const JsonValue* sub = obj.Get(key)) {
        if (sub->type == JType::Object) {
            ReadInt(*sub, "cost", dst.cost);
            ReadFloat(*sub, "height", dst.height);
        }
    }
}

static void ReadMonsterSpec(const JsonValue& obj, const char* key, MonsterSpec& dst) {
    if (const JsonValue* sub = obj.Get(key)) {
        if (sub->type == JType::Object) {
            ReadFloat(*sub, "hp", dst.hp);
            ReadFloat(*sub, "speed", dst.speed);
            ReadFloat(*sub, "damage", dst.damage);
            ReadInt(*sub, "bounty", dst.bounty);
            ReadFloat(*sub, "xp", dst.xp);
        }
    }
}

} // namespace

static bool ApplyConfigDirectory(const fs::path& dir, GameConfig& tmp, int& filesLoaded, std::string* outErr) {
    auto loadFile = [&](const char* fileName, auto applyFn) -> bool {
        fs::path p = dir / fileName;
        if (!fs::exists(p)) return true;
        JsonValue root;
        std::string parseErr;
        if (!ReadJsonFile(p, root, parseErr) || root.type != JType::Object) {
            if (outErr) *outErr = std::string(fileName) + ": " + (parseErr.empty() ? "Root must be a JSON object" : parseErr);
            return false;
        }
        applyFn(root);
        filesLoaded++;
        return true;
    };

    bool ok = true;
    ok = ok && loadFile("buildings.json", [&](const JsonValue& r) {
        ReadBuildingSpec(r, "peasantHut", tmp.buildings.peasantHut);
        ReadBuildingSpec(r, "watchtower", tmp.buildings.watchtower);
        ReadBuildingSpec(r, "blacksmith", tmp.buildings.blacksmith);
        ReadBuildingSpec(r, "farmland", tmp.buildings.farmland);
        ReadBuildingSpec(r, "road", tmp.buildings.road);
        ReadBuildingSpec(r, "townHall", tmp.buildings.townHall);
        ReadBuildingSpec(r, "townSquare", tmp.buildings.townSquare);
        ReadBuildingSpec(r, "forest", tmp.buildings.forest);
        ReadBuildingSpec(r, "adventurerLodging", tmp.buildings.adventurerLodging);
        ReadBuildingSpec(r, "tavern", tmp.buildings.tavern);
        ReadBuildingSpec(r, "fence", tmp.buildings.fence);
        ReadBuildingSpec(r, "woodcutter", tmp.buildings.woodcutter);
        ReadBuildingSpec(r, "wardPylon", tmp.buildings.wardPylon);
        ReadBuildingSpec(r, "memorial", tmp.buildings.memorial);
        ReadBuildingSpec(r, "infirmary", tmp.buildings.infirmary);
        ReadInt(r, "houseUpgradeLv2Gold", tmp.buildings.houseUpgradeLv2Gold);
        ReadInt(r, "houseUpgradeLv2Wood", tmp.buildings.houseUpgradeLv2Wood);
        ReadInt(r, "houseUpgradeLv3Gold", tmp.buildings.houseUpgradeLv3Gold);
        ReadInt(r, "houseUpgradeLv3Wood", tmp.buildings.houseUpgradeLv3Wood);
        ReadInt(r, "backyardCostGold", tmp.buildings.backyardCostGold);
        ReadInt(r, "backyardCostWood", tmp.buildings.backyardCostWood);
    });

    ok = ok && loadFile("economy.json", [&](const JsonValue& r) {
        ReadInt(r, "startingGold", tmp.economy.startingGold);
        ReadInt(r, "sectorGoldBonus", tmp.economy.sectorGoldBonus);
        ReadInt(r, "startingMeat", tmp.economy.startingMeat);
        ReadInt(r, "startingPlant", tmp.economy.startingPlant);
        ReadInt(r, "startingFirewood", tmp.economy.startingFirewood);
        ReadInt(r, "startingWeapons", tmp.economy.startingWeapons);
        ReadFloat(r, "taxPerCitizen", tmp.economy.taxPerCitizen);
        ReadFloat(r, "farmlandTaxRate", tmp.economy.farmlandTaxRate);
        ReadFloat(r, "taxResearchMult", tmp.economy.taxResearchMult);
        ReadInt(r, "guardDailyWage", tmp.economy.guardDailyWage);
        ReadFloat(r, "farmSowWage", tmp.economy.farmSowWage);
        ReadFloat(r, "farmHarvestWage", tmp.economy.farmHarvestWage);
        ReadFloat(r, "woodcutterWage", tmp.economy.woodcutterWage);
        ReadFloat(r, "ironCraftWage", tmp.economy.ironCraftWage);
        ReadFloat(r, "runicCraftWage", tmp.economy.runicCraftWage);
        ReadFloat(r, "ironArmorWage", tmp.economy.ironArmorWage);
        ReadFloat(r, "runicArmorWage", tmp.economy.runicArmorWage);
        ReadInt(r, "foodPrice", tmp.economy.foodPrice);
        ReadInt(r, "firewoodPrice", tmp.economy.firewoodPrice);
        ReadInt(r, "tavernFee", tmp.economy.tavernFee);
        ReadInt(r, "innLodgingFee", tmp.economy.innLodgingFee);
        ReadInt(r, "ironWeaponPrice", tmp.economy.ironWeaponPrice);
        ReadInt(r, "runicWeaponPrice", tmp.economy.runicWeaponPrice);
        ReadInt(r, "ironArmorPrice", tmp.economy.ironArmorPrice);
        ReadInt(r, "runicArmorPrice", tmp.economy.runicArmorPrice);
        ReadInt(r, "enhanceBaseCost", tmp.economy.enhanceBaseCost);
        ReadInt(r, "enhanceStepCost", tmp.economy.enhanceStepCost);
        ReadInt(r, "enhanceBaseChance", tmp.economy.enhanceBaseChance);
        ReadInt(r, "enhanceStepPenalty", tmp.economy.enhanceStepPenalty);
        ReadInt(r, "mercHireFee", tmp.economy.mercHireFee);
        ReadFloat(r, "mercDuration", tmp.economy.mercDuration);
        ReadInt(r, "questSlayCost", tmp.economy.questSlayCost);
        ReadInt(r, "questDungeonCost", tmp.economy.questDungeonCost);
        ReadInt(r, "questSweepCost", tmp.economy.questSweepCost);
        ReadInt(r, "questLootCost", tmp.economy.questLootCost);
        ReadInt(r, "questDefendCost", tmp.economy.questDefendCost);
        ReadInt(r, "enchantCost", tmp.economy.enchantCost);
        ReadInt(r, "expandLv2Cost", tmp.economy.expandLv2Cost);
        ReadInt(r, "expandLv3Cost", tmp.economy.expandLv3Cost);
        ReadInt(r, "researchSowingCost", tmp.economy.researchSowingCost);
        ReadInt(r, "researchTaxCost", tmp.economy.researchTaxCost);
        ReadInt(r, "researchPlowCost", tmp.economy.researchPlowCost);
        ReadInt(r, "researchInsulationCost", tmp.economy.researchInsulationCost);
        ReadInt(r, "marketMeatBuy", tmp.economy.marketMeatBuy);
        ReadInt(r, "marketMeatSell", tmp.economy.marketMeatSell);
        ReadInt(r, "marketPlantBuy", tmp.economy.marketPlantBuy);
        ReadInt(r, "marketPlantSell", tmp.economy.marketPlantSell);
        ReadInt(r, "marketWoodBuy", tmp.economy.marketWoodBuy);
        ReadInt(r, "marketWoodSell", tmp.economy.marketWoodSell);
        ReadInt(r, "marketSlimeBuy", tmp.economy.marketSlimeBuy);
        ReadInt(r, "marketBoneBuy", tmp.economy.marketBoneBuy);
        ReadInt(r, "marketLeatherBuy", tmp.economy.marketLeatherBuy);
        ReadInt(r, "marketDarkCoreBuy", tmp.economy.marketDarkCoreBuy);
        ReadFloat(r, "repairCostFactor", tmp.economy.repairCostFactor);
        ReadInt(r, "repairMinCost", tmp.economy.repairMinCost);
        ReadInt(r, "repairWorkerWage", tmp.economy.repairWorkerWage);
        ReadFloat(r, "repairTriggerThreshold", tmp.economy.repairTriggerThreshold);
    });

    ok = ok && loadFile("simulation.json", [&](const JsonValue& r) {
        ReadFloat(r, "dayDuration", tmp.sim.dayDuration);
        ReadInt(r, "daysPerSeason", tmp.sim.daysPerSeason);
        ReadInt(r, "maxNpcs", tmp.sim.maxNpcs);
        ReadFloat(r, "immigrantInterval", tmp.sim.immigrantInterval);
        ReadFloat(r, "adventurerImmigrantInterval", tmp.sim.adventurerImmigrantInterval);
        ReadFloat(r, "monsterSpawnInterval", tmp.sim.monsterSpawnInterval);
        ReadInt(r, "wildMonsterCapBase", tmp.sim.wildMonsterCapBase);
        ReadFloat(r, "cropGrowthBase", tmp.sim.cropGrowthBase);
        ReadFloat(r, "cropGrowthPlow", tmp.sim.cropGrowthPlow);
        ReadFloat(r, "hungerDrainRate", tmp.sim.hungerDrainRate);
        ReadFloat(r, "winterHungerMult", tmp.sim.winterHungerMult);
        ReadFloat(r, "autumnHungerMult", tmp.sim.autumnHungerMult);
        ReadFloat(r, "warmthDrainBase", tmp.sim.warmthDrainBase);
        ReadFloat(r, "warmthDrainSummer", tmp.sim.warmthDrainSummer);
        ReadFloat(r, "warmthDrainWinter", tmp.sim.warmthDrainWinter);
        ReadFloat(r, "insulationMult", tmp.sim.insulationMult);
        ReadFloat(r, "familyWorkplaceBonus", tmp.sim.familyWorkplaceBonus);
        ReadInt(r, "farmHarvestPlant", tmp.sim.farmHarvestPlant);
        ReadFloat(r, "farmHarvestRevenue", tmp.sim.farmHarvestRevenue);
        ReadInt(r, "woodcutterYield", tmp.sim.woodcutterYield);
        ReadInt(r, "craftWoodCost", tmp.sim.craftWoodCost);
        ReadInt(r, "autoCraftWeaponCap", tmp.sim.autoCraftWeaponCap);
        ReadInt(r, "farmlandMaxWorkers", tmp.sim.farmlandMaxWorkers);
        ReadInt(r, "woodcutterMaxWorkers", tmp.sim.woodcutterMaxWorkers);
        ReadInt(r, "blacksmithMaxWorkers", tmp.sim.blacksmithMaxWorkers);
        ReadFloat(r, "backyardProduceInterval", tmp.sim.backyardProduceInterval);
        ReadInt(r, "backyardPlantYield", tmp.sim.backyardPlantYield);
        ReadInt(r, "backyardMeatYield", tmp.sim.backyardMeatYield);
        ReadFloat(r, "frostbiteWarmthThreshold", tmp.sim.frostbiteWarmthThreshold);
        ReadFloat(r, "frostbiteSpeedMult", tmp.sim.frostbiteSpeedMult);
        ReadFloat(r, "familyUpgradeReserveGold", tmp.sim.familyUpgradeReserveGold);
        ReadInt(r, "autonomousWoodMinReserve", tmp.sim.autonomousWoodMinReserve);
        ReadFloat(r, "autonomousMinMood", tmp.sim.autonomousMinMood);
        ReadFloat(r, "autonomousCheckInterval", tmp.sim.autonomousCheckInterval);
        ReadInt(r, "rosterSpringFarm", tmp.sim.rosterSpringFarm);
        ReadInt(r, "rosterSpringWood", tmp.sim.rosterSpringWood);
        ReadInt(r, "rosterSpringSmith", tmp.sim.rosterSpringSmith);
        ReadInt(r, "rosterSummerFarm", tmp.sim.rosterSummerFarm);
        ReadInt(r, "rosterSummerWood", tmp.sim.rosterSummerWood);
        ReadInt(r, "rosterSummerSmith", tmp.sim.rosterSummerSmith);
        ReadInt(r, "rosterAutumnFarm", tmp.sim.rosterAutumnFarm);
        ReadInt(r, "rosterAutumnWood", tmp.sim.rosterAutumnWood);
        ReadInt(r, "rosterAutumnSmith", tmp.sim.rosterAutumnSmith);
        ReadInt(r, "rosterWinterFarm", tmp.sim.rosterWinterFarm);
        ReadInt(r, "rosterWinterWood", tmp.sim.rosterWinterWood);
        ReadInt(r, "rosterWinterSmith", tmp.sim.rosterWinterSmith);
        ReadInt(r, "maxNpcsLv1", tmp.sim.maxNpcsLv1);
        ReadInt(r, "maxNpcsLv2", tmp.sim.maxNpcsLv2);
        ReadInt(r, "maxNpcsLv3", tmp.sim.maxNpcsLv3);
        ReadFloat(r, "childEndDay", tmp.sim.childEndDay);
        ReadFloat(r, "youthEndDay", tmp.sim.youthEndDay);
        ReadFloat(r, "elderStartDay", tmp.sim.elderStartDay);
        ReadFloat(r, "naturalRetireDay", tmp.sim.naturalRetireDay);
        ReadInt(r, "settlerCharterCost", tmp.sim.settlerCharterCost);
        ReadInt(r, "settlerCharterDays", tmp.sim.settlerCharterDays);
        ReadInt(r, "birthSubsidyCost", tmp.sim.birthSubsidyCost);
        ReadFloat(r, "baseBirthDailyRate", tmp.sim.baseBirthDailyRate);
        ReadInt(r, "festivalCostGold", tmp.sim.festivalCostGold);
        ReadInt(r, "festivalCostFood", tmp.sim.festivalCostFood);
        ReadInt(r, "festivalDurationDays", tmp.sim.festivalDurationDays);
        ReadInt(r, "infirmaryHealFee", tmp.sim.infirmaryHealFee);
        ReadInt(r, "sanitationCostGold", tmp.sim.sanitationCostGold);
    });

    ok = ok && loadFile("combat.json", [&](const JsonValue& r) {
        ReadMonsterSpec(r, "slime", tmp.combat.slime);
        ReadMonsterSpec(r, "wolf", tmp.combat.wolf);
        ReadMonsterSpec(r, "orc", tmp.combat.orc);
        ReadMonsterSpec(r, "demonKnight", tmp.combat.demonKnight);
        if (const JsonValue* wt = r.Get("watchtower")) {
            if (wt->type == JType::Object) {
                ReadFloat(*wt, "arrowDamage", tmp.combat.watchtower.arrowDamage);
                ReadFloat(*wt, "arrowCooldown", tmp.combat.watchtower.arrowCooldown);
                ReadFloat(*wt, "range", tmp.combat.watchtower.range);
                ReadFloat(*wt, "arrowSpeed", tmp.combat.watchtower.arrowSpeed);
            }
        }
        if (const JsonValue* dg = r.Get("dungeons")) {
            if (dg->type == JType::Object) {
                ReadFloat(*dg, "tier1Hp", tmp.combat.dungeons.tier1Hp);
                ReadFloat(*dg, "tier2Hp", tmp.combat.dungeons.tier2Hp);
                ReadFloat(*dg, "tier3Hp", tmp.combat.dungeons.tier3Hp);
                ReadInt(*dg, "clearBountyPerTier", tmp.combat.dungeons.clearBountyPerTier);
            }
        }
        if (const JsonValue* cp = r.Get("campaign")) {
            if (cp->type == JType::Object) {
                ReadInt(*cp, "stage1Grant", tmp.combat.campaign.stage1Grant);
                ReadInt(*cp, "stage2Grant", tmp.combat.campaign.stage2Grant);
                ReadInt(*cp, "stage3Grant", tmp.combat.campaign.stage3Grant);
            }
        }
        if (const JsonValue* inv = r.Get("invasion")) {
            if (inv->type == JType::Object) {
                ReadInt(*inv, "intervalDays", tmp.combat.invasion.intervalDays);
                ReadInt(*inv, "bountyBase", tmp.combat.invasion.bountyBase);
                ReadFloat(*inv, "raiderSpeedMult", tmp.combat.invasion.raiderSpeedMult);
            }
        }
        if (const JsonValue* ld = r.Get("lord")) {
            if (ld->type == JType::Object) {
                ReadFloat(*ld, "maxHp", tmp.combat.lord.maxHp);
                ReadFloat(*ld, "auraRadius", tmp.combat.lord.auraRadius);
                ReadFloat(*ld, "auraMoraleSave", tmp.combat.lord.auraMoraleSave);
                ReadFloat(*ld, "skillCooldown", tmp.combat.lord.skillCooldown);
                ReadInt(*ld, "woundedDays", tmp.combat.lord.woundedDays);
            }
        }
        if (const JsonValue* dur = r.Get("durability")) {
            if (dur->type == JType::Object) {
                ReadFloat(*dur, "wearNormal", tmp.combat.durability.wearNormal);
                ReadFloat(*dur, "wearHeavy", tmp.combat.durability.wearHeavy);
                ReadFloat(*dur, "wearRout", tmp.combat.durability.wearRout);
                ReadFloat(*dur, "wornThreshold", tmp.combat.durability.wornThreshold);
                ReadFloat(*dur, "wornPenalty", tmp.combat.durability.wornPenalty);
                ReadInt(*dur, "slayerKills", tmp.combat.durability.slayerKills);
            }
        }
        if (const JsonValue* wd = r.Get("ward")) {
            if (wd->type == JType::Object) {
                ReadFloat(*wd, "thermalRadius", tmp.combat.ward.thermalRadius);
                ReadFloat(*wd, "snareRadius", tmp.combat.ward.snareRadius);
                ReadFloat(*wd, "sanctifiedRadius", tmp.combat.ward.sanctifiedRadius);
                ReadFloat(*wd, "fuelPerCore", tmp.combat.ward.fuelPerCore);
                ReadFloat(*wd, "thermalFuelPerDay", tmp.combat.ward.thermalFuelPerDay);
                ReadFloat(*wd, "snareFuelPerDay", tmp.combat.ward.snareFuelPerDay);
                ReadFloat(*wd, "sanctifiedFuelPerDay", tmp.combat.ward.sanctifiedFuelPerDay);
                ReadFloat(*wd, "snareSpeedMult", tmp.combat.ward.snareSpeedMult);
                ReadFloat(*wd, "sanctifiedDmgMult", tmp.combat.ward.sanctifiedDmgMult);
                ReadFloat(*wd, "thermalWarmthMult", tmp.combat.ward.thermalWarmthMult);
            }
        }
    });

    return ok;
}

bool LoadGameConfig(const std::string& dataDir, std::string* outErr) {
    fs::path dir(dataDir);
    if (!fs::exists(dir)) {
        fs::path fallback = fs::path("..") / dataDir;
        if (fs::exists(fallback)) dir = fallback;
    }

    if (!fs::exists(dir)) {
        if (outErr) *outErr = "Config directory not found: " + dataDir;
        return false;
    }

    GameConfig tmp;
    int filesLoaded = 0;
    if (!ApplyConfigDirectory(dir, tmp, filesLoaded, outErr)) return false;
    if (filesLoaded == 0) {
        if (outErr) *outErr = "No JSON config files found in " + dir.string();
        return false;
    }

    g_config = tmp;
    g_loadedDir = dir.string();
    return true;
}

bool LoadModsOverlay(const std::string& modsDir, std::string* outErr) {
    g_loadedMods.clear();
    std::error_code ec;
    fs::path root(modsDir);
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) {
        fs::path fallback = fs::path("..") / modsDir;
        if (fs::exists(fallback, ec) && fs::is_directory(fallback, ec)) {
            root = fallback;
        } else {
            return true; // No mods directory is valid (0 mods)
        }
    }

    std::vector<fs::path> modFolders;
    // Optional explicit load_order.txt
    fs::path orderPath = root / "load_order.txt";
    if (fs::exists(orderPath, ec)) {
        std::ifstream oin(orderPath);
        std::string line;
        while (std::getline(oin, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
            size_t st = 0;
            while (st < line.size() && (line[st] == ' ' || line[st] == '\t')) st++;
            line = line.substr(st);
            if (line.empty() || line[0] == '#') continue;
            fs::path cand = root / line;
            if (fs::exists(cand, ec) && fs::is_directory(cand, ec)) {
                modFolders.push_back(cand);
            }
        }
    }

    // Append remaining subdirectories in deterministic lexicographical order
    std::vector<fs::path> discovered;
    for (const auto& entry : fs::directory_iterator(root, ec)) {
        if (entry.is_directory(ec)) {
            discovered.push_back(entry.path());
        }
    }
    std::sort(discovered.begin(), discovered.end(), [](const fs::path& a, const fs::path& b) {
        return a.filename().string() < b.filename().string();
    });
    for (const auto& d : discovered) {
        bool already = false;
        for (const auto& ex : modFolders) {
            if (ex.filename() == d.filename()) { already = true; break; }
        }
        if (!already) modFolders.push_back(d);
    }

    bool allOk = true;
    for (const auto& mDir : modFolders) {
        ModInfo info;
        info.id = mDir.filename().string();
        info.name = info.id;
        info.author = "Community";
        info.version = "1.0";
        info.rootDir = mDir.string();
        info.enabled = true;

        fs::path manifestPath = mDir / "mod.json";
        if (fs::exists(manifestPath, ec)) {
            JsonValue mRoot;
            std::string mErr;
            if (ReadJsonFile(manifestPath, mRoot, mErr) && mRoot.type == JType::Object) {
                ReadString(mRoot, "name", info.name);
                ReadString(mRoot, "author", info.author);
                ReadString(mRoot, "version", info.version);
                ReadBool(mRoot, "enabled", info.enabled);
            }
        }

        if (info.enabled) {
            fs::path modData = mDir / "data";
            if (fs::exists(modData, ec) && fs::is_directory(modData, ec)) {
                int jCnt = 0;
                std::string jErr;
                if (!ApplyConfigDirectory(modData, g_config, jCnt, &jErr)) {
                    allOk = false;
                    if (outErr) *outErr = "Mod [" + info.id + "] " + jErr;
                }
                info.jsonOverrides = jCnt;
            }
            fs::path modAssets = mDir / "assets";
            if (fs::exists(modAssets, ec) && fs::is_directory(modAssets, ec)) {
                int aCnt = 0;
                for (const auto& ae : fs::recursive_directory_iterator(modAssets, ec)) {
                    if (ae.is_regular_file(ec)) aCnt++;
                }
                info.assetOverrides = aCnt;
            }
        }
        g_loadedMods.push_back(info);
    }
    return allOk;
}

bool LoadGameConfigWithMods(const std::string& dataDir, const std::string& modsDir, std::string* outErr) {
    if (!LoadGameConfig(dataDir, outErr)) return false;
    return LoadModsOverlay(modsDir, outErr);
}

std::string ResolveModdedAssetPath(const std::string& relPath) {
    std::string clean = relPath;
    if (clean.rfind("assets/", 0) == 0) clean = clean.substr(7);
    else if (clean.rfind("assets\\", 0) == 0) clean = clean.substr(7);

    std::error_code ec;
    // Reverse load order: later mods override earlier mods
    for (int i = (int)g_loadedMods.size() - 1; i >= 0; --i) {
        const ModInfo& m = g_loadedMods[(size_t)i];
        if (!m.enabled) continue;
        fs::path cand = fs::path(m.rootDir) / "assets" / clean;
        if (fs::exists(cand, ec) && fs::is_regular_file(cand, ec)) {
            return cand.string();
        }
    }
    fs::path base1 = fs::path("assets") / clean;
    if (fs::exists(base1, ec)) return base1.string();
    fs::path base2 = fs::path("..") / "assets" / clean;
    if (fs::exists(base2, ec)) return base2.string();
    return base1.string();
}
