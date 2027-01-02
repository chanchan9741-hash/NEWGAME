using System;
using System.Collections.Generic;
using System.IO;
using Godot;

namespace MedievalKeep;

public sealed class BakedChar3D
{
    public ImageTexture FrontSheet { get; init; } = null!; // 128x128 (2x2 of 64x64)
    public ImageTexture BackSheet { get; init; } = null!;  // 128x128 (2x2 of 64x64)
}

public struct CharLoadout3D
{
    public bool IsMale;
    public int HeadGear; // 0=none, 1=ponytail, 2=knight helm, 3=shortM, 4=hood
    public Color HairTint;
    public Color OutfitTint;
    public Color SkirtTint;
    public bool ClothOutfit;
    public int WeaponKind; // 0=none, 1=ironSword, 2=runeGreatsword, 3=crystalStaff, 4=longbow, 5=axe
    public bool HasShield;
    public bool HasEnhanceGlow;

    public ulong ComputeHash()
    {
        static ulong Mix(ulong h, ulong v) => h ^ (v + 0x9e3779b97f4a7c15UL + (h << 6) + (h >> 2));
        static ulong PackRgb(Color c) =>
            ((ulong)(byte)(c.R * 255) << 16) | ((ulong)(byte)(c.G * 255) << 8) | (byte)(c.B * 255);

        ulong h = 1469598103934665603UL;
        h = Mix(h, IsMale ? 1UL : 0UL);
        h = Mix(h, (ulong)HeadGear);
        h = Mix(h, PackRgb(HairTint));
        h = Mix(h, PackRgb(OutfitTint));
        h = Mix(h, PackRgb(SkirtTint));
        h = Mix(h, ClothOutfit ? 1UL : 0UL);
        h = Mix(h, (ulong)WeaponKind);
        h = Mix(h, HasShield ? 1UL : 0UL);
        h = Mix(h, HasEnhanceGlow ? 1UL : 0UL);
        return h;
    }
}

public partial class Pixel3DBaker : Node
{
    private sealed class PartMeshInfo
    {
        public Mesh Mesh = null!;
        public Transform3D LocalTransform;
        public List<(Color Albedo, bool Emissive)> Surfaces = new();
    }

    private sealed class PartAsset
    {
        public List<PartMeshInfo> Meshes = new();
        public bool Loaded => Meshes.Count > 0;
    }

    private sealed class RigParts
    {
        public PartAsset Pelvis = new(), Torso = new(), Head = new();
        public PartAsset ArmUL = new(), ArmUR = new(), ArmFL = new(), ArmFR = new(), HandL = new(), HandR = new();
        public PartAsset LegUL = new(), LegUR = new(), LegLL = new(), LegLR = new(), FootL = new(), FootR = new();
        public bool Loaded => Pelvis.Loaded && Torso.Loaded && Head.Loaded;
    }

    private struct PoseAngles
    {
        public float PelvisX, PelvisZ, PelvisRz, PelvisRy;
        public float TorsoRy, TorsoRz;
        public float HeadRy, HeadRz;
        public float ShLRx, ShLRy, ShLRz, ElLRy;
        public float ShRRx, ShRRy, ShRRz, ElRRy;
        public float HipLRx, HipLRy, KneeLRy, FootLRy;
        public float HipRRx, HipRRy, KneeRRy, FootRRy;
    }

    private Shader _celShader = null!;
    private readonly RigParts _female = new();
    private readonly RigParts _male = new();

    private PartAsset _hairPonytail = new();
    private PartAsset _hairShortM = new();
    private PartAsset _helmKnight = new();
    private PartAsset _helmHood = new();
    private PartAsset _wepIronSword = new();
    private PartAsset _wepRuneGreatsword = new();
    private PartAsset _wepCrystalStaff = new();
    private PartAsset _wepLongbow = new();
    private PartAsset _toolAxe = new();
    private PartAsset _shieldKite = new();
    private PartAsset _bldBlacksmith = new();

    // Offscreen SubViewports: 1 building viewport (144x144) + 8 character pose viewports (64x64)
    private SubViewport _bldViewport = null!;
    private Node3D _bldRoot = null!;
    private int _bldBakeWaitFrames = -1;

    private readonly SubViewport[] _charViewports = new SubViewport[8];
    private readonly Node3D[] _charRoots = new Node3D[8];
    private readonly Queue<(ulong Key, CharLoadout3D Loadout)> _pendingQueue = new();
    private readonly HashSet<ulong> _queuedKeys = new();
    private readonly Dictionary<ulong, BakedChar3D> _charCache = new();
    private bool _charBakeActive;
    private ulong _activeCharKey;
    private int _charBakeWaitFrames;

    public bool IsReady { get; private set; }
    public ImageTexture? BlacksmithTexture { get; private set; }
    public int CachedCharCount => _charCache.Count;
    public bool HasPendingBakes => _bldBakeWaitFrames >= 0 || _charBakeActive || _pendingQueue.Count > 0;

