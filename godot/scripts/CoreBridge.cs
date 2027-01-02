using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using Godot;

namespace MedievalKeep;

[StructLayout(LayoutKind.Sequential)]
public struct CoreHudSnap
{
    public int Gold;
    public int TownMeat;
    public int TownPlant;
    public int TownFirewood;
    public int TownWeapons;
    public int TownRareWeapons;
    public int TownIronArmor;
    public int TownRunicArmor;
    public int TownDarkCore;

    public int CurrentYear;
    public int CurrentSeason;
    public int CurrentDay;
    public int TotalDaysElapsed;
    public int CurrentWeather;
    public float DayTimer;
    public float DayDuration;

    public int TerritoryLevel;
    public int CampaignStage;
    public int FrontierSector;
    public int CurrentBiome;

    public int CitizenCount;
    public int CitizenCap;
    public int HousingCap;
    public int AdventurerCount;
    public int AdventurerCap;
    public int GuardCount;
    public int MilitiaCount;
    public int MonsterCount;
    public int ActiveDungeonCount;
    public int SickCount;
    public int FamilyCount;

    public int ProsperityScore;
    public float SettlementUnrest;
    public int TaxRatePct;
    public int LastDayNet;
    public int ProjectedDailyTax;
    public int MarketRegime;

    public int AttractionTotal;
    public float ImmigrantProgress;
    public float AdventurerImmigrantProgress;
    public int SettlerCharterDays;
    public int BirthSubsidyEnabled;
    public int EmigrationWarningDays;

    public int ActiveFestival;
    public int FestivalDaysLeft;
    public int SanitationDays;
    public int HasInfirmary;

