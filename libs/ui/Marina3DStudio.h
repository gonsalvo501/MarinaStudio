/*
 * Marina Studio — Sculpted 3D Drawing Figure & Pose Studio Pro (v1.7.0)
 * Clip Studio Paint 3D Drawing Figure-grade engine:
 *   - High-resolution CC0 sculpted human mesh (13,524 verts, 27,036 tris) loaded from mannequin_cc0.m3d
 *   - Real-time 50-bone Linear Blend Skinning (LBS) with continuous smooth skin deformation
 *   - Full 5-finger articulated hands (Left & Right) + 6 Hand Presets (Relaxed, Open, Fist, Point, Peace, Grab)
 *   - Body Morphs: Male / Female / Anime + Muscle, Weight, Height & Head-Ratio sliders
 *   - Fast C++ Z-Buffer Software Rasterizer with per-pixel smooth Phong clay shading, Rim light & Floor shadow
 *   - 3D Rotation Gizmo rings (X/Y/Z) on selected bone + Mouse IK dragging + 3D Floor Perspective Grid
 *   - Adjustable Studio Light direction + Manga Perspective FOV + Cel-Shading / Clay / LT modes
 *   - High-res Transparent Stamp & Z-Buffer/Normal-based LT Lineart extraction + .OBJ/.STL loader + Photo Pose Scanner
 */

#ifndef MARINASTUDIO_3D_STUDIO_H
#define MARINASTUDIO_3D_STUDIO_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <vector>

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTextStream>
#include <QVBoxLayout>
#include <QVector3D>
#include <QWheelEvent>
#include <QWidget>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"

namespace Marina3DStudio
{

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 &operator+=(const Vec3 &o) { x += o.x; y += o.y; z += o.z; return *this; }
};

inline float dot3(const Vec3 &a, const Vec3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross3(const Vec3 &a, const Vec3 &b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec3 norm3(const Vec3 &v) {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return (l > 1e-6f) ? Vec3(v.x / l, v.y / l, v.z / l) : Vec3(0.0f, 1.0f, 0.0f);
}

struct Mat34 {
    // 3x4 affine matrix: row-major [r00 r01 r02 tx; r10 r11 r12 ty; r20 r21 r22 tz]
    float m[12] = {1,0,0,0, 0,1,0,0, 0,0,1,0};

    static Mat34 identity() { return Mat34(); }

    static Mat34 translate(const Vec3 &t) {
        Mat34 r;
        r.m[3] = t.x; r.m[7] = t.y; r.m[11] = t.z;
        return r;
    }

    static Mat34 fromEulerDeg(float rxDeg, float ryDeg, float rzDeg) {
        const float k = 3.1415926535f / 180.0f;
        const float cx = std::cos(rxDeg * k), sx = std::sin(rxDeg * k);
        const float cy = std::cos(ryDeg * k), sy = std::sin(ryDeg * k);
        const float cz = std::cos(rzDeg * k), sz = std::sin(rzDeg * k);
        // R = Ry * Rx * Rz
        Mat34 r;
        r.m[0] = cy * cz + sy * sx * sz;
        r.m[1] = -cy * sz + sy * sx * cz;
        r.m[2] = sy * cx;
        r.m[4] = cx * sz;
        r.m[5] = cx * cz;
        r.m[6] = -sx;
        r.m[8] = -sy * cz + cy * sx * sz;
        r.m[9] = sy * sz + cy * sx * cz;
        r.m[10] = cy * cx;
        return r;
    }

    Mat34 operator*(const Mat34 &b) const {
        Mat34 r;
        for (int row = 0; row < 3; ++row) {
            const float a0 = m[row * 4 + 0], a1 = m[row * 4 + 1], a2 = m[row * 4 + 2], a3 = m[row * 4 + 3];
            r.m[row * 4 + 0] = a0 * b.m[0] + a1 * b.m[4] + a2 * b.m[8];
            r.m[row * 4 + 1] = a0 * b.m[1] + a1 * b.m[5] + a2 * b.m[9];
            r.m[row * 4 + 2] = a0 * b.m[2] + a1 * b.m[6] + a2 * b.m[10];
            r.m[row * 4 + 3] = a0 * b.m[3] + a1 * b.m[7] + a2 * b.m[11] + a3;
        }
        return r;
    }

    Vec3 transformPoint(const Vec3 &p) const {
        return {
            m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3],
            m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7],
            m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]
        };
    }

    Vec3 transformDir(const Vec3 &d) const {
        return {
            m[0] * d.x + m[1] * d.y + m[2] * d.z,
            m[4] * d.x + m[5] * d.y + m[6] * d.z,
            m[8] * d.x + m[9] * d.y + m[10] * d.z
        };
    }
};

// Bone indices matching build_mannequin_asset.py (50 bones)
enum BoneId : int {
    B_ROOT = 0,
    B_SPINE_LOW = 1,
    B_SPINE_MID = 2,
    B_CHEST = 3,
    B_NECK = 4,
    B_HEAD = 5,
    B_CLAV_L = 6,
    B_UARM_L = 7,
    B_LARM_L = 8,
    B_HAND_L = 9,
    B_LFINGER_START = 10, // 10..24 (5 fingers x 3 phalanges)
    B_CLAV_R = 25,
    B_UARM_R = 26,
    B_LARM_R = 27,
    B_HAND_R = 28,
    B_RFINGER_START = 29, // 29..43 (5 fingers x 3 phalanges)
    B_THIGH_L = 44,
    B_SHIN_L = 45,
    B_FOOT_L = 46,
    B_THIGH_R = 47,
    B_SHIN_R = 48,
    B_FOOT_R = 49,
    B_COUNT = 50
};

struct BoneInfo {
    int32_t parent = -1;
    Vec3 restHead;
    Vec3 restTail;
};

struct SkinWeight4 {
    uint8_t idx[4] = {0, 0, 0, 0};
    uint8_t w[4] = {255, 0, 0, 0};
};

struct TriIdx {
    uint32_t a, b, c;
};

struct MannequinAsset {
    bool loaded = false;
    uint32_t nVerts = 0;
    uint32_t nTris = 0;
    uint32_t nBones = 0;
    uint32_t nMorphs = 0;

    std::vector<BoneInfo> bones;
    std::vector<std::vector<Vec3>> morphBoneHeadDeltas; // [morph][bone]
    std::vector<Vec3> baseVerts;
    std::vector<SkinWeight4> skin;
    std::vector<std::vector<int16_t>> morphDeltasQ; // [morph][nVerts * 3], scale 1/10000
    std::vector<TriIdx> tris;

    bool loadFromDisk() {
        QStringList candidates = {
            QCoreApplication::applicationDirPath() + QStringLiteral("/mannequin_cc0.m3d"),
            QCoreApplication::applicationDirPath() + QStringLiteral("/../share/krita/marinastudio/mannequin_cc0.m3d"),
            QStringLiteral("C:/Proyectos/MarinaStudio-install/bin/mannequin_cc0.m3d"),
            QStringLiteral("C:/Proyectos/MarinaStudio/tools/mannequin_cc0.m3d")
        };
        QByteArray data;
        for (const QString &p : candidates) {
            QFile f(p);
            if (f.exists() && f.open(QIODevice::ReadOnly)) {
                data = f.readAll();
                break;
            }
        }
        if (data.size() < 20 || std::memcmp(data.constData(), "M3D1", 4) != 0) {
            return false;
        }
        const uint8_t *ptr = reinterpret_cast<const uint8_t *>(data.constData());
        size_t off = 4;
        auto readU32 = [&]() -> uint32_t {
            uint32_t v; std::memcpy(&v, ptr + off, 4); off += 4; return v;
        };
        auto readI32 = [&]() -> int32_t {
            int32_t v; std::memcpy(&v, ptr + off, 4); off += 4; return v;
        };
        auto readF32 = [&]() -> float {
            float v; std::memcpy(&v, ptr + off, 4); off += 4; return v;
        };

        nVerts = readU32();
        nTris = readU32();
        nBones = readU32();
        nMorphs = readU32();
        if (nBones != B_COUNT || nVerts == 0 || nTris == 0) return false;

        bones.resize(nBones);
        for (uint32_t b = 0; b < nBones; ++b) {
            bones[b].parent = readI32();
            bones[b].restHead = {readF32(), readF32(), readF32()};
            bones[b].restTail = {readF32(), readF32(), readF32()};
        }

        morphBoneHeadDeltas.assign(nMorphs, std::vector<Vec3>(nBones));
        for (uint32_t m = 0; m < nMorphs; ++m) {
            for (uint32_t b = 0; b < nBones; ++b) {
                morphBoneHeadDeltas[m][b] = {readF32(), readF32(), readF32()};
            }
        }

        baseVerts.resize(nVerts);
        for (uint32_t v = 0; v < nVerts; ++v) {
            baseVerts[v] = {readF32(), readF32(), readF32()};
        }

        skin.resize(nVerts);
        std::memcpy(skin.data(), ptr + off, nVerts * sizeof(SkinWeight4));
        off += nVerts * sizeof(SkinWeight4);

        morphDeltasQ.resize(nMorphs);
        const size_t morphBytes = static_cast<size_t>(nVerts) * 3 * sizeof(int16_t);
        for (uint32_t m = 0; m < nMorphs; ++m) {
            morphDeltasQ[m].resize(static_cast<size_t>(nVerts) * 3);
            std::memcpy(morphDeltasQ[m].data(), ptr + off, morphBytes);
            off += morphBytes;
        }

        tris.resize(nTris);
        for (uint32_t t = 0; t < nTris; ++t) {
            uint16_t idx[3];
            std::memcpy(idx, ptr + off, 6);
            off += 6;
            tris[t] = {idx[0], idx[1], idx[2]};
        }
        loaded = true;
        return true;
    }
};