    public void Initialize(string workspaceRoot)
    {
        _celShader = GD.Load<Shader>("res://shaders/pixel_cel.gdshader");
        if (_celShader == null)
        {
            GD.PushError("[Pixel3DBaker] Failed to load res://shaders/pixel_cel.gdshader");
            return;
        }

        string modelsDir = Path.Combine(workspaceRoot, "assets", "models");
        if (!Directory.Exists(modelsDir))
        {
            GD.PushWarning($"[Pixel3DBaker] assets/models not found at {modelsDir}");
            return;
        }

        LoadRig(_female, modelsDir, "female");
        LoadRig(_male, modelsDir, "male");

        _hairPonytail      = LoadGlb(Path.Combine(modelsDir, "gear", "hair_ponytail.glb"));
        _hairShortM        = LoadGlb(Path.Combine(modelsDir, "gear", "hair_short_m.glb"));
        _helmKnight        = LoadGlb(Path.Combine(modelsDir, "gear", "helm_knight.glb"));
        _helmHood          = LoadGlb(Path.Combine(modelsDir, "gear", "helm_hood.glb"));
        _wepIronSword      = LoadGlb(Path.Combine(modelsDir, "gear", "wep_iron_sword.glb"));
        _wepRuneGreatsword = LoadGlb(Path.Combine(modelsDir, "gear", "wep_rune_greatsword.glb"));
        _wepCrystalStaff   = LoadGlb(Path.Combine(modelsDir, "gear", "wep_crystal_staff.glb"));
        _wepLongbow        = LoadGlb(Path.Combine(modelsDir, "gear", "wep_longbow.glb"));
        _toolAxe           = LoadGlb(Path.Combine(modelsDir, "gear", "tool_axe.glb"));
        _shieldKite        = LoadGlb(Path.Combine(modelsDir, "gear", "shield_kite.glb"));
        _bldBlacksmith     = LoadGlb(Path.Combine(modelsDir, "buildings", "blacksmith.glb"));

        SetupSubViewports();
        IsReady = _female.Loaded && _male.Loaded;

        if (_bldBlacksmith.Loaded)
        {
            StartBlacksmithBake();
        }
        GD.Print($"[Pixel3DBaker] Ready={IsReady} blacksmith3D={_bldBlacksmith.Loaded} female={_female.Loaded} male={_male.Loaded}");
    }

    private void SetupSubViewports()
    {
        // Building SubViewport (144x144)
        (_bldViewport, _bldRoot) = CreateIsoViewport("Bld3DVP", 144, new Vector3(0.0f, 0.62f, 0.0f), 2.08f, 14.0f);

        // 8 Character pose SubViewports (64x64 each: 0..3 Front, 4..7 Back)
        for (int i = 0; i < 8; i++)
        {
            (_charViewports[i], _charRoots[i]) = CreateIsoViewport($"Char3DVP_{i}", 64, new Vector3(0.0f, 0.78f, 0.0f), 2.15f, 12.0f);
        }
    }

    private (SubViewport, Node3D) CreateIsoViewport(string name, int size, Vector3 target, float orthoSize, float dist)
    {
        var vp = new SubViewport
        {
            Name = name,
            Size = new Vector2I(size, size),
            OwnWorld3D = true,
            TransparentBg = true,
            Msaa3D = Viewport.Msaa.Disabled,
            RenderTargetUpdateMode = SubViewport.UpdateMode.Disabled,
            RenderTargetClearMode = SubViewport.ClearMode.Always
        };

        var worldEnv = new WorldEnvironment
        {
            Environment = new Godot.Environment
            {
                BackgroundMode = Godot.Environment.BGMode.Color,
                BackgroundColor = new Color(0, 0, 0, 0),
                AmbientLightSource = Godot.Environment.AmbientSource.Disabled,
                TonemapMode = Godot.Environment.ToneMapper.Linear
            }
        };
        vp.AddChild(worldEnv);

        var cam = new Camera3D
        {
            Projection = Camera3D.ProjectionType.Orthogonal,
            Size = orthoSize,
            Near = 0.1f,
            Far = 50.0f,
            Current = true
        };
        vp.AddChild(cam);
        var root = new Node3D { Name = "SceneRoot" };
        vp.AddChild(root);
        AddChild(vp);
        Vector3 camPos = target + new Vector3(0.6123724f * dist, 0.5000000f * dist, 0.6123724f * dist);
        cam.LookAtFromPosition(camPos, target, Vector3.Up);
        return (vp, root);
    }

    private void StartBlacksmithBake()
    {
        ClearNodeChildren(_bldRoot);
        SpawnPart(_bldRoot, _bldBlacksmith, Transform3D.Identity, 0, Colors.White, 0, false);
        _bldViewport.RenderTargetUpdateMode = SubViewport.UpdateMode.Once;
        _bldBakeWaitFrames = 2;
    }

