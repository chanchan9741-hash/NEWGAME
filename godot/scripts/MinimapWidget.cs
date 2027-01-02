using System;
using Godot;

namespace MedievalKeep;

/// <summary>
/// High-performance bottom-right square minimap card matching Medieval Keep v1.2:
/// renders the 40x40 terrain into a cached 40x40 ImageTexture (1 single GPU draw call instead of 1,600 DrawRects/frame!).
/// </summary>
public partial class MinimapWidget : PanelContainer
{
    private readonly MinimapCanvas _canvas;
    private readonly Label _lblTitle;
    private readonly Button _btnLensCycle;
    private readonly Button[] _lensBtns = new Button[4];

    public event Action<Vector2>? JumpRequested;
    public event Action<Vector2>? CommandMoveRequested;
    public event Action<int>? LensRequested;

    public MinimapWidget()
    {
        AddThemeStyleboxOverride("panel", UiTheme.MakePanelBox(UiTheme.ColPanel, UiTheme.ColBorder, radius: 6, padX: 8, padY: 7));
        MouseFilter = MouseFilterEnum.Stop;

        var vbox = new VBoxContainer();
        vbox.AddThemeConstantOverride("separation", 5);
        AddChild(vbox);

        var hdr = new HBoxContainer();
        hdr.AddThemeConstantOverride("separation", 4);
        _lblTitle = new Label { Text = "지도", SizeFlagsHorizontal = SizeFlags.ExpandFill };
        _lblTitle.AddThemeFontSizeOverride("font_size", 11);
        _lblTitle.AddThemeColorOverride("font_color", UiTheme.ColText);
        hdr.AddChild(_lblTitle);

        _btnLensCycle = new Button { Text = "[H] 기본", Flat = true };
        _btnLensCycle.AddThemeFontSizeOverride("font_size", 10);
        _btnLensCycle.AddThemeColorOverride("font_color", UiTheme.ColMuted);
        _btnLensCycle.AddThemeColorOverride("font_hover_color", UiTheme.ColGold);
        _btnLensCycle.Pressed += () => LensRequested?.Invoke(-1);
        hdr.AddChild(_btnLensCycle);
        vbox.AddChild(hdr);

        _canvas = new MinimapCanvas { CustomMinimumSize = new Vector2(180, 168), SizeFlagsVertical = SizeFlags.ExpandFill };
        _canvas.JumpRequested += p => JumpRequested?.Invoke(p);
        _canvas.CommandMoveRequested += p => CommandMoveRequested?.Invoke(p);
        vbox.AddChild(_canvas);

        var lensRow = new HBoxContainer();
        lensRow.AddThemeConstantOverride("separation", 3);
        for (int i = 0; i < 4; i++)
        {
            int lensId = i + 1;
            var b = new Button
            {
                ToggleMode = true,
                SizeFlagsHorizontal = SizeFlags.ExpandFill,
                CustomMinimumSize = new Vector2(0, 22)
            };
            b.AddThemeFontSizeOverride("font_size", 10);
            b.AddThemeStyleboxOverride("normal", UiTheme.MakeFlatButton(new Color(0.085f, 0.095f, 0.112f, 0.92f), UiTheme.ColBorder, false, false, 3, 2, 2));
            b.AddThemeStyleboxOverride("hover", UiTheme.MakeFlatButton(UiTheme.ColCardHover, new Color(1, 1, 1, 0.18f), false, false, 3, 2, 2));
            b.AddThemeStyleboxOverride("pressed", UiTheme.MakeFlatButton(UiTheme.ColCardActive, UiTheme.ColGold, goldBottomBar: true, false, 3, 2, 2));
            b.AddThemeColorOverride("font_color", UiTheme.ColMuted);
            b.AddThemeColorOverride("font_pressed_color", UiTheme.ColGold);
            b.Pressed += () => LensRequested?.Invoke(lensId);
            _lensBtns[i] = b;
            lensRow.AddChild(b);
        }
        vbox.AddChild(lensRow);
    }

    public void Bind(IsoWorld world, Camera2D camera) => _canvas.Bind(world, camera);

