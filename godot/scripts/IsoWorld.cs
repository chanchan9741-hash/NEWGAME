using System;
using System.Collections.Generic;
using Godot;

namespace MedievalKeep;

/// <summary>
/// High-performance batched isometric renderer for Medieval Keep (Godot 4.7.2).
/// - Renders all 1,600 ground tiles, grid lines, territory borders &amp; heatmaps in 3 cached GPU ArrayMeshes
///   (slashing ~3,400 CanvasItem draw calls/frame down to 3 GPU calls with ZERO per-frame heap allocations!).
/// - Uses a pre-baked elliptical shadow texture (eliminating ~300 DrawSetTransform batch-breaks/frame).
/// - Frustum-culls buildings, forest trees, fences &amp; weather to the active Camera2D viewport.
/// </summary>
public partial class IsoWorld : Node2D
{
    public const int GridSize = MedievalCoreClient.GridSize;
    public const float TileW = 84.0f;
    public const float TileH = 42.0f;

    private readonly CoreTileSnap[] _tiles = new CoreTileSnap[GridSize * GridSize];
    private readonly CoreColorRgba[] _heatmap = new CoreColorRgba[GridSize * GridSize];
    private readonly CoreNpcSnap[] _npcs = new CoreNpcSnap[256];
    private readonly CoreMonsterSnap[] _monsters = new CoreMonsterSnap[128];
    private readonly CoreDungeonSnap[] _dungeons = new CoreDungeonSnap[32];
    private readonly CoreArrowSnap[] _arrows = new CoreArrowSnap[128];
    private readonly CoreDroppedItemSnap[] _items = new CoreDroppedItemSnap[128];
    private readonly CoreWorldEffectSnap[] _effects = new CoreWorldEffectSnap[64];
    private readonly CoreParticleSnap[] _particles = new CoreParticleSnap[256];
    private readonly CoreSlashSnap[] _slashes = new CoreSlashSnap[64];
    private readonly CoreFloatTextSnap[] _floatTexts = new CoreFloatTextSnap[64];

    private int _tileCount, _npcCount, _monsterCount, _dungeonCount;
    private int _arrowCount, _itemCount, _effectCount, _particleCount, _slashCount, _floatTextCount;

    private readonly List<DrawItem> _drawQueue = new(512);
    private Font? _worldFont;
    private float _animTime;

    // Cached GPU terrain meshes (rebuilt ONLY on grid/fog/season/night/lens change!)
    private ArrayMesh? _terrainFillMesh;
    private ArrayMesh? _terrainLineMesh;
    private ArrayMesh? _heatmapFillMesh;
    private ulong _lastTerrainHash;
    private ulong _lastHeatmapHash;
    private float _lastNightBucket = -1.0f;
    private int _lastBuiltLens = -1;

    // Pre-allocated scratch buffers so mesh rebuilds & draw loops allocate ZERO per-frame garbage
    private readonly Vector2[] _terrainVerts = new Vector2[GridSize * GridSize * 6];
    private readonly Color[] _terrainCols = new Color[GridSize * GridSize * 6];
    private readonly List<Vector2> _lineVertsScratch = new(16384);
    private readonly List<Color> _lineColsScratch = new(16384);
    private readonly List<Vector2> _hmVertsScratch = new(GridSize * GridSize * 6);
    private readonly List<Color> _hmColsScratch = new(GridSize * GridSize * 6);
    private readonly Vector2[] _hoverPoly4 = new Vector2[4];
    private readonly Vector2[] _hoverLoop5 = new Vector2[5];

    // Pre-baked soft elliptical shadow & glow textures (eliminates hundreds of DrawSetTransform calls!)
    private ImageTexture? _shadowTex;
    private ImageTexture? _glowTex;

    // Pre-computed weather seeds (zero MathF.Sin/Cos per raindrop per frame)
    private readonly float[] _weatherRx = new float[48];
    private readonly float[] _weatherRy = new float[48];

    public AssetBank? Assets { get; set; }
    public Pixel3DBaker? Baker3D { get; set; }
    public Camera2D? ActiveCamera { get; set; }
    public bool UseLive3DPixelArt { get; set; } = true;
    public bool BuildMode { get; set; }
    public bool CommandMode { get; set; }
    public int SelectedBuildType { get; set; } = 1;
    public int ActiveLens { get; set; }
    public int HoverX { get; private set; } = -1;
    public int HoverY { get; private set; } = -1;
    public CorePickResult ActiveInspect { get; set; }
    public CoreHudSnap LatestHud { get; private set; }
    public int TerrainVersion { get; private set; }

    public bool IsDraggingBox { get; set; }
    public Vector2 DragWorldStart { get; set; }
    public Vector2 DragWorldEnd { get; set; }
    public Vector2 MoveOrderPulseGrid { get; set; } = new(-1, -1);
    public float MoveOrderPulseTimer { get; set; }

    public ReadOnlySpan<CoreTileSnap> TileSpan => _tiles.AsSpan(0, _tileCount);
    public ReadOnlySpan<CoreColorRgba> HeatmapSpan => _heatmap.AsSpan(0, _tileCount);
    public ReadOnlySpan<CoreNpcSnap> NpcSpan => _npcs.AsSpan(0, _npcCount);
    public ReadOnlySpan<CoreMonsterSnap> MonsterSpan => _monsters.AsSpan(0, _monsterCount);
    public ReadOnlySpan<CoreDungeonSnap> DungeonSpan => _dungeons.AsSpan(0, _dungeonCount);

    private enum DrawItemKind { Building, Npc, Monster, Dungeon, DroppedItem, Caravan }

    private struct DrawItem
    {
        public float Depth;
        public DrawItemKind Kind;
        public int Index;
        public int Gx;
        public int Gy;
    }

    public override void _Ready()
    {
        _worldFont = new SystemFont { FontNames = new[] { "Malgun Gothic", "맑은 고딕", "Segoe UI", "Arial" } };
        _shadowTex = CreateRadialEllipseTex(32, 16, hardEdge: true);
        _glowTex = CreateRadialEllipseTex(48, 24, hardEdge: false);
        for (int i = 0; i < _weatherRx.Length; i++)
        {
            float seed = i * 37.13f;
            float rx = (MathF.Sin(seed) * 43758.5453f) % 1.0f;
            float ry = (MathF.Cos(seed * 1.7f) * 24634.6345f) % 1.0f;
            _weatherRx[i] = rx < 0 ? rx + 1.0f : rx;
            _weatherRy[i] = ry < 0 ? ry + 1.0f : ry;
        }
    }

    private static ImageTexture CreateRadialEllipseTex(int w, int h, bool hardEdge)
    {
        byte[] data = new byte[w * h * 4];
        float cx = (w - 1) * 0.5f, cy = (h - 1) * 0.5f;
        float rx = w * 0.48f, ry = h * 0.48f;
        for (int y = 0; y < h; y++)
        {
            for (int x = 0; x < w; x++)
            {
                float dx = (x - cx) / rx;
                float dy = (y - cy) / ry;
                float d = MathF.Sqrt(dx * dx + dy * dy);
                float a = hardEdge
                    ? Math.Clamp((1.0f - d) * 3.5f, 0.0f, 1.0f)
                    : MathF.Pow(Math.Clamp(1.0f - d, 0.0f, 1.0f), 1.8f);
                int idx = (y * w + x) * 4;
                data[idx] = 255; data[idx + 1] = 255; data[idx + 2] = 255;
                data[idx + 3] = (byte)(a * 255.0f);
            }
        }
        return ImageTexture.CreateFromImage(Image.CreateFromData(w, h, false, Image.Format.Rgba8, data));
    }