    public override void _Process(double delta)
    {
        if (!IsReady) return;

        // 1. Collect baked 3D Blacksmith building
        if (_bldBakeWaitFrames > 0)
        {
            _bldBakeWaitFrames--;
            if (_bldBakeWaitFrames == 0)
            {
                _bldBakeWaitFrames = -1;
                Image raw = _bldViewport.GetTexture().GetImage();
                if (raw != null && !raw.IsEmpty())
                {
                    Image outlined = ApplyPixelOutline(raw, 0.22f);
                    Image cropped = CropAlphaTight(outlined, 2);
                    BlacksmithTexture = ImageTexture.CreateFromImage(cropped);
                    GD.Print($"[Pixel3DBaker] Baked 3D->Dot Blacksmith ({cropped.GetWidth()}x{cropped.GetHeight()})");
                }
            }
        }

        // 2. Collect baked 8-pose 3D Character sheet
        if (_charBakeActive)
        {
            _charBakeWaitFrames--;
            if (_charBakeWaitFrames <= 0)
            {
                _charBakeActive = false;
                Image frontSheet = Image.CreateEmpty(128, 128, false, Image.Format.Rgba8);
                Image backSheet = Image.CreateEmpty(128, 128, false, Image.Format.Rgba8);

                int opaqueCount = 0;
                for (int f = 0; f < 4; f++)
                {
                    int ox = (f % 2) * 64;
                    int oy = (f / 2) * 64;
                    Image rawF = _charViewports[f].GetTexture().GetImage();
                    Image rawB = _charViewports[f + 4].GetTexture().GetImage();
                    if (rawF != null && !rawF.IsEmpty())
                    {
                        Image outF = ApplyPixelOutline(rawF, 0.24f);
                        if (f == 0) opaqueCount += CountOpaquePixels(outF);
                        frontSheet.BlitRect(outF, new Rect2I(0, 0, 64, 64), new Vector2I(ox, oy));
                    }
                    if (rawB != null && !rawB.IsEmpty())
                    {
                        Image outB = ApplyPixelOutline(rawB, 0.24f);
                        if (f == 0) opaqueCount += CountOpaquePixels(outB);
                        backSheet.BlitRect(outB, new Rect2I(0, 0, 64, 64), new Vector2I(ox, oy));
                    }
                }

                // Never cache a blank/corrupted viewport frame — keep 2D sprite fallback safe!
                if (opaqueCount > 40)
                {
                    _charCache[_activeCharKey] = new BakedChar3D
                    {
                        FrontSheet = ImageTexture.CreateFromImage(frontSheet),
                        BackSheet = ImageTexture.CreateFromImage(backSheet)
                    };
                }
                else
                {
                    GD.PushWarning($"[Pixel3DBaker] Skipped blank 3D bake for key={_activeCharKey} (opaque={opaqueCount})");
                }
                _queuedKeys.Remove(_activeCharKey);
            }
        }

        // 3. Kick off next pending character bake
        if (!_charBakeActive && _pendingQueue.Count > 0)
        {
            var (key, lo) = _pendingQueue.Dequeue();
            if (_charCache.ContainsKey(key))
            {
                _queuedKeys.Remove(key);
                return;
            }
            for (int f = 0; f < 4; f++)
            {
                ClearNodeChildren(_charRoots[f]);
                BuildCharacterPose(_charRoots[f], lo, f, 0.0f);
                _charViewports[f].RenderTargetUpdateMode = SubViewport.UpdateMode.Once;

                ClearNodeChildren(_charRoots[f + 4]);
                BuildCharacterPose(_charRoots[f + 4], lo, f, 90.0f);
                _charViewports[f + 4].RenderTargetUpdateMode = SubViewport.UpdateMode.Once;
            }
            _activeCharKey = key;
            _charBakeActive = true;
            _charBakeWaitFrames = 2;
        }
    }

    public BakedChar3D? GetOrQueueCharacter(CoreNpcSnap npc)
    {
        if (!IsReady) return null;
        CharLoadout3D lo = BuildLoadoutForNpc(npc);
        ulong key = lo.ComputeHash();
        if (_charCache.TryGetValue(key, out BakedChar3D? cached))
            return cached;

        if (_queuedKeys.Add(key))
            _pendingQueue.Enqueue((key, lo));
        return null;
    }

