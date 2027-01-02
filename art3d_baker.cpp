#include "art3d_baker.h"
#include "raymath.h"
#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

// ============================================================================
// GLSL 330 SHADER 1: 4-Band Hue-Shifted Medieval Pixel Cel Shader (3D Pass)
// ============================================================================
static const char* kCelVertSrc = R"GLSL(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragNormal;
out vec3 fragWorldPos;

void main() {
    fragWorldPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

static const char* kCelFragSrc = R"GLSL(
#version 330
in vec3 fragNormal;
in vec3 fragWorldPos;

uniform vec4 colDiffuse;
uniform vec3 uLightDir;
uniform vec3 uFillDir;
uniform vec3 uRimDir;
uniform vec4 uMatTint;
uniform float uIsEmissive;
uniform float uSpecBoost;

out vec4 finalColor;

void main() {
    // glTF 2.0 baseColorFactor is linear -> convert cleanly to sRGB for exact medieval palette!
    vec3 srgbCol = pow(clamp(colDiffuse.rgb, 0.0, 1.0), vec3(1.0 / 2.2));
    vec3 baseCol = clamp(srgbCol * uMatTint.rgb, 0.0, 1.0);

    // Emissive parts (eyes, forge fire, lantern glass, arcane runes, crystal orb) stay pure & vivid!
    if (uIsEmissive > 0.5) {
        finalColor = vec4(baseCol, 1.0);
        return;
    }

    vec3 N = normalize(fragNormal);
    vec3 L = normalize(uLightDir);
    vec3 F = normalize(uFillDir);
    vec3 R = normalize(uRimDir);
    vec3 V = normalize(vec3(0.6123724, 0.5, 0.6123724));

    float ndl = max(dot(N, L), 0.0);
    float ndf = max(dot(N, F), 0.0);
    float ndr = max(dot(N, R), 0.0);

    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 18.0) * uSpecBoost;

    float hemi = 0.5 + 0.5 * N.y;
    float shade = 0.24 + 0.14 * hemi + 0.88 * ndl + 0.18 * ndf + 0.14 * ndr + 0.42 * spec;

    vec3 mult;
    vec3 addC;
    if (shade < 0.44) {
        mult = vec3(0.52, 0.50, 0.62);
        addC = vec3(-0.01, -0.01, 0.02);
    } else if (shade < 0.72) {
        mult = vec3(0.75, 0.74, 0.82);
        addC = vec3(0.00, 0.00, 0.01);
    } else if (shade < 1.02) {
        mult = vec3(1.00, 0.99, 0.97);
        addC = vec3(0.00, 0.00, 0.00);
    } else if (shade < 1.24 || uSpecBoost < 0.5) {
        mult = vec3(1.19, 1.15, 1.05);
        addC = vec3(0.03, 0.02, -0.01);
    } else {
        mult = vec3(1.42, 1.38, 1.28);
        addC = vec3(0.09, 0.08, 0.05);
    }

    vec3 outRgb = clamp(baseCol * mult + addC, 0.0, 1.0);
    finalColor = vec4(outRgb, 1.0);
}
)GLSL";

// ============================================================================
// GLSL 330 SHADER 2: Crisp 1px Pixel Outline & Selective Internal Crease Pass
// ============================================================================
static const char* kOutlineFragSrc = R"GLSL(
#version 330
in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec2 uTexelSize;
uniform float uCreaseThresh;

out vec4 finalColor;

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec4 center = texture(texture0, fragTexCoord);
    vec4 up     = texture(texture0, fragTexCoord + vec2(0.0,  uTexelSize.y));
    vec4 down   = texture(texture0, fragTexCoord + vec2(0.0, -uTexelSize.y));
    vec4 left   = texture(texture0, fragTexCoord + vec2(-uTexelSize.x, 0.0));
    vec4 right  = texture(texture0, fragTexCoord + vec2( uTexelSize.x, 0.0));

    // 1. Crisp 1px dark medieval slate outer silhouette outline (#1c1924)
    if (center.a < 0.5) {
        if (up.a > 0.5 || down.a > 0.5 || left.a > 0.5 || right.a > 0.5) {
            finalColor = vec4(0.11, 0.098, 0.141, 1.0);
        } else {
            finalColor = vec4(0.0);
        }
        return;
    }

    // 2. Selective colored 1px internal crease on sharp material/lighting drops
    float cLum = luma(center.rgb);
    bool isBrightEmissive = (cLum > 0.84 && (center.r > 0.85 || center.b > 0.85));
    vec3 outRgb = center.rgb;

    if (!isBrightEmissive && uCreaseThresh > 0.0) {
        float dR = (right.a > 0.5) ? length(center.rgb - right.rgb) : 0.0;
        float dD = (down.a  > 0.5) ? length(center.rgb - down.rgb)  : 0.0;
        bool creaseR = (dR > uCreaseThresh) && (cLum <= luma(right.rgb) + 0.02);
        bool creaseD = (dD > uCreaseThresh) && (cLum <= luma(down.rgb)  + 0.02);
        if (creaseR || creaseD) {
            outRgb = clamp(center.rgb * vec3(0.68, 0.65, 0.74), 0.0, 1.0);
        }
    }

    finalColor = vec4(outRgb, 1.0);
}
)GLSL";

struct RigPartModels {
    Model pelvis{};
    Model torso{};
    Model head{};
    Model armUL{};
    Model armUR{};
    Model armFL{};
    Model armFR{};
    Model handL{};
    Model handR{};
    Model legUL{};
    Model legUR{};
    Model legLL{};
    Model legLR{};
    Model footL{};
    Model footR{};
    bool loaded = false;
};

struct CachedEntry3D {
    BakedCharSheets3D sheets{};
    uint64_t lastUsedTick = 0;
};

struct BakerState {
    bool ready = false;
    Shader celShader{};
    Shader outlineShader{};

    int locLightDir     = -1;
    int locFillDir      = -1;
    int locRimDir       = -1;
    int locMatTint      = -1;
    int locIsEmissive   = -1;
    int locSpecBoost    = -1;
    int locTexelSize    = -1;
    int locCreaseThresh = -1;

    RigPartModels female{};
    RigPartModels male{};

    Model hairPonytail{};
    Model hairShortM{};
    Model helmKnight{};
    Model helmHood{};
    Model wepIronSword{};
    Model wepRuneGreatsword{};
    Model wepCrystalStaff{};
    Model wepLongbow{};
    Model toolAxe{};
    Model shieldKite{};
    Model bldBlacksmith{};

    RenderTexture2D rtCharRaw{};
    RenderTexture2D rtCharOut{};
    RenderTexture2D rtBldRaw{};

    std::unordered_map<uint64_t, CachedEntry3D> charCache;
    uint64_t cacheTick = 0;
    static constexpr size_t kMaxCacheEntries = 96;
};