struct PoseState {
    int bodyType = 0;       // 0=Masculino, 1=Femenino, 2=Anime
    float muscle = 0.25f;   // 0..1
    float weight = 0.0f;    // -1 (delgado) .. +1 (robusto)
    float heightScale = 1.0f; // 0.80..1.20
    float headScale = 1.0f;   // 0.80..1.35
    int lHandPreset = 0;    // 0=Relajada, 1=Abierta, 2=Puño, 3=Señalar, 4=Paz, 5=Agarrar
    int rHandPreset = 0;
    Vec3 rootOffset = {0.0f, 0.0f, 0.0f};
    std::array<Vec3, B_COUNT> boneRot; // Euler XYZ deg per bone

    PoseState() { resetPose(); }

    void resetPose() {
        rootOffset = {0.0f, 0.0f, 0.0f};
        for (auto &r : boneRot) r = {0.0f, 0.0f, 0.0f};
        applyHandPreset(true, lHandPreset);
        applyHandPreset(false, rHandPreset);
    }

    void applyHandPreset(bool isLeft, int preset) {
        if (isLeft) lHandPreset = preset;
        else rHandPreset = preset;
        const int base = isLeft ? B_LFINGER_START : B_RFINGER_START;
        // Sign so curling fingers bends inward toward the palm
        const float s = isLeft ? -1.0f : 1.0f;

        auto setFinger = [&](int fIdx, float curl1, float curl2, float curl3, float spreadZ = 0.0f) {
            const int b = base + fIdx * 3;
            if (fIdx == 0) {
                // Thumb curls across palm
                boneRot[b + 0] = {curl1 * 0.4f, s * curl1 * 0.6f, s * (curl1 * 0.35f + spreadZ)};
                boneRot[b + 1] = {curl2 * 0.3f, s * curl2 * 0.5f, s * curl2 * 0.45f};
                boneRot[b + 2] = {curl3 * 0.2f, s * curl3 * 0.4f, s * curl3 * 0.4f};
            } else {
                // Fingers 2..5 curl primarily around Z/X inward
                boneRot[b + 0] = {curl1 * 0.25f, 0.0f, s * curl1 + s * spreadZ};
                boneRot[b + 1] = {curl2 * 0.20f, 0.0f, s * curl2};
                boneRot[b + 2] = {curl3 * 0.15f, 0.0f, s * curl3};
            }
        };

        if (preset == 0) { // Relajada
            setFinger(0, 12, 10, 8);
            setFinger(1, 14, 18, 12);
            setFinger(2, 18, 22, 14);
            setFinger(3, 22, 26, 16);
            setFinger(4, 26, 30, 18);
        } else if (preset == 1) { // Abierta
            for (int f = 0; f < 5; ++f) setFinger(f, -4, -2, 0, (f - 2) * 3.0f);
        } else if (preset == 2) { // Puño
            setFinger(0, 48, 42, 35);
            for (int f = 1; f < 5; ++f) setFinger(f, 75, 85, 65);
        } else if (preset == 3) { // Señalar
            setFinger(0, 35, 30, 20);
            setFinger(1, -5, 0, 0);
            for (int f = 2; f < 5; ++f) setFinger(f, 75, 85, 65);
        } else if (preset == 4) { // Paz (V)
            setFinger(0, 40, 35, 25);
            setFinger(1, -4, 0, 0, -8.0f);
            setFinger(2, -4, 0, 0, 8.0f);
            setFinger(3, 75, 85, 65);
            setFinger(4, 75, 85, 65);
        } else if (preset == 5) { // Agarrar
            setFinger(0, 30, 28, 22);
            for (int f = 1; f < 5; ++f) setFinger(f, 45, 55, 42);
        }
    }
};

struct ExternalMesh {
    bool active = false;
    std::vector<Vec3> verts;
    std::vector<Vec3> norms;
    std::vector<TriIdx> tris;

    void recomputeNormals() {
        norms.assign(verts.size(), Vec3(0, 0, 0));
        for (const auto &t : tris) {
            const Vec3 n = cross3(verts[t.b] - verts[t.a], verts[t.c] - verts[t.a]);
            norms[t.a] += n; norms[t.b] += n; norms[t.c] += n;
        }
        for (auto &n : norms) n = norm3(n);
    }
};

// Fast Z-Buffer Software Rasterizer + Interactive 3D Viewport
class Sculpted3DViewport : public QWidget
{
public:
    MannequinAsset asset;
    ExternalMesh extMesh;
    PoseState pose;

    // Camera & Studio Lighting
    float camYaw = 18.0f;
    float camPitch = -6.0f;
    float camDist = 2.65f;
    float camPanX = 0.0f;
    float camPanY = 0.88f;
    float fovDeg = 42.0f;

    float lightAzimuth = 35.0f;
    float lightElevation = 42.0f;
    int shadingMode = 0; // 0 = Arcilla CSP, 1 = Cel-Shading Anime, 2 = Silueta LT
    bool showGrid = true;
    bool showShadow = true;
    bool showHandles = true;
    bool showHeadGuides = true;

    int selectedBone = B_UARM_L;

    // Deformed mesh buffers (reused across frames, zero per-frame alloc)
    std::vector<Vec3> morphedVerts;
    std::vector<Vec3> morphedRestHead;
    std::vector<Mat34> boneWorld;
    std::vector<Vec3> worldJointPos;
    std::vector<Vec3> skinnedVerts;
    std::vector<Vec3> skinnedNorms;
    bool morphDirty = true;
    bool skinDirty = true;

    // Software rasterizer buffers
    QImage frameImg;
    std::vector<float> zBuf;
    std::vector<Vec3> nBuf;
    std::vector<QPointF> projPts;
    std::vector<float> projDepth;
    std::vector<uint8_t> projValid;

    // Interactive handle hit areas
    struct HandleInfo {
        int boneId;
        const char *label;
        QPointF screenPt;
        bool visible = false;
    };
    std::vector<HandleInfo> handles;

    std::function<void()> onSelectionOrPoseChanged;

    explicit Sculpted3DViewport(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(320, 360);
        setMouseTracking(true);
        asset.loadFromDisk();
        if (asset.loaded) {
            morphedVerts.resize(asset.nVerts);
            skinnedVerts.resize(asset.nVerts);
            skinnedNorms.resize(asset.nVerts);
            morphedRestHead.resize(asset.nBones);
            boneWorld.resize(asset.nBones);
            worldJointPos.resize(asset.nBones);
        }
        handles = {
            {B_HEAD,    "Cabeza",   {}, false},
            {B_CHEST,   "Pecho",    {}, false},
            {B_ROOT,    "Pelvis",   {}, false},
            {B_UARM_L,  "Hombro I", {}, false},
            {B_LARM_L,  "Codo I",   {}, false},
            {B_HAND_L,  "Mano I",   {}, false},
            {B_UARM_R,  "Hombro D", {}, false},
            {B_LARM_R,  "Codo D",   {}, false},
            {B_HAND_R,  "Mano D",   {}, false},
            {B_SHIN_L,  "Rodilla I",{}, false},
            {B_FOOT_L,  "Pie I",    {}, false},
            {B_SHIN_R,  "Rodilla D",{}, false},
            {B_FOOT_R,  "Pie D",    {}, false}
        };
    }

    void markMorphDirty() { morphDirty = true; skinDirty = true; update(); }
    void markSkinDirty()  { skinDirty = true; update(); }

    void updateMorphs() {
        if (!asset.loaded || !morphDirty) return;
        const float qInv = 1.0f / 10000.0f;
        const int bodyMorph = std::max(0, std::min(2, pose.bodyType)); // 0=Male,1=Female,2=Anime
        const float wMuscle = std::max(0.0f, std::min(1.0f, pose.muscle));
        const float wHeavy = pose.weight > 0.0f ? pose.weight : 0.0f;
        const float wSlim  = pose.weight < 0.0f ? -pose.weight : 0.0f;

        const auto &mBody = asset.morphDeltasQ[bodyMorph];
        const auto &mMusc = asset.morphDeltasQ[3];
        const auto &mHeav = asset.morphDeltasQ[4];
        const auto &mSlim = asset.morphDeltasQ[5];

        // First compute morphed bone heads
        for (uint32_t b = 0; b < asset.nBones; ++b) {
            Vec3 h = asset.bones[b].restHead;
            h += asset.morphBoneHeadDeltas[bodyMorph][b];
            h += asset.morphBoneHeadDeltas[3][b] * wMuscle;
            h += asset.morphBoneHeadDeltas[4][b] * wHeavy;
            h += asset.morphBoneHeadDeltas[5][b] * wSlim;
            h.y *= pose.heightScale;
            morphedRestHead[b] = h;
        }

        const Vec3 neckH = morphedRestHead[B_NECK];
        const Vec3 headH = morphedRestHead[B_HEAD];
        const float hsDelta = pose.headScale - 1.0f;

        for (uint32_t v = 0; v < asset.nVerts; ++v) {
            const size_t k = static_cast<size_t>(v) * 3;
            Vec3 p = asset.baseVerts[v];
            p.x += (mBody[k + 0] + mMusc[k + 0] * wMuscle + mHeav[k + 0] * wHeavy + mSlim[k + 0] * wSlim) * qInv;
            p.y += (mBody[k + 1] + mMusc[k + 1] * wMuscle + mHeav[k + 1] * wHeavy + mSlim[k + 1] * wSlim) * qInv;
            p.z += (mBody[k + 2] + mMusc[k + 2] * wMuscle + mHeav[k + 2] * wHeavy + mSlim[k + 2] * wSlim) * qInv;
            p.y *= pose.heightScale;

            // Head-to-body ratio scaling smoothly blended above neck
            if (std::fabs(hsDelta) > 0.001f && p.y > neckH.y) {
                const float blend = std::min(1.0f, (p.y - neckH.y) / 0.08f);
                p.x += (p.x - headH.x) * hsDelta * blend;
                p.y += (p.y - headH.y) * hsDelta * blend;
                p.z += (p.z - headH.z) * hsDelta * blend;
            }
            morphedVerts[v] = p;
        }
        morphDirty = false;
        skinDirty = true;
    }