    public static CharLoadout3D BuildLoadoutForNpc(CoreNpcSnap npc)
    {
        Color[] hairPalette =
        {
            new(0.45f, 0.30f, 0.19f), new(0.24f, 0.19f, 0.17f),
            new(0.84f, 0.67f, 0.38f), new(0.68f, 0.33f, 0.20f),
            new(0.32f, 0.27f, 0.25f), new(0.75f, 0.60f, 0.36f)
        };
        Color[] clothPalette =
        {
            new(0.72f, 0.65f, 0.56f), new(0.55f, 0.66f, 0.56f),
            new(0.54f, 0.63f, 0.75f), new(0.77f, 0.61f, 0.49f),
            new(0.67f, 0.56f, 0.68f)
        };

        bool isMale = npc.IsFemale == 0;
        int hIdx = Math.Abs(npc.Id * 7 + npc.FamilyId * 3) % hairPalette.Length;
        int cIdx = Math.Abs(npc.FamilyId * 5 + npc.Id) % clothPalette.Length;

        var lo = new CharLoadout3D
        {
            IsMale = isMale,
            HairTint = npc.AgeStage == 3 ? new Color(0.84f, 0.85f, 0.88f) : hairPalette[hIdx],
            HeadGear = isMale ? 3 : 1
        };

        if (npc.IsLord != 0)
        {
            lo.OutfitTint = new Color(0.96f, 0.83f, 0.53f);
            lo.SkirtTint = new Color(0.75f, 0.30f, 0.30f);
            lo.ClothOutfit = false;
            lo.HairTint = new Color(0.32f, 0.28f, 0.35f);
            lo.WeaponKind = npc.WeaponTier >= 2 ? 2 : 1;
            lo.HasShield = true;
            lo.HasEnhanceGlow = true;
            return lo;
        }

        if (npc.IsAdventurer != 0)
        {
            lo.HasEnhanceGlow = npc.WeaponTier >= 2 || npc.EnhanceLevel >= 2 || npc.NamedTrait > 0;
            if (npc.AdvClass == 0) // Warrior
            {
                lo.OutfitTint = npc.Archetype == 1 ? new Color(0.96f, 0.89f, 0.70f) : Colors.White;
                lo.SkirtTint = npc.Archetype == 1 ? new Color(0.85f, 0.73f, 0.46f) : Colors.White;
                lo.ClothOutfit = false;
                lo.HeadGear = npc.ArmorTier >= 1 ? 2 : (isMale ? 3 : 1);
                lo.WeaponKind = (npc.WeaponTier >= 2 || npc.EnhanceLevel >= 2) ? 2 : 1;
                lo.HasShield = true;
            }
            else if (npc.AdvClass == 1) // Archer
            {
                lo.OutfitTint = new Color(0.54f, 0.78f, 0.57f);
                lo.SkirtTint = new Color(0.46f, 0.67f, 0.45f);
                lo.ClothOutfit = true;
                lo.HeadGear = 4;
                lo.WeaponKind = 4;
            }
            else if (npc.AdvClass == 2) // Mage
            {
                lo.OutfitTint = new Color(0.62f, 0.50f, 0.89f);
                lo.SkirtTint = new Color(0.53f, 0.42f, 0.83f);
                lo.ClothOutfit = true;
                lo.HairTint = (hIdx % 2 == 0) ? new Color(0.68f, 0.44f, 0.91f) : new Color(0.85f, 0.89f, 0.94f);
                lo.WeaponKind = 3;
            }
            else // Cleric
            {
                lo.OutfitTint = new Color(0.95f, 0.89f, 0.73f);
                lo.SkirtTint = new Color(0.89f, 0.81f, 0.60f);
                lo.ClothOutfit = true;
                lo.WeaponKind = 3;
            }
            return lo;
        }

        if (npc.IsGuard != 0 || npc.IsMilitia != 0)
        {
            lo.OutfitTint = npc.IsGuard != 0 ? new Color(0.86f, 0.90f, 0.96f) : new Color(0.77f, 0.82f, 0.88f);
            lo.SkirtTint = npc.IsGuard != 0 ? new Color(0.49f, 0.64f, 0.83f) : new Color(0.66f, 0.72f, 0.80f);
            lo.ClothOutfit = npc.ArmorTier < 1;
            lo.HeadGear = (npc.ArmorTier >= 1 || npc.IsGuard != 0) ? 2 : (isMale ? 3 : 1);
            lo.WeaponKind = npc.WeaponTier >= 2 ? 2 : 1;
            lo.HasShield = true;
            lo.HasEnhanceGlow = npc.WeaponTier >= 2;
            return lo;
        }

        lo.ClothOutfit = true;
        if (npc.WorkplaceType == 3) // Blacksmith artisan
        {
            lo.OutfitTint = new Color(0.82f, 0.60f, 0.44f);
            lo.SkirtTint = new Color(0.66f, 0.49f, 0.38f);
            lo.WeaponKind = 5;
        }
        else if (npc.WorkplaceType == 2) // Woodcutter
        {
            lo.OutfitTint = new Color(0.60f, 0.70f, 0.50f);
            lo.SkirtTint = new Color(0.48f, 0.41f, 0.33f);
            lo.WeaponKind = 5;
        }
        else
        {
            lo.OutfitTint = clothPalette[cIdx];
            lo.SkirtTint = clothPalette[cIdx].Darkened(0.18f);
            lo.WeaponKind = 0;
        }
        return lo;
    }