static BakerState g_b;

static void ApplyCelShaderToModel(Model& m) {
    if (m.meshCount <= 0) return;
    for (int i = 0; i < m.materialCount; ++i) {
        m.materials[i].shader = g_b.celShader;
    }
}

static Model LoadPartModel(const char* path) {
    if (!FileExists(path)) return Model{};
    Model m = LoadModel(path);
    ApplyCelShaderToModel(m);
    return m;
}

static void UnloadPartModel(Model& m) {
    if (m.meshCount > 0) {
        UnloadModel(m);
        m = Model{};
    }
}

static void LoadRigParts(RigPartModels& r, const char* prefix) {
    auto p = [&](const char* seg) {
        return std::string("assets/models/chars/") + prefix + "_" + seg + ".glb";
    };
    r.pelvis = LoadPartModel(p("pelvis").c_str());
    r.torso  = LoadPartModel(p("torso").c_str());
    r.head   = LoadPartModel(p("head").c_str());
    r.armUL  = LoadPartModel(p("arm_u_l").c_str());
    r.armUR  = LoadPartModel(p("arm_u_r").c_str());
    r.armFL  = LoadPartModel(p("arm_f_l").c_str());
    r.armFR  = LoadPartModel(p("arm_f_r").c_str());
    r.handL  = LoadPartModel(p("hand_l").c_str());
    r.handR  = LoadPartModel(p("hand_r").c_str());
    r.legUL  = LoadPartModel(p("leg_u_l").c_str());
    r.legUR  = LoadPartModel(p("leg_u_r").c_str());
    r.legLL  = LoadPartModel(p("leg_l_l").c_str());
    r.legLR  = LoadPartModel(p("leg_l_r").c_str());
    r.footL  = LoadPartModel(p("foot_l").c_str());
    r.footR  = LoadPartModel(p("foot_r").c_str());
    r.loaded = (r.pelvis.meshCount > 0 && r.torso.meshCount > 0 && r.head.meshCount > 0);
}

static void UnloadRigParts(RigPartModels& r) {
    UnloadPartModel(r.pelvis); UnloadPartModel(r.torso); UnloadPartModel(r.head);
    UnloadPartModel(r.armUL);  UnloadPartModel(r.armUR);
    UnloadPartModel(r.armFL);  UnloadPartModel(r.armFR);
    UnloadPartModel(r.handL);  UnloadPartModel(r.handR);
    UnloadPartModel(r.legUL);  UnloadPartModel(r.legUR);
    UnloadPartModel(r.legLL);  UnloadPartModel(r.legLR);
    UnloadPartModel(r.footL);  UnloadPartModel(r.footR);
    r.loaded = false;
}

static Matrix BlenderLocalToRaylib(float tx_b, float ty_b, float tz_b,
                                   float rx_deg, float ry_deg, float rz_deg) {
    const float D2R = 3.14159265f / 180.0f;
    Matrix rX = MatrixRotateX(rx_deg * D2R);
    Matrix rY = MatrixRotateZ(-ry_deg * D2R);
    Matrix rZ = MatrixRotateY(rz_deg * D2R);
    Matrix R  = MatrixMultiply(MatrixMultiply(rX, rY), rZ);
    Matrix T  = MatrixTranslate(tx_b, tz_b, -ty_b);
    return MatrixMultiply(R, T);
}