    public int InvasionActive;
    public int InvasionWave;
    public int InvasionTelegraphDays;
    public int FogEnabled;
    public int FogExploredPct;
    public int GuildRankIndex;
    public int GuildReputation;
    public int LordOrigin;
    public int LordDeployed;
    public int LordWoundedDays;
    public float LordSkillCooldown;
    public float LordSkillBuffTimer;
    public int Formation;
    public int SelectedTroopCount;
    public int CaravanActive;
    public float CaravanX;
    public float CaravanY;
    public int ColorblindMode;
    public int Language;
    public float CombatAudioIntensity;
    public float BannerTimer;
    public byte BannerR;
    public byte BannerG;
    public byte BannerB;
    public byte Pad0;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreTileSnap
{
    public int BuildingType;
    public int Level;
    public int Backyard;
    public int FarmState;
    public float FarmProgress;
    public float Hp;
    public float MaxHp;
    public float Height;
    public int AssignedFamilyId;
    public int MaxWorkers;
    public int WardMode;
    public byte WardEnabled;
    public byte IsRuined;
    public byte FogState;
    public byte InTerritory;
    public byte FloorR;
    public byte FloorG;
    public byte FloorB;
    public byte BldR;
    public byte BldG;
    public byte BldB;
    public byte Pad0;
    public byte Pad1;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreNpcSnap
{
    public int Id;
    public int FamilyId;
    public float GridX;
    public float GridY;
    public float Health;
    public float MaxHealth;
    public float Hunger;
    public float Mood;
    public float Warmth;
    public float Stress;
    public float Morale;
    public float Stamina;
    public float OrderX;
    public float OrderY;
    public float WalkTimer;
    public float AttackAnimTimer;
    public float HitFlashTimer;
    public float EmoteTimer;
    public int FacingDir;
    public int AgeStage;
    public int PersonalTrait;
    public int Illness;
    public int AdvClass;
    public int Archetype;
    public int AdventurerLevel;
    public int WeaponTier;
    public int ArmorTier;
    public int EnhanceLevel;
    public int NamedTrait;
    public int WorkplaceType;
    public int AttackAnimKind;
    public int EmoteKind;
    public byte IsAdventurer;
    public byte IsGuard;
    public byte IsMilitia;
    public byte IsHiredMerc;
    public byte IsLord;
    public byte IsSelected;
    public byte IsSleeping;
    public byte IsWorking;
    public byte IsRouting;
    public byte IsArrivingImmigrant;
    public byte IsFemale;
    public byte IsMoving;
    public byte HasManualOrder;
    public byte Pad0;
    public byte Pad1;
    public byte Pad2;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreMonsterSnap
{
    public int Id;
    public int Type;
    public float GridX;
    public float GridY;
    public float Health;
    public float MaxHealth;
    public float WalkTimer;
    public float AttackAnimTimer;
    public float HitFlashTimer;
    public int FacingDir;
    public byte IsBoss;
    public byte IsInvasionRaider;
    public byte Pad0;
    public byte Pad1;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreDungeonSnap
{
    public int Id;
    public int Tier;
    public int X;
    public int Y;
    public float Health;
    public float MaxHealth;
    public int Modifier;
    public byte Cleared;
    public byte Pad0;
    public byte Pad1;
    public byte Pad2;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreArrowSnap
{
    public float WorldX;
    public float WorldY;
    public float TargetX;
    public float TargetY;
    public byte IsMagic;
    public byte R;
    public byte G;
    public byte B;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreDroppedItemSnap
{
    public int Type;
    public int Count;
    public float GridX;
    public float GridY;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreWorldEffectSnap
{
    public float GridX;
    public float GridY;
    public float Timer;
    public float Duration;
    public float MaxRadius;
    public int Style;
    public byte R;
    public byte G;
    public byte B;
    public byte Pad0;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreParticleSnap
{
    public float WorldX;
    public float WorldY;
    public float Timer;
    public float MaxTimer;
    public float Size;
    public int Kind;
    public byte R;
    public byte G;
    public byte B;
    public byte Pad0;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreSlashSnap
{
    public float WorldX;
    public float WorldY;
    public float AngleDeg;
    public float Timer;
    public float Duration;
    public float Radius;
    public byte FlipX;
    public byte R;
    public byte G;
    public byte B;
}

[StructLayout(LayoutKind.Sequential)]
public unsafe struct CoreFloatTextSnap
{
    public float WorldX;
    public float WorldY;
    public float Timer;
    public byte R;
    public byte G;
    public byte B;
    public byte Pad0;
    public fixed byte TextBytes[64];

    public string GetText()
    {
        fixed (byte* ptr = TextBytes)
        {
            int len = 0;
            while (len < 64 && ptr[len] != 0) len++;
            return len > 0 ? Encoding.UTF8.GetString(ptr, len) : "";
        }
    }
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreColorRgba
{
    public byte R;
    public byte G;
    public byte B;
    public byte A;
}

[StructLayout(LayoutKind.Sequential)]
public struct CorePickResult
{
    public int Kind; // 0=None, 1=NPC, 2=Monster, 3=Dungeon, 4=Tile
    public int IdOrX;
    public int TileY;
    public int Pad0;
}

[StructLayout(LayoutKind.Sequential)]
public struct CoreAudioEvent
{
    public int SfxId;
    public int IsWorld;
    public float GridX;
    public float GridY;
    public float Volume;
}

public enum CorePolicyCode
{
    SettlerCharter = 1,
    ToggleBirthSubsidy = 2,
    EmergencySanitation = 3,
    HostFestival = 4,
    ExpandTerritory = 5,
    ToggleFog = 6
}

public static class CoreNative
{
    private const string LibName = "medieval_core";
    private static bool _resolverInstalled;

    public static void EnsureResolver()
    {
        if (_resolverInstalled) return;
        _resolverInstalled = true;
        NativeLibrary.SetDllImportResolver(typeof(CoreNative).Assembly, ResolveLibrary);
    }

    private static IntPtr ResolveLibrary(string libraryName, Assembly assembly, DllImportSearchPath? searchPath)
    {
        if (libraryName != LibName) return IntPtr.Zero;

        string[] candidates =
        {
            ProjectSettings.GlobalizePath("res://bin/medieval_core.dll"),
            Path.Combine(AppContext.BaseDirectory, "medieval_core.dll"),
            Path.Combine(Directory.GetCurrentDirectory(), "bin", "medieval_core.dll"),
            Path.Combine(Directory.GetCurrentDirectory(), "godot", "bin", "medieval_core.dll"),
        };

        foreach (string path in candidates)
        {
            if (File.Exists(path) && NativeLibrary.TryLoad(path, out IntPtr handle))
                return handle;
        }
        return IntPtr.Zero;
    }

    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetAbiVersion();
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern IntPtr Core_Create([MarshalAs(UnmanagedType.LPUTF8Str)] string workDirUtf8);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern void Core_Destroy(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_NewGame(IntPtr ctx, int lordOrigin, int enableRuins, int challenge, uint seed);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_ReloadConfigs(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern void Core_Step(IntPtr ctx, float dt, float timeScale, int paused);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern void Core_SetLanguage(IntPtr ctx, int lang);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetLanguage(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern void Core_SetColorblindMode(IntPtr ctx, int enabled);

    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetHudSnap(IntPtr ctx, out CoreHudSnap outSnap);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetBannerText(IntPtr ctx, byte[] outBuf, int bufSize);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetGridTiles(IntPtr ctx, [Out] CoreTileSnap[] outTiles, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetHeatmapOverlay(IntPtr ctx, int lens, [Out] CoreColorRgba[] outColors, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetNpcs(IntPtr ctx, [Out] CoreNpcSnap[] outNpcs, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetMonsters(IntPtr ctx, [Out] CoreMonsterSnap[] outMonsters, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetDungeons(IntPtr ctx, [Out] CoreDungeonSnap[] outDungeons, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetArrows(IntPtr ctx, [Out] CoreArrowSnap[] outArrows, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetDroppedItems(IntPtr ctx, [Out] CoreDroppedItemSnap[] outItems, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetWorldEffects(IntPtr ctx, [Out] CoreWorldEffectSnap[] outFx, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetParticles(IntPtr ctx, [Out] CoreParticleSnap[] outParticles, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetSlashes(IntPtr ctx, [Out] CoreSlashSnap[] outSlashes, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetFloatTexts(IntPtr ctx, [Out] CoreFloatTextSnap[] outTexts, int maxCount);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_DrainAudioEvents(IntPtr ctx, [Out] CoreAudioEvent[] outEvents, int maxCount);

    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_PickWorld(IntPtr ctx, float worldX, float worldY, int gridX, int gridY, int prevKind, int prevIdOrX, int prevTileY, out CorePickResult outPick);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetInspectJson(IntPtr ctx, int pickKind, int idOrX, int tileY, byte[] outBuf, int bufSize);

    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern void Core_ClearTroopSelection(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_SelectAllTroops(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_SelectTroopAtWorld(IntPtr ctx, float worldX, float worldY);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_SelectTroopsInWorldRect(IntPtr ctx, float minX, float minY, float maxX, float maxY);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_IssueAttackOrMoveAtWorld(IntPtr ctx, float worldX, float worldY, int gridX, int gridY);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern void Core_IssueRetreatOrder(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_SetFormation(IntPtr ctx, int formationType);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_ToggleMilitiaRally(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_ToggleLordDeploy(IntPtr ctx);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_TriggerLordSkill(IntPtr ctx);

    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_PlaceBuilding(IntPtr ctx, int gx, int gy, int buildingType);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_DemolishBuilding(IntPtr ctx, int gx, int gy);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_SetTaxRatePct(IntPtr ctx, int pct);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_TriggerPolicy(IntPtr ctx, int policyCode, int arg);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_SaveSlot(IntPtr ctx, int slot);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_LoadSlot(IntPtr ctx, int slot);

    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetBuildingCost(int buildingType);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetBuildingName(int buildingType, byte[] outBuf, int bufSize);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetSeasonName(int season, byte[] outBuf, int bufSize);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetFormationName(int formation, byte[] outBuf, int bufSize);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetStatusJson(IntPtr ctx, byte[] outBuf, int bufSize);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_GetPanelJson(IntPtr ctx, [MarshalAs(UnmanagedType.LPUTF8Str)] string panelNameUtf8, int a1, int a2, byte[] outBuf, int bufSize);
    [DllImport(LibName, CallingConvention = CallingConvention.Cdecl)] public static extern int Core_ExecAction(IntPtr ctx, [MarshalAs(UnmanagedType.LPUTF8Str)] string actionUtf8, int a1, int a2, int a3);
}

public sealed class MedievalCoreClient : IDisposable
{
    public const int GridSize = 40;
    public const int ExpectedAbiVersion = 4;

    private IntPtr _ctx;
    private readonly byte[] _strBuf = new byte[32768];

    public string WorkspaceRoot { get; }

    public MedievalCoreClient(string workspaceRoot)
    {
        CoreNative.EnsureResolver();
        WorkspaceRoot = workspaceRoot;
        int abi = CoreNative.Core_GetAbiVersion();
        if (abi != ExpectedAbiVersion)
            throw new InvalidOperationException($"medieval_core.dll ABI mismatch: got {abi}, expected {ExpectedAbiVersion}");
        _ctx = CoreNative.Core_Create(workspaceRoot);
        if (_ctx == IntPtr.Zero)
            throw new InvalidOperationException("Core_Create returned null.");
    }

    public bool IsValid => _ctx != IntPtr.Zero;

    public bool NewGame(int lordOrigin, bool enableRuins, int challenge, uint seed) =>
        _ctx != IntPtr.Zero && CoreNative.Core_NewGame(_ctx, lordOrigin, enableRuins ? 1 : 0, challenge, seed) != 0;

    public void Step(float dt, float timeScale, bool paused) { if (_ctx != IntPtr.Zero) CoreNative.Core_Step(_ctx, dt, timeScale, paused ? 1 : 0); }
    public bool GetHudSnap(out CoreHudSnap snap) { if (_ctx == IntPtr.Zero) { snap = default; return false; } return CoreNative.Core_GetHudSnap(_ctx, out snap) != 0; }
    public int GetTiles(CoreTileSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetGridTiles(_ctx, buf, buf.Length);
    public int GetHeatmapOverlay(int lens, CoreColorRgba[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetHeatmapOverlay(_ctx, lens, buf, buf.Length);
    public int GetNpcs(CoreNpcSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetNpcs(_ctx, buf, buf.Length);
    public int GetMonsters(CoreMonsterSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetMonsters(_ctx, buf, buf.Length);
    public int GetDungeons(CoreDungeonSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetDungeons(_ctx, buf, buf.Length);
    public int GetArrows(CoreArrowSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetArrows(_ctx, buf, buf.Length);
    public int GetDroppedItems(CoreDroppedItemSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetDroppedItems(_ctx, buf, buf.Length);
    public int GetWorldEffects(CoreWorldEffectSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetWorldEffects(_ctx, buf, buf.Length);
    public int GetParticles(CoreParticleSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetParticles(_ctx, buf, buf.Length);
    public int GetSlashes(CoreSlashSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetSlashes(_ctx, buf, buf.Length);
    public int GetFloatTexts(CoreFloatTextSnap[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetFloatTexts(_ctx, buf, buf.Length);
    public int DrainAudio(CoreAudioEvent[] buf) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_DrainAudioEvents(_ctx, buf, buf.Length);

    public bool PickWorld(float wx, float wy, int gx, int gy, CorePickResult prev, out CorePickResult result)
    {
        if (_ctx == IntPtr.Zero) { result = default; return false; }
        return CoreNative.Core_PickWorld(_ctx, wx, wy, gx, gy, prev.Kind, prev.IdOrX, prev.TileY, out result) != 0;
    }

    public string GetInspectJson(CorePickResult pick)
    {
        if (_ctx == IntPtr.Zero || pick.Kind == 0) return "{}";
        int n = CoreNative.Core_GetInspectJson(_ctx, pick.Kind, pick.IdOrX, pick.TileY, _strBuf, _strBuf.Length);
        return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : "{}";
    }

    public void ClearTroopSelection() { if (_ctx != IntPtr.Zero) CoreNative.Core_ClearTroopSelection(_ctx); }
    public int SelectAllTroops() => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_SelectAllTroops(_ctx);
    public int SelectTroopAtWorld(float wx, float wy) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_SelectTroopAtWorld(_ctx, wx, wy);
    public int SelectTroopsInWorldRect(float minX, float minY, float maxX, float maxY) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_SelectTroopsInWorldRect(_ctx, minX, minY, maxX, maxY);
    public int IssueAttackOrMoveAtWorld(float wx, float wy, int gx, int gy) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_IssueAttackOrMoveAtWorld(_ctx, wx, wy, gx, gy);
    public void IssueRetreatOrder() { if (_ctx != IntPtr.Zero) CoreNative.Core_IssueRetreatOrder(_ctx); }
    public int SetFormation(int form) => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_SetFormation(_ctx, form);
    public int ToggleMilitiaRally() => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_ToggleMilitiaRally(_ctx);
    public int ToggleLordDeploy() => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_ToggleLordDeploy(_ctx);
    public bool TriggerLordSkill() => _ctx != IntPtr.Zero && CoreNative.Core_TriggerLordSkill(_ctx) != 0;

    public bool PlaceBuilding(int gx, int gy, int buildingType) => _ctx != IntPtr.Zero && CoreNative.Core_PlaceBuilding(_ctx, gx, gy, buildingType) != 0;
    public bool DemolishBuilding(int gx, int gy) => _ctx != IntPtr.Zero && CoreNative.Core_DemolishBuilding(_ctx, gx, gy) != 0;
    public int SetTaxRatePct(int pct) => _ctx == IntPtr.Zero ? pct : CoreNative.Core_SetTaxRatePct(_ctx, pct);
    public bool TriggerPolicy(CorePolicyCode code, int arg = 0) => _ctx != IntPtr.Zero && CoreNative.Core_TriggerPolicy(_ctx, (int)code, arg) != 0;
    public void SetLanguage(int lang) { if (_ctx != IntPtr.Zero) CoreNative.Core_SetLanguage(_ctx, lang); }
    public int GetLanguage() => _ctx == IntPtr.Zero ? 0 : CoreNative.Core_GetLanguage(_ctx);
    public void SetColorblindMode(bool enabled) { if (_ctx != IntPtr.Zero) CoreNative.Core_SetColorblindMode(_ctx, enabled ? 1 : 0); }
    public bool ReloadConfigs() => _ctx != IntPtr.Zero && CoreNative.Core_ReloadConfigs(_ctx) != 0;
    public bool SaveSlot(int slot) => _ctx != IntPtr.Zero && CoreNative.Core_SaveSlot(_ctx, slot) != 0;
    public bool LoadSlot(int slot) => _ctx != IntPtr.Zero && CoreNative.Core_LoadSlot(_ctx, slot) != 0;

    public int GetBuildingCost(int buildingType) => CoreNative.Core_GetBuildingCost(buildingType);
    public string GetBuildingName(int bt) { int n = CoreNative.Core_GetBuildingName(bt, _strBuf, _strBuf.Length); return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : ""; }
    public string GetSeasonName(int s) { int n = CoreNative.Core_GetSeasonName(s, _strBuf, _strBuf.Length); return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : ""; }
    public string GetFormationName(int f) { int n = CoreNative.Core_GetFormationName(f, _strBuf, _strBuf.Length); return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : ""; }
    public string GetBannerText() { if (_ctx == IntPtr.Zero) return ""; int n = CoreNative.Core_GetBannerText(_ctx, _strBuf, _strBuf.Length); return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : ""; }
    public string GetStatusJson() { if (_ctx == IntPtr.Zero) return "{}"; int n = CoreNative.Core_GetStatusJson(_ctx, _strBuf, _strBuf.Length); return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : "{}"; }

    public string GetPanelJson(string panelName, int a1 = 0, int a2 = 0)
    {
        if (_ctx == IntPtr.Zero) return "{}";
        int n = CoreNative.Core_GetPanelJson(_ctx, panelName, a1, a2, _strBuf, _strBuf.Length);
        return n > 0 ? Encoding.UTF8.GetString(_strBuf, 0, n) : "{}";
    }

    public int ExecAction(string action, int a1 = 0, int a2 = 0, int a3 = 0) =>
        _ctx == IntPtr.Zero ? 0 : CoreNative.Core_ExecAction(_ctx, action, a1, a2, a3);

    public void Dispose()
    {
        if (_ctx != IntPtr.Zero)
        {
            CoreNative.Core_Destroy(_ctx);
            _ctx = IntPtr.Zero;
        }
    }
}