    private void BuildCharacterPose(Node3D parent, CharLoadout3D lo, int poseIdx, float rootRotZDeg)
    {
        RigParts r = lo.IsMale ? _male : _female;
        if (!r.Loaded) return;

        float wSc = lo.IsMale ? 1.09f : 1.00f;
        float hSc = lo.IsMale ? 1.03f : 1.00f;
        PoseAngles pa = GetPoseAngles(poseIdx, hSc);

        Transform3D mRoot   = BlenderLocalToGodot(0, 0, 0, 0, 0, rootRotZDeg);
        Transform3D mPelvis = mRoot * BlenderLocalToGodot(pa.PelvisX, 0, pa.PelvisZ, 0, pa.PelvisRy, pa.PelvisRz);
        Transform3D mTorso  = mPelvis * BlenderLocalToGodot(0, 0, 0.05f * hSc, 0, pa.TorsoRy, pa.TorsoRz);
        Transform3D mNeck   = mTorso * BlenderLocalToGodot(0, 0, 0.37f * hSc, 0, 0, 0);
        Transform3D mHead   = mNeck * BlenderLocalToGodot(0, 0, 0.265f * hSc, 0, pa.HeadRy, pa.HeadRz);

        float shY = 0.225f * wSc, shZ = 0.305f * hSc;
        Transform3D mShL   = mTorso * BlenderLocalToGodot(0, shY, shZ, pa.ShLRx, pa.ShLRy, pa.ShLRz);
        Transform3D mElL   = mShL * BlenderLocalToGodot(0, 0, -0.21f * hSc, 0, pa.ElLRy, 0);
        Transform3D mHandL = mElL * BlenderLocalToGodot(0, 0, -0.21f * hSc, 0, 0, 0);

        Transform3D mShR   = mTorso * BlenderLocalToGodot(0, -shY, shZ, pa.ShRRx, pa.ShRRy, pa.ShRRz);
        Transform3D mElR   = mShR * BlenderLocalToGodot(0, 0, -0.21f * hSc, 0, pa.ElRRy, 0);
        Transform3D mHandR = mElR * BlenderLocalToGodot(0, 0, -0.21f * hSc, 0, 0, 0);

        float hipY = 0.095f * wSc;
        Transform3D mHipL  = mPelvis * BlenderLocalToGodot(0, hipY, -0.04f, pa.HipLRx, pa.HipLRy, 0);
        Transform3D mKneeL = mHipL * BlenderLocalToGodot(0, 0, -0.24f * hSc, 0, pa.KneeLRy, 0);
        Transform3D mFootL = mKneeL * BlenderLocalToGodot(0, 0, -0.25f * hSc, 0, pa.FootLRy, 0);

        Transform3D mHipR  = mPelvis * BlenderLocalToGodot(0, -hipY, -0.04f, pa.HipRRx, pa.HipRRy, 0);
        Transform3D mKneeR = mHipR * BlenderLocalToGodot(0, 0, -0.24f * hSc, 0, pa.KneeRRy, 0);
        Transform3D mFootR = mKneeR * BlenderLocalToGodot(0, 0, -0.25f * hSc, 0, pa.FootRRy, 0);

        int bodySpec = lo.ClothOutfit ? -1 : 0;
        SpawnPart(parent, r.Pelvis, mPelvis, 3, lo.SkirtTint, bodySpec, false);
        SpawnPart(parent, r.Torso,  mTorso,  2, lo.OutfitTint, bodySpec, false);
        SpawnPart(parent, r.Head,   mHead,   0, Colors.White, -1, false);
        SpawnPart(parent, r.ArmUL,  mShL,    2, lo.OutfitTint, bodySpec, false);
        SpawnPart(parent, r.ArmFL,  mElL,    2, lo.OutfitTint, bodySpec, false);
        SpawnPart(parent, r.HandL,  mHandL,  0, Colors.White, bodySpec, false);
        SpawnPart(parent, r.ArmUR,  mShR,    2, lo.OutfitTint, bodySpec, false);
        SpawnPart(parent, r.ArmFR,  mElR,    2, lo.OutfitTint, bodySpec, false);
        SpawnPart(parent, r.HandR,  mHandR,  0, Colors.White, bodySpec, false);
        SpawnPart(parent, r.LegUL,  mHipL,   3, lo.SkirtTint, bodySpec, false);
        SpawnPart(parent, r.LegLL,  mKneeL,  0, Colors.White, bodySpec, false);
        SpawnPart(parent, r.FootL,  mFootL,  0, Colors.White, bodySpec, false);
        SpawnPart(parent, r.LegUR,  mHipR,   3, lo.SkirtTint, bodySpec, false);
        SpawnPart(parent, r.LegLR,  mKneeR,  0, Colors.White, bodySpec, false);
        SpawnPart(parent, r.FootR,  mFootR,  0, Colors.White, bodySpec, false);

        if (lo.HeadGear == 1 && _hairPonytail.Loaded)      SpawnPart(parent, _hairPonytail, mHead, 1, lo.HairTint, 1, false);
        else if (lo.HeadGear == 2 && _helmKnight.Loaded)   SpawnPart(parent, _helmKnight,   mHead, 0, Colors.White, 1, false);
        else if (lo.HeadGear == 3 && _hairShortM.Loaded)   SpawnPart(parent, _hairShortM,   mHead, 1, lo.HairTint, 1, false);
        else if (lo.HeadGear == 4 && _helmHood.Loaded)     SpawnPart(parent, _helmHood,     mHead, 0, Colors.White, -1, false);

        PartAsset? wep = lo.WeaponKind switch
        {
            1 => _wepIronSword,
            2 => _wepRuneGreatsword,
            3 => _wepCrystalStaff,
            4 => _wepLongbow,
            5 => _toolAxe,
            _ => null
        };
        if (wep != null && wep.Loaded)
        {
            float armPitch = pa.ShLRy + pa.ElLRy;
            float targetWorldPitch = lo.WeaponKind switch
            {
                3 => poseIdx == 3 ? 42.0f : 16.0f,
                4 => poseIdx == 3 ? 8.0f : 14.0f,
                5 => poseIdx == 3 ? 64.0f : 32.0f,
                _ => poseIdx == 3 ? 72.0f : 38.0f
            };
            float offZ = lo.WeaponKind switch { 3 => -0.14f, 4 => 0.0f, 5 => -0.04f, _ => -0.02f };
            float localPitch = targetWorldPitch - armPitch;
            Transform3D mWep = mHandL * BlenderLocalToGodot(0.05f, 0.03f, offZ, 0, localPitch, 0);
            SpawnPart(parent, wep, mWep, 0, Colors.White, 1, lo.HasEnhanceGlow);
        }

        if (lo.HasShield && _shieldKite.Loaded)
        {
            Transform3D mShd = mElR * BlenderLocalToGodot(0.07f, -0.085f, -0.10f, 0, 4.0f, -32.0f);
            SpawnPart(parent, _shieldKite, mShd, 0, Colors.White, 1, false);
        }
    }