// Tint modes:
//   0 = none (exact .glb material color)
//   1 = hair dye (tints neutral bright hair base only; keeps gold hair tie untinted!)
//   2 = armor/cloth outfit tint (tints cool grey/slate armor plates; keeps warm skin & brown leather belt untouched!)
//   3 = skirt/tunic tint (tints all meshes on pelvis skirt cleanly)
static void DrawModelWorld(const Model& m, const Matrix& worldMat,
                           int tintMode = 0, Color tintCol = WHITE,
                           int specMode = 0, bool forceEmissiveGlow = false) {
    if (m.meshCount <= 0) return;
    for (int i = 0; i < m.meshCount; ++i) {
        int matIdx = m.meshMaterial[i];
        Material mat = m.materials[matIdx];
        Color emCol  = mat.maps[MATERIAL_MAP_EMISSION].color;
        Color difCol = mat.maps[MATERIAL_MAP_DIFFUSE].color;

        bool isEm = (emCol.r > 8 || emCol.g > 8 || emCol.b > 8);
        float sr = powf((float)difCol.r / 255.0f, 1.0f / 2.2f);
        float sg = powf((float)difCol.g / 255.0f, 1.0f / 2.2f);
        float sb = powf((float)difCol.b / 255.0f, 1.0f / 2.2f);

        float tintArr[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        if (tintMode == 1) {
            // Hair dye: neutral light hair base has high brightness & low saturation
            float maxC = std::max(sr, std::max(sg, sb));
            float minC = std::min(sr, std::min(sg, sb));
            if (maxC > 0.65f && (maxC - minC) < 0.14f) {
                tintArr[0] = (float)tintCol.r / 255.0f;
                tintArr[1] = (float)tintCol.g / 255.0f;
                tintArr[2] = (float)tintCol.b / 255.0f;
            }
        } else if (tintMode == 2 && (tintCol.r != 255 || tintCol.g != 255 || tintCol.b != 255)) {
            // Outfit tint: skip warm peach skin (sr > 0.80 && sr - sb > 0.22) and warm brown leather belt!
            bool isWarmSkinOrBelt = (sr - sb) > 0.16f;
            if (!isWarmSkinOrBelt) {
                tintArr[0] = (float)tintCol.r / 255.0f;
                tintArr[1] = (float)tintCol.g / 255.0f;
                tintArr[2] = (float)tintCol.b / 255.0f;
            }
        } else if (tintMode == 3 && (tintCol.r != 255 || tintCol.g != 255 || tintCol.b != 255)) {
            tintArr[0] = (float)tintCol.r / 255.0f;
            tintArr[1] = (float)tintCol.g / 255.0f;
            tintArr[2] = (float)tintCol.b / 255.0f;
        }

        if (forceEmissiveGlow && isEm) {
            tintArr[0] = 1.16f; tintArr[1] = 1.16f; tintArr[2] = 1.16f;
        }

        // specMode: 0 = auto, 1 = force on (metal/hair), -1 = force off (matte cloth)
        float specFlag = 0.0f;
        if (specMode > 0) specFlag = 1.0f;
        else if (specMode == 0 && (sr - sb) < 0.12f && sb > 0.35f) specFlag = 1.0f;

        float emVal = isEm ? 1.0f : 0.0f;
        SetShaderValue(g_b.celShader, g_b.locIsEmissive, &emVal, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_b.celShader, g_b.locSpecBoost,  &specFlag, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_b.celShader, g_b.locMatTint,    tintArr, SHADER_UNIFORM_VEC4);

        DrawMesh(m.meshes[i], mat, worldMat);
    }
}

struct PoseAngles {
    float pelvisX, pelvisZ, pelvisRz, pelvisRy;
    float torsoRy, torsoRz;
    float headRy, headRz;
    float shLRx, shLRy, shLRz, elLRy;
    float shRRx, shRRy, shRRz, elRRy;
    float hipLRx, hipLRy, kneeLRy, footLRy;
    float hipRRx, hipRRy, kneeRRy, footRRy;
};

static PoseAngles GetPoseAngles(int poseIdx, float hSc) {
    PoseAngles p{};
    p.pelvisZ = 0.56f * hSc;
    if (poseIdx == 0) {
        p.torsoRy = 2; p.torsoRz = -6;
        p.headRz = -4;
        p.shLRx = 14; p.shLRy = -4;  p.elLRy = -14;
        p.shRRx = -14; p.shRRy = -4; p.elRRy = -14;
        p.hipLRx = 4;  p.hipLRy = -6; p.kneeLRy = 6;
        p.hipRRx = -4; p.hipRRy = 6;  p.kneeRRy = 6;
    } else if (poseIdx == 1) {
        p.pelvisZ = 0.545f * hSc; p.pelvisRz = -8;
        p.torsoRy = 6; p.torsoRz = 10; p.headRy = -3; p.headRz = -8;
        p.hipLRx = 3;  p.hipLRy = -28; p.kneeLRy = 12; p.footLRy = 8;
        p.hipRRx = -3; p.hipRRy = 24;  p.kneeRRy = 22; p.footRRy = 10;
        p.shRRx = -16; p.shRRy = -24; p.elRRy = -18;
        p.shLRx = 22;  p.shLRy = 16;  p.elLRy = -14;
    } else if (poseIdx == 2) {
        p.pelvisZ = 0.545f * hSc; p.pelvisRz = 8;
        p.torsoRy = 6; p.torsoRz = -12; p.headRy = -3; p.headRz = 4;
        p.hipRRx = -3; p.hipRRy = -28; p.kneeRRy = 12; p.footRRy = 8;
        p.hipLRx = 3;  p.hipLRy = 24;  p.kneeLRy = 22; p.footLRy = 10;
        p.shLRx = 18;  p.shLRy = -28; p.elLRy = -20;
        p.shRRx = -18; p.shRRy = 20;  p.elRRy = -16;
    } else {
        p.pelvisX = 0.02f; p.pelvisZ = 0.505f * hSc; p.pelvisRy = 4; p.pelvisRz = 10;
        p.torsoRy = 14; p.torsoRz = -20; p.headRy = -8; p.headRz = 10;
        p.hipLRx = 5;  p.hipLRy = -34; p.kneeLRy = 22; p.footLRy = 10;
        p.hipRRx = -5; p.hipRRy = 32;  p.kneeRRy = 10; p.footRRy = -8;
        p.shLRx = 24;  p.shLRy = -68; p.shLRz = -8; p.elLRy = -12;
        p.shRRx = -24; p.shRRy = 34;  p.shRRz = 8;  p.elRRy = -36;
    }
    return p;
}

static Camera3D MakeIsoCamera3D(Vector3 target, float orthoHeight, float dist = 12.0f) {
    Camera3D cam{};
    cam.target     = target;
    cam.position   = Vector3{ target.x + 0.6123724f * dist,
                              target.y + 0.5000000f * dist,
                              target.z + 0.6123724f * dist };
    cam.up         = Vector3{ 0.0f, 1.0f, 0.0f };
    cam.fovy       = orthoHeight;
    cam.projection = CAMERA_ORTHOGRAPHIC;
    return cam;
}

static void RenderCharacterFrame(const CharacterLoadout3D& loadout, int poseIdx, float rootRotZDeg) {
    const RigPartModels& r = loadout.isMale ? g_b.male : g_b.female;
    if (!r.loaded) return;

    const float wSc = loadout.isMale ? 1.09f : 1.00f;
    const float hSc = loadout.isMale ? 1.03f : 1.00f;
    PoseAngles pa = GetPoseAngles(poseIdx, hSc);

    Matrix mRoot   = BlenderLocalToRaylib(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, rootRotZDeg);
    Matrix mPelvis = MatrixMultiply(BlenderLocalToRaylib(pa.pelvisX, 0.0f, pa.pelvisZ, 0.0f, pa.pelvisRy, pa.pelvisRz), mRoot);
    Matrix mTorso  = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, 0.05f * hSc, 0.0f, pa.torsoRy, pa.torsoRz), mPelvis);
    Matrix mNeck   = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, 0.37f * hSc, 0.0f, 0.0f, 0.0f), mTorso);
    Matrix mHead   = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, 0.265f * hSc, 0.0f, pa.headRy, pa.headRz), mNeck);

    float shY = 0.225f * wSc, shZ = 0.305f * hSc;
    Matrix mShL   = MatrixMultiply(BlenderLocalToRaylib(0.0f,  shY, shZ, pa.shLRx, pa.shLRy, pa.shLRz), mTorso);
    Matrix mElL   = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.21f * hSc, 0.0f, pa.elLRy, 0.0f), mShL);
    Matrix mHandL = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.21f * hSc, 0.0f, 0.0f, 0.0f), mElL);

    Matrix mShR   = MatrixMultiply(BlenderLocalToRaylib(0.0f, -shY, shZ, pa.shRRx, pa.shRRy, pa.shRRz), mTorso);
    Matrix mElR   = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.21f * hSc, 0.0f, pa.elRRy, 0.0f), mShR);
    Matrix mHandR = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.21f * hSc, 0.0f, 0.0f, 0.0f), mElR);

    float hipY = 0.095f * wSc;
    Matrix mHipL  = MatrixMultiply(BlenderLocalToRaylib(0.0f,  hipY, -0.04f, pa.hipLRx, pa.hipLRy, 0.0f), mPelvis);
    Matrix mKneeL = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.24f * hSc, 0.0f, pa.kneeLRy, 0.0f), mHipL);
    Matrix mFootL = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.25f * hSc, 0.0f, pa.footLRy, 0.0f), mKneeL);

    Matrix mHipR  = MatrixMultiply(BlenderLocalToRaylib(0.0f, -hipY, -0.04f, pa.hipRRx, pa.hipRRy, 0.0f), mPelvis);
    Matrix mKneeR = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.24f * hSc, 0.0f, pa.kneeRRy, 0.0f), mHipR);
    Matrix mFootR = MatrixMultiply(BlenderLocalToRaylib(0.0f, 0.0f, -0.25f * hSc, 0.0f, pa.footRRy, 0.0f), mKneeR);

    int bodySpec = loadout.clothOutfit ? -1 : 0;
    DrawModelWorld(r.pelvis, mPelvis, 3, loadout.skirtTint,  bodySpec);
    DrawModelWorld(r.torso,  mTorso,  2, loadout.outfitTint, bodySpec);
    DrawModelWorld(r.head,   mHead,   0, WHITE,              -1);
    DrawModelWorld(r.armUL,  mShL,    2, loadout.outfitTint, bodySpec);
    DrawModelWorld(r.armFL,  mElL,    2, loadout.outfitTint, bodySpec);
    DrawModelWorld(r.handL,  mHandL,  0, WHITE,              bodySpec);
    DrawModelWorld(r.armUR,  mShR,    2, loadout.outfitTint, bodySpec);
    DrawModelWorld(r.armFR,  mElR,    2, loadout.outfitTint, bodySpec);
    DrawModelWorld(r.handR,  mHandR,  0, WHITE,              bodySpec);
    DrawModelWorld(r.legUL,  mHipL,   3, loadout.skirtTint,  bodySpec);
    DrawModelWorld(r.legLL,  mKneeL,  0, WHITE,              bodySpec);
    DrawModelWorld(r.footL,  mFootL,  0, WHITE,              bodySpec);
    DrawModelWorld(r.legUR,  mHipR,   3, loadout.skirtTint,  bodySpec);
    DrawModelWorld(r.legLR,  mKneeR,  0, WHITE,              bodySpec);
    DrawModelWorld(r.footR,  mFootR,  0, WHITE,              bodySpec);

    // 1. Live 3D Headgear attached directly to Head joint (true 3D Z-buffer occlusion!)
    if (loadout.headGear == 1 && g_b.hairPonytail.meshCount > 0) {
        DrawModelWorld(g_b.hairPonytail, mHead, 1, loadout.hairTint, 1);
    } else if (loadout.headGear == 2 && g_b.helmKnight.meshCount > 0) {
        DrawModelWorld(g_b.helmKnight, mHead, 0, WHITE, 1);
    } else if (loadout.headGear == 3 && g_b.hairShortM.meshCount > 0) {
        DrawModelWorld(g_b.hairShortM, mHead, 1, loadout.hairTint, 1);
    } else if (loadout.headGear == 4 && g_b.helmHood.meshCount > 0) {
        DrawModelWorld(g_b.helmHood, mHead, 0, WHITE, -1);
    }

    // 2. Live 3D Weapon / Work Tool attached directly to Lead Hand (Hand_L)!
    const Model* wepModel = nullptr;
    if (loadout.weaponKind == 1)      wepModel = &g_b.wepIronSword;
    else if (loadout.weaponKind == 2) wepModel = &g_b.wepRuneGreatsword;
    else if (loadout.weaponKind == 3) wepModel = &g_b.wepCrystalStaff;
    else if (loadout.weaponKind == 4) wepModel = &g_b.wepLongbow;
    else if (loadout.weaponKind == 5) wepModel = &g_b.toolAxe;

    if (wepModel && wepModel->meshCount > 0) {
        float armPitch = pa.shLRy + pa.elLRy;
        float targetWorldPitch = 38.0f;
        float offZ = -0.02f;
        if (loadout.weaponKind == 3) {
            targetWorldPitch = (poseIdx == 3) ? 42.0f : 16.0f;
            offZ = -0.14f;
        } else if (loadout.weaponKind == 4) {
            // Longbow held upright forward-arc!
            targetWorldPitch = (poseIdx == 3) ? 8.0f : 14.0f;
            offZ = 0.0f;
        } else if (loadout.weaponKind == 5) {
            targetWorldPitch = (poseIdx == 3) ? 64.0f : 32.0f;
            offZ = -0.04f;
        } else {
            targetWorldPitch = (poseIdx == 3) ? 72.0f : 38.0f;
        }
        float localPitch = targetWorldPitch - armPitch;
        Matrix mWepLocal = BlenderLocalToRaylib(0.05f, 0.03f, offZ, 0.0f, localPitch, 0.0f);
        Matrix mWepWorld = MatrixMultiply(mWepLocal, mHandL);
        DrawModelWorld(*wepModel, mWepWorld, 0, WHITE, 1, loadout.hasEnhanceGlow);
    }

    // 3. Live 3D Kite Shield mounted on Offhand Forearm (Elbow_R)
    if (loadout.hasShield && g_b.shieldKite.meshCount > 0) {
        Matrix mShdLocal = BlenderLocalToRaylib(0.07f, -0.085f, -0.10f, 0.0f, 4.0f, -32.0f);
        Matrix mShdWorld = MatrixMultiply(mShdLocal, mElR);
        DrawModelWorld(g_b.shieldKite, mShdWorld, 0, WHITE, 1);
    }
}