    public void RefreshState(bool ko, int activeLens, int exploredPct, bool fogEnabled)
    {
        _lblTitle.Text = fogEnabled
            ? (ko ? $"지도 {exploredPct}%" : $"Map {exploredPct}%")
            : (ko ? "지도" : "Map");

        string[] koNames = { "기본", "보온", "방어", "가문", "인력" };
        string[] enNames = { "Base", "Warm", "Def", "Rich", "Work" };
        int idx = Math.Clamp(activeLens, 0, 4);
        _btnLensCycle.Text = $"[H] {(ko ? koNames[idx] : enNames[idx])}";
        _btnLensCycle.AddThemeColorOverride("font_color", activeLens > 0 ? UiTheme.ColGold : UiTheme.ColMuted);

        for (int i = 0; i < 4; i++)
        {
            _lensBtns[i].Text = ko ? koNames[i + 1] : enNames[i + 1];
            _lensBtns[i].SetPressedNoSignal(activeLens == i + 1);
        }
    }

    public void RedrawMap(bool forceTerrainRebuild = false) => _canvas.RequestRedraw(forceTerrainRebuild);

    private partial class MinimapCanvas : Control
    {
        private const int GridSize = MedievalCoreClient.GridSize;
        private IsoWorld? _world;
        private Camera2D? _camera;
        private bool _dragging;

        private readonly byte[] _pixels = new byte[GridSize * GridSize * 4];
        private Image? _mapImg;
        private ImageTexture? _mapTex;
        private int _lastTerrainVersion = -1;
        private int _lastLens = -1;
        private int _minTx, _minTy, _maxTx = -1, _maxTy = -1;
        private readonly Vector2[] _camLoop = new Vector2[5];

        public event Action<Vector2>? JumpRequested;
        public event Action<Vector2>? CommandMoveRequested;

        public void Bind(IsoWorld world, Camera2D camera)
        {
            _world = world;
            _camera = camera;
            MouseFilter = MouseFilterEnum.Stop;
        }

        public void RequestRedraw(bool forceTerrainRebuild)
        {
            if (_world == null) return;
            if (forceTerrainRebuild || _mapTex == null || _world.TerrainVersion != _lastTerrainVersion || _world.ActiveLens != _lastLens)
            {
                RebuildMapTexture();
            }
            QueueRedraw();
        }

        private void RebuildMapTexture()
        {
            if (_world == null) return;
            ReadOnlySpan<CoreTileSnap> tiles = _world.TileSpan;
            if (tiles.Length < GridSize * GridSize) return;
            ReadOnlySpan<CoreColorRgba> hm = _world.HeatmapSpan;
            bool hasHeatmap = _world.ActiveLens > 0 && hm.Length >= GridSize * GridSize;

            _lastTerrainVersion = _world.TerrainVersion;
            _lastLens = _world.ActiveLens;
            _minTx = GridSize; _minTy = GridSize; _maxTx = -1; _maxTy = -1;

            for (int y = 0; y < GridSize; y++)
            {
                for (int x = 0; x < GridSize; x++)
                {
                    int idx = y * GridSize + x;
                    int p = idx * 4;
                    CoreTileSnap t = tiles[idx];
                    if (t.InTerritory != 0)
                    {
                        if (x < _minTx) _minTx = x; if (y < _minTy) _minTy = y;
                        if (x > _maxTx) _maxTx = x; if (y > _maxTy) _maxTy = y;
                    }
                    if (t.FogState == 0)
                    {
                        _pixels[p] = 9; _pixels[p + 1] = 11; _pixels[p + 2] = 13; _pixels[p + 3] = 255;
                        continue;
                    }

                    byte r = 28, g = 41, b = 33;
                    if (t.InTerritory != 0) { r = 44; g = 64; b = 46; }
                    if (t.BuildingType == 4 || t.BuildingType == 7) { r = 118; g = 115; b = 107; }
                    else if (t.BuildingType == 8) { r = 23; g = 51; b = 31; }
                    else if (t.BuildingType == 6) { r = 235; g = 199; b = 107; }
                    else if (t.BuildingType == 15) { r = 92; g = 214; b = 143; }
                    else if (t.BuildingType == 2 || t.BuildingType == 13) { r = 115; g = 184; b = 245; }
                    else if (t.BuildingType == 11) { r = 143; g = 115; b = 76; }
                    else if (t.BuildingType != 0) { r = 204; g = 173; b = 117; }

                    if (hasHeatmap && hm[idx].A > 15)
                    {
                        r = (byte)((r * 35 + hm[idx].R * 65) / 100);
                        g = (byte)((g * 35 + hm[idx].G * 65) / 100);
                        b = (byte)((b * 35 + hm[idx].B * 65) / 100);
                    }
                    if (t.FogState == 1)
                    {
                        r = (byte)(r * 54 / 100);
                        g = (byte)(g * 54 / 100);
                        b = (byte)(b * 54 / 100);
                    }
                    _pixels[p] = r; _pixels[p + 1] = g; _pixels[p + 2] = b; _pixels[p + 3] = 255;
                }
            }

            if (_mapImg == null || _mapTex == null)
            {
                _mapImg = Image.CreateFromData(GridSize, GridSize, false, Image.Format.Rgba8, _pixels);
                _mapTex = ImageTexture.CreateFromImage(_mapImg);
            }
            else
            {
                _mapImg.SetData(GridSize, GridSize, false, Image.Format.Rgba8, _pixels);
                _mapTex.Update(_mapImg);
            }
        }