    private void SpawnPart(Node3D parent, PartAsset part, Transform3D worldXf,
                           int tintMode, Color tintCol, int specMode, bool forceGlow)
    {
        foreach (PartMeshInfo info in part.Meshes)
        {
            var mi = new MeshInstance3D
            {
                Mesh = info.Mesh,
                Transform = worldXf * info.LocalTransform
            };
            for (int s = 0; s < info.Surfaces.Count; s++)
            {
                var (albedo, isEm) = info.Surfaces[s];
                Color matTint = Colors.White;

                if (tintMode == 1)
                {
                    float maxC = MathF.Max(albedo.R, MathF.Max(albedo.G, albedo.B));
                    float minC = MathF.Min(albedo.R, MathF.Min(albedo.G, albedo.B));
                    if (maxC > 0.65f && (maxC - minC) < 0.14f) matTint = tintCol;
                }
                else if (tintMode == 2 && (tintCol.R < 0.99f || tintCol.G < 0.99f || tintCol.B < 0.99f))
                {
                    bool isWarmSkinOrBelt = (albedo.R - albedo.B) > 0.16f;
                    if (!isWarmSkinOrBelt) matTint = tintCol;
                }
                else if (tintMode == 3)
                {
                    matTint = tintCol;
                }

                if (forceGlow && isEm)
                    matTint = new Color(1.16f, 1.16f, 1.16f);

                float specFlag = 0.0f;
                if (specMode > 0) specFlag = 1.0f;
                else if (specMode == 0 && (albedo.R - albedo.B) < 0.12f && albedo.B > 0.35f) specFlag = 1.0f;

                var sm = new ShaderMaterial { Shader = _celShader };
                sm.SetShaderParameter("base_color", new Vector4(albedo.R, albedo.G, albedo.B, 1.0f));
                sm.SetShaderParameter("mat_tint", new Vector3(matTint.R, matTint.G, matTint.B));
                sm.SetShaderParameter("is_emissive", isEm ? 1.0f : 0.0f);
                sm.SetShaderParameter("spec_boost", specFlag);
                mi.SetSurfaceOverrideMaterial(s, sm);
            }
            parent.AddChild(mi);
        }
    }

    private static Transform3D BlenderLocalToGodot(float txB, float tyB, float tzB, float rxDeg, float ryDeg, float rzDeg)
    {
        Basis b = new Basis(Vector3.Up, Mathf.DegToRad(rzDeg))
                * new Basis(Vector3.Back, Mathf.DegToRad(-ryDeg))
                * new Basis(Vector3.Right, Mathf.DegToRad(rxDeg));
        return new Transform3D(b, new Vector3(txB, tzB, -tyB));
    }