static void RunOutlinePass(const RenderTexture2D& srcRaw, RenderTexture2D& dstOut, float creaseThresh) {
    float texel[2] = { 1.0f / (float)srcRaw.texture.width, 1.0f / (float)srcRaw.texture.height };
    SetShaderValue(g_b.outlineShader, g_b.locTexelSize,    texel,         SHADER_UNIFORM_VEC2);
    SetShaderValue(g_b.outlineShader, g_b.locCreaseThresh, &creaseThresh, SHADER_UNIFORM_FLOAT);

    BeginTextureMode(dstOut);
    ClearBackground(BLANK);
    BeginShaderMode(g_b.outlineShader);
    Rectangle src{ 0.0f, 0.0f, (float)srcRaw.texture.width, -(float)srcRaw.texture.height };
    Rectangle dst{ 0.0f, 0.0f, (float)dstOut.texture.width,  (float)dstOut.texture.height };
    DrawTexturePro(srcRaw.texture, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();
}

static uint64_t HashLoadout3D(const CharacterLoadout3D& lo) {
    auto mix = [](uint64_t h, uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    };
    uint64_t h = 1469598103934665603ULL;
    h = mix(h, (uint64_t)(lo.isMale ? 1 : 0));
    h = mix(h, (uint64_t)lo.headGear);
    h = mix(h, ((uint64_t)lo.hairTint.r << 16) | ((uint64_t)lo.hairTint.g << 8) | lo.hairTint.b);
    h = mix(h, ((uint64_t)lo.outfitTint.r << 16) | ((uint64_t)lo.outfitTint.g << 8) | lo.outfitTint.b);
    h = mix(h, ((uint64_t)lo.skirtTint.r << 16) | ((uint64_t)lo.skirtTint.g << 8) | lo.skirtTint.b);
    h = mix(h, (uint64_t)(lo.clothOutfit ? 1 : 0));
    h = mix(h, (uint64_t)lo.weaponKind);
    h = mix(h, (uint64_t)(lo.hasShield ? 1 : 0));
    h = mix(h, (uint64_t)(lo.hasEnhanceGlow ? 1 : 0));
    return h;
}

} // namespace