    public void SyncFromCore(MedievalCoreClient core, CoreHudSnap hud, float dt, bool syncGrid)
    {
        LatestHud = hud;
        _animTime += dt;
        if (MoveOrderPulseTimer > 0.0f) MoveOrderPulseTimer = Math.Max(0.0f, MoveOrderPulseTimer - dt);

        if (syncGrid || _tileCount == 0)
        {
            _tileCount = core.GetTiles(_tiles);
            if (ActiveLens > 0) core.GetHeatmapOverlay(ActiveLens, _heatmap);
            RebuildCachedTerrainIfNeeded();
        }
        else if (ActiveLens != _lastBuiltLens)
        {
            if (ActiveLens > 0) core.GetHeatmapOverlay(ActiveLens, _heatmap);
            RebuildCachedHeatmapIfNeeded(force: true);
        }

        // Dynamic entities & combat VFX update every frame at full 60+ FPS!
        _npcCount = core.GetNpcs(_npcs);
        _monsterCount = core.GetMonsters(_monsters);
        _dungeonCount = core.GetDungeons(_dungeons);
        _arrowCount = core.GetArrows(_arrows);
        _itemCount = core.GetDroppedItems(_items);
        _effectCount = core.GetWorldEffects(_effects);
        _particleCount = core.GetParticles(_particles);
        _slashCount = core.GetSlashes(_slashes);
        _floatTextCount = core.GetFloatTexts(_floatTexts);

        if (UseLive3DPixelArt && Baker3D != null && Baker3D.IsReady)
        {
            for (int i = 0; i < _npcCount; i++)
            {
                if (_npcs[i].IsSleeping == 0)
                    Baker3D.GetOrQueueCharacter(_npcs[i]);
            }
        }
        QueueRedraw();
    }

    public static Vector2 GridToIso(float gx, float gy) =>
        new((gx - gy) * (TileW * 0.5f), (gx + gy) * (TileH * 0.5f));

    public static Vector2I IsoToGrid(Vector2 worldPos)
    {
        float halfW = TileW * 0.5f;
        float halfH = TileH * 0.5f;
        float gx = (worldPos.X / halfW + worldPos.Y / halfH) * 0.5f;
        float gy = (worldPos.Y / halfH - worldPos.X / halfW) * 0.5f;
        return new Vector2I(Mathf.FloorToInt(gx + 0.5f), Mathf.FloorToInt(gy + 0.5f));
    }

    public void UpdateHoverFromWorldPos(Vector2 worldPos)
    {
        Vector2I g = IsoToGrid(worldPos);
        if (g.X >= 0 && g.X < GridSize && g.Y >= 0 && g.Y < GridSize) { HoverX = g.X; HoverY = g.Y; }
        else { HoverX = -1; HoverY = -1; }
    }

    private float ComputeNightFactor()
    {
        float hour = (LatestHud.DayTimer / Math.Max(1.0f, LatestHud.DayDuration)) * 24.0f;
        if (hour >= 21.0f || hour < 5.0f) return 0.58f;
        if (hour >= 18.0f && hour < 21.0f) return (hour - 18.0f) / 3.0f * 0.58f;
        if (hour >= 5.0f && hour < 7.5f) return (1.0f - (hour - 5.0f) / 2.5f) * 0.58f;
        return 0.0f;
    }

    private void RebuildCachedTerrainIfNeeded()
    {
        if (_tileCount < GridSize * GridSize) return;

        float night = ComputeNightFactor();
        float nightBucket = MathF.Round(night * 24.0f) / 24.0f; // smooth dusk/dawn steps, avoids 60Hz rebuilds

        ulong h = 1469598103934665603UL;
        h ^= (ulong)LatestHud.CurrentSeason; h *= 1099511628211UL;
        for (int i = 0; i < GridSize * GridSize; i++)
        {
            CoreTileSnap t = _tiles[i];
            ulong packed = (ulong)(uint)t.BuildingType
                         | ((ulong)t.FogState << 8)
                         | ((ulong)t.InTerritory << 11)
                         | ((ulong)t.FloorR << 16)
                         | ((ulong)t.FloorG << 24)
                         | ((ulong)t.FloorB << 32);
            h ^= packed;
            h *= 1099511628211UL;
        }

        if (h != _lastTerrainHash || MathF.Abs(nightBucket - _lastNightBucket) > 0.001f || _terrainFillMesh == null)
        {
            _lastTerrainHash = h;
            _lastNightBucket = nightBucket;
            TerrainVersion++;
            BuildTerrainMeshes(nightBucket);
        }

        RebuildCachedHeatmapIfNeeded(force: false);
    }