    private static PoseAngles GetPoseAngles(int poseIdx, float hSc)
    {
        PoseAngles p = default;
        p.PelvisZ = 0.56f * hSc;
        if (poseIdx == 0)
        {
            p.TorsoRy = 2; p.TorsoRz = -6; p.HeadRz = -4;
            p.ShLRx = 14; p.ShLRy = -4; p.ElLRy = -14;
            p.ShRRx = -14; p.ShRRy = -4; p.ElRRy = -14;
            p.HipLRx = 4; p.HipLRy = -6; p.KneeLRy = 6;
            p.HipRRx = -4; p.HipRRy = 6; p.KneeRRy = 6;
        }
        else if (poseIdx == 1)
        {
            p.PelvisZ = 0.545f * hSc; p.PelvisRz = -8;
            p.TorsoRy = 6; p.TorsoRz = 10; p.HeadRy = -3; p.HeadRz = -8;
            p.HipLRx = 3; p.HipLRy = -28; p.KneeLRy = 12; p.FootLRy = 8;
            p.HipRRx = -3; p.HipRRy = 24; p.KneeRRy = 22; p.FootRRy = 10;
            p.ShRRx = -16; p.ShRRy = -24; p.ElRRy = -18;
            p.ShLRx = 22; p.ShLRy = 16; p.ElLRy = -14;
        }
        else if (poseIdx == 2)
        {
            p.PelvisZ = 0.545f * hSc; p.PelvisRz = 8;
            p.TorsoRy = 6; p.TorsoRz = -12; p.HeadRy = -3; p.HeadRz = 4;
            p.HipRRx = -3; p.HipRRy = -28; p.KneeRRy = 12; p.FootRRy = 8;
            p.HipLRx = 3; p.HipLRy = 24; p.KneeLRy = 22; p.FootLRy = 10;
            p.ShLRx = 18; p.ShLRy = -28; p.ElLRy = -20;
            p.ShRRx = -18; p.ShRRy = 20; p.ElRRy = -16;
        }
        else
        {
            p.PelvisX = 0.02f; p.PelvisZ = 0.505f * hSc; p.PelvisRy = 4; p.PelvisRz = 10;
            p.TorsoRy = 14; p.TorsoRz = -20; p.HeadRy = -8; p.HeadRz = 10;
            p.HipLRx = 5; p.HipLRy = -34; p.KneeLRy = 22; p.FootLRy = 10;
            p.HipRRx = -5; p.HipRRy = 32; p.KneeRRy = 10; p.FootRRy = -8;
            p.ShLRx = 24; p.ShLRy = -68; p.ShLRz = -8; p.ElLRy = -12;
            p.ShRRx = -24; p.ShRRy = 34; p.ShRRz = 8; p.ElRRy = -36;
        }
        return p;
    }

    private void LoadRig(RigParts r, string modelsDir, string prefix)
    {
        string P(string seg) => Path.Combine(modelsDir, "chars", $"{prefix}_{seg}.glb");
        r.Pelvis = LoadGlb(P("pelvis")); r.Torso = LoadGlb(P("torso")); r.Head = LoadGlb(P("head"));
        r.ArmUL = LoadGlb(P("arm_u_l")); r.ArmUR = LoadGlb(P("arm_u_r"));
        r.ArmFL = LoadGlb(P("arm_f_l")); r.ArmFR = LoadGlb(P("arm_f_r"));
        r.HandL = LoadGlb(P("hand_l"));  r.HandR = LoadGlb(P("hand_r"));
        r.LegUL = LoadGlb(P("leg_u_l")); r.LegUR = LoadGlb(P("leg_u_r"));
        r.LegLL = LoadGlb(P("leg_l_l")); r.LegLR = LoadGlb(P("leg_l_r"));
        r.FootL = LoadGlb(P("foot_l"));  r.FootR = LoadGlb(P("foot_r"));
    }

    private static PartAsset LoadGlb(string filePath)
    {
        var asset = new PartAsset();
        if (!File.Exists(filePath)) return asset;

        var doc = new GltfDocument();
        var state = new GltfState();
        if (doc.AppendFromFile(filePath, state) != Error.Ok) return asset;
        Node? root = doc.GenerateScene(state);
        if (root == null) return asset;

        CollectMeshes(root, Transform3D.Identity, asset.Meshes);
        root.Free();
        return asset;
    }

    private static void CollectMeshes(Node node, Transform3D parentXf, List<PartMeshInfo> outList)
    {
        Transform3D curXf = node is Node3D n3 ? parentXf * n3.Transform : parentXf;
        if (node is MeshInstance3D mi && mi.Mesh != null)
        {
            var info = new PartMeshInfo { Mesh = mi.Mesh, LocalTransform = curXf };
            int surfCount = mi.Mesh.GetSurfaceCount();
            for (int s = 0; s < surfCount; s++)
            {
                Material? mat = mi.GetActiveMaterial(s) ?? mi.Mesh.SurfaceGetMaterial(s);
                Color albedo = Colors.White;
                bool emissive = false;
                if (mat is BaseMaterial3D bm)
                {
                    albedo = bm.AlbedoColor;
                    if (bm.EmissionEnabled && (bm.Emission.R > 0.04f || bm.Emission.G > 0.04f || bm.Emission.B > 0.04f))
                    {
                        emissive = true;
                        albedo = bm.Emission;
                    }
                }
                info.Surfaces.Add((albedo, emissive));
            }
            outList.Add(info);
        }
        foreach (Node ch in node.GetChildren())
            CollectMeshes(ch, curXf, outList);
    }