bool InitArt3DBaker() {
    if (g_b.ready) return true;

    g_b.celShader     = LoadShaderFromMemory(kCelVertSrc, kCelFragSrc);
    g_b.outlineShader = LoadShaderFromMemory(nullptr, kOutlineFragSrc);
    if (g_b.celShader.id == 0 || g_b.outlineShader.id == 0) return false;

    g_b.locLightDir     = GetShaderLocation(g_b.celShader, "uLightDir");
    g_b.locFillDir      = GetShaderLocation(g_b.celShader, "uFillDir");
    g_b.locRimDir       = GetShaderLocation(g_b.celShader, "uRimDir");
    g_b.locMatTint      = GetShaderLocation(g_b.celShader, "uMatTint");
    g_b.locIsEmissive   = GetShaderLocation(g_b.celShader, "uIsEmissive");
    g_b.locSpecBoost    = GetShaderLocation(g_b.celShader, "uSpecBoost");
    g_b.locTexelSize    = GetShaderLocation(g_b.outlineShader, "uTexelSize");
    g_b.locCreaseThresh = GetShaderLocation(g_b.outlineShader, "uCreaseThresh");

    float lightDir[3] = { -0.25f, 0.78f,  0.57f };
    float fillDir[3]  = {  0.76f, 0.35f, -0.54f };
    float rimDir[3]   = { -0.60f, 0.55f, -0.58f };
    SetShaderValue(g_b.celShader, g_b.locLightDir, lightDir, SHADER_UNIFORM_VEC3);
    SetShaderValue(g_b.celShader, g_b.locFillDir,  fillDir,  SHADER_UNIFORM_VEC3);
    SetShaderValue(g_b.celShader, g_b.locRimDir,   rimDir,   SHADER_UNIFORM_VEC3);

    LoadRigParts(g_b.female, "female");
    LoadRigParts(g_b.male,   "male");

    g_b.hairPonytail      = LoadPartModel("assets/models/gear/hair_ponytail.glb");
    g_b.hairShortM        = LoadPartModel("assets/models/gear/hair_short_m.glb");
    g_b.helmKnight        = LoadPartModel("assets/models/gear/helm_knight.glb");
    g_b.helmHood          = LoadPartModel("assets/models/gear/helm_hood.glb");
    g_b.wepIronSword      = LoadPartModel("assets/models/gear/wep_iron_sword.glb");
    g_b.wepRuneGreatsword = LoadPartModel("assets/models/gear/wep_rune_greatsword.glb");
    g_b.wepCrystalStaff   = LoadPartModel("assets/models/gear/wep_crystal_staff.glb");
    g_b.wepLongbow        = LoadPartModel("assets/models/gear/wep_longbow.glb");
    g_b.toolAxe           = LoadPartModel("assets/models/gear/tool_axe.glb");
    g_b.shieldKite        = LoadPartModel("assets/models/gear/shield_kite.glb");
    g_b.bldBlacksmith     = LoadPartModel("assets/models/buildings/blacksmith.glb");

    g_b.rtCharRaw = LoadRenderTexture(64, 64);
    g_b.rtCharOut = LoadRenderTexture(64, 64);
    g_b.rtBldRaw  = LoadRenderTexture(144, 144);
    SetTextureFilter(g_b.rtCharRaw.texture, TEXTURE_FILTER_POINT);
    SetTextureFilter(g_b.rtCharOut.texture, TEXTURE_FILTER_POINT);
    SetTextureFilter(g_b.rtBldRaw.texture,  TEXTURE_FILTER_POINT);
    SetTextureWrap(g_b.rtCharRaw.texture, TEXTURE_WRAP_CLAMP);
    SetTextureWrap(g_b.rtCharOut.texture, TEXTURE_WRAP_CLAMP);
    SetTextureWrap(g_b.rtBldRaw.texture,  TEXTURE_WRAP_CLAMP);

    g_b.ready = g_b.female.loaded && g_b.male.loaded;
    return g_b.ready;
}

void ShutdownArt3DBaker() {
    if (!g_b.ready && g_b.celShader.id == 0) return;
    for (auto& kv : g_b.charCache) {
        UnloadBakedCharSheets3D(kv.second.sheets);
    }
    g_b.charCache.clear();

    UnloadRigParts(g_b.female);
    UnloadRigParts(g_b.male);
    UnloadPartModel(g_b.hairPonytail);
    UnloadPartModel(g_b.hairShortM);
    UnloadPartModel(g_b.helmKnight);
    UnloadPartModel(g_b.helmHood);
    UnloadPartModel(g_b.wepIronSword);
    UnloadPartModel(g_b.wepRuneGreatsword);
    UnloadPartModel(g_b.wepCrystalStaff);
    UnloadPartModel(g_b.wepLongbow);
    UnloadPartModel(g_b.toolAxe);
    UnloadPartModel(g_b.shieldKite);
    UnloadPartModel(g_b.bldBlacksmith);

    if (g_b.rtCharRaw.id > 0) UnloadRenderTexture(g_b.rtCharRaw);
    if (g_b.rtCharOut.id > 0) UnloadRenderTexture(g_b.rtCharOut);
    if (g_b.rtBldRaw.id  > 0) UnloadRenderTexture(g_b.rtBldRaw);
    if (g_b.celShader.id     > 0) UnloadShader(g_b.celShader);
    if (g_b.outlineShader.id > 0) UnloadShader(g_b.outlineShader);
    g_b = BakerState{};
}

bool IsArt3DBakerReady() { return g_b.ready; }
int GetCachedArt3DLoadoutCount() { return (int)g_b.charCache.size(); }

void UnloadBakedCharSheets3D(BakedCharSheets3D& sheets) {
    if (sheets.front512.id > 0) UnloadRenderTexture(sheets.front512);
    if (sheets.back512.id  > 0) UnloadRenderTexture(sheets.back512);
    sheets = BakedCharSheets3D{};
}