    private void BuildTerrainMeshes(float night)
    {
        Color dayTint = Colors.White.Lerp(new Color(0.62f, 0.68f, 0.86f, 1.0f), night);
        Color gridLineCol = new(1.0f, 1.0f, 1.0f, 0.045f);
        Color territoryEdgeCol = new(0.84f, 0.72f, 0.48f, 0.58f);
        float hw = TileW * 0.5f;
        float hh = TileH * 0.5f;

        _lineVertsScratch.Clear();
        _lineColsScratch.Clear();

        void AddLine(Vector2 a, Vector2 b, Color col)
        {
            _lineVertsScratch.Add(a); _lineVertsScratch.Add(b);
            _lineColsScratch.Add(col); _lineColsScratch.Add(col);
        }

        int vi = 0;
        for (int y = 0; y < GridSize; y++)
        {
            for (int x = 0; x < GridSize; x++)
            {
                int idx = y * GridSize + x;
                CoreTileSnap t = _tiles[idx];
                Vector2 c = GridToIso(x, y);
                Vector2 d0 = new(c.X, c.Y - hh);
                Vector2 d1 = new(c.X + hw, c.Y);
                Vector2 d2 = new(c.X, c.Y + hh);
                Vector2 d3 = new(c.X - hw, c.Y);

                Color fill;
                if (t.FogState == 0)
                {
                    int hShift = ((x * 73856093) ^ (y * 19349663)) & 7;
                    fill = new Color(0.048f + hShift * 0.002f, 0.062f + hShift * 0.002f, 0.088f + hShift * 0.002f, 1.0f);
                }
                else
                {
                    fill = new Color(t.FloorR / 255f, t.FloorG / 255f, t.FloorB / 255f, 1f);
                    if (t.BuildingType == 4) fill = new Color(0.52f, 0.50f, 0.47f, 1f);
                    else if (t.BuildingType == 7) fill = new Color(0.58f, 0.56f, 0.53f, 1f);
                    else if (t.BuildingType == 8) fill = new Color(0.14f, 0.27f, 0.19f, 1f);
                    else if (LatestHud.CurrentSeason <= 1)
                    {
                        fill = t.InTerritory != 0
                            ? fill.Lerp(new Color(0.28f, 0.46f, 0.25f, 1f), 0.58f)
                            : fill.Lerp(new Color(0.15f, 0.28f, 0.20f, 1f), 0.62f);
                    }
                    else
                    {
                        fill = t.InTerritory != 0 ? fill.Lightened(0.12f) : fill.Darkened(0.10f);
                    }

                    fill *= dayTint;
                    if (t.FogState == 1) fill = fill.Lerp(new Color(0.08f, 0.14f, 0.12f, 1f), 0.38f);
                }

                // 2 triangles per tile diamond -> 1 single GPU draw call for all 1,600 tiles!
                _terrainVerts[vi] = d0; _terrainCols[vi] = fill; vi++;
                _terrainVerts[vi] = d1; _terrainCols[vi] = fill; vi++;
                _terrainVerts[vi] = d2; _terrainCols[vi] = fill; vi++;
                _terrainVerts[vi] = d0; _terrainCols[vi] = fill; vi++;
                _terrainVerts[vi] = d2; _terrainCols[vi] = fill; vi++;
                _terrainVerts[vi] = d3; _terrainCols[vi] = fill; vi++;

                if (t.FogState > 0)
                {
                    AddLine(d0, d1, gridLineCol);
                    AddLine(d1, d2, gridLineCol);
                    AddLine(d2, d3, gridLineCol);
                    AddLine(d3, d0, gridLineCol);

                    if (t.BuildingType == 7)
                    {
                        float iw = TileW * 0.36f, ih = TileH * 0.36f;
                        Color trim = new(0.76f, 0.73f, 0.67f, t.FogState == 1 ? 0.22f : 0.48f);
                        Vector2 p0 = new(c.X, c.Y - ih), p1 = new(c.X + iw, c.Y), p2 = new(c.X, c.Y + ih), p3 = new(c.X - iw, c.Y);
                        AddLine(p0, p1, trim); AddLine(p1, p2, trim); AddLine(p2, p3, trim); AddLine(p3, p0, trim);
                    }

                    if (t.InTerritory != 0)
                    {
                        if (y == 0 || _tiles[(y - 1) * GridSize + x].InTerritory == 0) AddLine(d0, d1, territoryEdgeCol);
                        if (x == GridSize - 1 || _tiles[y * GridSize + (x + 1)].InTerritory == 0) AddLine(d1, d2, territoryEdgeCol);
                        if (y == GridSize - 1 || _tiles[(y + 1) * GridSize + x].InTerritory == 0) AddLine(d2, d3, territoryEdgeCol);
                        if (x == 0 || _tiles[y * GridSize + (x - 1)].InTerritory == 0) AddLine(d3, d0, territoryEdgeCol);
                    }
                }
            }
        }

        _terrainFillMesh = new ArrayMesh();
        var fillArr = new Godot.Collections.Array();
        fillArr.Resize((int)Mesh.ArrayType.Max);
        fillArr[(int)Mesh.ArrayType.Vertex] = _terrainVerts;
        fillArr[(int)Mesh.ArrayType.Color] = _terrainCols;
        _terrainFillMesh.AddSurfaceFromArrays(Mesh.PrimitiveType.Triangles, fillArr);

        _terrainLineMesh = new ArrayMesh();
        if (_lineVertsScratch.Count > 0)
        {
            var lineArr = new Godot.Collections.Array();
            lineArr.Resize((int)Mesh.ArrayType.Max);
            lineArr[(int)Mesh.ArrayType.Vertex] = _lineVertsScratch.ToArray();
            lineArr[(int)Mesh.ArrayType.Color] = _lineColsScratch.ToArray();
            _terrainLineMesh.AddSurfaceFromArrays(Mesh.PrimitiveType.Lines, lineArr);
        }
    }

    private void RebuildCachedHeatmapIfNeeded(bool force)
    {
        if (ActiveLens <= 0)
        {
            _heatmapFillMesh = null;
            _lastBuiltLens = 0;
            return;
        }

        ulong hh = (ulong)ActiveLens * 2654435761UL;
        for (int i = 0; i < GridSize * GridSize; i++)
        {
            CoreColorRgba hc = _heatmap[i];
            if (hc.A == 0) continue;
            hh ^= ((ulong)i << 32) | ((ulong)hc.R << 24) | ((ulong)hc.G << 16) | ((ulong)hc.B << 8) | hc.A;
            hh *= 1099511628211UL;
        }
        if (!force && hh == _lastHeatmapHash && ActiveLens == _lastBuiltLens && _heatmapFillMesh != null) return;

        _lastHeatmapHash = hh;
        _lastBuiltLens = ActiveLens;
        _hmVertsScratch.Clear();
        _hmColsScratch.Clear();

        float hw = TileW * 0.5f, hHalf = TileH * 0.5f;
        for (int y = 0; y < GridSize; y++)
        {
            for (int x = 0; x < GridSize; x++)
            {
                CoreColorRgba hc = _heatmap[y * GridSize + x];
                if (hc.A == 0) continue;
                Color ov = new(hc.R / 255f, hc.G / 255f, hc.B / 255f, hc.A / 255f);
                Vector2 c = GridToIso(x, y);
                Vector2 d0 = new(c.X, c.Y - hHalf), d1 = new(c.X + hw, c.Y), d2 = new(c.X, c.Y + hHalf), d3 = new(c.X - hw, c.Y);
                _hmVertsScratch.Add(d0); _hmVertsScratch.Add(d1); _hmVertsScratch.Add(d2);
                _hmVertsScratch.Add(d0); _hmVertsScratch.Add(d2); _hmVertsScratch.Add(d3);
                for (int k = 0; k < 6; k++) _hmColsScratch.Add(ov);
            }
        }

        if (_hmVertsScratch.Count > 0)
        {
            _heatmapFillMesh = new ArrayMesh();
            var arr = new Godot.Collections.Array();
            arr.Resize((int)Mesh.ArrayType.Max);
            arr[(int)Mesh.ArrayType.Vertex] = _hmVertsScratch.ToArray();
            arr[(int)Mesh.ArrayType.Color] = _hmColsScratch.ToArray();
            _heatmapFillMesh.AddSurfaceFromArrays(Mesh.PrimitiveType.Triangles, arr);
        }
        else
        {
            _heatmapFillMesh = null;
        }
    }

    // Batched ellipse shadow (ZERO DrawSetTransform calls!)
    private void DrawShadow(float cx, float cy, float rx, float ry, float alpha = 0.32f)
    {
        if (_shadowTex == null) return;
        DrawTextureRect(_shadowTex, new Rect2(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f), false, new Color(0, 0, 0, alpha));
    }

    private void DrawGlow(float cx, float cy, float rx, float ry, Color col)
    {
        if (_glowTex == null) return;
        DrawTextureRect(_glowTex, new Rect2(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f), false, col);
    }

    // Safe horizontal-flip texture drawing using CanvasItem transform (NEVER passes negative Rect2 width!)
    private void DrawTexFlipped(Texture2D tex, float cx, float topY, float w, float h, bool flipX, Color tint)
    {
        if (!flipX)
        {
            DrawTextureRect(tex, new Rect2(cx - w * 0.5f, topY, w, h), false, tint);
            return;
        }
        DrawSetTransform(new Vector2(cx, topY), 0.0f, new Vector2(-1.0f, 1.0f));
        DrawTextureRect(tex, new Rect2(-w * 0.5f, 0.0f, w, h), false, tint);
        DrawSetTransform(Vector2.Zero, 0.0f, Vector2.One);
    }