    void updateSkinning() {
        if (!asset.loaded) return;
        if (morphDirty) updateMorphs();
        if (!skinDirty) return;

        // 1. Compute world matrices in strict topological order (parent < b)
        for (uint32_t b = 0; b < asset.nBones; ++b) {
            const int p = asset.bones[b].parent;
            const Vec3 &h = morphedRestHead[b];
            const Vec3 &rot = pose.boneRot[b];
            Mat34 local = Mat34::translate(h)
                        * Mat34::fromEulerDeg(rot.x, rot.y, rot.z)
                        * Mat34::translate(Vec3(-h.x, -h.y, -h.z));
            if (p < 0) {
                boneWorld[b] = Mat34::translate(pose.rootOffset) * local;
            } else {
                boneWorld[b] = boneWorld[p] * local;
            }
            worldJointPos[b] = boneWorld[b].transformPoint(h);
        }

        // 2. Linear Blend Skinning (LBS) over all 13,524 vertices
        for (uint32_t v = 0; v < asset.nVerts; ++v) {
            const Vec3 &p = morphedVerts[v];
            const SkinWeight4 &sw = asset.skin[v];
            Vec3 out(0.0f, 0.0f, 0.0f);
            for (int k = 0; k < 4; ++k) {
                if (sw.w[k] == 0) continue;
                const float wf = static_cast<float>(sw.w[k]) * (1.0f / 255.0f);
                out += boneWorld[sw.idx[k]].transformPoint(p) * wf;
            }
            skinnedVerts[v] = out;
        }

        // Keep feet grounded lightly if rootOffset.y == 0
        // 3. Smooth per-vertex normals for studio clay Phong shading
        std::fill(skinnedNorms.begin(), skinnedNorms.end(), Vec3(0.0f, 0.0f, 0.0f));
        for (const auto &t : asset.tris) {
            const Vec3 e1 = skinnedVerts[t.b] - skinnedVerts[t.a];
            const Vec3 e2 = skinnedVerts[t.c] - skinnedVerts[t.a];
            const Vec3 n = cross3(e1, e2);
            skinnedNorms[t.a] += n;
            skinnedNorms[t.b] += n;
            skinnedNorms[t.c] += n;
        }
        for (auto &n : skinnedNorms) n = norm3(n);

        skinDirty = false;
    }

    // Camera view transform: World -> Camera space (camera looks down -Z, +Y up, +X right)
    struct CamBasis {
        Vec3 pos, right, up, fwd;
        float focal;
        float cx, cy;
    };

    CamBasis buildCamera(int w, int h) const {
        const float k = 3.1415926535f / 180.0f;
        const float cyaw = std::cos(camYaw * k), syaw = std::sin(camYaw * k);
        const float cp = std::cos(camPitch * k), sp = std::sin(camPitch * k);
        const Vec3 target(camPanX, camPanY, 0.0f);
        const Vec3 camOffset(camDist * cp * syaw, -camDist * sp, camDist * cp * cyaw);
        CamBasis cb;
        cb.pos = target + camOffset;
        cb.fwd = norm3(target - cb.pos);
        cb.right = norm3(cross3(cb.fwd, Vec3(0.0f, 1.0f, 0.0f)));
        cb.up = cross3(cb.right, cb.fwd);
        cb.focal = (0.5f * static_cast<float>(h)) / std::tan(0.5f * fovDeg * k);
        cb.cx = 0.5f * static_cast<float>(w);
        cb.cy = 0.5f * static_cast<float>(h);
        return cb;
    }

    bool projectWorld(const CamBasis &cb, const Vec3 &wp, QPointF &outPt, float &outDepth) const {
        const Vec3 rel = wp - cb.pos;
        const float z = dot3(rel, cb.fwd);
        if (z < 0.08f) return false;
        const float x = dot3(rel, cb.right);
        const float y = dot3(rel, cb.up);
        const float invZ = cb.focal / z;
        outPt = QPointF(cb.cx + x * invZ, cb.cy - y * invZ);
        outDepth = z;
        return true;
    }

    // Core high-speed C++ Z-Buffer software renderer (supports transparent output for canvas stamp & LT)
    QImage renderFrame(int w, int h, bool transparentBg, bool drawOverlays, bool storeBuffers = false) {
        if (w < 8 || h < 8) return QImage();
        if (!extMesh.active) updateSkinning();

        QImage img(w, h, QImage::Format_ARGB32);
        if (transparentBg) {
            img.fill(Qt::transparent);
        } else {
            // Subtle Clip Studio Paint dark-neutral studio gradient background
            for (int y = 0; y < h; ++y) {
                const float t = static_cast<float>(y) / static_cast<float>(h);
                const int c = static_cast<int>(44 - t * 14);
                const QRgb rowCol = qRgb(c, c + 2, c + 6);
                QRgb *scan = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < w; ++x) scan[x] = rowCol;
            }
        }

        const size_t pxCount = static_cast<size_t>(w) * static_cast<size_t>(h);
        if (zBuf.size() != pxCount) zBuf.resize(pxCount);
        std::fill(zBuf.begin(), zBuf.end(), std::numeric_limits<float>::infinity());
        if (storeBuffers) {
            if (nBuf.size() != pxCount) nBuf.resize(pxCount);
            std::fill(nBuf.begin(), nBuf.end(), Vec3(0, 0, 0));
        }

        const CamBasis cb = buildCamera(w, h);

        // Draw 3D floor perspective grid first (behind mesh)
        if (!transparentBg && showGrid) {
            QPainter gp(&img);
            gp.setRenderHint(QPainter::Antialiasing, true);
            for (int i = -6; i <= 6; ++i) {
                const float g = static_cast<float>(i) * 0.28f;
                QPointF p1, p2; float d1, d2;
                if (projectWorld(cb, Vec3(g, 0.0f, -1.68f), p1, d1) &&
                    projectWorld(cb, Vec3(g, 0.0f,  1.68f), p2, d2)) {
                    gp.setPen(QPen(i == 0 ? QColor(75, 130, 210, 145) : QColor(90, 98, 112, 75), i == 0 ? 1.4 : 1.0));
                    gp.drawLine(p1, p2);
                }
                if (projectWorld(cb, Vec3(-1.68f, 0.0f, g), p1, d1) &&
                    projectWorld(cb, Vec3( 1.68f, 0.0f, g), p2, d2)) {
                    gp.setPen(QPen(i == 0 ? QColor(200, 82, 82, 145) : QColor(90, 98, 112, 75), i == 0 ? 1.4 : 1.0));
                    gp.drawLine(p1, p2);
                }
            }
        }

        // Studio Light Direction
        const float k = 3.1415926535f / 180.0f;
        const Vec3 lightDir = norm3(Vec3(
            std::cos(lightElevation * k) * std::sin(lightAzimuth * k),
            std::sin(lightElevation * k),
            std::cos(lightElevation * k) * std::cos(lightAzimuth * k)
        ));

        const std::vector<Vec3> &verts = extMesh.active ? extMesh.verts : skinnedVerts;
        const std::vector<Vec3> &norms = extMesh.active ? extMesh.norms : skinnedNorms;
        const std::vector<TriIdx> &tris = extMesh.active ? extMesh.tris : asset.tris;