bool BakeCharacterLoadout3D(const CharacterLoadout3D& loadout, BakedCharSheets3D& outSheets) {
    if (!g_b.ready) return false;
    if (outSheets.front512.id == 0) {
        outSheets.front512 = LoadRenderTexture(512, 512);
        SetTextureFilter(outSheets.front512.texture, TEXTURE_FILTER_POINT);
    }
    if (outSheets.back512.id == 0) {
        outSheets.back512 = LoadRenderTexture(512, 512);
        SetTextureFilter(outSheets.back512.texture, TEXTURE_FILTER_POINT);
    }

    Camera3D cam = MakeIsoCamera3D(Vector3{ 0.0f, 0.78f, 0.0f }, 2.15f, 12.0f);

    for (int dir = 0; dir < 2; ++dir) {
        float rotZDeg = (dir == 0) ? 0.0f : 90.0f;
        RenderTexture2D& targetSheet = (dir == 0) ? outSheets.front512 : outSheets.back512;

        BeginTextureMode(targetSheet);
        ClearBackground(BLANK);
        EndTextureMode();

        for (int f = 0; f < 4; ++f) {
            BeginTextureMode(g_b.rtCharRaw);
            ClearBackground(BLANK);
            BeginMode3D(cam);
            RenderCharacterFrame(loadout, f, rotZDeg);
            EndMode3D();
            EndTextureMode();

            RunOutlinePass(g_b.rtCharRaw, g_b.rtCharOut, 0.24f);

            int col = f % 2;
            int row = f / 2;
            BeginTextureMode(targetSheet);
            Rectangle src{ 0.0f, 0.0f, (float)g_b.rtCharOut.texture.width, -(float)g_b.rtCharOut.texture.height };
            Rectangle dst{ (float)(col * 256), (float)(row * 256), 256.0f, 256.0f };
            DrawTexturePro(g_b.rtCharOut.texture, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
            EndTextureMode();
        }
    }
    outSheets.valid = true;
    return true;
}

CharacterLoadout3D BuildNpcLoadout3D(const NPC& npc) {
    CharacterLoadout3D lo{};
    bool isMale = (npc.gender == "Male");
    lo.isMale = isMale;

    // Deterministic medieval hair palette (keeps cache compact while giving lively visual variety!)
    static const Color kHairPalette[5] = {
        Color{ 208,  86,  52, 255 }, // Auburn Chestnut
        Color{ 238, 198,  92, 255 }, // Golden Blonde
        Color{ 118,  78,  52, 255 }, // Dark Walnut Brown
        Color{  76,  72,  84, 255 }, // Raven Slate
        Color{ 218, 222, 232, 255 }, // Elder Silver
    };
    int hairIdx = (npc.id >= 0 ? npc.id : 0) % 5;
    lo.hairTint = (!npc.isLord && !npc.isAdventurer && npc.ageStage == AGE_ELDER)
        ? Color{ 226, 230, 238, 255 }
        : kHairPalette[hairIdx];
    lo.headGear = isMale ? 3 : 1; // ShortHairM or Ponytail

    if (npc.isLord) {
        // Protagonist Lord: Royal Golden-Steel Mantle + Glowing Runic Greatsword + Kite Shield
        lo.outfitTint     = Color{ 244, 212, 134, 255 };
        lo.skirtTint      = Color{ 192,  76,  76, 255 };
        lo.clothOutfit    = false;
        lo.headGear       = isMale ? 3 : 1;
        lo.hairTint       = Color{  82,  72,  88, 255 };
        lo.weaponKind     = (npc.weaponTier >= 2) ? 2 : 1;
        lo.hasShield      = true;
        lo.hasEnhanceGlow = true;
        return lo;
    }

    if (npc.isAdventurer) {
        lo.hasEnhanceGlow = (npc.weaponTier >= 2 || npc.enhanceLevel >= 2 || npc.namedTrait > 0);
        if (npc.advClass == ADV_WARRIOR) {
            lo.outfitTint  = (npc.archetype == ARCH_PALADIN) ? Color{ 246, 228, 178, 255 } : WHITE;
            lo.skirtTint   = (npc.archetype == ARCH_PALADIN) ? Color{ 218, 186, 118, 255 } : WHITE;
            lo.clothOutfit = false;
            lo.headGear    = (npc.armorTier >= 1) ? 2 : (isMale ? 3 : 1);
            lo.weaponKind  = (npc.weaponTier >= 2 || npc.enhanceLevel >= 2) ? 2 : 1;
            lo.hasShield   = true;
        } else if (npc.advClass == ADV_ARCHER) {
            lo.outfitTint  = Color{ 138, 198, 146, 255 };
            lo.skirtTint   = Color{ 118, 172, 116, 255 };
            lo.clothOutfit = true;
            lo.headGear    = 4; // 3D Forest Ranger Hood!
            lo.weaponKind  = 4; // 3D Longbow!
            lo.hasShield   = false;
        } else if (npc.advClass == ADV_MAGE) {
            lo.outfitTint  = Color{ 158, 128, 226, 255 };
            lo.skirtTint   = Color{ 136, 108, 212, 255 };
            lo.clothOutfit = true;
            lo.hairTint    = (hairIdx % 2 == 0) ? Color{ 174, 112, 232, 255 } : Color{ 218, 226, 240, 255 };
            lo.headGear    = isMale ? 3 : 1;
            lo.weaponKind  = 3; // 3D Arcane Crystal Staff!
            lo.hasShield   = false;
        } else {
            // Cleric
            lo.outfitTint  = Color{ 242, 228, 186, 255 };
            lo.skirtTint   = Color{ 226, 206, 152, 255 };
            lo.clothOutfit = true;
            lo.headGear    = isMale ? 3 : 1;
            lo.weaponKind  = 3; // 3D Sanctuary Staff!
            lo.hasShield   = false;
        }
        return lo;
    }

    if (npc.isGuard || npc.isMilitia) {
        lo.outfitTint  = npc.isGuard ? Color{ 220, 230, 244, 255 } : Color{ 196, 208, 224, 255 };
        lo.skirtTint   = npc.isGuard ? Color{ 126, 162, 212, 255 } : Color{ 168, 184, 204, 255 };
        lo.clothOutfit = (npc.armorTier < 1);
        lo.headGear    = (npc.armorTier >= 1 || npc.isGuard) ? 2 : (isMale ? 3 : 1);
        lo.weaponKind  = (npc.weaponTier >= 2) ? 2 : 1;
        lo.hasShield   = true;
        lo.hasEnhanceGlow = (npc.weaponTier >= 2);
        return lo;
    }

    // Villagers / Workers / Artisans: Cozy matte medieval cloth varied by family/workplace!
    lo.clothOutfit = true;
    lo.hasShield   = false;
    if (npc.workplaceType == 3) {
        // Blacksmith artisan: warm leather-apron amber
        lo.outfitTint = Color{ 208, 152, 112, 255 };
        lo.skirtTint  = Color{ 168, 126,  96, 255 };
        lo.weaponKind = 5;
    } else if (npc.workplaceType == 2 || npc.isForaging) {
        // Woodcutter / Forager: olive-brown tunic + axe
        lo.outfitTint = Color{ 168, 186, 134, 255 };
        lo.skirtTint  = Color{ 146, 156, 116, 255 };
        lo.weaponKind = 5;
    } else {
        static const Color kPeasantCloth[4] = {
            Color{ 218, 192, 152, 255 }, // Warm Linen
            Color{ 164, 196, 152, 255 }, // Sage Wool
            Color{ 208, 158, 138, 255 }, // Terracotta Homespun
            Color{ 168, 188, 214, 255 }, // Slate Homespun
        };
        int famIdx = (npc.familyId >= 0 ? npc.familyId : npc.id) % 4;
        lo.outfitTint = kPeasantCloth[famIdx];
        lo.skirtTint  = kPeasantCloth[(famIdx + 1) % 4];
        lo.weaponKind = (npc.workplaceType == 1) ? 5 : 0;
    }
    return lo;
}

const BakedCharSheets3D* GetOrBakeNpcSheets3D(const NPC& npc) {
    if (!g_b.ready) return nullptr;
    CharacterLoadout3D lo = BuildNpcLoadout3D(npc);
    uint64_t key = HashLoadout3D(lo);
    ++g_b.cacheTick;

    auto it = g_b.charCache.find(key);
    if (it != g_b.charCache.end()) {
        it->second.lastUsedTick = g_b.cacheTick;
        return &it->second.sheets;
    }

    // Evict oldest entry if cache hits cap
    if (g_b.charCache.size() >= BakerState::kMaxCacheEntries) {
        uint64_t oldestKey = 0;
        uint64_t oldestTick = UINT64_MAX;
        for (const auto& kv : g_b.charCache) {
            if (kv.second.lastUsedTick < oldestTick) {
                oldestTick = kv.second.lastUsedTick;
                oldestKey = kv.first;
            }
        }
        auto ev = g_b.charCache.find(oldestKey);
        if (ev != g_b.charCache.end()) {
            UnloadBakedCharSheets3D(ev->second.sheets);
            g_b.charCache.erase(ev);
        }
    }

    CachedEntry3D entry{};
    entry.lastUsedTick = g_b.cacheTick;
    if (!BakeCharacterLoadout3D(lo, entry.sheets)) {
        UnloadBakedCharSheets3D(entry.sheets);
        return nullptr;
    }
    auto res = g_b.charCache.emplace(key, entry);
    return &res.first->second.sheets;
}

bool BakeBlacksmithBuilding3D(RenderTexture2D& outTex, int logicalSize) {
    if (!g_b.ready || g_b.bldBlacksmith.meshCount <= 0) return false;
    if (outTex.id == 0) {
        outTex = LoadRenderTexture(logicalSize, logicalSize);
        SetTextureFilter(outTex.texture, TEXTURE_FILTER_POINT);
    }
    RenderTexture2D rawLocal = (logicalSize == 144) ? g_b.rtBldRaw : LoadRenderTexture(logicalSize, logicalSize);
    SetTextureFilter(rawLocal.texture, TEXTURE_FILTER_POINT);
    SetTextureWrap(rawLocal.texture, TEXTURE_WRAP_CLAMP);

    Camera3D cam = MakeIsoCamera3D(Vector3{ 0.0f, 0.62f, 0.0f }, 2.08f, 14.0f);

    BeginTextureMode(rawLocal);
    ClearBackground(BLANK);
    BeginMode3D(cam);
    DrawModelWorld(g_b.bldBlacksmith, MatrixIdentity(), 0, WHITE, 0);
    EndMode3D();
    EndTextureMode();

    RunOutlinePass(rawLocal, outTex, 0.22f);
    if (logicalSize != 144) UnloadRenderTexture(rawLocal);
    return true;
}

Texture2D BakeBlacksmithTexture2D(int logicalSize) {
    if (!g_b.ready || g_b.bldBlacksmith.meshCount <= 0) return Texture2D{};
    RenderTexture2D rt{};
    if (!BakeBlacksmithBuilding3D(rt, logicalSize)) return Texture2D{};

    Image img = LoadImageFromTexture(rt.texture);
    UnloadRenderTexture(rt);
    ImageFlipVertical(&img);

    // Tight RGBA crop with 2px pad so bottom isometric diamond vertex sits cleanly on the tile!
    Rectangle alphaBox = GetImageAlphaBorder(img, 0.1f);
    if (alphaBox.width > 8.0f && alphaBox.height > 8.0f) {
        float x0 = std::max(0.0f, alphaBox.x - 2.0f);
        float y0 = std::max(0.0f, alphaBox.y - 2.0f);
        float x1 = std::min((float)img.width,  alphaBox.x + alphaBox.width  + 2.0f);
        float y1 = std::min((float)img.height, alphaBox.y + alphaBox.height + 2.0f);
        ImageCrop(&img, Rectangle{ x0, y0, x1 - x0, y1 - y0 });
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id > 0) {
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    }
    return tex;
}

int RunArt3DPilotCapture(const std::string& outDir) {
    if (!InitArt3DBaker()) {
        std::printf("[ART3D_TEST] FAILED to initialize Art3DBaker!\n");
        return 1;
    }

    struct DemoSpec {
        const char* title;
        CharacterLoadout3D lo;
    };
    DemoSpec specs[5] = {
        { "1. Female Warrior (Auburn + Sword + Shield)",
          CharacterLoadout3D{ false, 1, Color{ 212, 82, 50, 255 }, WHITE, WHITE, false, 1, true, false } },
        { "2. Female Paladin (Blonde + Rune Sword +7)",
          CharacterLoadout3D{ false, 1, Color{ 244, 206, 92, 255 }, Color{ 246, 228, 178, 255 }, Color{ 218, 186, 118, 255 }, false, 2, true, true } },
        { "3. Female Mage (Violet + Crystal Staff)",
          CharacterLoadout3D{ false, 1, Color{ 166, 96, 224, 255 }, Color{ 158, 128, 226, 255 }, Color{ 136, 108, 212, 255 }, true, 3, false, true } },
        { "4. Male Ranger (Hood + Longbow)",
          CharacterLoadout3D{ true,  4, WHITE, Color{ 138, 198, 146, 255 }, Color{ 118, 172, 116, 255 }, true, 4, false, false } },
        { "5. Male Champion (Helm + Rune Greatsword +7)",
          CharacterLoadout3D{ true,  2, WHITE, WHITE, WHITE, false, 2, true, true } },
    };

    double t0 = GetTime();
    BakedCharSheets3D baked[5];
    for (int i = 0; i < 5; ++i) {
        BakeCharacterLoadout3D(specs[i].lo, baked[i]);
    }
    RenderTexture2D bldTex{};
    BakeBlacksmithBuilding3D(bldTex, 144);
    double bakeMs = (GetTime() - t0) * 1000.0;
    std::printf("[ART3D_TEST] Live GPU baked 5 characters (40 frames) + 1 building in %.2f ms!\n", bakeMs);

    // Capture 1: Gear Swap Grid
    RenderTexture2D canvas1 = LoadRenderTexture(1280, 720);
    BeginTextureMode(canvas1);
    ClearBackground(Color{ 20, 23, 29, 255 });
    DrawRectangle(0, 0, 1280, 44, Color{ 14, 17, 22, 255 });
    DrawText(TextFormat("Raylib 6.0 LIVE In-Game 3D -> Pixel Shader Equipment Cache (5 Loadouts x 8 Frames + Building in %.1f ms!)", bakeMs),
             16, 12, 18, Color{ 238, 214, 152, 255 });

    const int cardW = 236, cardH = 296, gap = 14, startX = 22;
    for (int i = 0; i < 5; ++i) {
        int x0 = startX + i * (cardW + gap);
        for (int row = 0; row < 2; ++row) {
            int y0 = 60 + row * (cardH + 22);
            DrawRectangle(x0, y0, cardW, cardH, row == 0 ? Color{ 44, 58, 48, 255 } : Color{ 42, 50, 62, 255 });
            DrawRectangleLines(x0, y0, cardW, cardH, Color{ 108, 182, 134, 255 });

            const RenderTexture2D& sh = (row == 0) ? baked[i].front512 : baked[i].back512;
            Rectangle src{ 0.0f, 0.0f, (float)sh.texture.width, -(float)sh.texture.height };
            Rectangle dst{ (float)(x0 + 8), (float)(y0 + 34), 220.0f, 220.0f };
            DrawLine(x0 + 8 + 110, y0 + 34, x0 + 8 + 110, y0 + 34 + 220, Color{ 75, 92, 82, 160 });
            DrawLine(x0 + 8, y0 + 34 + 110, x0 + 8 + 220, y0 + 34 + 110, Color{ 75, 92, 82, 160 });
            DrawTexturePro(sh.texture, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);

            DrawText(row == 0 ? specs[i].title : "Back NE (90 deg Turn, Same 3D Gear)",
                     x0 + 6, y0 + 10, 10, Color{ 230, 236, 242, 255 });
            DrawText("F0 Idle | F1 WalkA / F2 WalkB | F3 Strike",
                     x0 + 12, y0 + cardH - 22, 10, Color{ 165, 180, 172, 255 });
        }
    }
    EndTextureMode();

    Image img1 = LoadImageFromTexture(canvas1.texture);
    ImageFlipVertical(&img1);
    std::string path1 = outDir + "/raylib_live_gear_swap.png";
    ExportImage(img1, path1.c_str());
    UnloadImage(img1);
    UnloadRenderTexture(canvas1);

    // Capture 2: Live Scene Harmony
    RenderTexture2D canvas2 = LoadRenderTexture(1280, 720);
    BeginTextureMode(canvas2);
    ClearBackground(Color{ 64, 98, 56, 255 });

    const float tw = 252.0f, th = 126.0f;
    const float cx0 = 640.0f, cy0 = 420.0f;
    for (int gy = -4; gy <= 5; ++gy) {
        for (int gx = -5; gx <= 5; ++gx) {
            float sx = cx0 + (float)(gx - gy) * (tw * 0.5f);
            float sy = cy0 + (float)(gx + gy) * (th * 0.5f);
            Vector2 pT{ sx, sy - th * 0.5f }, pR{ sx + tw * 0.5f, sy }, pB{ sx, sy + th * 0.5f }, pL{ sx - tw * 0.5f, sy };
            bool isRoad = (gy == 1);
            Color fc = isRoad
                ? (((gx + gy) & 1) ? Color{ 126, 120, 108, 255 } : Color{ 136, 130, 118, 255 })
                : (((gx + gy) & 1) ? Color{ 72, 108, 60, 255 }   : Color{ 80, 118, 66, 255 });
            DrawTriangle(pL, pB, pR, fc);
            DrawTriangle(pL, pR, pT, fc);
            DrawLineV(pL, pB, Color{ 56, 84, 48, 135 });
            DrawLineV(pB, pR, Color{ 56, 84, 48, 135 });
        }
    }

    DrawEllipse((int)cx0, (int)cy0 + 6, 150, 74, Color{ 12, 18, 14, 96 });
    Rectangle bSrc{ 0.0f, 0.0f, (float)bldTex.texture.width, -(float)bldTex.texture.height };
    float bDraw = 432.0f;
    Rectangle bDst{ cx0 - bDraw * 0.5f, cy0 + th * 0.5f + 26.0f - bDraw, bDraw, bDraw };
    DrawTexturePro(bldTex.texture, bSrc, bDst, Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);

    auto drawHero = [&](const RenderTexture2D& sh, int fIdx, bool flipX, float footX, float footY) {
        DrawEllipse((int)footX, (int)footY + 2, 28, 12, Color{ 10, 16, 12, 118 });
        int col = fIdx % 2;
        int row = fIdx / 2;
        float srcX = (float)(col * 256);
        float srcY = (float)((1 - row) * 256);
        Rectangle src{ srcX, srcY, flipX ? -256.0f : 256.0f, -256.0f };
        float cellDraw = 192.0f;
        Rectangle dst{ footX - cellDraw * 0.5f, footY - cellDraw * 0.855f, cellDraw, cellDraw };
        DrawTexturePro(sh.texture, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
    };

    drawHero(baked[0].front512, 0, false, cx0 - 210.0f, cy0 + 96.0f);
    drawHero(baked[1].front512, 3, false, cx0 - 340.0f, cy0 + 160.0f);
    drawHero(baked[2].back512,  2, false, cx0 - 52.0f,  cy0 + 195.0f);
    drawHero(baked[3].front512, 1, true,  cx0 + 215.0f, cy0 + 145.0f);
    drawHero(baked[4].front512, 3, false, cx0 + 365.0f, cy0 + 95.0f);

    DrawRectangle(0, 0, 1280, 44, Color{ 16, 20, 26, 225 });
    DrawText("100% LIVE Raylib 6.0 In-Game 3D (.glb) -> GLSL Pixel Shader Scene (Building + 5 Live-Geared Heroes, ZERO Shimmering!)",
             16, 12, 17, Color{ 238, 214, 152, 255 });
    EndTextureMode();

    Image img2 = LoadImageFromTexture(canvas2.texture);
    ImageFlipVertical(&img2);
    std::string path2 = outDir + "/raylib_live_world_scene.png";
    ExportImage(img2, path2.c_str());
    UnloadImage(img2);
    UnloadRenderTexture(canvas2);

    for (int i = 0; i < 5; ++i) UnloadBakedCharSheets3D(baked[i]);
    UnloadRenderTexture(bldTex);
    ShutdownArt3DBaker();
    std::printf("[ART3D_TEST] Saved %s and %s\n", path1.c_str(), path2.c_str());
    return 0;
}