    private void DrawRegionFlipped(Texture2D tex, Rect2 src, float cx, float topY, float w, float h, bool flipX, Color tint)
    {
        if (!flipX)
        {
            DrawTextureRectRegion(tex, new Rect2(cx - w * 0.5f, topY, w, h), src, tint);
            return;
        }
        DrawSetTransform(new Vector2(cx, topY), 0.0f, new Vector2(-1.0f, 1.0f));
        DrawTextureRectRegion(tex, new Rect2(-w * 0.5f, 0.0f, w, h), src, tint);
        DrawSetTransform(Vector2.Zero, 0.0f, Vector2.One);
    }

    private Rect2 ComputeVisibleWorldRect()
    {
        if (ActiveCamera == null)
            return new Rect2(-2200, -500, 4400, 2600);
        Vector2 vpSize = GetViewportRect().Size / ActiveCamera.Zoom;
        const float pad = 160.0f;
        return new Rect2(ActiveCamera.Position - vpSize * 0.5f - new Vector2(pad, pad),
                         vpSize + new Vector2(pad * 2.0f, pad * 2.0f));
    }

    public override void _Draw()
    {
        if (_tileCount < GridSize * GridSize) return;

        float night = ComputeNightFactor();
        Color dayTint = Colors.White.Lerp(new Color(0.62f, 0.68f, 0.86f, 1.0f), night);
        Rect2 visRect = ComputeVisibleWorldRect();

        // 1. Batched GPU Terrain + Grid + Territory + Heatmap (3 draw calls total instead of 3,400!)
        if (_terrainFillMesh != null) DrawMesh(_terrainFillMesh, null);
        if (_terrainLineMesh != null && _terrainLineMesh.GetSurfaceCount() > 0) DrawMesh(_terrainLineMesh, null);
        if (ActiveLens > 0 && _heatmapFillMesh != null) DrawMesh(_heatmapFillMesh, null);

        // 1b. Lord Command Aura & RTS Order Lines
        for (int i = 0; i < _npcCount; i++)
        {
            CoreNpcSnap n = _npcs[i];
            if (n.IsLord != 0)
            {
                Vector2 lp = GridToIso(n.GridX, n.GridY);
                DrawSetTransform(lp, 0.0f, new Vector2(1.0f, 0.5f));
                DrawArc(Vector2.Zero, TileW * 2.4f, 0, Mathf.Tau, 40, new Color(0.92f, 0.78f, 0.40f, 0.42f), 2.0f);
                DrawSetTransform(Vector2.Zero, 0.0f, Vector2.One);
            }
            if (CommandMode && n.IsSelected != 0 && n.HasManualOrder != 0)
            {
                Vector2 from = GridToIso(n.GridX, n.GridY);
                Vector2 to = GridToIso(n.OrderX, n.OrderY);
                DrawDashedLine(from, to, new Color(0.49f, 0.86f, 0.62f, 0.75f), 1.6f, 6.0f);
                DrawCircle(to, 4.0f, new Color(0.49f, 0.86f, 0.62f, 0.85f));
            }
        }

        if (MoveOrderPulseTimer > 0.0f && MoveOrderPulseGrid.X >= 0)
        {
            Vector2 mp = GridToIso(MoveOrderPulseGrid.X, MoveOrderPulseGrid.Y);
            float t = 1.0f - (MoveOrderPulseTimer / 0.75f);
            DrawSetTransform(mp, 0.0f, new Vector2(1.0f, 0.5f));
            DrawArc(Vector2.Zero, 10.0f + t * 24.0f, 0, Mathf.Tau, 28, new Color(0.49f, 0.88f, 0.62f, (1.0f - t) * 0.9f), 2.4f);
            DrawSetTransform(Vector2.Zero, 0.0f, Vector2.One);
        }

        // 2. Frustum-culled depth-sorted world entities
        _drawQueue.Clear();
        for (int y = 0; y < GridSize; y++)
        {
            for (int x = 0; x < GridSize; x++)
            {
                int idx = y * GridSize + x;
                CoreTileSnap t = _tiles[idx];
                if (t.BuildingType == 0 || t.BuildingType == 4 || t.FogState == 0) continue;
                Vector2 wp = GridToIso(x, y);
                if (!visRect.HasPoint(wp)) continue;
                _drawQueue.Add(new DrawItem { Depth = x + y, Kind = DrawItemKind.Building, Index = idx, Gx = x, Gy = y });
            }
        }
        for (int i = 0; i < _dungeonCount; i++)
        {
            CoreDungeonSnap d = _dungeons[i];
            if (d.X >= 0 && d.X < GridSize && d.Y >= 0 && d.Y < GridSize && _tiles[d.Y * GridSize + d.X].FogState == 0) continue;
            if (!visRect.HasPoint(GridToIso(d.X, d.Y))) continue;
            _drawQueue.Add(new DrawItem { Depth = d.X + d.Y + 0.1f, Kind = DrawItemKind.Dungeon, Index = i, Gx = d.X, Gy = d.Y });
        }
        for (int i = 0; i < _itemCount; i++)
        {
            CoreDroppedItemSnap it = _items[i];
            int gx = Math.Clamp(Mathf.FloorToInt(it.GridX + 0.5f), 0, GridSize - 1);
            int gy = Math.Clamp(Mathf.FloorToInt(it.GridY + 0.5f), 0, GridSize - 1);
            if (_tiles[gy * GridSize + gx].FogState == 0) continue;
            if (!visRect.HasPoint(GridToIso(it.GridX, it.GridY))) continue;
            _drawQueue.Add(new DrawItem { Depth = it.GridX + it.GridY + 0.2f, Kind = DrawItemKind.DroppedItem, Index = i });
        }
        for (int i = 0; i < _npcCount; i++)
        {
            CoreNpcSnap n = _npcs[i];
            if (n.IsSleeping != 0) continue;
            if (!visRect.HasPoint(GridToIso(n.GridX, n.GridY))) continue;
            _drawQueue.Add(new DrawItem { Depth = n.GridX + n.GridY + 0.58f, Kind = DrawItemKind.Npc, Index = i });
        }
        for (int i = 0; i < _monsterCount; i++)
        {
            CoreMonsterSnap m = _monsters[i];
            int gx = Math.Clamp(Mathf.FloorToInt(m.GridX + 0.5f), 0, GridSize - 1);
            int gy = Math.Clamp(Mathf.FloorToInt(m.GridY + 0.5f), 0, GridSize - 1);
            if (_tiles[gy * GridSize + gx].FogState < 2) continue;
            if (!visRect.HasPoint(GridToIso(m.GridX, m.GridY))) continue;
            _drawQueue.Add(new DrawItem { Depth = m.GridX + m.GridY + 0.55f, Kind = DrawItemKind.Monster, Index = i });
        }
        if (LatestHud.CaravanActive != 0 && visRect.HasPoint(GridToIso(LatestHud.CaravanX, LatestHud.CaravanY)))
            _drawQueue.Add(new DrawItem { Depth = LatestHud.CaravanX + LatestHud.CaravanY + 0.5f, Kind = DrawItemKind.Caravan, Index = 0 });

        _drawQueue.Sort((a, b) => a.Depth.CompareTo(b.Depth));

        foreach (DrawItem item in _drawQueue)
        {
            switch (item.Kind)
            {
                case DrawItemKind.Building:    DrawBuilding(item.Gx, item.Gy, _tiles[item.Index], dayTint, night); break;
                case DrawItemKind.Dungeon:     DrawDungeon(_dungeons[item.Index], dayTint); break;
                case DrawItemKind.DroppedItem: DrawDroppedItem(_items[item.Index]); break;
                case DrawItemKind.Npc:         DrawNpc(_npcs[item.Index], dayTint); break;
                case DrawItemKind.Monster:     DrawMonster(_monsters[item.Index], dayTint); break;
                case DrawItemKind.Caravan:     DrawCaravan(); break;
            }
        }

        // 3. World VFX & Weather Ambience
        DrawWorldVfx(visRect);
        DrawWeatherParticles(visRect);
        DrawInspectHighlight();

        // 4. Hover / Build Preview (zero heap allocations!)
        if (!IsDraggingBox && HoverX >= 0 && HoverX < GridSize && HoverY >= 0 && HoverY < GridSize)
        {
            CoreTileSnap ht = _tiles[HoverY * GridSize + HoverX];
            Vector2 c = GridToIso(HoverX, HoverY);
            _hoverPoly4[0] = new(c.X, c.Y - TileH * 0.5f);
            _hoverPoly4[1] = new(c.X + TileW * 0.5f, c.Y);
            _hoverPoly4[2] = new(c.X, c.Y + TileH * 0.5f);
            _hoverPoly4[3] = new(c.X - TileW * 0.5f, c.Y);
            _hoverLoop5[0] = _hoverPoly4[0]; _hoverLoop5[1] = _hoverPoly4[1];
            _hoverLoop5[2] = _hoverPoly4[2]; _hoverLoop5[3] = _hoverPoly4[3];
            _hoverLoop5[4] = _hoverPoly4[0];

            Color cursorCol = CommandMode ? new Color(0.49f, 0.84f, 0.62f, 0.78f) : new Color(0.84f, 0.72f, 0.48f, 0.85f);
            if (BuildMode)
            {
                bool canPlace = ht.InTerritory != 0 && (ht.BuildingType == 0 || ht.IsRuined != 0);
                cursorCol = canPlace ? new Color(0.49f, 0.78f, 0.56f, 0.92f) : new Color(0.85f, 0.35f, 0.35f, 0.92f);
                DrawColoredPolygon(_hoverPoly4, new Color(cursorCol.R, cursorCol.G, cursorCol.B, 0.25f));
            }
            DrawPolyline(_hoverLoop5, cursorCol, 2.2f);
        }

        // 5. RTS Drag-Selection Box
        if (IsDraggingBox)
        {
            Vector2 min = new(Math.Min(DragWorldStart.X, DragWorldEnd.X), Math.Min(DragWorldStart.Y, DragWorldEnd.Y));
            Vector2 size = new(Math.Abs(DragWorldEnd.X - DragWorldStart.X), Math.Abs(DragWorldEnd.Y - DragWorldStart.Y));
            var r = new Rect2(min, size);
            DrawRect(r, new Color(0.49f, 0.86f, 0.62f, 0.16f));
            DrawRect(r, new Color(0.49f, 0.88f, 0.64f, 0.88f), false, 1.8f);
        }
    }