        if (!verts.empty() && !tris.empty()) {
            // Projected soft floor shadow ellipse under character
            if (!transparentBg && showShadow && !extMesh.active) {
                QPainter sp(&img);
                sp.setRenderHint(QPainter::Antialiasing, true);
                const float shOffX = -lightDir.x * 0.25f;
                const float shOffZ = -lightDir.z * 0.25f;
                QPolygonF shPoly;
                for (int s = 0; s < 20; ++s) {
                    const float a = static_cast<float>(s) * (6.2831853f / 20.0f);
                    Vec3 wp(pose.rootOffset.x + shOffX + std::cos(a) * 0.30f,
                            0.002f,
                            pose.rootOffset.z + shOffZ + std::sin(a) * 0.24f);
                    QPointF pt; float d;
                    if (projectWorld(cb, wp, pt, d)) shPoly << pt;
                }
                if (shPoly.size() >= 3) {
                    sp.setPen(Qt::NoPen);
                    sp.setBrush(QColor(12, 14, 18, 95));
                    sp.drawPolygon(shPoly);
                }
            }

            // Project all vertices once
            const size_t nv = verts.size();
            if (projPts.size() != nv) {
                projPts.resize(nv);
                projDepth.resize(nv);
                projValid.resize(nv);
            }
            for (size_t i = 0; i < nv; ++i) {
                projValid[i] = projectWorld(cb, verts[i], projPts[i], projDepth[i]) ? 1 : 0;
            }

            // Rasterize triangles with Z-buffer & smooth Phong/MatCap shading
            const Vec3 viewDir = norm3(cb.pos - Vec3(camPanX, camPanY, 0.0f));
            const Vec3 halfVec = norm3(lightDir + viewDir);

            for (const auto &tri : tris) {
                if (!projValid[tri.a] || !projValid[tri.b] || !projValid[tri.c]) continue;

                const QPointF &pa = projPts[tri.a];
                const QPointF &pb = projPts[tri.b];
                const QPointF &pc = projPts[tri.c];

                const float ax = static_cast<float>(pa.x()), ay = static_cast<float>(pa.y());
                const float bx = static_cast<float>(pb.x()), by = static_cast<float>(pb.y());
                const float cx = static_cast<float>(pc.x()), cy = static_cast<float>(pc.y());

                // Signed 2D area (backface culling)
                const float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
                if (std::fabs(area) < 0.01f) continue;
                // Check world face normal toward camera to cull backfaces cleanly regardless of winding
                const Vec3 faceN = cross3(verts[tri.b] - verts[tri.a], verts[tri.c] - verts[tri.a]);
                if (dot3(faceN, cb.pos - verts[tri.a]) <= 0.0f) continue;

                const int minX = std::max(0, static_cast<int>(std::floor(std::min({ax, bx, cx}))));
                const int maxX = std::min(w - 1, static_cast<int>(std::ceil(std::max({ax, bx, cx}))));
                const int minY = std::max(0, static_cast<int>(std::floor(std::min({ay, by, cy}))));
                const int maxY = std::min(h - 1, static_cast<int>(std::ceil(std::max({ay, by, cy}))));
                if (minX > maxX || minY > maxY) continue;

                const float invArea = 1.0f / area;
                const float za = projDepth[tri.a], zb = projDepth[tri.b], zc = projDepth[tri.c];
                const Vec3 &na = norms[tri.a], &nb = norms[tri.b], &nc = norms[tri.c];

                for (int y = minY; y <= maxY; ++y) {
                    const float py = static_cast<float>(y) + 0.5f;
                    QRgb *scan = reinterpret_cast<QRgb *>(img.scanLine(y));
                    const size_t rowOff = static_cast<size_t>(y) * static_cast<size_t>(w);

                    for (int x = minX; x <= maxX; ++x) {
                        const float px = static_cast<float>(x) + 0.5f;
                        const float w0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) * invArea;
                        if (w0 < 0.0f) continue;
                        const float w1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) * invArea;
                        if (w1 < 0.0f) continue;
                        const float w2 = 1.0f - w0 - w1;
                        if (w2 < 0.0f) continue;

                        const float z = w0 * za + w1 * zb + w2 * zc;
                        const size_t idx = rowOff + static_cast<size_t>(x);
                        if (z >= zBuf[idx]) continue;
                        zBuf[idx] = z;

                        // Smooth interpolated normal
                        Vec3 n = norm3(na * w0 + nb * w1 + nc * w2);
                        if (storeBuffers) nBuf[idx] = n;

                        const float ndotl = std::max(0.0f, dot3(n, lightDir));
                        const float ndotv = std::max(0.0f, dot3(n, viewDir));
                        const float spec = std::pow(std::max(0.0f, dot3(n, halfVec)), 28.0f) * 0.20f;
                        const float rim = std::pow(1.0f - ndotv, 2.6f) * 0.16f;
                        const float hemi = 0.5f + 0.5f * n.y; // Sky/ground ambient

                        int R, G, B;
                        if (shadingMode == 1) {
                            // Cel-Shading Anime
                            const float band = (ndotl > 0.52f) ? 0.95f : (ndotl > 0.18f ? 0.72f : 0.44f);
                            const float vcol = std::min(1.0f, band + rim * 0.5f);
                            R = static_cast<int>(218 * vcol);
                            G = static_cast<int>(224 * vcol);
                            B = static_cast<int>(236 * vcol);
                        } else if (shadingMode == 2) {
                            // Clean high-contrast reference for LT
                            const float vcol = std::min(1.0f, 0.30f + 0.65f * ndotl + rim * 0.2f);
                            R = G = B = static_cast<int>(242 * vcol);
                        } else {
                            // Clip Studio Paint 3D Drawing Figure Classic Clay
                            const float diff = 0.24f + 0.16f * hemi + 0.58f * ndotl;
                            const float rF = std::min(1.0f, diff * 0.85f + spec + rim * 0.85f);
                            const float gF = std::min(1.0f, diff * 0.88f + spec + rim * 0.92f);
                            const float bF = std::min(1.0f, diff * 0.93f + spec + rim * 1.05f);
                            R = static_cast<int>(rF * 255.0f);
                            G = static_cast<int>(gF * 255.0f);
                            B = static_cast<int>(bF * 255.0f);
                        }
                        scan[x] = qRgba(R, G, B, 255);
                    }
                }
            }

            // Optional CSP-style subtle head guide cross (centerline + eye line)
            if (showHeadGuides && !extMesh.active && asset.loaded) {
                QPainter gp(&img);
                gp.setRenderHint(QPainter::Antialiasing, true);
                gp.setPen(QPen(QColor(70, 140, 235, 130), 1.2));
                const Vec3 hc = morphedRestHead[B_HEAD] + Vec3(0.0f, 0.068f, 0.015f);
                // Vertical face centerline
                QPointF prev; bool hasPrev = false;
                for (int s = -8; s <= 8; ++s) {
                    const float a = static_cast<float>(s) * 0.14f;
                    Vec3 pLocal = hc + Vec3(0.0f, std::sin(a) * 0.105f, std::cos(a) * 0.112f);
                    Vec3 pW = boneWorld[B_HEAD].transformPoint(pLocal);
                    QPointF sp; float d;
                    if (projectWorld(cb, pW, sp, d)) {
                        const int ix = std::max(0, std::min(w - 1, static_cast<int>(sp.x())));
                        const int iy = std::max(0, std::min(h - 1, static_cast<int>(sp.y())));
                        if (d <= zBuf[static_cast<size_t>(iy) * w + ix] + 0.03f) {
                            if (hasPrev) gp.drawLine(prev, sp);
                            prev = sp; hasPrev = true;
                        } else {
                            hasPrev = false;
                        }
                    }
                }
                // Horizontal eye line
                hasPrev = false;
                for (int s = -8; s <= 8; ++s) {
                    const float a = static_cast<float>(s) * 0.14f;
                    Vec3 pLocal = hc + Vec3(std::sin(a) * 0.095f, 0.005f, std::cos(a) * 0.112f);
                    Vec3 pW = boneWorld[B_HEAD].transformPoint(pLocal);
                    QPointF sp; float d;
                    if (projectWorld(cb, pW, sp, d)) {
                        const int ix = std::max(0, std::min(w - 1, static_cast<int>(sp.x())));
                        const int iy = std::max(0, std::min(h - 1, static_cast<int>(sp.y())));
                        if (d <= zBuf[static_cast<size_t>(iy) * w + ix] + 0.03f) {
                            if (hasPrev) gp.drawLine(prev, sp);
                            prev = sp; hasPrev = true;
                        } else {
                            hasPrev = false;
                        }
                    }
                }
            }
        }

        // Draw Interactive IK Handles & 3D Rotation Gizmo Rings (X Red, Y Green, Z Blue)
        if (drawOverlays && !extMesh.active && asset.loaded) {
            QPainter op(&img);
            op.setRenderHint(QPainter::Antialiasing, true);

            // 1. 3D Rotation Gizmo rings around selectedBone
            if (selectedBone >= 0 && selectedBone < B_COUNT) {
                const Vec3 pivot = worldJointPos[selectedBone];
                const float rGizmo = 0.14f;
                auto drawRing = [&](const Vec3 &uAxis, const Vec3 &vAxis, const QColor &col) {
                    op.setPen(QPen(col, 1.8));
                    QPointF prev; bool first = true;
                    for (int s = 0; s <= 28; ++s) {
                        const float a = static_cast<float>(s) * (6.2831853f / 28.0f);
                        const Vec3 wp = pivot + uAxis * (std::cos(a) * rGizmo) + vAxis * (std::sin(a) * rGizmo);
                        QPointF sp; float d;
                        if (projectWorld(cb, wp, sp, d)) {
                            if (!first) op.drawLine(prev, sp);
                            prev = sp; first = false;
                        } else {
                            first = true;
                        }
                    }
                };
                drawRing(Vec3(0, 1, 0), Vec3(0, 0, 1), QColor(235, 78, 78, 210));  // X ring (Red)
                drawRing(Vec3(1, 0, 0), Vec3(0, 0, 1), QColor(78, 215, 108, 210)); // Y ring (Green)
                drawRing(Vec3(1, 0, 0), Vec3(0, 1, 0), QColor(78, 152, 245, 210)); // Z ring (Blue)
            }

            // 2. IK Joint Nodes
            if (showHandles) {
                for (auto &hi : handles) {
                    QPointF sp; float d;
                    hi.visible = projectWorld(cb, worldJointPos[hi.boneId], sp, d);
                    hi.screenPt = sp;
                    if (!hi.visible) continue;
                    const bool isSel = (hi.boneId == selectedBone);
                    const float rad = isSel ? 7.0f : 5.0f;
                    op.setPen(QPen(Qt::white, isSel ? 2.0 : 1.3));
                    op.setBrush(isSel ? QColor(245, 158, 11, 235) : QColor(42, 130, 218, 200));
                    op.drawEllipse(sp, rad, rad);
                }
            }

            // HUD status bar
            op.setPen(QColor(210, 218, 230, 195));
            op.setFont(QFont(QStringLiteral("Segoe UI"), 8));
            op.drawText(8, h - 8,
                        QStringLiteral("Izq: Orbitar / Arrastrar nodo IK  •  Der: Pan  •  Rueda: Zoom  •  27k tris LBS"));
        }

        return img;
    }

    // Clip Studio Paint EX-grade LT Extraction (Depth + Normal Discontinuity + Screentone)
    QImage renderLTLineart(int w, int h, bool withScreentone) {
        QImage colorRef = renderFrame(w, h, true, false, true);
        QImage out(w, h, QImage::Format_ARGB32);
        out.fill(Qt::transparent);

        for (int y = 1; y < h - 1; ++y) {
            QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
            const QRgb *src = reinterpret_cast<const QRgb *>(colorRef.constScanLine(y));
            for (int x = 1; x < w - 1; ++x) {
                const size_t idx = static_cast<size_t>(y) * w + x;
                const float zc = zBuf[idx];
                const bool hit = std::isfinite(zc);

                const float zL = zBuf[idx - 1], zR = zBuf[idx + 1];
                const float zU = zBuf[idx - w], zD = zBuf[idx + w];

                // 1. Silhouette edge (depth jump or background boundary)
                bool isSilhouette = false;
                if (hit) {
                    if (!std::isfinite(zL) || !std::isfinite(zR) || !std::isfinite(zU) || !std::isfinite(zD)) {
                        isSilhouette = true;
                    } else {
                        const float dz = std::max({std::fabs(zc - zL), std::fabs(zc - zR),
                                                   std::fabs(zc - zU), std::fabs(zc - zD)});
                        if (dz > 0.042f) isSilhouette = true;
                    }
                }

                // 2. Internal anatomical crease edge (normal angle jump)
                float crease = 0.0f;
                if (hit && !isSilhouette) {
                    const Vec3 &nc = nBuf[idx];
                    const float dMin = std::min({
                        dot3(nc, nBuf[idx - 1]), dot3(nc, nBuf[idx + 1]),
                        dot3(nc, nBuf[idx - w]), dot3(nc, nBuf[idx + w])
                    });
                    if (dMin < 0.80f) crease = std::min(1.0f, (0.80f - dMin) * 5.0f);
                }

                if (isSilhouette) {
                    dst[x] = qRgba(12, 14, 18, 255);
                } else if (crease > 0.15f) {
                    dst[x] = qRgba(24, 28, 36, static_cast<int>(crease * 235.0f));
                } else if (hit && withScreentone) {
                    const int lum = qGray(src[x]);
                    if (lum < 115 && ((x + y) % 4 == 0 && (x - y + 1024) % 4 == 0)) {
                        dst[x] = qRgba(25, 28, 35, 165);
                    } else if (lum < 155 && ((x + y) % 6 == 0 && (x - y + 1024) % 6 == 0)) {
                        dst[x] = qRgba(40, 44, 52, 110);
                    }
                }
            }
        }
        return out;
    }

    bool loadExternalObj(const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
        ExternalMesh m;
        QTextStream in(&f);
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QLatin1String("v "))) {
                const QStringList p = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                if (p.size() >= 4) {
                    Vec3 v(p[1].toFloat(), p[2].toFloat(), p[3].toFloat());
                    m.verts.push_back(v);
                    minX = std::min(minX, v.x); maxX = std::max(maxX, v.x);
                    minY = std::min(minY, v.y); maxY = std::max(maxY, v.y);
                    minZ = std::min(minZ, v.z); maxZ = std::max(maxZ, v.z);
                }
            } else if (line.startsWith(QLatin1String("f "))) {
                const QStringList p = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                std::vector<uint32_t> idx;
                for (int i = 1; i < p.size(); ++i) {
                    int vi = p[i].split(QLatin1Char('/')).first().toInt();
                    if (vi < 0) vi = static_cast<int>(m.verts.size()) + vi;
                    else vi -= 1;
                    if (vi >= 0 && vi < static_cast<int>(m.verts.size())) idx.push_back(static_cast<uint32_t>(vi));
                }
                for (size_t i = 1; i + 1 < idx.size(); ++i) {
                    m.tris.push_back({idx[0], idx[i], idx[i + 1]});
                }
            }
        }
        if (m.verts.empty() || m.tris.empty()) return false;
        const float cx = 0.5f * (minX + maxX);
        const float cz = 0.5f * (minZ + maxZ);
        const float span = std::max({maxX - minX, maxY - minY, maxZ - minZ, 0.001f});
        const float sc = 1.70f / span;
        for (auto &v : m.verts) {
            v = Vec3((v.x - cx) * sc, (v.y - minY) * sc, (v.z - cz) * sc);
        }
        m.recomputeNormals();
        m.active = true;
        extMesh = std::move(m);
        update();
        return true;
    }

    bool loadExternalStl(const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return false;
        QByteArray d = f.readAll();
        if (d.size() < 84) return false;
        uint32_t nTris = 0;
        std::memcpy(&nTris, d.constData() + 80, 4);
        if (static_cast<size_t>(d.size()) < 84 + static_cast<size_t>(nTris) * 50) return false;
        ExternalMesh m;
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        const char *p = d.constData() + 84;
        for (uint32_t t = 0; t < nTris; ++t) {
            float v[9];
            std::memcpy(v, p + 12, 36);
            p += 50;
            const uint32_t base = static_cast<uint32_t>(m.verts.size());
            for (int k = 0; k < 3; ++k) {
                Vec3 pt(v[k * 3], v[k * 3 + 2], v[k * 3 + 1]);
                m.verts.push_back(pt);
                minX = std::min(minX, pt.x); maxX = std::max(maxX, pt.x);
                minY = std::min(minY, pt.y); maxY = std::max(maxY, pt.y);
                minZ = std::min(minZ, pt.z); maxZ = std::max(maxZ, pt.z);
            }
            m.tris.push_back({base, base + 1, base + 2});
        }
        const float cx = 0.5f * (minX + maxX);
        const float cz = 0.5f * (minZ + maxZ);
        const float span = std::max({maxX - minX, maxY - minY, maxZ - minZ, 0.001f});
        const float sc = 1.70f / span;
        for (auto &v : m.verts) v = Vec3((v.x - cx) * sc, (v.y - minY) * sc, (v.z - cz) * sc);
        m.recomputeNormals();
        m.active = true;
        extMesh = std::move(m);
        update();
        return true;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (!asset.loaded && !extMesh.active) {
            p.fillRect(rect(), QColor(32, 35, 42));
            p.setPen(Qt::white);
            p.drawText(rect(), Qt::AlignCenter,
                       QStringLiteral("No se encontró mannequin_cc0.m3d\nReinstala o carga un .OBJ/.STL"));
            return;
        }
        frameImg = renderFrame(width(), height(), false, true, false);
        p.drawImage(0, 0, frameImg);
    }

    void mousePressEvent(QMouseEvent *ev) override {
        lastMouse = ev->pos();
        draggingHandleBone = -1;
        dragMode = 0;

        if (ev->button() == Qt::LeftButton && !extMesh.active && showHandles) {
            // Check IK handle hit
            for (const auto &hi : handles) {
                if (!hi.visible) continue;
                const QPointF d = ev->pos() - hi.screenPt;
                if (d.x() * d.x() + d.y() * d.y() <= 144.0) { // 12px hit radius
                    selectedBone = hi.boneId;
                    draggingHandleBone = hi.boneId;
                    dragMode = 3; // IK / bone drag
                    if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
                    update();
                    return;
                }
            }
        }
        if (ev->button() == Qt::RightButton || (ev->button() == Qt::LeftButton && (ev->modifiers() & Qt::ShiftModifier))) {
            dragMode = 2; // Pan
        } else if (ev->button() == Qt::LeftButton) {
            dragMode = 1; // Orbit
        }
    }

    void mouseMoveEvent(QMouseEvent *ev) override {
        const QPoint delta = ev->pos() - lastMouse;
        lastMouse = ev->pos();

        if (dragMode == 1) {
            camYaw -= delta.x() * 0.65f;
            camPitch = std::max(-78.0f, std::min(78.0f, camPitch + delta.y() * 0.55f));
            update();
        } else if (dragMode == 2) {
            camPanX -= delta.x() * 0.0035f * camDist;
            camPanY += delta.y() * 0.0035f * camDist;
            update();
        } else if (dragMode == 3 && draggingHandleBone >= 0) {
            // Direct intuitive IK / bone posing on drag
            const float dx = static_cast<float>(delta.x()) * 0.55f;
            const float dy = static_cast<float>(delta.y()) * 0.55f;
            auto clamp = [](float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); };
            if (draggingHandleBone == B_HAND_L) {
                pose.boneRot[B_UARM_L].x = clamp(pose.boneRot[B_UARM_L].x - dy * 0.7f, -155.0f, 90.0f);
                pose.boneRot[B_UARM_L].z = clamp(pose.boneRot[B_UARM_L].z + dx * 0.7f, -95.0f, 110.0f);
                pose.boneRot[B_LARM_L].x = clamp(pose.boneRot[B_LARM_L].x - dy * 0.45f, -135.0f, 10.0f);
            } else if (draggingHandleBone == B_HAND_R) {
                pose.boneRot[B_UARM_R].x = clamp(pose.boneRot[B_UARM_R].x - dy * 0.7f, -155.0f, 90.0f);
                pose.boneRot[B_UARM_R].z = clamp(pose.boneRot[B_UARM_R].z + dx * 0.7f, -110.0f, 95.0f);
                pose.boneRot[B_LARM_R].x = clamp(pose.boneRot[B_LARM_R].x - dy * 0.45f, -135.0f, 10.0f);
            } else if (draggingHandleBone == B_FOOT_L) {
                pose.boneRot[B_THIGH_L].x = clamp(pose.boneRot[B_THIGH_L].x + dy * 0.7f, -125.0f, 65.0f);
                pose.boneRot[B_THIGH_L].z = clamp(pose.boneRot[B_THIGH_L].z + dx * 0.5f, -45.0f, 65.0f);
                pose.boneRot[B_SHIN_L].x = clamp(pose.boneRot[B_SHIN_L].x - dy * 0.6f, 0.0f, 135.0f);
            } else if (draggingHandleBone == B_FOOT_R) {
                pose.boneRot[B_THIGH_R].x = clamp(pose.boneRot[B_THIGH_R].x + dy * 0.7f, -125.0f, 65.0f);
                pose.boneRot[B_THIGH_R].z = clamp(pose.boneRot[B_THIGH_R].z + dx * 0.5f, -65.0f, 45.0f);
                pose.boneRot[B_SHIN_R].x = clamp(pose.boneRot[B_SHIN_R].x - dy * 0.6f, 0.0f, 135.0f);
            } else if (draggingHandleBone == B_HEAD) {
                pose.boneRot[B_HEAD].y = clamp(pose.boneRot[B_HEAD].y + dx, -75.0f, 75.0f);
                pose.boneRot[B_HEAD].x = clamp(pose.boneRot[B_HEAD].x + dy, -55.0f, 55.0f);
            } else if (draggingHandleBone == B_CHEST) {
                pose.boneRot[B_SPINE_MID].x = clamp(pose.boneRot[B_SPINE_MID].x + dy * 0.6f, -55.0f, 65.0f);
                pose.boneRot[B_SPINE_MID].y = clamp(pose.boneRot[B_SPINE_MID].y + dx * 0.6f, -60.0f, 60.0f);
            } else if (draggingHandleBone == B_ROOT) {
                pose.boneRot[B_ROOT].y = clamp(pose.boneRot[B_ROOT].y + dx * 0.7f, -180.0f, 180.0f);
                pose.boneRot[B_ROOT].x = clamp(pose.boneRot[B_ROOT].x + dy * 0.5f, -60.0f, 60.0f);
            } else {
                pose.boneRot[draggingHandleBone].x = clamp(pose.boneRot[draggingHandleBone].x + dy, -160.0f, 160.0f);
                pose.boneRot[draggingHandleBone].y = clamp(pose.boneRot[draggingHandleBone].y + dx, -160.0f, 160.0f);
            }
            markSkinDirty();
            if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override {
        dragMode = 0;
        draggingHandleBone = -1;
    }

    void wheelEvent(QWheelEvent *ev) override {
        const float delta = static_cast<float>(ev->angleDelta().y()) / 120.0f;
        camDist = std::max(0.75f, std::min(6.5f, camDist - delta * 0.22f));
        update();
    }

private:
    QPoint lastMouse;
    int dragMode = 0;
    int draggingHandleBone = -1;
};