        private Rect2 GetMapRect()
        {
            float side = Math.Min(Size.X, Size.Y) - 4.0f;
            return new Rect2((Size.X - side) * 0.5f, (Size.Y - side) * 0.5f, side, side);
        }

        private Vector2 GridToLocal(float gx, float gy)
        {
            Rect2 r = GetMapRect();
            return new Vector2(r.Position.X + (gx / GridSize) * r.Size.X, r.Position.Y + (gy / GridSize) * r.Size.Y);
        }

        private Vector2 LocalToGrid(Vector2 pos)
        {
            Rect2 r = GetMapRect();
            float gx = (pos.X - r.Position.X) / Math.Max(1.0f, r.Size.X) * GridSize;
            float gy = (pos.Y - r.Position.Y) / Math.Max(1.0f, r.Size.Y) * GridSize;
            return new Vector2(Math.Clamp(gx, 0.0f, GridSize - 1.0f), Math.Clamp(gy, 0.0f, GridSize - 1.0f));
        }

        public override void _GuiInput(InputEvent @event)
        {
            if (@event is InputEventMouseButton mb)
            {
                if (mb.ButtonIndex == MouseButton.Left)
                {
                    _dragging = mb.Pressed;
                    if (mb.Pressed) { JumpRequested?.Invoke(LocalToGrid(mb.Position)); AcceptEvent(); }
                }
                else if (mb.ButtonIndex == MouseButton.Right && mb.Pressed)
                {
                    CommandMoveRequested?.Invoke(LocalToGrid(mb.Position));
                    AcceptEvent();
                }
            }
            else if (@event is InputEventMouseMotion mm && _dragging)
            {
                JumpRequested?.Invoke(LocalToGrid(mm.Position));
                AcceptEvent();
            }
        }