    private static void ClearNodeChildren(Node node)
    {
        foreach (Node ch in node.GetChildren())
        {
            node.RemoveChild(ch);
            ch.Free();
        }
    }

    // Ultra-fast raw RGBA8 byte[] pixel outline (zero C#->Godot GetPixel/SetPixel interop! <0.3ms vs ~150ms)
    private static Image ApplyPixelOutline(Image src, float creaseThresh)
    {
        if (src.GetFormat() != Image.Format.Rgba8)
            src.Convert(Image.Format.Rgba8);

        int w = src.GetWidth();
        int h = src.GetHeight();
        byte[] s = src.GetData();
        byte[] d = new byte[w * h * 4];

        const byte outR = 28, outG = 25, outB = 36;
        float threshSq = creaseThresh * creaseThresh * (255.0f * 255.0f);

        for (int y = 0; y < h; y++)
        {
            int rowOff = y * w;
            for (int x = 0; x < w; x++)
            {
                int i = (rowOff + x) * 4;
                if (s[i + 3] < 128)
                {
                    bool adj = (y > 0 && s[((y - 1) * w + x) * 4 + 3] > 128)
                            || (y + 1 < h && s[((y + 1) * w + x) * 4 + 3] > 128)
                            || (x > 0 && s[(rowOff + x - 1) * 4 + 3] > 128)
                            || (x + 1 < w && s[(rowOff + x + 1) * 4 + 3] > 128);
                    if (adj)
                    {
                        d[i] = outR; d[i + 1] = outG; d[i + 2] = outB; d[i + 3] = 255;
                    }
                    continue;
                }

                byte cr = s[i], cg = s[i + 1], cb = s[i + 2];
                float cLum = cr * 0.299f + cg * 0.587f + cb * 0.114f;
                bool brightEm = cLum > 214.0f && (cr > 216 || cb > 216);

                if (!brightEm && creaseThresh > 0.0f)
                {
                    bool crease = false;
                    if (x + 1 < w)
                    {
                        int ri = i + 4;
                        if (s[ri + 3] > 128)
                        {
                            float dr = cr - s[ri], dg = cg - s[ri + 1], db = cb - s[ri + 2];
                            if (dr * dr + dg * dg + db * db > threshSq)
                            {
                                float rLum = s[ri] * 0.299f + s[ri + 1] * 0.587f + s[ri + 2] * 0.114f;
                                if (cLum <= rLum + 5.0f) crease = true;
                            }
                        }
                    }
                    if (!crease && y + 1 < h)
                    {
                        int di = ((y + 1) * w + x) * 4;
                        if (s[di + 3] > 128)
                        {
                            float dr = cr - s[di], dg = cg - s[di + 1], db = cb - s[di + 2];
                            if (dr * dr + dg * dg + db * db > threshSq)
                            {
                                float dLum = s[di] * 0.299f + s[di + 1] * 0.587f + s[di + 2] * 0.114f;
                                if (cLum <= dLum + 5.0f) crease = true;
                            }
                        }
                    }
                    if (crease)
                    {
                        d[i] = (byte)(cr * 0.68f);
                        d[i + 1] = (byte)(cg * 0.65f);
                        d[i + 2] = (byte)(cb * 0.74f);
                        d[i + 3] = 255;
                        continue;
                    }
                }

                d[i] = cr; d[i + 1] = cg; d[i + 2] = cb; d[i + 3] = 255;
            }
        }
        return Image.CreateFromData(w, h, false, Image.Format.Rgba8, d);
    }

    private static int CountOpaquePixels(Image img)
    {
        byte[] data = img.GetData();
        int count = 0;
        for (int i = 3; i < data.Length; i += 4)
            if (data[i] > 128) count++;
        return count;
    }

    private static Image CropAlphaTight(Image src, int pad)
    {
        if (src.GetFormat() != Image.Format.Rgba8)
            src.Convert(Image.Format.Rgba8);
        int w = src.GetWidth(), h = src.GetHeight();
        byte[] data = src.GetData();
        int minX = w, minY = h, maxX = -1, maxY = -1;
        for (int y = 0; y < h; y++)
        {
            int row = y * w;
            for (int x = 0; x < w; x++)
            {
                if (data[(row + x) * 4 + 3] > 25)
                {
                    if (x < minX) minX = x;
                    if (y < minY) minY = y;
                    if (x > maxX) maxX = x;
                    if (y > maxY) maxY = y;
                }
            }
        }
        if (maxX < minX || maxY < minY) return src;
        minX = Math.Max(0, minX - pad);
        minY = Math.Max(0, minY - pad);
        maxX = Math.Min(w - 1, maxX + pad);
        maxY = Math.Min(h - 1, maxY + pad);
        return src.GetRegion(new Rect2I(minX, minY, maxX - minX + 1, maxY - minY + 1));
    }
}