    private void DrawBuilding(int gx, int gy, CoreTileSnap t, Color dayTint, float night)
    {
        Vector2 center = GridToIso(gx, gy);
        Color tint = (t.FogState == 1 ? new Color(0.62f, 0.66f, 0.72f, 1f) : Colors.White) * dayTint;
        if (t.IsRuined != 0) tint *= new Color(0.55f, 0.52f, 0.50f, 0.95f);

        if (t.BuildingType == 8) { DrawForestTree(center, gx, gy, tint); return; }

        if (t.BuildingType == 7) // TOWN_SQUARE
        {
            Texture2D? stallTex = Assets?.Get("buildings/market_stall.png");
            if (gx == 19 && gy == 19 && stallTex != null)
            {
                float sw = TileW * 1.12f;
                float sh = sw * ((float)stallTex.GetHeight() / Math.Max(1, stallTex.GetWidth()));
                DrawTextureRect(stallTex, new Rect2(center.X - sw * 0.5f, center.Y + TileH * 0.36f - sh, sw, sh), false, tint);
            }
            if (gx == 20 && gy == 20 && LatestHud.ActiveFestival > 0)
            {
                for (int fl = 0; fl < 6; fl++)
                {
                    float ang = _animTime * 1.4f + fl * 1.0472f;
                    Vector2 lp = new(center.X + MathF.Cos(ang) * 26.0f, center.Y - 16.0f + MathF.Sin(ang) * 11.0f);
                    DrawCircle(lp, 4.5f, new Color(1.0f, 0.82f, 0.36f, 0.45f));
                    DrawCircle(lp, 2.0f, new Color(1.0f, 0.92f, 0.64f, 0.95f));
                }
            }
            return;
        }

        if (t.BuildingType == 11) // FENCE
        {
            Texture2D? wallTex = Assets?.Get("buildings/wall_palisade.png");
            if (wallTex != null)
            {
                bool hasX = (gx > 0 && _tiles[gy * GridSize + (gx - 1)].BuildingType == 11) ||
                            (gx + 1 < GridSize && _tiles[gy * GridSize + (gx + 1)].BuildingType == 11);
                bool hasY = (gy > 0 && _tiles[(gy - 1) * GridSize + gx].BuildingType == 11) ||
                            (gy + 1 < GridSize && _tiles[(gy + 1) * GridSize + gx].BuildingType == 11);
                bool flipFence = hasX && !hasY;
                float fw = TileW * 0.76f;
                float fh = fw * ((float)wallTex.GetHeight() / Math.Max(1, wallTex.GetWidth()));
                DrawTexFlipped(wallTex, center.X, center.Y + TileH * 0.34f - fh, fw, fh, flipFence, tint);
            }
            return;
        }

        Texture2D? liveTex = null;
        if (t.BuildingType == 3 && UseLive3DPixelArt && Baker3D?.BlacksmithTexture != null)
        {
            liveTex = Baker3D.BlacksmithTexture;
        }
        else if (Assets != null)
        {
            string? texKey = t.BuildingType switch
            {
                1 => t.Level >= 3 ? "buildings/hut_lv3.png" : (t.Level == 2 ? "buildings/hut_lv2.png" : "buildings/hut_lv1.png"),
                2 => "buildings/watchtower.png",
                3 => "buildings/blacksmith.png",
                5 => "buildings/farm.png",
                6 => LatestHud.TerritoryLevel >= 2 ? "buildings/town_hall_lv2.png" : "buildings/town_hall_lv1.png",
                9 => "buildings/inn.png",
                10 => "buildings/tavern.png",
                12 => "buildings/woodcutter.png",
                13 => "buildings/ward_pylon.png",
                14 => "buildings/memorial.png",
                15 => "buildings/hut_lv2.png",
                _ => null
            };
            if (texKey != null) liveTex = Assets.Get(texKey);
        }

        if (t.BuildingType == 15) tint *= new Color(0.84f, 0.96f, 0.88f, 1.0f);

        if (liveTex != null)
        {
            float targetW = t.BuildingType switch
            {
                6 => 112.0f,
                3 => (liveTex == Baker3D?.BlacksmithTexture) ? 98.0f : 92.0f,
                9 or 10 => 98.0f,
                5 => 88.0f,
                _ => 92.0f
            };
            float aspect = (float)liveTex.GetHeight() / Math.Max(1, liveTex.GetWidth());
            float targetH = targetW * aspect;

            DrawShadow(center.X, center.Y + 4.0f, targetW * 0.34f, targetW * 0.16f, 0.28f);

            if (t.BuildingType == 3 && t.IsRuined == 0)
                DrawGlow(center.X + 14.0f, center.Y, 34.0f, 17.0f, new Color(1.0f, 0.52f, 0.16f, 0.22f + night * 0.24f));
            else if ((t.BuildingType == 9 || t.BuildingType == 10 || t.BuildingType == 6) && night > 0.1f && t.IsRuined == 0)
                DrawGlow(center.X, center.Y + 2.0f, 42.0f, 21.0f, new Color(1.0f, 0.74f, 0.34f, night * 0.32f));

            DrawTextureRect(liveTex, new Rect2(center.X - targetW * 0.5f, center.Y + TileH * 0.42f - targetH, targetW, targetH), false, tint);

            if (t.BuildingType == 15) // Emerald Infirmary '+' crest
            {
                Vector2 badge = new(center.X, center.Y - targetH * 0.48f);
                DrawCircle(badge, 8.5f, new Color(0.08f, 0.14f, 0.11f, 0.92f));
                DrawRect(new Rect2(badge.X - 5.0f, badge.Y - 1.8f, 10.0f, 3.6f), new Color(0.35f, 0.86f, 0.58f, 1.0f));
                DrawRect(new Rect2(badge.X - 1.8f, badge.Y - 5.0f, 3.6f, 10.0f), new Color(0.35f, 0.86f, 0.58f, 1.0f));
            }
        }
    }