// Apply full-body studio pose presets
inline void applyBodyPreset(PoseState &p, int presetIdx) {
    p.resetPose();
    if (presetIdx == 1) { // Caminando
        p.boneRot[B_SPINE_MID] = {6, -8, 0};
        p.boneRot[B_HEAD]      = {-4, 8, 0};
        p.boneRot[B_UARM_L]    = {-24, 0, -26};
        p.boneRot[B_LARM_L]    = {-28, 0, 0};
        p.boneRot[B_UARM_R]    = {26, 0, 26};
        p.boneRot[B_LARM_R]    = {-18, 0, 0};
        p.boneRot[B_THIGH_L]   = {-28, 0, -3};
        p.boneRot[B_SHIN_L]    = {16, 0, 0};
        p.boneRot[B_THIGH_R]   = {22, 0, 3};
        p.boneRot[B_SHIN_R]    = {28, 0, 0};
    } else if (presetIdx == 2) { // Sentado
        p.rootOffset = {0.0f, -0.38f, 0.0f};
        p.boneRot[B_SPINE_MID] = {8, 0, 0};
        p.boneRot[B_UARM_L]    = {-22, 0, -22};
        p.boneRot[B_LARM_L]    = {-48, 0, 0};
        p.boneRot[B_UARM_R]    = {-22, 0, 22};
        p.boneRot[B_LARM_R]    = {-48, 0, 0};
        p.boneRot[B_THIGH_L]   = {-86, 0, -6};
        p.boneRot[B_SHIN_L]    = {88, 0, 0};
        p.boneRot[B_THIGH_R]   = {-86, 0, 6};
        p.boneRot[B_SHIN_R]    = {88, 0, 0};
    } else if (presetIdx == 3) { // Acción / Combate
        p.rootOffset = {0.0f, -0.14f, 0.0f};
        p.boneRot[B_ROOT]      = {10, 22, 0};
        p.boneRot[B_SPINE_MID] = {14, -26, -6};
        p.boneRot[B_HEAD]      = {-10, 18, 4};
        p.boneRot[B_UARM_L]    = {-78, -18, -18};
        p.boneRot[B_LARM_L]    = {-85, 0, 0};
        p.boneRot[B_UARM_R]    = {34, 15, 36};
        p.boneRot[B_LARM_R]    = {-52, 0, 0};
        p.boneRot[B_THIGH_L]   = {-48, -10, -12};
        p.boneRot[B_SHIN_L]    = {54, 0, 0};
        p.boneRot[B_THIGH_R]   = {32, 12, 14};
        p.boneRot[B_SHIN_R]    = {24, 0, 0};
        p.applyHandPreset(true, 2);
        p.applyHandPreset(false, 2);
    } else if (presetIdx == 4) { // Salto Dinámico
        p.rootOffset = {0.0f, 0.12f, 0.0f};
        p.boneRot[B_ROOT]      = {-12, -16, 4};
        p.boneRot[B_SPINE_MID] = {-14, 14, 0};
        p.boneRot[B_UARM_L]    = {-128, 0, 22};
        p.boneRot[B_LARM_L]    = {-32, 0, 0};
        p.boneRot[B_UARM_R]    = {36, 0, 38};
        p.boneRot[B_LARM_R]    = {-62, 0, 0};
        p.boneRot[B_THIGH_L]   = {-78, 0, -12};
        p.boneRot[B_SHIN_L]    = {108, 0, 0};
        p.boneRot[B_THIGH_R]   = {28, 0, 12};
        p.boneRot[B_SHIN_R]    = {46, 0, 0};
        p.applyHandPreset(true, 1);
        p.applyHandPreset(false, 2);
    } else if (presetIdx == 5) { // Heroica (Contraposto)
        p.boneRot[B_ROOT]      = {0, -12, -4};
        p.boneRot[B_SPINE_MID] = {-5, 16, 6};
        p.boneRot[B_HEAD]      = {2, -10, -4};
        p.boneRot[B_UARM_L]    = {10, 0, -32};
        p.boneRot[B_LARM_L]    = {-24, 0, 0};
        p.boneRot[B_UARM_R]    = {16, 0, 38};
        p.boneRot[B_LARM_R]    = {-74, 0, 24};
        p.boneRot[B_THIGH_L]   = {6, 0, -8};
        p.boneRot[B_SHIN_L]    = {8, 0, 0};
        p.boneRot[B_THIGH_R]   = {-14, 0, 6};
        p.boneRot[B_SHIN_R]    = {22, 0, 0};
        p.applyHandPreset(true, 0);
        p.applyHandPreset(false, 5);
    }
}