        public override void _Draw()
        {
            if (_world == null || _mapTex == null) return;
            ReadOnlySpan<CoreTileSnap> tiles = _world.TileSpan;
            if (tiles.Length < GridSize * GridSize) return;

            Rect2 mr = GetMapRect();
            float cellW = mr.Size.X / GridSize;
            float cellH = mr.Size.Y / GridSize;

            // 1 SINGLE GPU draw call for all 1,600 minimap tiles!
            DrawTextureRect(_mapTex, mr, false);

            // Gold territory rectangle
            if (_maxTx >= _minTx && _maxTy >= _minTy)
            {
                var tr = new Rect2(mr.Position.X + _minTx * cellW, mr.Position.Y + _minTy * cellH,
                                   (_maxTx - _minTx + 1) * cellW, (_maxTy - _minTy + 1) * cellH);
                DrawRect(tr, new Color(0.84f, 0.72f, 0.48f, 0.75f), false, 1.2f);
            }

            // Dungeons
            foreach (CoreDungeonSnap d in _world.DungeonSpan)
            {
                if (d.X < 0 || d.X >= GridSize || d.Y < 0 || d.Y >= GridSize) continue;
                if (tiles[d.Y * GridSize + d.X].FogState == 0) continue;
                Vector2 p = GridToLocal(d.X + 0.5f, d.Y + 0.5f);
                DrawRect(new Rect2(p.X - 2.4f, p.Y - 2.4f, 4.8f, 4.8f),
                         d.Cleared != 0 ? UiTheme.ColGood : new Color(0.90f, 0.28f, 0.68f));
            }

            // Monsters
            foreach (CoreMonsterSnap m in _world.MonsterSpan)
            {
                int gx = Math.Clamp(Mathf.FloorToInt(m.GridX + 0.5f), 0, GridSize - 1);
                int gy = Math.Clamp(Mathf.FloorToInt(m.GridY + 0.5f), 0, GridSize - 1);
                if (tiles[gy * GridSize + gx].FogState < 2) continue;
                Vector2 mp = GridToLocal(m.GridX, m.GridY);
                float sz = m.IsBoss != 0 ? 4.4f : 2.8f;
                DrawRect(new Rect2(mp.X - sz * 0.5f, mp.Y - sz * 0.5f, sz, sz), new Color(0.94f, 0.34f, 0.34f));
            }

            // NPCs
            foreach (CoreNpcSnap n in _world.NpcSpan)
            {
                if (n.IsSleeping != 0) continue;
                Color c = n.IsLord != 0 ? new Color(1.0f, 0.86f, 0.36f)
                        : (n.IsSelected != 0 ? new Color(0.36f, 0.96f, 0.64f)
                        : (n.IsAdventurer != 0 ? new Color(0.68f, 0.52f, 0.95f)
                        : (n.IsMilitia != 0 || n.IsGuard != 0 ? new Color(0.42f, 0.76f, 0.98f)
                        : new Color(0.92f, 0.90f, 0.84f))));
                Vector2 np = GridToLocal(n.GridX, n.GridY);
                float sz = (n.IsLord != 0 || n.IsSelected != 0) ? 4.0f : 2.4f;
                DrawRect(new Rect2(np.X - sz * 0.5f, np.Y - sz * 0.5f, sz, sz), c);
            }

            if (_world.LatestHud.CaravanActive != 0)
            {
                Vector2 cp = GridToLocal(_world.LatestHud.CaravanX, _world.LatestHud.CaravanY);
                DrawRect(new Rect2(cp.X - 2.4f, cp.Y - 2.4f, 4.8f, 4.8f), UiTheme.ColGold);
            }

            // Camera viewport frame (zero heap allocation!)
            if (_camera != null)
            {
                Vector2 vpSize = GetViewportRect().Size / _camera.Zoom;
                Vector2 wTL = _camera.Position - vpSize * 0.5f;
                Vector2 wBR = _camera.Position + vpSize * 0.5f;
                Vector2 wTR = new(wBR.X, wTL.Y);
                Vector2 wBL = new(wTL.X, wBR.Y);

                Vector2 ClampP(Vector2 p) => new(Math.Clamp(p.X, mr.Position.X + 1, mr.End.X - 1),
                                                 Math.Clamp(p.Y, mr.Position.Y + 1, mr.End.Y - 1));
                _camLoop[0] = ClampP(GridToLocal(IsoToGridFloat(wTL).X, IsoToGridFloat(wTL).Y));
                _camLoop[1] = ClampP(GridToLocal(IsoToGridFloat(wTR).X, IsoToGridFloat(wTR).Y));
                _camLoop[2] = ClampP(GridToLocal(IsoToGridFloat(wBR).X, IsoToGridFloat(wBR).Y));
                _camLoop[3] = ClampP(GridToLocal(IsoToGridFloat(wBL).X, IsoToGridFloat(wBL).Y));
                _camLoop[4] = _camLoop[0];
                DrawPolyline(_camLoop, new Color(0.96f, 0.94f, 0.86f, 0.72f), 1.2f);
            }

            DrawRect(mr, new Color(1, 1, 1, 0.10f), false, 1.0f);
        }

        private static Vector2 IsoToGridFloat(Vector2 worldPos)
        {
            float halfW = IsoWorld.TileW * 0.5f;
            float halfH = IsoWorld.TileH * 0.5f;
            float gx = (worldPos.X / halfW + worldPos.Y / halfH) * 0.5f;
            float gy = (worldPos.Y / halfH - worldPos.X / halfW) * 0.5f;
            return new Vector2(gx, gy);
        }
    }
}