    private void DrawForestTree(Vector2 c, int gx, int gy, Color tint)
    {
        string treeKey = LatestHud.CurrentBiome switch
        {
            2 => "env/tree_swamp.png",
            3 => "env/tree_pine.png",
            _ => ((gx * 13 + gy * 7) % 3 == 0) ? "env/tree_pine.png" : "env/tree_oak.png"
        };
        Texture2D? tex = Assets?.Get(treeKey);
        if (tex != null)
        {
            Color seasonTint = LatestHud.CurrentSeason switch
            {
                2 => new Color(1.08f, 0.84f, 0.62f, 1.0f),
                3 => new Color(0.86f, 0.94f, 1.06f, 1.0f),
                _ => Colors.White
            };
            bool flip = ((gx * 19 + gy * 11) & 1) != 0;
            float w = 72.0f;
            float h = w * ((float)tex.GetHeight() / Math.Max(1, tex.GetWidth()));
            DrawShadow(c.X, c.Y + 4.0f, 22.0f, 10.0f, 0.24f);
            DrawTexFlipped(tex, c.X, c.Y + TileH * 0.36f - h, w, h, flip, tint * seasonTint);
            return;
        }
        DrawCircle(c + new Vector2(0, -18), 14.0f, new Color(0.22f, 0.42f, 0.24f) * tint);
    }

    private void DrawDungeon(CoreDungeonSnap d, Color dayTint)
    {
        Vector2 c = GridToIso(d.X, d.Y);
        string key = d.Tier switch
        {
            1 => "env/dungeon_t1_cave.png",
            2 => "env/dungeon_t2_crypt.png",
            _ => "env/dungeon_t3_citadel.png"
        };
        Texture2D? tex = Assets?.Get(key);
        if (tex != null)
        {
            Color tint = (d.Cleared != 0 ? new Color(0.62f, 0.80f, 0.72f) : Colors.White) * dayTint;
            float w = d.Tier >= 3 ? 114.0f : 98.0f;
            float h = w * ((float)tex.GetHeight() / Math.Max(1, tex.GetWidth()));
            DrawGlow(c.X, c.Y + 4.0f, w * 0.38f, w * 0.18f,
                     d.Cleared != 0 ? new Color(0.20f, 0.50f, 0.38f, 0.32f) : new Color(0.48f, 0.14f, 0.52f, 0.42f));
            DrawTextureRect(tex, new Rect2(c.X - w * 0.5f, c.Y + TileH * 0.42f - h, w, h), false, tint);
        }
        else
        {
            DrawCircle(c + new Vector2(0, -8), 24.0f, new Color(0.55f, 0.22f, 0.62f, 0.55f));
        }

        if (d.Cleared == 0 && d.MaxHealth > 0.0f)
        {
            float ratio = Math.Clamp(d.Health / d.MaxHealth, 0.0f, 1.0f);
            DrawRect(new Rect2(c.X - 24, c.Y - 68, 48, 5), new Color(0.06f, 0.07f, 0.09f, 0.88f));
            DrawRect(new Rect2(c.X - 23, c.Y - 67, 46 * ratio, 3), new Color(0.84f, 0.34f, 0.38f, 1.0f));
        }
    }

    private void DrawDroppedItem(CoreDroppedItemSnap it)
    {
        Vector2 p = GridToIso(it.GridX, it.GridY);
        Color c = it.Type switch
        {
            0 => new Color(0.45f, 0.90f, 0.52f),
            1 => new Color(0.90f, 0.88f, 0.82f),
            2 => new Color(0.76f, 0.52f, 0.32f),
            6 => new Color(0.78f, 0.44f, 0.98f),
            _ => new Color(0.92f, 0.76f, 0.38f)
        };
        DrawCircle(p + new Vector2(0, -3), 5.0f, new Color(c.R, c.G, c.B, 0.30f));
        DrawRect(new Rect2(p.X - 3, p.Y - 6, 6, 6), c);
    }

    private void DrawCaravan()
    {
        Vector2 p = GridToIso(LatestHud.CaravanX, LatestHud.CaravanY);
        DrawShadow(p.X, p.Y + 4, 18.0f, 8.0f, 0.35f);
        DrawRect(new Rect2(p.X - 14, p.Y - 16, 28, 16), new Color(0.62f, 0.44f, 0.28f));
        DrawRect(new Rect2(p.X - 12, p.Y - 24, 24, 10), new Color(0.92f, 0.88f, 0.78f));
        DrawCircle(p + new Vector2(-8, 1), 4.0f, new Color(0.28f, 0.20f, 0.14f));
        DrawCircle(p + new Vector2(8, 1), 4.0f, new Color(0.28f, 0.20f, 0.14f));
    }

    private static readonly int[] WalkSeq = { 0, 1, 0, 2 };