// Create the complete CSP-style 3D Studio Docker
inline QDockWidget *create3DStudioDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    auto *dock = new QDockWidget(QStringLiteral("Estudio 3D + IK + LT"), win);
    dock->setObjectName(QStringLiteral("MarinaStudio3DDocker"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *root = new QWidget(dock);
    auto *mainLay = new QVBoxLayout(root);
    mainLay->setContentsMargins(4, 4, 4, 4);
    mainLay->setSpacing(4);

    auto *vp = new Sculpted3DViewport(root);
    mainLay->addWidget(vp, 1);

    // Quick Action Bar (Stamp 3D + Extract LT + Load OBJ/STL)
    auto *actRow = new QHBoxLayout();
    actRow->setSpacing(4);
    auto *btnStamp = new QPushButton(QStringLiteral("Estampar 3D"), root);
    btnStamp->setToolTip(QStringLiteral("Renderiza el maniquí en alta resolución transparente y lo pega como capa"));
    auto *btnLT = new QPushButton(QStringLiteral("Extraer LT"), root);
    btnLT->setToolTip(QStringLiteral("Extrae Lineart limpio por Z-Buffer + Normales (+ Trama opcional)"));
    auto *btnObj = new QPushButton(QStringLiteral("OBJ/STL"), root);
    btnObj->setToolTip(QStringLiteral("Cargar modelo 3D externo (.obj / .stl)"));
    auto *btnPhoto = new QPushButton(QStringLiteral("Foto→Pose"), root);
    btnPhoto->setToolTip(QStringLiteral("Estimar pose desde una fotografía de referencia"));
    actRow->addWidget(btnStamp);
    actRow->addWidget(btnLT);
    actRow->addWidget(btnObj);
    actRow->addWidget(btnPhoto);
    mainLay->addLayout(actRow);

    // Compact 3-Tab Studio Inspector (Cuerpo / Pose & Dedos / Luz & Cámara)
    auto *tabs = new QTabWidget(root);
    tabs->setMaximumHeight(245);

    auto makeSliderRow = [](QWidget *parent, const QString &label, int lo, int hi, int val) -> std::pair<QHBoxLayout *, QSlider *> {
        auto *row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        auto *lbl = new QLabel(label, parent);
        lbl->setFixedWidth(74);
        auto *sl = new QSlider(Qt::Horizontal, parent);
        sl->setRange(lo, hi);
        sl->setValue(val);
        auto *valLbl = new QLabel(QString::number(val), parent);
        valLbl->setFixedWidth(34);
        valLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QObject::connect(sl, &QSlider::valueChanged, valLbl, [valLbl](int v) { valLbl->setText(QString::number(v)); });
        row->addWidget(lbl);
        row->addWidget(sl, 1);
        row->addWidget(valLbl);
        return {row, sl};
    };

    // --- TAB 1: CUERPO Y PROPORCIONES ---
    auto *tabBody = new QWidget(tabs);
    auto *bLay = new QVBoxLayout(tabBody);
    bLay->setContentsMargins(6, 6, 6, 6);
    bLay->setSpacing(4);

    auto *typeRow = new QHBoxLayout();
    typeRow->addWidget(new QLabel(QStringLiteral("Tipo:"), tabBody));
    auto *cbBodyType = new QComboBox(tabBody);
    cbBodyType->addItems({QStringLiteral("Masculino (CSP)"), QStringLiteral("Femenino (CSP)"), QStringLiteral("Anime / Manga")});
    typeRow->addWidget(cbBodyType, 1);
    auto *btnMannequinReset = new QPushButton(QStringLiteral("Maniquí"), tabBody);
    btnMannequinReset->setToolTip(QStringLiteral("Volver al maniquí esculpido si cargaste un OBJ externo"));
    typeRow->addWidget(btnMannequinReset);
    bLay->addLayout(typeRow);

    auto [rMusc, slMuscle] = makeSliderRow(tabBody, QStringLiteral("Músculo"), 0, 100, 25);
    auto [rWeight, slWeight] = makeSliderRow(tabBody, QStringLiteral("Peso"), -100, 100, 0);
    auto [rHeight, slHeight] = makeSliderRow(tabBody, QStringLiteral("Altura %"), 80, 120, 100);
    auto [rHead, slHead] = makeSliderRow(tabBody, QStringLiteral("Cabeza %"), 80, 135, 100);
    bLay->addLayout(rMusc);
    bLay->addLayout(rWeight);
    bLay->addLayout(rHeight);
    bLay->addLayout(rHead);
    bLay->addStretch();
    tabs->addTab(tabBody, QStringLiteral("Cuerpo"));

    // --- TAB 2: POSE, HUESOS Y DEDOS ---
    auto *tabPose = new QWidget(tabs);
    auto *pLay = new QVBoxLayout(tabPose);
    pLay->setContentsMargins(6, 6, 6, 6);
    pLay->setSpacing(4);

    auto *presetRow = new QHBoxLayout();
    presetRow->addWidget(new QLabel(QStringLiteral("Pose:"), tabPose));
    auto *cbPose = new QComboBox(tabPose);
    cbPose->addItems({
        QStringLiteral("De pie (A-Pose)"),
        QStringLiteral("Caminando"),
        QStringLiteral("Sentado"),
        QStringLiteral("Acción / Combate"),
        QStringLiteral("Salto Dinámico"),
        QStringLiteral("Heroica (Contraposto)")
    });
    presetRow->addWidget(cbPose, 1);
    auto *btnResetPose = new QPushButton(QStringLiteral("Reset"), tabPose);
    presetRow->addWidget(btnResetPose);
    pLay->addLayout(presetRow);

    auto *boneRow = new QHBoxLayout();
    boneRow->addWidget(new QLabel(QStringLiteral("Hueso:"), tabPose));
    auto *cbBone = new QComboBox(tabPose);
    struct BoneEntry { const char *name; int id; };
    static const BoneEntry boneEntries[] = {
        {"Pelvis (Root)", B_ROOT}, {"Cintura", B_SPINE_LOW}, {"Torso / Pecho", B_SPINE_MID},
        {"Cuello", B_NECK}, {"Cabeza", B_HEAD},
        {"Hombro Izq", B_UARM_L}, {"Codo Izq", B_LARM_L}, {"Muñeca Izq", B_HAND_L},
        {"Hombro Der", B_UARM_R}, {"Codo Der", B_LARM_R}, {"Muñeca Der", B_HAND_R},
        {"Muslo Izq", B_THIGH_L}, {"Rodilla Izq", B_SHIN_L}, {"Pie Izq", B_FOOT_L},
        {"Muslo Der", B_THIGH_R}, {"Rodilla Der", B_SHIN_R}, {"Pie Der", B_FOOT_R}
    };
    for (const auto &be : boneEntries) cbBone->addItem(QString::fromUtf8(be.name), be.id);
    cbBone->setCurrentIndex(5); // Hombro Izq
    boneRow->addWidget(cbBone, 1);
    pLay->addLayout(boneRow);

    auto rRXPair = makeSliderRow(tabPose, QStringLiteral("Rot X (Rojo)"), -160, 160, 0);
    auto rRYPair = makeSliderRow(tabPose, QStringLiteral("Rot Y (Verde)"), -160, 160, 0);
    auto rRZPair = makeSliderRow(tabPose, QStringLiteral("Rot Z (Azul)"), -160, 160, 0);
    QSlider *slRotX = rRXPair.second;
    QSlider *slRotY = rRYPair.second;
    QSlider *slRotZ = rRZPair.second;
    pLay->addLayout(rRXPair.first);
    pLay->addLayout(rRYPair.first);
    pLay->addLayout(rRZPair.first);

    // Hand 5-finger presets row
    auto *handRow = new QHBoxLayout();
    handRow->addWidget(new QLabel(QStringLiteral("Mano I:"), tabPose));
    auto *cbHandL = new QComboBox(tabPose);
    QStringList handNames = {
        QStringLiteral("Relajada"), QStringLiteral("Abierta"), QStringLiteral("Puño"),
        QStringLiteral("Señalar"), QStringLiteral("Paz (V)"), QStringLiteral("Agarrar")
    };
    cbHandL->addItems(handNames);
    handRow->addWidget(cbHandL, 1);
    handRow->addWidget(new QLabel(QStringLiteral("Mano D:"), tabPose));
    auto *cbHandR = new QComboBox(tabPose);
    cbHandR->addItems(handNames);
    handRow->addWidget(cbHandR, 1);
    pLay->addLayout(handRow);
    tabs->addTab(tabPose, QStringLiteral("Pose y Dedos"));

    // --- TAB 3: LUZ, CÁMARA Y ESTILO ---
    auto *tabLight = new QWidget(tabs);
    auto *lLay = new QVBoxLayout(tabLight);
    lLay->setContentsMargins(6, 6, 6, 6);
    lLay->setSpacing(4);

    auto *shadeRow = new QHBoxLayout();
    shadeRow->addWidget(new QLabel(QStringLiteral("Estilo:"), tabLight));
    auto *cbShade = new QComboBox(tabLight);
    cbShade->addItems({QStringLiteral("Arcilla CSP"), QStringLiteral("Cel-Shading Anime"), QStringLiteral("Alto Contraste LT")});
    shadeRow->addWidget(cbShade, 1);
    lLay->addLayout(shadeRow);

    auto [rLAz, slLightAz] = makeSliderRow(tabLight, QStringLiteral("Luz Azimut"), -180, 180, 35);
    auto [rLEl, slLightEl] = makeSliderRow(tabLight, QStringLiteral("Luz Altura"), -45, 85, 42);
    auto [rFov, slFov]     = makeSliderRow(tabLight, QStringLiteral("FOV Manga"), 20, 85, 42);
    lLay->addLayout(rLAz);
    lLay->addLayout(rLEl);
    lLay->addLayout(rFov);

    auto *chkRow = new QHBoxLayout();
    auto *chkHandles = new QCheckBox(QStringLiteral("Nodos IK"), tabLight);
    chkHandles->setChecked(true);
    auto *chkGuides = new QCheckBox(QStringLiteral("Guía Cara"), tabLight);
    chkGuides->setChecked(true);
    auto *chkTone = new QCheckBox(QStringLiteral("Trama LT"), tabLight);
    chkTone->setChecked(true);
    chkRow->addWidget(chkHandles);
    chkRow->addWidget(chkGuides);
    chkRow->addWidget(chkTone);
    lLay->addLayout(chkRow);
    lLay->addStretch();
    tabs->addTab(tabLight, QStringLiteral("Luz / Cámara"));

    mainLay->addWidget(tabs);
    dock->setWidget(root);

    // Sync bone rotation sliders from viewport selection
    auto syncBoneSliders = [vp, cbBone, slRotX, slRotY, slRotZ]() {
        const int b = vp->selectedBone;
        for (int i = 0; i < cbBone->count(); ++i) {
            if (cbBone->itemData(i).toInt() == b) {
                cbBone->blockSignals(true);
                cbBone->setCurrentIndex(i);
                cbBone->blockSignals(false);
                break;
            }
        }
        const Vec3 &r = vp->pose.boneRot[b];
        slRotX->blockSignals(true); slRotX->setValue(static_cast<int>(std::round(r.x))); slRotX->blockSignals(false);
        slRotY->blockSignals(true); slRotY->setValue(static_cast<int>(std::round(r.y))); slRotY->blockSignals(false);
        slRotZ->blockSignals(true); slRotZ->setValue(static_cast<int>(std::round(r.z))); slRotZ->blockSignals(false);
    };
    vp->onSelectionOrPoseChanged = syncBoneSliders;

    // Connections — Body Morphs
    QObject::connect(cbBodyType, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) {
        vp->pose.bodyType = idx;
        vp->markMorphDirty();
    });
    QObject::connect(btnMannequinReset, &QPushButton::clicked, vp, [vp]() {
        vp->extMesh.active = false;
        vp->markMorphDirty();
    });
    QObject::connect(slMuscle, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.muscle = v / 100.0f;
        vp->markMorphDirty();
    });
    QObject::connect(slWeight, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.weight = v / 100.0f;
        vp->markMorphDirty();
    });
    QObject::connect(slHeight, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.heightScale = v / 100.0f;
        vp->markMorphDirty();
    });
    QObject::connect(slHead, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.headScale = v / 100.0f;
        vp->markMorphDirty();
    });

    // Connections — Pose, Bones & Fingers
    QObject::connect(cbPose, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp, syncBoneSliders, cbHandL, cbHandR](int idx) {
        applyBodyPreset(vp->pose, idx);
        cbHandL->blockSignals(true); cbHandL->setCurrentIndex(vp->pose.lHandPreset); cbHandL->blockSignals(false);
        cbHandR->blockSignals(true); cbHandR->setCurrentIndex(vp->pose.rHandPreset); cbHandR->blockSignals(false);
        vp->markSkinDirty();
        syncBoneSliders();
    });
    QObject::connect(btnResetPose, &QPushButton::clicked, vp, [vp, cbPose, cbHandL, cbHandR, syncBoneSliders]() {
        vp->pose.lHandPreset = 0;
        vp->pose.rHandPreset = 0;
        vp->pose.resetPose();
        vp->camYaw = 18.0f; vp->camPitch = -6.0f; vp->camDist = 2.65f;
        vp->camPanX = 0.0f; vp->camPanY = 0.88f;
        cbPose->blockSignals(true); cbPose->setCurrentIndex(0); cbPose->blockSignals(false);
        cbHandL->blockSignals(true); cbHandL->setCurrentIndex(0); cbHandL->blockSignals(false);
        cbHandR->blockSignals(true); cbHandR->setCurrentIndex(0); cbHandR->blockSignals(false);
        vp->markSkinDirty();
        syncBoneSliders();
    });
    QObject::connect(cbBone, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp, cbBone, syncBoneSliders](int idx) {
        vp->selectedBone = cbBone->itemData(idx).toInt();
        syncBoneSliders();
        vp->update();
    });
    QObject::connect(slRotX, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.boneRot[vp->selectedBone].x = static_cast<float>(v);
        vp->markSkinDirty();
    });
    QObject::connect(slRotY, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.boneRot[vp->selectedBone].y = static_cast<float>(v);
        vp->markSkinDirty();
    });
    QObject::connect(slRotZ, &QSlider::valueChanged, vp, [vp](int v) {
        vp->pose.boneRot[vp->selectedBone].z = static_cast<float>(v);
        vp->markSkinDirty();
    });
    QObject::connect(cbHandL, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) {
        vp->pose.applyHandPreset(true, idx);
        vp->markSkinDirty();
    });
    QObject::connect(cbHandR, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) {
        vp->pose.applyHandPreset(false, idx);
        vp->markSkinDirty();
    });

    // Connections — Light & Camera
    QObject::connect(cbShade, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) {
        vp->shadingMode = idx;
        vp->update();
    });
    QObject::connect(slLightAz, &QSlider::valueChanged, vp, [vp](int v) {
        vp->lightAzimuth = static_cast<float>(v);
        vp->update();
    });
    QObject::connect(slLightEl, &QSlider::valueChanged, vp, [vp](int v) {
        vp->lightElevation = static_cast<float>(v);
        vp->update();
    });
    QObject::connect(slFov, &QSlider::valueChanged, vp, [vp](int v) {
        vp->fovDeg = static_cast<float>(v);
        vp->update();
    });
    QObject::connect(chkHandles, &QCheckBox::toggled, vp, [vp](bool on) {
        vp->showHandles = on;
        vp->update();
    });
    QObject::connect(chkGuides, &QCheckBox::toggled, vp, [vp](bool on) {
        vp->showHeadGuides = on;
        vp->update();
    });

    // Connections — Stamp 3D / Extract LT / Load OBJ-STL / Photo->Pose
    QObject::connect(btnStamp, &QPushButton::clicked, dock, [vp, viewManager]() {
        QImage hi = vp->renderFrame(960, 1080, true, false, false);
        MarinaComicStudio::addQImageAsNewLayer(viewManager, hi, QStringLiteral("Maniquí 3D (Referencia)"));
    });
    QObject::connect(btnLT, &QPushButton::clicked, dock, [vp, viewManager, chkTone]() {
        QImage lt = vp->renderLTLineart(960, 1080, chkTone->isChecked());
        MarinaComicStudio::addQImageAsNewLayer(viewManager, lt, QStringLiteral("Lineart LT 3D"));
    });
    QObject::connect(btnObj, &QPushButton::clicked, dock, [vp]() {
        const QString p = QFileDialog::getOpenFileName(
            vp, QStringLiteral("Cargar modelo 3D (.obj / .stl)"),
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
            QStringLiteral("Modelos 3D (*.obj *.stl)"));
        if (p.isEmpty()) return;
        if (p.endsWith(QLatin1String(".stl"), Qt::CaseInsensitive)) vp->loadExternalStl(p);
        else vp->loadExternalObj(p);
    });
    QObject::connect(btnPhoto, &QPushButton::clicked, dock, [vp, syncBoneSliders]() {
        const QString p = QFileDialog::getOpenFileName(
            vp, QStringLiteral("Escanear Pose desde Foto"),
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            QStringLiteral("Imágenes (*.png *.jpg *.jpeg *.webp)"));
        if (p.isEmpty()) return;
        QImage img(p);
        if (img.isNull()) return;
        QImage sm = img.scaled(64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
        // Analyze silhouette center-of-mass tilt and upper-body spread
        double topMassL = 0, topMassR = 0, midX = 0, midCount = 0;
        const int bgLum = qGray(sm.pixel(1, 1));
        for (int y = 4; y < 60; ++y) {
            for (int x = 4; x < 60; ++x) {
                const int lum = qGray(sm.pixel(x, y));
                if (std::abs(lum - bgLum) > 28) {
                    if (y < 28) {
                        if (x < 32) topMassL += (32 - x);
                        else topMassR += (x - 32);
                    }
                    midX += (x - 32);
                    midCount += 1.0;
                }
            }
        }
        vp->pose.resetPose();
        const float lean = midCount > 10.0 ? static_cast<float>(midX / midCount) * 1.4f : 0.0f;
        vp->pose.boneRot[B_SPINE_MID].z = std::max(-30.0f, std::min(30.0f, lean));
        vp->pose.boneRot[B_UARM_L].z = std::max(-80.0f, std::min(20.0f, -static_cast<float>(topMassL / 180.0)));
        vp->pose.boneRot[B_UARM_R].z = std::max(-20.0f, std::min(80.0f,  static_cast<float>(topMassR / 180.0)));
        vp->pose.boneRot[B_LARM_L].x = -26.0f;
        vp->pose.boneRot[B_LARM_R].x = -26.0f;
        vp->markSkinDirty();
        syncBoneSliders();
    });

    return dock;
}

} // namespace Marina3DStudio

#endif // MARINASTUDIO_3D_STUDIO_H