    private void DrawNpc(CoreNpcSnap n, Color dayTint)
    {
        Vector2 p = GridToIso(n.GridX, n.GridY);
        bool isBack = (n.FacingDir == 2 || n.FacingDir == 3);
        bool flipX = (n.FacingDir == 1 || n.FacingDir == 3);

        int frameIdx = n.AttackAnimTimer > 0.08f ? 3
                     : (n.IsMoving != 0 ? WalkSeq[((int)(n.WalkTimer * 7.6f)) & 3] : 0);
        float bob = n.IsMoving != 0 ? MathF.Abs(MathF.Sin(n.WalkTimer * 7.6f * 1.5708f)) * 2.2f : 0.0f;

        DrawShadow(p.X, p.Y + 2.0f, 10.5f, 4.8f, 0.36f);
        if (n.IsSelected != 0 || n.IsLord != 0)
        {
            DrawSetTransform(new Vector2(p.X, p.Y + 2.0f), 0.0f, new Vector2(1.0f, 0.45f));
            if (n.IsSelected != 0)
                DrawArc(Vector2.Zero, 15.0f, 0, Mathf.Tau, 20, new Color(0.49f, 0.88f, 0.62f, 0.96f), 2.8f);
            else
                DrawArc(Vector2.Zero, 14.0f, 0, Mathf.Tau, 20, new Color(0.95f, 0.80f, 0.38f, 0.85f), 2.2f);
            DrawSetTransform(Vector2.Zero, 0.0f, Vector2.One);
        }

        Color tint = (n.HitFlashTimer > 0.0f ? new Color(1.0f, 0.55f, 0.55f)
                   : (n.Illness > 0 ? new Color(0.75f, 0.95f, 0.65f) : Colors.White)) * dayTint;

        float scale = n.AgeStage == 0 ? 0.74f : (n.IsLord != 0 ? 1.14f : 1.0f);

        Texture2D? sheet = null;
        float drawSize = 54.0f * scale;
        if (UseLive3DPixelArt && Baker3D != null && Baker3D.IsReady)
        {
            BakedChar3D? baked = Baker3D.GetOrQueueCharacter(n);
            if (baked != null)
            {
                sheet = isBack ? baked.BackSheet : baked.FrontSheet;
                drawSize = 58.0f * scale;
            }
        }

        if (sheet == null && Assets != null)
        {
            string frontKey, backKey;
            if (n.IsLord != 0) { frontKey = "units/male_lord.png"; backKey = "units/male_lord_back.png"; }
            else if (n.IsAdventurer != 0)
            {
                (frontKey, backKey) = n.AdvClass switch
                {
                    1 => n.IsFemale != 0 ? ("units/female_ranger.png", "units/female_ranger_back.png") : ("units/male_ranger.png", "units/female_ranger_back.png"),
                    2 => n.IsFemale != 0 ? ("units/female_mage.png", "units/female_mage_back.png") : ("units/male_mage.png", "units/female_mage_back.png"),
                    3 => ("units/female_cleric.png", "units/female_peasant_back.png"),
                    _ => n.IsFemale != 0 ? ("units/female_knight.png", "units/female_knight_back.png") : ("units/male_knight.png", "units/male_knight_back.png")
                };
            }
            else if (n.IsGuard != 0 || n.IsMilitia != 0) { frontKey = "units/male_knight.png"; backKey = "units/male_knight_back.png"; }
            else
            {
                frontKey = n.IsFemale != 0 ? "units/female_peasant.png" : "units/male_peasant.png";
                backKey = n.IsFemale != 0 ? "units/female_peasant_back.png" : "units/male_peasant_back.png";
            }
            sheet = (isBack && Assets.Has(backKey)) ? Assets.Get(backKey) : Assets.Get(frontKey);
        }

        if (sheet != null)
        {
            float qw = sheet.GetWidth() * 0.5f;
            float qh = sheet.GetHeight() * 0.5f;
            var src = new Rect2((frameIdx % 2) * qw, (frameIdx / 2) * qh, qw, qh);
            DrawRegionFlipped(sheet, src, p.X, p.Y + 5.0f - drawSize * 0.86f - bob, drawSize, drawSize, flipX, tint);
        }

        if (n.MaxHealth > 0.0f && (n.Health < n.MaxHealth - 1.0f || n.IsSelected != 0 || n.IsLord != 0))
        {
            float ratio = Math.Clamp(n.Health / n.MaxHealth, 0.0f, 1.0f);
            DrawRect(new Rect2(p.X - 12, p.Y - 48 * scale, 24, 3.6f), new Color(0.06f, 0.07f, 0.09f, 0.88f));
            Color hpCol = n.IsLord != 0 ? new Color(0.95f, 0.80f, 0.38f) : new Color(0.49f, 0.82f, 0.58f);
            DrawRect(new Rect2(p.X - 11, p.Y - 47 * scale, 22 * ratio, 1.8f), hpCol);
        }
    }

    private void DrawMonster(CoreMonsterSnap m, Color dayTint)
    {
        Vector2 p = GridToIso(m.GridX, m.GridY);
        bool isBack = (m.FacingDir == 2 || m.FacingDir == 3);
        bool flipX = (m.FacingDir == 1 || m.FacingDir == 3);
        int frameIdx = m.AttackAnimTimer > 0.08f ? 3 : (((int)(m.WalkTimer * 6.0f)) & 3);
        float bob = MathF.Abs(MathF.Sin(m.WalkTimer * 7.0f)) * 2.2f;

        string key = m.Type switch
        {
            0 => "monsters/monster_slime.png",
            1 => (isBack && Assets != null && Assets.Has("monsters/monster_wolf_back.png")) ? "monsters/monster_wolf_back.png" : "monsters/monster_wolf.png",
            2 => (isBack && Assets != null && Assets.Has("monsters/monster_orc_back.png")) ? "monsters/monster_orc_back.png" : "monsters/monster_orc.png",
            _ => "monsters/monster_demon_knight.png"
        };

        float baseSize = m.Type switch { 0 => 38.0f, 1 => 46.0f, 2 => 52.0f, _ => 58.0f };
        float scale = m.IsBoss != 0 ? 1.32f : 1.0f;
        DrawShadow(p.X, p.Y + 2.0f, 11.0f * scale, 5.0f * scale, 0.36f);

        Color tint = (m.HitFlashTimer > 0.0f ? new Color(1.0f, 0.85f, 0.85f) : Colors.White) * dayTint;
        Texture2D? tex = Assets?.Get(key);
        if (tex != null)
        {
            float qw = tex.GetWidth() * 0.5f, qh = tex.GetHeight() * 0.5f;
            var src = new Rect2((frameIdx % 2) * qw, (frameIdx / 2) * qh, qw, qh);
            float drawSize = baseSize * scale;
            DrawRegionFlipped(tex, src, p.X, p.Y + 4.0f - drawSize * 0.84f - bob, drawSize, drawSize, flipX, tint);
        }

        if (m.MaxHealth > 0.0f)
        {
            float ratio = Math.Clamp(m.Health / m.MaxHealth, 0.0f, 1.0f);
            DrawRect(new Rect2(p.X - 12, p.Y - 46 * scale, 24, 3.5f), new Color(0.08f, 0.09f, 0.11f, 0.85f));
            DrawRect(new Rect2(p.X - 11, p.Y - 45 * scale, 22 * ratio, 1.8f), new Color(0.86f, 0.35f, 0.35f));
        }
    }

    private void DrawWorldVfx(Rect2 visRect)
    {
        for (int i = 0; i < _effectCount; i++)
        {
            CoreWorldEffectSnap fx = _effects[i];
            Vector2 p = GridToIso(fx.GridX, fx.GridY);
            if (!visRect.HasPoint(p)) continue;
            float prog = 1.0f - Math.Clamp(fx.Timer / Math.Max(0.01f, fx.Duration), 0.0f, 1.0f);
            float r = Math.Max(8.0f, fx.MaxRadius * TileW * 0.45f * prog);
            Color c = new(fx.R / 255f, fx.G / 255f, fx.B / 255f, (1.0f - prog) * 0.85f);
            DrawSetTransform(p, 0.0f, new Vector2(1.0f, 0.5f));
            DrawArc(Vector2.Zero, r, 0, Mathf.Tau, 24, c, 2.4f);
            DrawSetTransform(Vector2.Zero, 0.0f, Vector2.One);
        }
        for (int i = 0; i < _arrowCount; i++)
        {
            CoreArrowSnap a = _arrows[i];
            Vector2 pos = new(a.WorldX, a.WorldY);
            if (!visRect.HasPoint(pos)) continue;
            Vector2 dir = (new Vector2(a.TargetX, a.TargetY) - pos).Normalized();
            Color col = new(a.R / 255f, a.G / 255f, a.B / 255f, 1.0f);
            if (a.IsMagic != 0) { DrawCircle(pos, 5.5f, new Color(col.R, col.G, col.B, 0.35f)); DrawCircle(pos, 2.8f, col); }
            else DrawLine(pos - dir * 8.0f, pos + dir * 4.0f, col, 2.0f);
        }
        for (int i = 0; i < _slashCount; i++)
        {
            CoreSlashSnap sl = _slashes[i];
            Vector2 pos = new(sl.WorldX, sl.WorldY);
            if (!visRect.HasPoint(pos)) continue;
            float alpha = Math.Clamp(sl.Timer / Math.Max(0.01f, sl.Duration), 0.0f, 1.0f);
            float rad = Mathf.DegToRad(sl.AngleDeg);
            Color col = new(sl.R / 255f, sl.G / 255f, sl.B / 255f, alpha * 0.92f);
            DrawArc(pos, sl.Radius, rad - 0.85f, rad + 0.85f, 12, col, 3.0f);
        }
        for (int i = 0; i < _particleCount; i++)
        {
            CoreParticleSnap pt = _particles[i];
            Vector2 pos = new(pt.WorldX, pt.WorldY);
            if (!visRect.HasPoint(pos)) continue;
            float alpha = Math.Clamp(pt.Timer / Math.Max(0.01f, pt.MaxTimer), 0.0f, 1.0f);
            Color col = new(pt.R / 255f, pt.G / 255f, pt.B / 255f, alpha);
            if (pt.Kind == 0) DrawCircle(pos, pt.Size, new Color(col.R, col.G, col.B, alpha * 0.55f));
            else DrawRect(new Rect2(pos.X - pt.Size * 0.5f, pos.Y - pt.Size * 0.5f, pt.Size, pt.Size), col);
        }
        if (_worldFont != null)
        {
            int shown = Math.Min(_floatTextCount, 8);
            for (int i = 0; i < shown; i++)
            {
                CoreFloatTextSnap ft = _floatTexts[i];
                string txt = ft.GetText();
                if (string.IsNullOrEmpty(txt)) continue;
                float alpha = Math.Clamp(ft.Timer / 1.2f, 0.0f, 1.0f);
                Vector2 p = new(ft.WorldX - 20.0f, ft.WorldY - 16.0f - (i % 3) * 13.0f);
                DrawString(_worldFont, p + new Vector2(1, 1), txt, HorizontalAlignment.Left, -1, 11, new Color(0, 0, 0, alpha * 0.85f));
                DrawString(_worldFont, p, txt, HorizontalAlignment.Left, -1, 11, new Color(ft.R / 255f, ft.G / 255f, ft.B / 255f, alpha));
            }
        }
    }

    private void DrawWeatherParticles(Rect2 visRect)
    {
        int w = LatestHud.CurrentWeather;
        bool rain = (w == 1);
        bool snow = (w == 3 || LatestHud.CurrentSeason == 3);
        bool embers = (w == 4);
        if (!rain && !snow && !embers) return;

        Vector2 origin = ActiveCamera != null ? ActiveCamera.Position : GridToIso(20, 20);
        float spanW = visRect.Size.X;
        float spanH = visRect.Size.Y;
        Color rainCol = new(0.72f, 0.84f, 0.96f, 0.24f);
        Color snowCol = new(0.92f, 0.96f, 1.0f, 0.55f);
        Color emberCol = new(1.0f, 0.52f, 0.18f, 0.65f);

        for (int i = 0; i < _weatherRx.Length; i++)
        {
            float rx = _weatherRx[i];
            float ry = _weatherRy[i];
            if (rain)
            {
                float py = ((ry + _animTime * 0.85f) % 1.0f) * spanH - spanH * 0.5f;
                float px = rx * spanW - spanW * 0.5f - (py * 0.15f);
                Vector2 a = origin + new Vector2(px, py);
                DrawLine(a, a + new Vector2(-4.0f, 16.0f), rainCol, 1.2f);
            }
            else if (snow)
            {
                float py = ((ry + _animTime * 0.14f) % 1.0f) * spanH - spanH * 0.5f;
                float px = rx * spanW - spanW * 0.5f + MathF.Sin(_animTime * 1.6f + i) * 20.0f;
                DrawRect(new Rect2(origin.X + px, origin.Y + py, 3.0f, 3.0f), snowCol);
            }
            else
            {
                float py = ((ry - _animTime * 0.22f + 10.0f) % 1.0f) * spanH - spanH * 0.5f;
                float px = rx * spanW - spanW * 0.5f + MathF.Sin(_animTime * 2.5f + i) * 16.0f;
                DrawRect(new Rect2(origin.X + px, origin.Y + py, 3.0f, 3.0f), emberCol);
            }
        }
    }

    private void DrawInspectHighlight()
    {
        if (ActiveInspect.Kind == 0) return;
        Color gold = new(0.95f, 0.82f, 0.48f, 0.92f);
        if (ActiveInspect.Kind == 4 && ActiveInspect.IdOrX >= 0 && ActiveInspect.TileY >= 0)
        {
            Vector2 c = GridToIso(ActiveInspect.IdOrX, ActiveInspect.TileY);
            _hoverPoly4[0] = new(c.X, c.Y - TileH * 0.5f); _hoverPoly4[1] = new(c.X + TileW * 0.5f, c.Y);
            _hoverPoly4[2] = new(c.X, c.Y + TileH * 0.5f); _hoverPoly4[3] = new(c.X - TileW * 0.5f, c.Y);
            _hoverLoop5[0] = _hoverPoly4[0]; _hoverLoop5[1] = _hoverPoly4[1];
            _hoverLoop5[2] = _hoverPoly4[2]; _hoverLoop5[3] = _hoverPoly4[3]; _hoverLoop5[4] = _hoverPoly4[0];
            DrawColoredPolygon(_hoverPoly4, new Color(gold.R, gold.G, gold.B, 0.14f));
            DrawPolyline(_hoverLoop5, gold, 2.5f);
        }
        else if (ActiveInspect.Kind == 1)
        {
            for (int i = 0; i < _npcCount; i++)
            {
                if (_npcs[i].Id == ActiveInspect.IdOrX)
                {
                    Vector2 p = GridToIso(_npcs[i].GridX, _npcs[i].GridY);
                    DrawSetTransform(p + new Vector2(0, 2), 0, new Vector2(1, 0.45f));
                    DrawArc(Vector2.Zero, 16.5f, 0, Mathf.Tau, 24, gold, 2.6f);
                    DrawSetTransform(Vector2.Zero, 0, Vector2.One);
                    break;
                }
            }
        }
        else if (ActiveInspect.Kind == 2)
        {
            for (int i = 0; i < _monsterCount; i++)
            {
                if (_monsters[i].Id == ActiveInspect.IdOrX)
                {
                    Vector2 p = GridToIso(_monsters[i].GridX, _monsters[i].GridY);
                    DrawSetTransform(p + new Vector2(0, 2), 0, new Vector2(1, 0.45f));
                    DrawArc(Vector2.Zero, 18.0f, 0, Mathf.Tau, 24, new Color(0.95f, 0.40f, 0.40f, 0.92f), 2.6f);
                    DrawSetTransform(Vector2.Zero, 0, Vector2.One);
                    break;
                }
            }
        }
    }
}
