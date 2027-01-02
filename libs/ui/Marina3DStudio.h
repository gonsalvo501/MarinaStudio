/*
 * Marina Studio — Multi-Actor Sculpted 3D Pose & Perspective Studio Pro (v1.9.0)
 * Clip Studio Paint 3D Drawing Figure & Scene Engine:
 *   - Multi-Actor 3D Scene: multiple sculpted CC0 mannequins & external .OBJ/.STL/.GLB props
 *     sharing one real Z-buffer with true mutual occlusion and studio floor shadows
 *   - High-resolution CC0 sculpted human mesh (13,524 verts, 27,036 tris) from mannequin_cc0.m3d
 *   - Real-time 50-bone Linear Blend Skinning (LBS) with 5 articulated fingers per hand + 6 Hand Presets
 *   - Body Morphs: Male / Female / Anime + Muscle, Weight, Height & Head-Ratio sliders
 *   - Direct Mouse Dragging on 3D Rotation Gizmo Rings (Red X / Green Y / Blue Z) + IK Handle dragging
 *   - 1-Click Real Canvas Perspective Ruler generated from the 3D camera's vanishing points
 *   - Fast C++ Z-Buffer Software Rasterizer with per-pixel smooth Phong clay shading, Cel-Shading & LT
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
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector3D>
#include <QWheelEvent>
#include <QWidget>

#include "KisMainWindow.h"
#include "KisView.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "canvas/kis_canvas2.h"
#include "kis_painting_assistant.h"
#include "kis_painting_assistants_decoration.h"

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
    float m[12] = {1,0,0,0, 0,1,0,0, 0,0,1,0};

    static Mat34 identity() { return Mat34(); }
    static Mat34 translate(const Vec3 &t) {
        Mat34 r; r.m[3] = t.x; r.m[7] = t.y; r.m[11] = t.z; return r;
    }
    static Mat34 scaleUniform(float s) {
        Mat34 r; r.m[0] = s; r.m[5] = s; r.m[10] = s; return r;
    }
    static Mat34 fromEulerDeg(float rxDeg, float ryDeg, float rzDeg) {
        const float k = 3.1415926535f / 180.0f;
        const float cx = std::cos(rxDeg * k), sx = std::sin(rxDeg * k);
        const float cy = std::cos(ryDeg * k), sy = std::sin(ryDeg * k);
        const float cz = std::cos(rzDeg * k), sz = std::sin(rzDeg * k);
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
};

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
    B_LFINGER_START = 10,
    B_CLAV_R = 25,
    B_UARM_R = 26,
    B_LARM_R = 27,
    B_HAND_R = 28,
    B_RFINGER_START = 29,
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
    uint32_t nVerts = 0, nTris = 0, nBones = 0, nMorphs = 0;
    std::vector<BoneInfo> bones;
    std::vector<std::vector<Vec3>> morphBoneHeadDeltas;
    std::vector<Vec3> baseVerts;
    std::vector<float> vertAO; // Per-vertex cavity Ambient Occlusion (0.68..1.05) for sculpted studio look
    std::vector<SkinWeight4> skin;
    std::vector<std::vector<int16_t>> morphDeltasQ;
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
            if (f.exists() && f.open(QIODevice::ReadOnly)) { data = f.readAll(); break; }
        }
        if (data.size() < 20 || std::memcmp(data.constData(), "M3D1", 4) != 0) return false;
        const uint8_t *ptr = reinterpret_cast<const uint8_t *>(data.constData());
        const size_t totalBytes = static_cast<size_t>(data.size());
        size_t off = 4;
        auto hasBytes = [&](size_t need) -> bool { return need <= totalBytes && off <= totalBytes - need; };
        auto readU32 = [&]() -> uint32_t { uint32_t v = 0; if (hasBytes(4)) { std::memcpy(&v, ptr + off, 4); off += 4; } return v; };
        auto readI32 = [&]() -> int32_t  { int32_t  v = 0; if (hasBytes(4)) { std::memcpy(&v, ptr + off, 4); off += 4; } return v; };
        auto readF32 = [&]() -> float    { float    v = 0; if (hasBytes(4)) { std::memcpy(&v, ptr + off, 4); off += 4; } return v; };

        nVerts = readU32(); nTris = readU32(); nBones = readU32(); nMorphs = readU32();
        if (nBones != B_COUNT || nVerts == 0 || nVerts > 65535 || nTris == 0 || nMorphs < 6) return false;

        if (!hasBytes(static_cast<size_t>(nBones) * 28)) return false;
        bones.resize(nBones);
        for (uint32_t b = 0; b < nBones; ++b) {
            bones[b].parent = readI32();
            bones[b].restHead = {readF32(), readF32(), readF32()};
            bones[b].restTail = {readF32(), readF32(), readF32()};
        }
        if (!hasBytes(static_cast<size_t>(nMorphs) * nBones * 12)) return false;
        morphBoneHeadDeltas.assign(nMorphs, std::vector<Vec3>(nBones));
        for (uint32_t m = 0; m < nMorphs; ++m)
            for (uint32_t b = 0; b < nBones; ++b)
                morphBoneHeadDeltas[m][b] = {readF32(), readF32(), readF32()};

        if (!hasBytes(static_cast<size_t>(nVerts) * 12)) return false;
        baseVerts.resize(nVerts);
        for (uint32_t v = 0; v < nVerts; ++v) baseVerts[v] = {readF32(), readF32(), readF32()};

        const size_t skinBytes = static_cast<size_t>(nVerts) * sizeof(SkinWeight4);
        if (!hasBytes(skinBytes)) return false;
        skin.resize(nVerts);
        std::memcpy(skin.data(), ptr + off, skinBytes);
        off += skinBytes;
        for (auto &sw : skin) {
            for (int k = 0; k < 4; ++k) {
                if (sw.idx[k] >= nBones) { sw.idx[k] = 0; sw.w[k] = 0; }
            }
        }

        morphDeltasQ.resize(nMorphs);
        const size_t morphBytes = static_cast<size_t>(nVerts) * 3 * sizeof(int16_t);
        for (uint32_t m = 0; m < nMorphs; ++m) {
            if (!hasBytes(morphBytes)) return false;
            morphDeltasQ[m].resize(static_cast<size_t>(nVerts) * 3);
            std::memcpy(morphDeltasQ[m].data(), ptr + off, morphBytes);
            off += morphBytes;
        }

        if (!hasBytes(static_cast<size_t>(nTris) * 6)) return false;
        tris.resize(nTris);
        for (uint32_t t = 0; t < nTris; ++t) {
            uint16_t idx[3]; std::memcpy(idx, ptr + off, 6); off += 6;
            if (idx[0] >= nVerts || idx[1] >= nVerts || idx[2] >= nVerts) return false;
            tris[t] = {idx[0], idx[1], idx[2]};
        }

        // Precompute smooth cavity Ambient Occlusion per vertex (eye sockets, nose, fingers, musculature)
        vertAO.assign(nVerts, 1.0f);
        std::vector<Vec3> avgNbr(nVerts, Vec3(0, 0, 0));
        std::vector<Vec3> baseN(nVerts, Vec3(0, 0, 0));
        std::vector<uint16_t> deg(nVerts, 0);
        for (const auto &t : tris) {
            const Vec3 fn = cross3(baseVerts[t.b] - baseVerts[t.a], baseVerts[t.c] - baseVerts[t.a]);
            baseN[t.a] += fn; baseN[t.b] += fn; baseN[t.c] += fn;
            avgNbr[t.a] += baseVerts[t.b] + baseVerts[t.c]; deg[t.a] += 2;
            avgNbr[t.b] += baseVerts[t.a] + baseVerts[t.c]; deg[t.b] += 2;
            avgNbr[t.c] += baseVerts[t.a] + baseVerts[t.b]; deg[t.c] += 2;
        }
        for (uint32_t v = 0; v < nVerts; ++v) {
            if (deg[v] == 0) continue;
            const Vec3 n = norm3(baseN[v]);
            const Vec3 lap = (avgNbr[v] * (1.0f / static_cast<float>(deg[v]))) - baseVerts[v];
            const float concavity = dot3(lap, n); // >0 in creases/sockets, <0 on ridges
            vertAO[v] = std::max(0.68f, std::min(1.06f, 1.0f - concavity * 42.0f));
        }

        loaded = true;
        return true;
    }
};

struct PoseState {
    int bodyType = 0;
    float muscle = 0.25f;
    float weight = 0.0f;
    float heightScale = 1.0f;
    float headScale = 1.0f;
    // CSP-grade Body Zone Proportions
    float shoulderWidth = 1.0f; // 0.75..1.30
    float waistWidth = 1.0f;    // 0.70..1.35
    float hipWidth = 1.0f;      // 0.75..1.35
    float legLength = 1.0f;     // 0.85..1.20
    // CSP Ver.2/3 Parametric 3D Head Sculpting + Facial Expressions
    float jawTaper = 0.0f;      // -0.5 (square) .. +0.8 (anime V-chin)
    float craniumScale = 0.0f;  // -0.3 .. +0.4
    float noseDepth = 0.0f;     // -0.5 .. +0.8
    int facialExpr = 0;         // 0=Neutral, 1=Sonrisa, 2=Sorpresa, 3=Enfado
    // Individual 5-finger curl (0..100%) per hand
    std::array<float, 5> lFingerCurl = {12, 16, 20, 24, 28};
    std::array<float, 5> rFingerCurl = {12, 16, 20, 24, 28};
    int lHandPreset = 0;
    int rHandPreset = 0;
    Vec3 rootOffset = {0.0f, 0.0f, 0.0f};
    std::array<Vec3, B_COUNT> boneRot;

    PoseState() { resetPose(); }

    void setSingleFingerCurl(bool isLeft, int fIdx, float curlPct) {
        if (fIdx < 0 || fIdx > 4) return;
        const float c = std::max(-15.0f, std::min(100.0f, curlPct));
        if (isLeft) lFingerCurl[fIdx] = c;
        else rFingerCurl[fIdx] = c;
        const int base = isLeft ? B_LFINGER_START : B_RFINGER_START;
        const float s = isLeft ? -1.0f : 1.0f;
        const int b = base + fIdx * 3;
        if (fIdx == 0) {
            boneRot[b + 0] = {c * 0.28f, s * c * 0.42f, s * c * 0.25f};
            boneRot[b + 1] = {c * 0.22f, s * c * 0.38f, s * c * 0.32f};
            boneRot[b + 2] = {c * 0.16f, s * c * 0.30f, s * c * 0.28f};
        } else {
            boneRot[b + 0] = {c * 0.20f, 0.0f, s * c * 0.78f};
            boneRot[b + 1] = {c * 0.16f, 0.0f, s * c * 0.88f};
            boneRot[b + 2] = {c * 0.12f, 0.0f, s * c * 0.68f};
        }
    }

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
        const float s = isLeft ? -1.0f : 1.0f;

        auto setFinger = [&](int fIdx, float curl1, float curl2, float curl3, float spreadZ = 0.0f) {
            const int b = base + fIdx * 3;
            if (fIdx == 0) {
                boneRot[b + 0] = {curl1 * 0.4f, s * curl1 * 0.6f, s * (curl1 * 0.35f + spreadZ)};
                boneRot[b + 1] = {curl2 * 0.3f, s * curl2 * 0.5f, s * curl2 * 0.45f};
                boneRot[b + 2] = {curl3 * 0.2f, s * curl3 * 0.4f, s * curl3 * 0.4f};
            } else {
                boneRot[b + 0] = {curl1 * 0.25f, 0.0f, s * curl1 + s * spreadZ};
                boneRot[b + 1] = {curl2 * 0.20f, 0.0f, s * curl2};
                boneRot[b + 2] = {curl3 * 0.15f, 0.0f, s * curl3};
            }
        };

        if (preset == 0) {
            setFinger(0, 12, 10, 8); setFinger(1, 14, 18, 12); setFinger(2, 18, 22, 14);
            setFinger(3, 22, 26, 16); setFinger(4, 26, 30, 18);
        } else if (preset == 1) {
            for (int f = 0; f < 5; ++f) setFinger(f, -4, -2, 0, (f - 2) * 3.0f);
        } else if (preset == 2) {
            setFinger(0, 48, 42, 35);
            for (int f = 1; f < 5; ++f) setFinger(f, 75, 85, 65);
        } else if (preset == 3) {
            setFinger(0, 35, 30, 20); setFinger(1, -5, 0, 0);
            for (int f = 2; f < 5; ++f) setFinger(f, 75, 85, 65);
        } else if (preset == 4) {
            setFinger(0, 40, 35, 25); setFinger(1, -4, 0, 0, -8.0f); setFinger(2, -4, 0, 0, 8.0f);
            setFinger(3, 75, 85, 65); setFinger(4, 75, 85, 65);
        } else if (preset == 5) {
            setFinger(0, 30, 28, 22);
            for (int f = 1; f < 5; ++f) setFinger(f, 45, 55, 42);
        }
    }
};

struct ExternalMesh {
    std::vector<Vec3> verts;
    std::vector<Vec3> norms;
    std::vector<QPointF> uvs;
    std::vector<TriIdx> tris;
    QImage texture;

    void normalizeAndRecompute() {
        if (verts.empty()) return;
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        for (const auto &v : verts) {
            minX = std::min(minX, v.x); maxX = std::max(maxX, v.x);
            minY = std::min(minY, v.y); maxY = std::max(maxY, v.y);
            minZ = std::min(minZ, v.z); maxZ = std::max(maxZ, v.z);
        }
        const float cx = 0.5f * (minX + maxX), cz = 0.5f * (minZ + maxZ);
        const float span = std::max({maxX - minX, maxY - minY, maxZ - minZ, 0.001f});
        const float sc = 1.60f / span;
        for (auto &v : verts) v = Vec3((v.x - cx) * sc, (v.y - minY) * sc, (v.z - cz) * sc);
        if (uvs.size() != verts.size()) {
            uvs.resize(verts.size());
            for (size_t i = 0; i < verts.size(); ++i) {
                uvs[i] = QPointF(std::fmod(std::fabs(verts[i].x * 0.7f + verts[i].z * 0.7f), 1.0),
                                 std::fmod(std::fabs(verts[i].y * 0.7f), 1.0));
            }
        }
        norms.assign(verts.size(), Vec3(0, 0, 0));
        for (const auto &t : tris) {
            const Vec3 n = cross3(verts[t.b] - verts[t.a], verts[t.c] - verts[t.a]);
            norms[t.a] += n; norms[t.b] += n; norms[t.c] += n;
        }
        for (auto &n : norms) n = norm3(n);
    }
};

// Procedural 3D Primitives with clean proportion grid texture (CSP 3D Primitives!)
inline QImage buildPrimitiveGridTexture() {
    QImage tex(128, 128, QImage::Format_RGB32);
    tex.fill(QColor(214, 220, 230));
    QPainter p(&tex);
    p.setPen(QPen(QColor(150, 162, 182), 1));
    for (int i = 0; i <= 128; i += 16) { p.drawLine(i, 0, i, 128); p.drawLine(0, i, 128, i); }
    p.setPen(QPen(QColor(102, 128, 168), 2));
    p.drawRect(0, 0, 127, 127);
    p.end();
    return tex;
}

inline ExternalMesh buildPrimitiveMesh(int kind) {
    ExternalMesh m;
    auto addQuad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
        uint32_t i0 = static_cast<uint32_t>(m.verts.size());
        m.verts.push_back(a); m.uvs.push_back({0, 0});
        m.verts.push_back(b); m.uvs.push_back({1, 0});
        m.verts.push_back(c); m.uvs.push_back({1, 1});
        m.verts.push_back(d); m.uvs.push_back({0, 1});
        m.tris.push_back({i0, i0 + 1, i0 + 2});
        m.tris.push_back({i0, i0 + 2, i0 + 3});
    };
    if (kind == 0) { // Cubo / Mesa
        float s = 0.35f;
        addQuad({-s,0,s},{s,0,s},{s,2*s,s},{-s,2*s,s});
        addQuad({s,0,-s},{-s,0,-s},{-s,2*s,-s},{s,2*s,-s});
        addQuad({-s,0,-s},{-s,0,s},{-s,2*s,s},{-s,2*s,-s});
        addQuad({s,0,s},{s,0,-s},{s,2*s,-s},{s,2*s,s});
        addQuad({-s,2*s,s},{s,2*s,s},{s,2*s,-s},{-s,2*s,-s});
        addQuad({-s,0,-s},{s,0,-s},{s,0,s},{-s,0,s});
    } else if (kind == 1) { // Esfera
        const int rings = 12, segs = 18;
        const float r = 0.38f;
        for (int i = 0; i <= rings; ++i) {
            float phi = 3.14159265f * i / rings;
            for (int j = 0; j <= segs; ++j) {
                float th = 6.2831853f * j / segs;
                m.verts.push_back({r * std::sin(phi) * std::cos(th), r + r * std::cos(phi), r * std::sin(phi) * std::sin(th)});
                m.uvs.push_back({static_cast<double>(j) / segs, static_cast<double>(i) / rings});
            }
        }
        for (int i = 0; i < rings; ++i) {
            for (int j = 0; j < segs; ++j) {
                uint32_t a = i * (segs + 1) + j, b = a + 1, c = a + segs + 1, d = c + 1;
                m.tris.push_back({a, c, b}); m.tris.push_back({b, c, d});
            }
        }
    } else if (kind == 2) { // Columna / Cilindro
        const int segs = 18; const float r = 0.24f, h = 1.50f;
        for (int j = 0; j < segs; ++j) {
            float a0 = 6.2831853f * j / segs, a1 = 6.2831853f * (j + 1) / segs;
            addQuad({r*std::cos(a0),0,r*std::sin(a0)}, {r*std::cos(a1),0,r*std::sin(a1)},
                    {r*std::cos(a1),h,r*std::sin(a1)}, {r*std::cos(a0),h,r*std::sin(a0)});
        }
    } else { // Pared / Fondo con cuadrícula
        addQuad({-1.1f,0,-0.6f},{1.1f,0,-0.6f},{1.1f,1.8f,-0.6f},{-1.1f,1.8f,-0.6f});
    }
    m.norms.assign(m.verts.size(), Vec3(0, 0, 0));
    for (const auto &t : m.tris) {
        const Vec3 n = cross3(m.verts[t.b] - m.verts[t.a], m.verts[t.c] - m.verts[t.a]);
        m.norms[t.a] += n; m.norms[t.b] += n; m.norms[t.c] += n;
    }
    for (auto &n : m.norms) n = norm3(n);
    m.texture = buildPrimitiveGridTexture();
    return m;
}

struct SceneActor {
    QString name;
    bool isExternal = false;
    PoseState pose;
    ExternalMesh extBase;

    // Scene placement transform
    Vec3 worldPos = {0.0f, 0.0f, 0.0f};
    float worldYaw = 0.0f;
    float worldScale = 1.0f;

    // Deformed world-space mesh
    std::vector<Vec3> morphedVerts;
    std::vector<Vec3> morphedRestHead;
    std::vector<Mat34> boneWorld;
    std::vector<Vec3> worldJointPos;
    std::vector<Vec3> worldVerts;
    std::vector<Vec3> worldNorms;
    bool morphDirty = true;
    bool skinDirty = true;
};

// Parse binary glTF 2.0 (.glb) mesh (POSITION + optional indices)
inline bool parseGlbMesh(const QString &path, ExternalMesh &out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray raw = f.readAll();
    if (raw.size() < 28 || std::memcmp(raw.constData(), "glTF", 4) != 0) return false;
    const uint8_t *b = reinterpret_cast<const uint8_t *>(raw.constData());
    uint32_t jsonLen = 0, jsonType = 0;
    std::memcpy(&jsonLen, b + 12, 4);
    std::memcpy(&jsonType, b + 16, 4);
    if (jsonType != 0x4E4F534Au || 20 + jsonLen + 8 > static_cast<uint32_t>(raw.size())) return false;

    const QJsonObject root = QJsonDocument::fromJson(QByteArray(raw.constData() + 20, static_cast<int>(jsonLen))).object();
    const size_t binHdr = 20 + jsonLen;
    uint32_t binLen = 0, binType = 0;
    std::memcpy(&binLen, b + binHdr, 4);
    std::memcpy(&binType, b + binHdr + 4, 4);
    if (binType != 0x004E4942u || binHdr + 8 + static_cast<size_t>(binLen) > static_cast<size_t>(raw.size())) return false;
    const uint8_t *binPtr = b + binHdr + 8;

    const QJsonArray accessors = root.value(QStringLiteral("accessors")).toArray();
    const QJsonArray views = root.value(QStringLiteral("bufferViews")).toArray();
    const QJsonArray meshes = root.value(QStringLiteral("meshes")).toArray();

    for (const QJsonValue &mv : meshes) {
        for (const QJsonValue &pv : mv.toObject().value(QStringLiteral("primitives")).toArray()) {
            const QJsonObject prim = pv.toObject();
            const int posAccIdx = prim.value(QStringLiteral("attributes")).toObject().value(QStringLiteral("POSITION")).toInt(-1);
            if (posAccIdx < 0 || posAccIdx >= accessors.size()) continue;
            const QJsonObject posAcc = accessors[posAccIdx].toObject();
            const int bvIdx = posAcc.value(QStringLiteral("bufferView")).toInt(-1);
            if (bvIdx < 0 || bvIdx >= views.size()) continue;
            const QJsonObject bv = views[bvIdx].toObject();
            const int rawVCount = posAcc.value(QStringLiteral("count")).toInt(0);
            if (rawVCount <= 0) continue;
            const size_t vCount = static_cast<size_t>(rawVCount);
            const size_t byteOff = static_cast<size_t>(std::max(0, bv.value(QStringLiteral("byteOffset")).toInt()))
                                 + static_cast<size_t>(std::max(0, posAcc.value(QStringLiteral("byteOffset")).toInt()));
            const size_t stride = std::max<size_t>(12, static_cast<size_t>(bv.value(QStringLiteral("byteStride")).toInt(12)));
            if (byteOff > binLen || vCount * stride > binLen - byteOff) continue;

            const uint32_t vBase = static_cast<uint32_t>(out.verts.size());
            for (size_t i = 0; i < vCount; ++i) {
                float p[3];
                std::memcpy(p, binPtr + byteOff + i * stride, 12);
                out.verts.push_back({p[0], p[1], p[2]});
            }

            const int idxAccIdx = prim.value(QStringLiteral("indices")).toInt(-1);
            if (idxAccIdx >= 0 && idxAccIdx < accessors.size()) {
                const QJsonObject iAcc = accessors[idxAccIdx].toObject();
                const int ibvIdx = iAcc.value(QStringLiteral("bufferView")).toInt(-1);
                if (ibvIdx < 0 || ibvIdx >= views.size()) continue;
                const QJsonObject ibv = views[ibvIdx].toObject();
                const int rawICount = iAcc.value(QStringLiteral("count")).toInt(0);
                if (rawICount <= 0) continue;
                const size_t iCount = static_cast<size_t>(rawICount);
                const int compType = iAcc.value(QStringLiteral("componentType")).toInt();
                const size_t elemBytes = (compType == 5125) ? 4 : ((compType == 5123) ? 2 : ((compType == 5121) ? 1 : 0));
                if (elemBytes == 0) continue;
                const size_t iOff = static_cast<size_t>(std::max(0, ibv.value(QStringLiteral("byteOffset")).toInt()))
                                  + static_cast<size_t>(std::max(0, iAcc.value(QStringLiteral("byteOffset")).toInt()));
                if (iOff > binLen || iCount * elemBytes > binLen - iOff) continue;

                std::vector<uint32_t> idxs;
                idxs.reserve(iCount);
                for (size_t i = 0; i < iCount; ++i) {
                    if (compType == 5123) { uint16_t v; std::memcpy(&v, binPtr + iOff + i * 2, 2); idxs.push_back(v); }
                    else if (compType == 5125) { uint32_t v; std::memcpy(&v, binPtr + iOff + i * 4, 4); idxs.push_back(v); }
                    else if (compType == 5121) { idxs.push_back(binPtr[iOff + i]); }
                }
                for (size_t i = 0; i + 2 < idxs.size(); i += 3) {
                    if (idxs[i] < vCount && idxs[i + 1] < vCount && idxs[i + 2] < vCount) {
                        out.tris.push_back({vBase + idxs[i], vBase + idxs[i + 1], vBase + idxs[i + 2]});
                    }
                }
            } else {
                for (uint32_t i = 0; i + 2 < vCount; i += 3) {
                    out.tris.push_back({vBase + i, vBase + i + 1, vBase + i + 2});
                }
            }
        }
    }
    if (out.verts.empty() || out.tris.empty()) return false;
    out.normalizeAndRecompute();
    return true;
}

// Multi-Actor Z-Buffer Viewport with Interactive 3D Gizmo Ring Dragging & Perspective Export
class Sculpted3DViewport : public QWidget
{
public:
    MannequinAsset asset;
    std::vector<SceneActor> actors;
    int activeActor = 0;

    // Camera & Studio Lighting
    float camYaw = 18.0f;
    float camPitch = -6.0f;
    float camDist = 2.75f;
    float camPanX = 0.0f;
    float camPanY = 0.88f;
    float fovDeg = 42.0f;

    float lightAzimuth = 35.0f;
    float lightElevation = 42.0f;
    float mangaExaggeration = 0.0f; // 0..1 dramatic foreshortening near camera
    bool floorCollision = true;
    int shadingMode = 0;
    bool showGrid = true;
    bool showShadow = true;
    bool showHandles = true;
    bool showHeadGuides = true;

    int selectedBone = B_UARM_L;

    // Software rasterizer buffers
    QImage frameImg;
    std::vector<float> zBuf;
    std::vector<Vec3> nBuf;
    std::vector<QPointF> projPts;
    std::vector<float> projDepth;
    std::vector<uint8_t> projValid;

    // Interactive IK handles + 3D Gizmo Ring screen polylines for direct mouse ring dragging
    struct HandleInfo {
        int boneId;
        const char *label;
        QPointF screenPt;
        bool visible = false;
    };
    std::vector<HandleInfo> handles;
    std::array<std::vector<QPointF>, 3> gizmoRings; // 0=Red X, 1=Green Y, 2=Blue Z
    QPointF gizmoPivotScreen;
    int draggingGizmoAxis = -1;
    int hoverHandleBone = -1;
    int hoverGizmoAxis = -1;
    float lastGizmoAngle = 0.0f;
    std::vector<PoseState> undoStack;

    void pushUndo() {
        if (auto *a = currentActor()) {
            if (!a->isExternal) {
                undoStack.push_back(a->pose);
                if (undoStack.size() > 25) undoStack.erase(undoStack.begin());
            }
        }
    }

    bool undoPose() {
        if (undoStack.empty()) return false;
        if (auto *a = currentActor()) {
            if (!a->isExternal) {
                a->pose = undoStack.back();
                undoStack.pop_back();
                markMorphDirty();
                if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
                return true;
            }
        }
        return false;
    }

    void mirrorActivePose() {
        auto *a = currentActor();
        if (!a || a->isExternal) return;
        pushUndo();
        auto &r = a->pose.boneRot;
        auto swapPair = [&](int bL, int bR) {
            Vec3 tmp = r[bL];
            r[bL] = {r[bR].x, -r[bR].y, -r[bR].z};
            r[bR] = {tmp.x, -tmp.y, -tmp.z};
        };
        for (int b : {B_ROOT, B_SPINE_LOW, B_SPINE_MID, B_CHEST, B_NECK, B_HEAD}) {
            r[b].y = -r[b].y;
            r[b].z = -r[b].z;
        }
        swapPair(B_CLAV_L, B_CLAV_R);
        swapPair(B_UARM_L, B_UARM_R);
        swapPair(B_LARM_L, B_LARM_R);
        swapPair(B_HAND_L, B_HAND_R);
        swapPair(B_THIGH_L, B_THIGH_R);
        swapPair(B_SHIN_L, B_SHIN_R);
        swapPair(B_FOOT_L, B_FOOT_R);
        const int oldL = a->pose.lHandPreset;
        a->pose.applyHandPreset(true, a->pose.rHandPreset);
        a->pose.applyHandPreset(false, oldL);
        markSkinDirty();
        if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
    }

    std::function<void()> onSelectionOrPoseChanged;

    explicit Sculpted3DViewport(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(140, 130);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMouseTracking(true);
        asset.loadFromDisk();
        addMannequinActor(QStringLiteral("Maniquí 1"), Vec3(0.0f, 0.0f, 0.0f));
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

    SceneActor *currentActor() {
        if (actors.empty()) return nullptr;
        activeActor = std::max(0, std::min(static_cast<int>(actors.size()) - 1, activeActor));
        return &actors[activeActor];
    }

    void addMannequinActor(const QString &name, const Vec3 &pos) {
        SceneActor a;
        a.name = name;
        a.isExternal = false;
        a.worldPos = pos;
        if (asset.loaded) {
            a.morphedVerts.resize(asset.nVerts);
            a.worldVerts.resize(asset.nVerts);
            a.worldNorms.resize(asset.nVerts);
            a.morphedRestHead.resize(asset.nBones);
            a.boneWorld.resize(asset.nBones);
            a.worldJointPos.resize(asset.nBones);
        }
        actors.push_back(std::move(a));
        activeActor = static_cast<int>(actors.size()) - 1;
        update();
    }

    void markMorphDirty() {
        if (auto *a = currentActor()) { a->morphDirty = true; a->skinDirty = true; }
        update();
    }
    void markSkinDirty() {
        if (auto *a = currentActor()) { a->skinDirty = true; }
        update();
    }

    void updateActorGeometry(SceneActor &a) {
        const Mat34 actorMat = Mat34::translate(a.worldPos)
                             * Mat34::fromEulerDeg(0.0f, a.worldYaw, 0.0f)
                             * Mat34::scaleUniform(a.worldScale);

        if (a.isExternal) {
            if (!a.skinDirty) return;
            const size_t nv = a.extBase.verts.size();
            a.worldVerts.resize(nv);
            a.worldNorms.resize(nv);
            const Mat34 rotOnly = Mat34::fromEulerDeg(0.0f, a.worldYaw, 0.0f);
            for (size_t i = 0; i < nv; ++i) {
                a.worldVerts[i] = actorMat.transformPoint(a.extBase.verts[i]);
                a.worldNorms[i] = norm3(rotOnly.transformPoint(a.extBase.norms[i]));
            }
            a.skinDirty = false;
            return;
        }

        if (!asset.loaded) return;
        if (a.morphedVerts.size() != asset.nVerts) {
            a.morphedVerts.resize(asset.nVerts);
            a.worldVerts.resize(asset.nVerts);
            a.worldNorms.resize(asset.nVerts);
            a.morphedRestHead.resize(asset.nBones);
            a.boneWorld.resize(asset.nBones);
            a.worldJointPos.resize(asset.nBones);
        }

        if (a.morphDirty) {
            const float qInv = 1.0f / 10000.0f;
            const int bodyMorph = std::max(0, std::min(2, a.pose.bodyType));
            const float wMuscle = std::max(0.0f, std::min(1.0f, a.pose.muscle));
            const float wHeavy = a.pose.weight > 0.0f ? a.pose.weight : 0.0f;
            const float wSlim  = a.pose.weight < 0.0f ? -a.pose.weight : 0.0f;

            const auto &mBody = asset.morphDeltasQ[bodyMorph];
            const auto &mMusc = asset.morphDeltasQ[3];
            const auto &mHeav = asset.morphDeltasQ[4];
            const auto &mSlim = asset.morphDeltasQ[5];

            for (uint32_t b = 0; b < asset.nBones; ++b) {
                Vec3 h = asset.bones[b].restHead;
                h += asset.morphBoneHeadDeltas[bodyMorph][b];
                h += asset.morphBoneHeadDeltas[3][b] * wMuscle;
                h += asset.morphBoneHeadDeltas[4][b] * wHeavy;
                h += asset.morphBoneHeadDeltas[5][b] * wSlim;
                h.y *= a.pose.heightScale;
                a.morphedRestHead[b] = h;
            }
            const Vec3 neckH = a.morphedRestHead[B_NECK];
            const Vec3 headH = a.morphedRestHead[B_HEAD];
            const float pelY = a.morphedRestHead[B_ROOT].y;
            const float shY  = a.morphedRestHead[B_UARM_L].y;
            const float wstY = a.morphedRestHead[B_SPINE_LOW].y;
            const float hsDelta = a.pose.headScale - 1.0f;

            for (uint32_t v = 0; v < asset.nVerts; ++v) {
                const size_t k = static_cast<size_t>(v) * 3;
                Vec3 p = asset.baseVerts[v];
                p.x += (mBody[k + 0] + mMusc[k + 0] * wMuscle + mHeav[k + 0] * wHeavy + mSlim[k + 0] * wSlim) * qInv;
                p.y += (mBody[k + 1] + mMusc[k + 1] * wMuscle + mHeav[k + 1] * wHeavy + mSlim[k + 1] * wSlim) * qInv;
                p.z += (mBody[k + 2] + mMusc[k + 2] * wMuscle + mHeav[k + 2] * wHeavy + mSlim[k + 2] * wSlim) * qInv;
                p.y *= a.pose.heightScale;

                // Leg length proportion (scales legs below pelvis smoothly)
                if (std::fabs(a.pose.legLength - 1.0f) > 0.002f) {
                    if (p.y < pelY) {
                        p.y *= a.pose.legLength;
                    } else {
                        p.y += pelY * (a.pose.legLength - 1.0f);
                    }
                }

                // Body zone widths (Shoulders, Waist, Hips) with smooth Gaussian falloff
                const float dSh = (p.y - shY) / 0.16f;
                const float wSh = std::exp(-dSh * dSh);
                const float dWs = (p.y - wstY) / 0.13f;
                const float wWs = std::exp(-dWs * dWs);
                const float dHp = (p.y - pelY) / 0.15f;
                const float wHp = std::exp(-dHp * dHp);
                const float zoneX = 1.0f + (a.pose.shoulderWidth - 1.0f) * wSh
                                         + (a.pose.waistWidth    - 1.0f) * wWs
                                         + (a.pose.hipWidth      - 1.0f) * wHp;
                p.x *= zoneX;

                // Head-to-body ratio & CSP Parametric 3D Head Sculpting above neck
                if (p.y > neckH.y) {
                    const float hBlend = std::min(1.0f, (p.y - neckH.y) / 0.07f);
                    if (std::fabs(hsDelta) > 0.001f) {
                        p.x += (p.x - headH.x) * hsDelta * hBlend;
                        p.y += (p.y - headH.y) * hsDelta * hBlend;
                        p.z += (p.z - headH.z) * hsDelta * hBlend;
                    }
                    // Jaw V-taper (Anime sharp chin vs realistic wide jaw)
                    if (std::fabs(a.pose.jawTaper) > 0.005f && p.y < headH.y + 0.045f) {
                        const float jW = std::max(0.0f, 1.0f - std::fabs(p.y - (headH.y + 0.005f)) / 0.055f) * hBlend;
                        p.x *= (1.0f - a.pose.jawTaper * 0.24f * jW);
                        if (p.z > headH.z + 0.03f && std::fabs(p.x) < 0.035f) {
                            p.y -= a.pose.jawTaper * 0.012f * jW; // Slightly pointier chin
                        }
                    }
                    // Cranium / Forehead volume
                    if (std::fabs(a.pose.craniumScale) > 0.005f && p.y > headH.y + 0.055f) {
                        const float cW = std::min(1.0f, (p.y - (headH.y + 0.055f)) / 0.06f);
                        p.x += (p.x - headH.x) * a.pose.craniumScale * 0.35f * cW;
                        p.y += (p.y - headH.y) * a.pose.craniumScale * 0.25f * cW;
                        p.z += (p.z - headH.z) * a.pose.craniumScale * 0.30f * cW;
                    }
                    // Nose bridge & tip prominence
                    if (std::fabs(a.pose.noseDepth) > 0.005f && p.z > headH.z + 0.085f &&
                        std::fabs(p.x) < 0.025f && p.y > headH.y + 0.025f && p.y < headH.y + 0.085f) {
                        const float nW = (1.0f - std::fabs(p.x) / 0.025f);
                        p.z += a.pose.noseDepth * 0.018f * nW;
                    }
                    // 3D Facial Expressions (Smile / Surprise / Angry)
                    if (a.pose.facialExpr > 0 && p.z > headH.z + 0.06f) {
                        const float mx = std::fabs(p.x);
                        const float my = p.y - headH.y;
                        if (a.pose.facialExpr == 1 && my > 0.005f && my < 0.042f && mx > 0.015f && mx < 0.055f) {
                            p.y += 0.009f * (mx / 0.055f); // Smile corners up
                            p.z -= 0.005f * (mx / 0.055f);
                        } else if (a.pose.facialExpr == 2 && my > -0.025f && my < 0.032f && mx < 0.045f) {
                            p.y -= 0.014f * (1.0f - mx / 0.045f); // Open jaw/surprise
                        } else if (a.pose.facialExpr == 3 && my > 0.065f && my < 0.105f && mx < 0.055f) {
                            p.y -= 0.008f * (1.0f - mx / 0.055f); // Furrowed angry brow
                            p.z += 0.006f * (1.0f - mx / 0.055f);
                        }
                    }
                }
                a.morphedVerts[v] = p;
            }
            a.morphDirty = false;
            a.skinDirty = true;
        }

        if (!a.skinDirty) return;

        for (uint32_t b = 0; b < asset.nBones; ++b) {
            const int p = asset.bones[b].parent;
            const Vec3 &h = a.morphedRestHead[b];
            const Vec3 &rot = a.pose.boneRot[b];
            Mat34 local = Mat34::translate(h)
                        * Mat34::fromEulerDeg(rot.x, rot.y, rot.z)
                        * Mat34::translate(Vec3(-h.x, -h.y, -h.z));
            if (p < 0) a.boneWorld[b] = actorMat * Mat34::translate(a.pose.rootOffset) * local;
            else       a.boneWorld[b] = a.boneWorld[p] * local;
            a.worldJointPos[b] = a.boneWorld[b].transformPoint(h);
        }

        for (uint32_t v = 0; v < asset.nVerts; ++v) {
            const Vec3 &p = a.morphedVerts[v];
            const SkinWeight4 &sw = asset.skin[v];
            Vec3 out(0.0f, 0.0f, 0.0f);
            for (int k = 0; k < 4; ++k) {
                if (sw.w[k] == 0) continue;
                const float wf = static_cast<float>(sw.w[k]) * (1.0f / 255.0f);
                out += a.boneWorld[sw.idx[k]].transformPoint(p) * wf;
            }
            a.worldVerts[v] = out;
        }
        // Floor collision solver: prevents feet/hands from sinking below y=0 floor plane
        if (floorCollision) {
            float minY = 1e9f;
            for (const auto &v : a.worldVerts) minY = std::min(minY, v.y);
            if (minY < 0.0f) {
                const float lift = -minY;
                for (auto &v : a.worldVerts) v.y += lift;
                for (auto &j : a.worldJointPos) j.y += lift;
                for (auto &bm : a.boneWorld) bm.m[7] += lift; // Keep Head Guides & bone matrices aligned!
            }
        }

        std::fill(a.worldNorms.begin(), a.worldNorms.end(), Vec3(0.0f, 0.0f, 0.0f));
        for (const auto &t : asset.tris) {
            const Vec3 n = cross3(a.worldVerts[t.b] - a.worldVerts[t.a], a.worldVerts[t.c] - a.worldVerts[t.a]);
            a.worldNorms[t.a] += n; a.worldNorms[t.b] += n; a.worldNorms[t.c] += n;
        }
        for (auto &n : a.worldNorms) n = norm3(n);
        a.skinDirty = false;
    }

    struct CamBasis {
        Vec3 pos, right, up, fwd;
        float focal, cx, cy;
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
        // Optional dramatic Manga Perspective foreshortening for vertices close to camera
        const float zEff = (mangaExaggeration > 0.01f) ? std::max(0.15f, z - mangaExaggeration * 0.45f * std::max(0.0f, camDist - z)) : z;
        const float invZ = cb.focal / zEff;
        outPt = QPointF(cb.cx + x * invZ, cb.cy - y * invZ);
        outDepth = z;
        return true;
    }

    // Create real magnetized Vanishing Point Perspective Rulers on the active canvas from the 3D Camera!
    bool createPerspectiveRulerOnCanvas(KisViewManager *viewManager) {
        if (!viewManager || !viewManager->canvasBase() || !viewManager->image()) return false;
        KisCanvas2 *canvas = viewManager->canvasBase();
        if (!canvas || !canvas->paintingAssistantsDecoration()) return false;
        KisPaintingAssistantFactory *vpFactory = KisPaintingAssistantFactoryRegistry::instance()->get(QStringLiteral("vanishing point"));
        if (!vpFactory) return false;

        const QSize imgSz = viewManager->image()->size();
        const CamBasis cb = buildCamera(imgSz.width(), imgSz.height());
        auto deco = canvas->paintingAssistantsDecoration();

        // Project world +X, -X, +Z, -Z far points to locate true 2-point perspective vanishing points
        const Vec3 dirs[2] = {Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f)};
        int added = 0;
        for (int i = 0; i < 2; ++i) {
            Vec3 d = dirs[i];
            if (dot3(d, cb.fwd) < 0.0f) d = d * -1.0f;
            QPointF vpPt; float depth = 0.0f;
            if (!projectWorld(cb, cb.pos + d * 500.0f, vpPt, depth)) {
                vpPt = QPointF(i == 0 ? imgSz.width() * 0.12 : imgSz.width() * 0.88, imgSz.height() * 0.45);
            }
            // Convert pixel coords -> Document points, and add ONLY HandleType::NORMAL so VanishingPointAssistant creates all 4 valid SIDE handles!
            KisPaintingAssistantSP asst(vpFactory->createPaintingAssistant());
            asst->addHandle(new KisPaintingAssistantHandle(viewManager->image()->pixelToDocument(vpPt)), HandleType::NORMAL);
            deco->addAssistant(asst);
            ++added;
        }
        deco->setVisible(true);
        deco->setAssistantVisible(true);
        return added > 0;
    }

    QImage renderFrame(int w, int h, bool transparentBg, bool drawOverlays, bool storeBuffers = false) {
        if (w < 8 || h < 8) return QImage();
        for (auto &a : actors) updateActorGeometry(a);

        QImage img(w, h, QImage::Format_ARGB32);
        if (transparentBg) {
            img.fill(Qt::transparent);
        } else {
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

        if (!transparentBg && showGrid) {
            QPainter gp(&img);
            gp.setRenderHint(QPainter::Antialiasing, true);
            for (int i = -6; i <= 6; ++i) {
                const float g = static_cast<float>(i) * 0.30f;
                QPointF p1, p2; float d1, d2;
                if (projectWorld(cb, Vec3(g, 0.0f, -1.80f), p1, d1) &&
                    projectWorld(cb, Vec3(g, 0.0f,  1.80f), p2, d2)) {
                    gp.setPen(QPen(i == 0 ? QColor(75, 130, 210, 145) : QColor(90, 98, 112, 75), i == 0 ? 1.4 : 1.0));
                    gp.drawLine(p1, p2);
                }
                if (projectWorld(cb, Vec3(-1.80f, 0.0f, g), p1, d1) &&
                    projectWorld(cb, Vec3( 1.80f, 0.0f, g), p2, d2)) {
                    gp.setPen(QPen(i == 0 ? QColor(200, 82, 82, 145) : QColor(90, 98, 112, 75), i == 0 ? 1.4 : 1.0));
                    gp.drawLine(p1, p2);
                }
            }
        }

        const float k = 3.1415926535f / 180.0f;
        const Vec3 lightDir = norm3(Vec3(
            std::cos(lightElevation * k) * std::sin(lightAzimuth * k),
            std::sin(lightElevation * k),
            std::cos(lightElevation * k) * std::cos(lightAzimuth * k)
        ));
        const Vec3 viewDir = norm3(cb.pos - Vec3(camPanX, camPanY, 0.0f));
        const Vec3 halfVec = norm3(lightDir + viewDir);

        // Real Projected Silhouette Shadows composited ONCE via clean alpha mask (zero double-darkened overlap!)
        if (!transparentBg && showShadow && lightDir.y > 0.08f) {
            QImage shMask(w, h, QImage::Format_ARGB32);
            shMask.fill(Qt::transparent);
            QPainter sp(&shMask);
            sp.setPen(Qt::NoPen);
            sp.setBrush(QColor(12, 14, 20, 255));
            const float invLy = 1.0f / std::max(0.18f, lightDir.y);
            for (const auto &a : actors) {
                const auto &verts = a.worldVerts;
                const auto &tris  = a.isExternal ? a.extBase.tris : asset.tris;
                const int step = (tris.size() > 10000) ? 2 : 1;
                for (size_t ti = 0; ti < tris.size(); ti += step) {
                    const auto &t = tris[ti];
                    auto projSh = [&](const Vec3 &p, QPointF &outP) -> bool {
                        const float kSh = std::max(0.0f, p.y) * invLy;
                        Vec3 spt(p.x - lightDir.x * kSh, 0.002f, p.z - lightDir.z * kSh);
                        float d; return projectWorld(cb, spt, outP, d);
                    };
                    QPointF pa, pb, pc;
                    if (projSh(verts[t.a], pa) && projSh(verts[t.b], pb) && projSh(verts[t.c], pc)) {
                        QPointF poly[3] = {pa, pb, pc};
                        sp.drawConvexPolygon(poly, 3);
                    }
                }
            }
            sp.end();
            QPainter comp(&img);
            comp.setOpacity(0.32);
            comp.drawImage(0, 0, shMask);
            comp.end();
        }

        // Rasterize ALL actors into the shared Z-buffer!
        for (int ai = 0; ai < static_cast<int>(actors.size()); ++ai) {
            const SceneActor &a = actors[ai];
            const std::vector<Vec3> &verts = a.worldVerts;
            const std::vector<Vec3> &norms = a.worldNorms;
            const std::vector<TriIdx> &tris = a.isExternal ? a.extBase.tris : asset.tris;
            if (verts.empty() || tris.empty()) continue;

            const size_t nv = verts.size();
            if (projPts.size() < nv) {
                projPts.resize(nv); projDepth.resize(nv); projValid.resize(nv);
            }
            for (size_t i = 0; i < nv; ++i) {
                projValid[i] = projectWorld(cb, verts[i], projPts[i], projDepth[i]) ? 1 : 0;
            }

            // Slight warm tint distinction for inactive actors in multi-character scenes
            const bool isAct = (ai == activeActor);
            const float tintR = isAct ? 0.85f : 0.78f;
            const float tintG = isAct ? 0.88f : 0.82f;
            const float tintB = isAct ? 0.93f : 0.88f;

            for (const auto &tri : tris) {
                if (!projValid[tri.a] || !projValid[tri.b] || !projValid[tri.c]) continue;
                const QPointF &pa = projPts[tri.a], &pb = projPts[tri.b], &pc = projPts[tri.c];
                const float ax = static_cast<float>(pa.x()), ay = static_cast<float>(pa.y());
                const float bx = static_cast<float>(pb.x()), by = static_cast<float>(pb.y());
                const float cx = static_cast<float>(pc.x()), cy = static_cast<float>(pc.y());

                const float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
                if (std::fabs(area) < 0.01f) continue;
                const Vec3 faceN = cross3(verts[tri.b] - verts[tri.a], verts[tri.c] - verts[tri.a]);
                if (dot3(faceN, cb.pos - verts[tri.a]) <= 0.0f) continue;

                const int minX = std::max(0, static_cast<int>(std::floor(std::min({ax, bx, cx}))));
                const int maxX = std::min(w - 1, static_cast<int>(std::ceil(std::max({ax, bx, cx}))));
                const int minY = std::max(0, static_cast<int>(std::floor(std::min({ay, by, cy}))));
                const int maxY = std::min(h - 1, static_cast<int>(std::ceil(std::max({ay, by, cy}))));
                if (minX > maxX || minY > maxY) continue;

                const float invArea = 1.0f / area;
                const float za = std::max(0.12f, projDepth[tri.a]);
                const float zb = std::max(0.12f, projDepth[tri.b]);
                const float zc = std::max(0.12f, projDepth[tri.c]);
                const float invZa = 1.0f / za, invZb = 1.0f / zb, invZc = 1.0f / zc;
                const Vec3 &na = norms[tri.a], &nb = norms[tri.b], &nc = norms[tri.c];
                const float aoA = (!a.isExternal && tri.a < asset.vertAO.size()) ? asset.vertAO[tri.a] : 1.0f;
                const float aoB = (!a.isExternal && tri.b < asset.vertAO.size()) ? asset.vertAO[tri.b] : 1.0f;
                const float aoC = (!a.isExternal && tri.c < asset.vertAO.size()) ? asset.vertAO[tri.c] : 1.0f;
                const bool hasTex = a.isExternal && !a.extBase.texture.isNull() &&
                                    tri.a < a.extBase.uvs.size() && tri.b < a.extBase.uvs.size() && tri.c < a.extBase.uvs.size();
                const float uA = hasTex ? static_cast<float>(a.extBase.uvs[tri.a].x()) * invZa : 0.0f;
                const float vA = hasTex ? static_cast<float>(a.extBase.uvs[tri.a].y()) * invZa : 0.0f;
                const float uB = hasTex ? static_cast<float>(a.extBase.uvs[tri.b].x()) * invZb : 0.0f;
                const float vB = hasTex ? static_cast<float>(a.extBase.uvs[tri.b].y()) * invZb : 0.0f;
                const float uC = hasTex ? static_cast<float>(a.extBase.uvs[tri.c].x()) * invZc : 0.0f;
                const float vC = hasTex ? static_cast<float>(a.extBase.uvs[tri.c].y()) * invZc : 0.0f;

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

                        const float invZ = w0 * invZa + w1 * invZb + w2 * invZc;
                        const float z = 1.0f / std::max(1e-5f, invZ);
                        const size_t idx = rowOff + static_cast<size_t>(x);
                        if (z >= zBuf[idx]) continue;
                        zBuf[idx] = z;

                        Vec3 n = norm3(na * w0 + nb * w1 + nc * w2);
                        if (storeBuffers) nBuf[idx] = n;

                        const float ndotl = std::max(0.0f, dot3(n, lightDir));
                        const float ndotv = std::max(0.0f, dot3(n, viewDir));
                        // Fast inline specular (~x^28) & rim (~(1-ndotv)^3) — 2.5x faster than std::pow
                        const float nh = std::max(0.0f, dot3(n, halfVec));
                        const float nh2 = nh * nh, nh4 = nh2 * nh2, nh8 = nh4 * nh4, nh16 = nh8 * nh8;
                        const float spec = (nh16 * nh8 * nh4) * 0.20f;
                        const float oneMinusV = 1.0f - ndotv;
                        const float rim = (oneMinusV * oneMinusV * oneMinusV) * 0.16f;
                        const float ao = w0 * aoA + w1 * aoB + w2 * aoC;
                        const float hemi = 0.5f + 0.5f * n.y;

                        // Perspective-correct UV texture sampling for 3D Primitives & Props
                        float texR = tintR, texG = tintG, texB = tintB;
                        if (hasTex) {
                            const float u = (uA * w0 + uB * w1 + uC * w2) * z;
                            const float v = (vA * w0 + vB * w1 + vC * w2) * z;
                            const int tw = a.extBase.texture.width(), th = a.extBase.texture.height();
                            const int tx = std::max(0, std::min(tw - 1, static_cast<int>(std::fmod(std::fabs(u), 1.0f) * tw)));
                            const int ty = std::max(0, std::min(th - 1, static_cast<int>(std::fmod(std::fabs(v), 1.0f) * th)));
                            const QRgb tc = reinterpret_cast<const QRgb *>(a.extBase.texture.constScanLine(ty))[tx];
                            texR = qRed(tc) / 255.0f; texG = qGreen(tc) / 255.0f; texB = qBlue(tc) / 255.0f;
                        }

                        int R, G, B;
                        if (shadingMode == 1) {
                            const float band = (ndotl * ao > 0.50f) ? 0.96f : (ndotl * ao > 0.17f ? 0.72f : 0.43f);
                            const float vcol = std::min(1.0f, band + rim * 0.5f);
                            R = static_cast<int>(218 * vcol); G = static_cast<int>(224 * vcol); B = static_cast<int>(236 * vcol);
                        } else if (shadingMode == 2) {
                            const float vcol = std::min(1.0f, (0.28f + 0.67f * ndotl) * ao + rim * 0.2f);
                            R = G = B = static_cast<int>(242 * vcol);
                        } else {
                            // Sculpted Studio Clay / UV Textured Prop with Cavity AO
                            const float diff = (0.22f + 0.18f * hemi + 0.60f * ndotl) * ao;
                            R = static_cast<int>(std::min(1.0f, diff * texR + spec + rim * 0.88f) * 255.0f);
                            G = static_cast<int>(std::min(1.0f, diff * texG + spec + rim * 0.94f) * 255.0f);
                            B = static_cast<int>(std::min(1.0f, diff * texB + spec + rim * 1.06f) * 255.0f);
                        }
                        scan[x] = qRgba(R, G, B, 255);
                    }
                }
            }

            // Head guide lines on mannequins
            if (showHeadGuides && !a.isExternal && asset.loaded) {
                QPainter gp(&img);
                gp.setRenderHint(QPainter::Antialiasing, true);
                gp.setPen(QPen(QColor(70, 140, 235, 125), 1.2));
                const Vec3 hc = a.morphedRestHead[B_HEAD] + Vec3(0.0f, 0.068f, 0.015f);
                for (int mode = 0; mode < 2; ++mode) {
                    QPointF prev; bool hasPrev = false;
                    for (int s = -8; s <= 8; ++s) {
                        const float ang = static_cast<float>(s) * 0.14f;
                        Vec3 pLocal = (mode == 0)
                            ? (hc + Vec3(0.0f, std::sin(ang) * 0.105f, std::cos(ang) * 0.112f))
                            : (hc + Vec3(std::sin(ang) * 0.095f, 0.005f, std::cos(ang) * 0.112f));
                        Vec3 pW = a.boneWorld[B_HEAD].transformPoint(pLocal);
                        QPointF sp; float d;
                        if (projectWorld(cb, pW, sp, d)) {
                            const int ix = std::max(0, std::min(w - 1, static_cast<int>(sp.x())));
                            const int iy = std::max(0, std::min(h - 1, static_cast<int>(sp.y())));
                            if (d <= zBuf[static_cast<size_t>(iy) * w + ix] + 0.03f) {
                                if (hasPrev) gp.drawLine(prev, sp);
                                prev = sp; hasPrev = true;
                            } else hasPrev = false;
                        }
                    }
                }
            }
        }

        // Overlays: Draggable 3D Rotation Gizmo Rings + IK Handles for active mannequin
        for (auto &r : gizmoRings) r.clear();
        SceneActor *cur = currentActor();
        if (drawOverlays && cur && !cur->isExternal && asset.loaded) {
            QPainter op(&img);
            op.setRenderHint(QPainter::Antialiasing, true);

            if (selectedBone >= 0 && selectedBone < B_COUNT) {
                const Vec3 pivot = cur->worldJointPos[selectedBone];
                float pivD = 0.0f;
                projectWorld(cb, pivot, gizmoPivotScreen, pivD);
                const float rGizmo = 0.16f * cur->worldScale;
                const Vec3 uAxes[3] = {Vec3(0, 1, 0), Vec3(1, 0, 0), Vec3(1, 0, 0)};
                const Vec3 vAxes[3] = {Vec3(0, 0, 1), Vec3(0, 0, 1), Vec3(0, 1, 0)};
                const QColor cols[3] = {QColor(235, 78, 78, 225), QColor(78, 215, 108, 225), QColor(78, 152, 245, 225)};

                for (int ax = 0; ax < 3; ++ax) {
                    const bool isActive = (draggingGizmoAxis == ax || hoverGizmoAxis == ax);
                    op.setPen(QPen(isActive ? QColor(255, 220, 60, 255) : cols[ax], isActive ? 3.2 : 1.9));
                    QPointF prev; bool first = true;
                    for (int s = 0; s <= 28; ++s) {
                        const float ang = static_cast<float>(s) * (6.2831853f / 28.0f);
                        const Vec3 wp = pivot + uAxes[ax] * (std::cos(ang) * rGizmo) + vAxes[ax] * (std::sin(ang) * rGizmo);
                        QPointF sp; float d;
                        if (projectWorld(cb, wp, sp, d)) {
                            gizmoRings[ax].push_back(sp);
                            if (!first) op.drawLine(prev, sp);
                            prev = sp; first = false;
                        } else first = true;
                    }
                }
            }

            if (showHandles) {
                for (auto &hi : handles) {
                    QPointF sp; float d;
                    hi.visible = projectWorld(cb, cur->worldJointPos[hi.boneId], sp, d);
                    hi.screenPt = sp;
                    if (!hi.visible) continue;
                    const bool isSel = (hi.boneId == selectedBone);
                    const bool isHov = (hi.boneId == hoverHandleBone);
                    const float rad = isHov ? 8.0f : (isSel ? 7.0f : 5.2f);
                    op.setPen(QPen(isHov ? QColor(255, 230, 80) : Qt::white, (isSel || isHov) ? 2.2 : 1.3));
                    op.setBrush(isHov ? QColor(255, 195, 30, 245) : (isSel ? QColor(245, 158, 11, 235) : QColor(42, 130, 218, 205)));
                    op.drawEllipse(sp, rad, rad);

                    if (isHov) {
                        const QString tip = QString::fromUtf8(hi.label) + QStringLiteral(" (2x clic: Reset)");
                        op.setFont(QFont(QStringLiteral("Segoe UI"), 8, QFont::DemiBold));
                        const QRect tr = op.fontMetrics().boundingRect(tip).adjusted(-5, -2, 5, 2);
                        const QPointF tp(std::min(static_cast<double>(w - tr.width() - 6), sp.x() + 12.0),
                                         std::max(18.0, sp.y() - 10.0));
                        op.setPen(Qt::NoPen);
                        op.setBrush(QColor(20, 23, 30, 215));
                        op.drawRoundedRect(QRectF(tp.x(), tp.y() - tr.height() + 3, tr.width(), tr.height()), 4, 4);
                        op.setPen(QColor(245, 248, 255));
                        op.drawText(QPointF(tp.x() + 5, tp.y()), tip);
                    }
                }
            }

            if (hoverGizmoAxis >= 0 && hoverHandleBone < 0) {
                static const char *axNames[3] = {"Eje X (Rojo) — Gira en círculo", "Eje Y (Verde) — Gira en círculo", "Eje Z (Azul) — Gira en círculo"};
                op.setFont(QFont(QStringLiteral("Segoe UI"), 8, QFont::DemiBold));
                op.setPen(QColor(255, 224, 90));
                op.drawText(8, 16, QString::fromUtf8(axNames[hoverGizmoAxis]));
            }

            op.setPen(QColor(210, 218, 230, 200));
            op.setFont(QFont(QStringLiteral("Segoe UI"), 8));
            op.drawText(8, h - 8,
                        QStringLiteral("Izq: Orbitar / Anillo XYZ / Nodo IK  •  Der: Pan  •  2x clic nodo: Reset"));
        }
        return img;
    }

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
                const float zL = zBuf[idx - 1], zR = zBuf[idx + 1], zU = zBuf[idx - w], zD = zBuf[idx + w];
                bool isSil = false;
                if (hit) {
                    if (!std::isfinite(zL) || !std::isfinite(zR) || !std::isfinite(zU) || !std::isfinite(zD)) isSil = true;
                    else if (std::max({std::fabs(zc - zL), std::fabs(zc - zR), std::fabs(zc - zU), std::fabs(zc - zD)}) > 0.042f) isSil = true;
                }
                float crease = 0.0f;
                if (hit && !isSil) {
                    const Vec3 &nc = nBuf[idx];
                    const float dMin = std::min({dot3(nc, nBuf[idx - 1]), dot3(nc, nBuf[idx + 1]),
                                                 dot3(nc, nBuf[idx - w]), dot3(nc, nBuf[idx + w])});
                    if (dMin < 0.80f) crease = std::min(1.0f, (0.80f - dMin) * 5.0f);
                }
                if (isSil) dst[x] = qRgba(12, 14, 18, 255);
                else if (crease > 0.15f) dst[x] = qRgba(24, 28, 36, static_cast<int>(crease * 235.0f));
                else if (hit && withScreentone) {
                    const int lum = qGray(src[x]);
                    if (lum < 115 && ((x + y) % 4 == 0 && (x - y + 1024) % 4 == 0)) dst[x] = qRgba(25, 28, 35, 165);
                    else if (lum < 155 && ((x + y) % 6 == 0 && (x - y + 1024) % 6 == 0)) dst[x] = qRgba(40, 44, 52, 110);
                }
            }
        }
        return out;
    }

    bool loadExternalModelAsActor(const QString &path) {
        ExternalMesh m;
        bool ok = false;
        if (path.endsWith(QLatin1String(".glb"), Qt::CaseInsensitive)) {
            ok = parseGlbMesh(path, m);
        } else if (path.endsWith(QLatin1String(".stl"), Qt::CaseInsensitive)) {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly)) {
                QByteArray d = f.readAll();
                if (d.size() >= 84) {
                    uint32_t nTris = 0; std::memcpy(&nTris, d.constData() + 80, 4);
                    if (static_cast<size_t>(d.size()) >= 84 + static_cast<size_t>(nTris) * 50) {
                        const char *p = d.constData() + 84;
                        for (uint32_t t = 0; t < nTris; ++t) {
                            float v[9]; std::memcpy(v, p + 12, 36); p += 50;
                            const uint32_t base = static_cast<uint32_t>(m.verts.size());
                            for (int k = 0; k < 3; ++k) m.verts.push_back({v[k * 3], v[k * 3 + 2], v[k * 3 + 1]});
                            m.tris.push_back({base, base + 1, base + 2});
                        }
                        m.normalizeAndRecompute();
                        ok = !m.tris.empty();
                    }
                }
            }
        } else {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QTextStream in(&f);
                while (!in.atEnd()) {
                    const QString line = in.readLine().trimmed();
                    if (line.startsWith(QLatin1String("v "))) {
                        const QStringList p = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                        if (p.size() >= 4) m.verts.push_back({p[1].toFloat(), p[2].toFloat(), p[3].toFloat()});
                    } else if (line.startsWith(QLatin1String("f "))) {
                        const QStringList p = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                        std::vector<uint32_t> idx;
                        for (int i = 1; i < p.size(); ++i) {
                            int vi = p[i].split(QLatin1Char('/')).first().toInt();
                            vi = (vi < 0) ? (static_cast<int>(m.verts.size()) + vi) : (vi - 1);
                            if (vi >= 0 && vi < static_cast<int>(m.verts.size())) idx.push_back(static_cast<uint32_t>(vi));
                        }
                        for (size_t i = 1; i + 1 < idx.size(); ++i) m.tris.push_back({idx[0], idx[i], idx[i + 1]});
                    }
                }
                m.normalizeAndRecompute();
                ok = !m.tris.empty();
            }
        }
        if (!ok) return false;
        SceneActor a;
        a.name = QFileInfo(path).baseName();
        a.isExternal = true;
        a.extBase = std::move(m);
        a.worldPos = Vec3(static_cast<float>(actors.size()) * 0.75f, 0.0f, 0.0f);
        actors.push_back(std::move(a));
        activeActor = static_cast<int>(actors.size()) - 1;
        update();
        return true;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (!asset.loaded && actors.empty()) {
            p.fillRect(rect(), QColor(32, 35, 42));
            p.setPen(Qt::white);
            p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No se encontró mannequin_cc0.m3d"));
            return;
        }
        // Adaptive draft resolution while actively dragging for buttery 60fps interaction, full crisp res on release
        const float scale = (dragMode != 0 && width() > 260) ? 0.68f : 1.0f;
        const int rw = std::max(64, static_cast<int>(width() * scale));
        const int rh = std::max(64, static_cast<int>(height() * scale));
        frameImg = renderFrame(rw, rh, false, true, false);
        if (scale < 0.99f) {
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawImage(rect(), frameImg);
            // Scale hit points back to widget coordinates
            const double sx = static_cast<double>(width()) / rw;
            const double sy = static_cast<double>(height()) / rh;
            for (auto &hi : handles) hi.screenPt = QPointF(hi.screenPt.x() * sx, hi.screenPt.y() * sy);
            gizmoPivotScreen = QPointF(gizmoPivotScreen.x() * sx, gizmoPivotScreen.y() * sy);
            for (auto &ring : gizmoRings)
                for (auto &pt : ring) pt = QPointF(pt.x() * sx, pt.y() * sy);
        } else {
            p.drawImage(0, 0, frameImg);
        }
    }

    void mouseDoubleClickEvent(QMouseEvent *ev) override {
        SceneActor *cur = currentActor();
        if (!cur || cur->isExternal) return;
        // Double-click any IK handle to reset only that bone to neutral
        for (const auto &hi : handles) {
            if (!hi.visible) continue;
            const QPointF d = ev->pos() - hi.screenPt;
            if (d.x() * d.x() + d.y() * d.y() <= 169.0) {
                pushUndo();
                cur->pose.boneRot[hi.boneId] = {0.0f, 0.0f, 0.0f};
                if (hi.boneId == B_HAND_L) { cur->pose.boneRot[B_UARM_L] = {0,0,0}; cur->pose.boneRot[B_LARM_L] = {0,0,0}; }
                if (hi.boneId == B_HAND_R) { cur->pose.boneRot[B_UARM_R] = {0,0,0}; cur->pose.boneRot[B_LARM_R] = {0,0,0}; }
                if (hi.boneId == B_FOOT_L) { cur->pose.boneRot[B_THIGH_L] = {0,0,0}; cur->pose.boneRot[B_SHIN_L] = {0,0,0}; }
                if (hi.boneId == B_FOOT_R) { cur->pose.boneRot[B_THIGH_R] = {0,0,0}; cur->pose.boneRot[B_SHIN_R] = {0,0,0}; }
                selectedBone = hi.boneId;
                markSkinDirty();
                if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
                return;
            }
        }
    }

    void mousePressEvent(QMouseEvent *ev) override {
        lastMouse = ev->pos();
        draggingHandleBone = -1;
        draggingGizmoAxis = -1;
        dragMode = 0;

        SceneActor *cur = currentActor();
        if (ev->button() == Qt::LeftButton && cur && !cur->isExternal) {
            // 1. Check IK Handle hit first (generous 13px hit radius for easy clicking)
            if (showHandles) {
                for (const auto &hi : handles) {
                    if (!hi.visible) continue;
                    const QPointF d = ev->pos() - hi.screenPt;
                    if (d.x() * d.x() + d.y() * d.y() <= 169.0) {
                        pushUndo();
                        selectedBone = hi.boneId;
                        draggingHandleBone = hi.boneId;
                        dragMode = 3;
                        setCursor(Qt::ClosedHandCursor);
                        if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
                        update();
                        return;
                    }
                }
            }
            // 2. Check Direct 3D Gizmo Ring Hit (Red X / Green Y / Blue Z)
            double bestDist2 = 121.0; // 11px generous hit radius
            int bestAxis = -1;
            for (int ax = 0; ax < 3; ++ax) {
                for (const QPointF &pt : gizmoRings[ax]) {
                    const QPointF d = ev->pos() - pt;
                    const double d2 = d.x() * d.x() + d.y() * d.y();
                    if (d2 < bestDist2) { bestDist2 = d2; bestAxis = ax; }
                }
            }
            if (bestAxis >= 0) {
                pushUndo();
                draggingGizmoAxis = bestAxis;
                lastGizmoAngle = static_cast<float>(std::atan2(ev->pos().y() - gizmoPivotScreen.y(), ev->pos().x() - gizmoPivotScreen.x()));
                dragMode = 4; // Polar-angle Gizmo Ring Rotation
                setCursor(Qt::ClosedHandCursor);
                update();
                return;
            }
        }
        if (ev->button() == Qt::RightButton || (ev->button() == Qt::LeftButton && (ev->modifiers() & Qt::ShiftModifier))) {
            dragMode = 2;
            setCursor(Qt::SizeAllCursor);
        } else if (ev->button() == Qt::LeftButton) {
            dragMode = 1;
            setCursor(Qt::ClosedHandCursor);
        }
    }

    void mouseMoveEvent(QMouseEvent *ev) override {
        const QPoint delta = ev->pos() - lastMouse;
        lastMouse = ev->pos();
        SceneActor *cur = currentActor();

        if (dragMode == 0) {
            // Live hover feedback on IK nodes and 3D Gizmo rings
            int newHovHandle = -1;
            int newHovAxis = -1;
            if (cur && !cur->isExternal) {
                if (showHandles) {
                    for (const auto &hi : handles) {
                        if (!hi.visible) continue;
                        const QPointF d = ev->pos() - hi.screenPt;
                        if (d.x() * d.x() + d.y() * d.y() <= 169.0) { newHovHandle = hi.boneId; break; }
                    }
                }
                if (newHovHandle < 0) {
                    double bestD2 = 121.0;
                    for (int ax = 0; ax < 3; ++ax) {
                        for (const QPointF &pt : gizmoRings[ax]) {
                            const QPointF d = ev->pos() - pt;
                            const double d2 = d.x() * d.x() + d.y() * d.y();
                            if (d2 < bestD2) { bestD2 = d2; newHovAxis = ax; }
                        }
                    }
                }
            }
            if (newHovHandle != hoverHandleBone || newHovAxis != hoverGizmoAxis) {
                hoverHandleBone = newHovHandle;
                hoverGizmoAxis = newHovAxis;
                setCursor((hoverHandleBone >= 0 || hoverGizmoAxis >= 0) ? Qt::PointingHandCursor : Qt::OpenHandCursor);
                update();
            }
            return;
        }

        if (dragMode == 1) {
            camYaw -= delta.x() * 0.65f;
            camPitch = std::max(-78.0f, std::min(78.0f, camPitch + delta.y() * 0.55f));
            update();
        } else if (dragMode == 2) {
            camPanX -= delta.x() * 0.0035f * camDist;
            camPanY += delta.y() * 0.0035f * camDist;
            update();
        } else if (dragMode == 4 && cur && !cur->isExternal && draggingGizmoAxis >= 0) {
            // Intuitive polar circular rotation following mouse angle around bone pivot
            const float curAng = static_cast<float>(std::atan2(ev->pos().y() - gizmoPivotScreen.y(), ev->pos().x() - gizmoPivotScreen.x()));
            float dAng = curAng - lastGizmoAngle;
            if (dAng > 3.14159f) dAng -= 6.28318f;
            if (dAng < -3.14159f) dAng += 6.28318f;
            lastGizmoAngle = curAng;
            const float step = dAng * (180.0f / 3.14159265f);
            auto clamp = [](float v) { return std::max(-165.0f, std::min(165.0f, v)); };
            if (draggingGizmoAxis == 0) cur->pose.boneRot[selectedBone].x = clamp(cur->pose.boneRot[selectedBone].x + step);
            else if (draggingGizmoAxis == 1) cur->pose.boneRot[selectedBone].y = clamp(cur->pose.boneRot[selectedBone].y + step);
            else cur->pose.boneRot[selectedBone].z = clamp(cur->pose.boneRot[selectedBone].z + step);
            markSkinDirty();
            if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
        } else if (dragMode == 3 && cur && !cur->isExternal && draggingHandleBone >= 0) {
            const float dx = static_cast<float>(delta.x()) * 0.55f;
            const float dy = static_cast<float>(delta.y()) * 0.55f;
            auto clamp = [](float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); };
            auto &br = cur->pose.boneRot;
            // Camera-relative horizontal projection so dragging works naturally from front, side, and back views!
            const float relYawRad = (camYaw - cur->worldYaw) * (3.14159265f / 180.0f);
            const float dxView = dx * std::cos(relYawRad);
            const float dzView = dx * std::sin(relYawRad);
            // Full-Body IK Chain with Anatomical Limits (Clavicle + Spine + Pelvis follow naturally!)
            if (draggingHandleBone == B_HAND_L) {
                br[B_UARM_L].x    = clamp(br[B_UARM_L].x - dy * 0.68f + dzView * 0.45f, -155.0f, 90.0f);
                br[B_UARM_L].z    = clamp(br[B_UARM_L].z + dxView * 0.68f, -95.0f, 110.0f);
                br[B_LARM_L].x    = clamp(br[B_LARM_L].x - dy * 0.48f, -140.0f, 0.0f);
                br[B_CLAV_L].z    = clamp(br[B_CLAV_L].z + dxView * 0.16f, -22.0f, 28.0f);
                br[B_SPINE_MID].y = clamp(br[B_SPINE_MID].y + dxView * 0.14f, -45.0f, 45.0f);
                br[B_SPINE_MID].x = clamp(br[B_SPINE_MID].x - dy * 0.10f, -35.0f, 45.0f);
            } else if (draggingHandleBone == B_HAND_R) {
                br[B_UARM_R].x    = clamp(br[B_UARM_R].x - dy * 0.68f - dzView * 0.45f, -155.0f, 90.0f);
                br[B_UARM_R].z    = clamp(br[B_UARM_R].z + dxView * 0.68f, -110.0f, 95.0f);
                br[B_LARM_R].x    = clamp(br[B_LARM_R].x - dy * 0.48f, -140.0f, 0.0f);
                br[B_CLAV_R].z    = clamp(br[B_CLAV_R].z + dxView * 0.16f, -28.0f, 22.0f);
                br[B_SPINE_MID].y = clamp(br[B_SPINE_MID].y + dxView * 0.14f, -45.0f, 45.0f);
                br[B_SPINE_MID].x = clamp(br[B_SPINE_MID].x - dy * 0.10f, -35.0f, 45.0f);
            } else if (draggingHandleBone == B_FOOT_L) {
                br[B_THIGH_L].x = clamp(br[B_THIGH_L].x + dy * 0.68f - dzView * 0.40f, -125.0f, 65.0f);
                br[B_THIGH_L].z = clamp(br[B_THIGH_L].z + dxView * 0.48f, -45.0f, 65.0f);
                br[B_SHIN_L].x  = clamp(br[B_SHIN_L].x  - dy * 0.62f, 0.0f, 140.0f);
                br[B_FOOT_L].x  = clamp(-br[B_THIGH_L].x * 0.25f - br[B_SHIN_L].x * 0.25f, -45.0f, 55.0f);
                br[B_ROOT].z    = clamp(br[B_ROOT].z + dxView * 0.08f, -22.0f, 22.0f);
            } else if (draggingHandleBone == B_FOOT_R) {
                br[B_THIGH_R].x = clamp(br[B_THIGH_R].x + dy * 0.68f + dzView * 0.40f, -125.0f, 65.0f);
                br[B_THIGH_R].z = clamp(br[B_THIGH_R].z + dxView * 0.48f, -65.0f, 45.0f);
                br[B_SHIN_R].x  = clamp(br[B_SHIN_R].x  - dy * 0.62f, 0.0f, 140.0f);
                br[B_FOOT_R].x  = clamp(-br[B_THIGH_R].x * 0.25f - br[B_SHIN_R].x * 0.25f, -45.0f, 55.0f);
                br[B_ROOT].z    = clamp(br[B_ROOT].z + dxView * 0.08f, -22.0f, 22.0f);
            } else if (draggingHandleBone == B_HEAD) {
                br[B_HEAD].y = clamp(br[B_HEAD].y + dxView, -75.0f, 75.0f);
                br[B_HEAD].x = clamp(br[B_HEAD].x + dy, -55.0f, 55.0f);
            } else if (draggingHandleBone == B_CHEST) {
                br[B_SPINE_MID].x = clamp(br[B_SPINE_MID].x + dy * 0.6f, -55.0f, 65.0f);
                br[B_SPINE_MID].y = clamp(br[B_SPINE_MID].y + dxView * 0.6f, -60.0f, 60.0f);
            } else if (draggingHandleBone == B_ROOT) {
                br[B_ROOT].y = clamp(br[B_ROOT].y + dx * 0.7f, -180.0f, 180.0f);
                br[B_ROOT].x = clamp(br[B_ROOT].x + dy * 0.5f, -60.0f, 60.0f);
            } else {
                br[draggingHandleBone].x = clamp(br[draggingHandleBone].x + dy, -160.0f, 160.0f);
                br[draggingHandleBone].y = clamp(br[draggingHandleBone].y + dxView, -160.0f, 160.0f);
            }
            markSkinDirty();
            if (onSelectionOrPoseChanged) onSelectionOrPoseChanged();
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override {
        const bool wasDragging = (dragMode != 0);
        dragMode = 0;
        draggingHandleBone = -1;
        draggingGizmoAxis = -1;
        setCursor(Qt::OpenHandCursor);
        if (wasDragging) update(); // Crisp 100% resolution final frame
    }

    void wheelEvent(QWheelEvent *ev) override {
        const float delta = static_cast<float>(ev->angleDelta().y()) / 120.0f;
        camDist = std::max(0.75f, std::min(7.5f, camDist - delta * 0.22f));
        update();
    }

private:
    QPoint lastMouse;
    int dragMode = 0;
    int draggingHandleBone = -1;
};

inline void applyBodyPreset(PoseState &p, int presetIdx) {
    p.resetPose();
    if (presetIdx == 1) {
        p.boneRot[B_SPINE_MID] = {6, -8, 0}; p.boneRot[B_HEAD] = {-4, 8, 0};
        p.boneRot[B_UARM_L] = {-24, 0, -26}; p.boneRot[B_LARM_L] = {-28, 0, 0};
        p.boneRot[B_UARM_R] = {26, 0, 26};   p.boneRot[B_LARM_R] = {-18, 0, 0};
        p.boneRot[B_THIGH_L] = {-28, 0, -3}; p.boneRot[B_SHIN_L] = {16, 0, 0};
        p.boneRot[B_THIGH_R] = {22, 0, 3};   p.boneRot[B_SHIN_R] = {28, 0, 0};
    } else if (presetIdx == 2) {
        p.rootOffset = {0.0f, -0.38f, 0.0f}; p.boneRot[B_SPINE_MID] = {8, 0, 0};
        p.boneRot[B_UARM_L] = {-22, 0, -22}; p.boneRot[B_LARM_L] = {-48, 0, 0};
        p.boneRot[B_UARM_R] = {-22, 0, 22};  p.boneRot[B_LARM_R] = {-48, 0, 0};
        p.boneRot[B_THIGH_L] = {-86, 0, -6}; p.boneRot[B_SHIN_L] = {88, 0, 0};
        p.boneRot[B_THIGH_R] = {-86, 0, 6};  p.boneRot[B_SHIN_R] = {88, 0, 0};
    } else if (presetIdx == 3) {
        p.rootOffset = {0.0f, -0.14f, 0.0f}; p.boneRot[B_ROOT] = {10, 22, 0};
        p.boneRot[B_SPINE_MID] = {14, -26, -6}; p.boneRot[B_HEAD] = {-10, 18, 4};
        p.boneRot[B_UARM_L] = {-78, -18, -18}; p.boneRot[B_LARM_L] = {-85, 0, 0};
        p.boneRot[B_UARM_R] = {34, 15, 36};    p.boneRot[B_LARM_R] = {-52, 0, 0};
        p.boneRot[B_THIGH_L] = {-48, -10, -12}; p.boneRot[B_SHIN_L] = {54, 0, 0};
        p.boneRot[B_THIGH_R] = {32, 12, 14};   p.boneRot[B_SHIN_R] = {24, 0, 0};
        p.applyHandPreset(true, 2); p.applyHandPreset(false, 2);
    } else if (presetIdx == 4) {
        p.rootOffset = {0.0f, 0.12f, 0.0f}; p.boneRot[B_ROOT] = {-12, -16, 4};
        p.boneRot[B_SPINE_MID] = {-14, 14, 0};
        p.boneRot[B_UARM_L] = {-128, 0, 22}; p.boneRot[B_LARM_L] = {-32, 0, 0};
        p.boneRot[B_UARM_R] = {36, 0, 38};   p.boneRot[B_LARM_R] = {-62, 0, 0};
        p.boneRot[B_THIGH_L] = {-78, 0, -12}; p.boneRot[B_SHIN_L] = {108, 0, 0};
        p.boneRot[B_THIGH_R] = {28, 0, 12};   p.boneRot[B_SHIN_R] = {46, 0, 0};
        p.applyHandPreset(true, 1); p.applyHandPreset(false, 2);
    } else if (presetIdx == 5) {
        p.boneRot[B_ROOT] = {0, -12, -4}; p.boneRot[B_SPINE_MID] = {-5, 16, 6};
        p.boneRot[B_HEAD] = {2, -10, -4};
        p.boneRot[B_UARM_L] = {10, 0, -32}; p.boneRot[B_LARM_L] = {-24, 0, 0};
        p.boneRot[B_UARM_R] = {16, 0, 38};  p.boneRot[B_LARM_R] = {-74, 0, 24};
        p.boneRot[B_THIGH_L] = {6, 0, -8};  p.boneRot[B_SHIN_L] = {8, 0, 0};
        p.boneRot[B_THIGH_R] = {-14, 0, 6}; p.boneRot[B_SHIN_R] = {22, 0, 0};
        p.applyHandPreset(true, 0); p.applyHandPreset(false, 5);
    }
}

inline QDockWidget *create3DStudioDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaStudio3DDocker"))) {
        return existing;
    }
    auto *dock = new QDockWidget(QStringLiteral("3D"), win);
    dock->setObjectName(QStringLiteral("MarinaStudio3DDocker"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *root = new QWidget(scroll);
    root->setMinimumWidth(140);
    auto *mainLay = new QVBoxLayout(root);
    mainLay->setContentsMargins(3, 3, 3, 3);
    mainLay->setSpacing(3);

    // Compact 2-row Camera & Pose Bar (4 buttons/row -> NEVER overflows or clips horizontally!)
    auto *camGrid = new QGridLayout();
    camGrid->setSpacing(2);
    auto *bFront = new QPushButton(QStringLiteral("Fr"), root);   bFront->setToolTip(QStringLiteral("Vista Frontal"));
    auto *b34    = new QPushButton(QStringLiteral("3/4"), root);  b34->setToolTip(QStringLiteral("Vista 3/4"));
    auto *bSide  = new QPushButton(QStringLiteral("Perf"), root); bSide->setToolTip(QStringLiteral("Vista Perfil"));
    auto *bBack  = new QPushButton(QStringLiteral("Esp"), root);  bBack->setToolTip(QStringLiteral("Vista Espalda"));
    auto *bUndo  = new QPushButton(QStringLiteral("↶"), root);    bUndo->setToolTip(QStringLiteral("Deshacer último cambio de pose"));
    auto *bMirr  = new QPushButton(QStringLiteral("⇄"), root);    bMirr->setToolTip(QStringLiteral("Espejar pose (Izquierda ↔ Derecha)"));
    auto *bCam   = new QPushButton(QStringLiteral("📷"), root);   bCam->setCheckable(true); bCam->setToolTip(QStringLiteral("Capturar pose en vivo desde Webcam (Offline)"));
    auto *bPop   = new QPushButton(QStringLiteral("⛶"), root);    bPop->setToolTip(QStringLiteral("Abrir / Acoplar Estudio 3D en ventana grande"));
    for (QPushButton *b : {bFront, b34, bSide, bBack, bUndo, bMirr, bCam, bPop}) {
        b->setMinimumWidth(24);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setStyleSheet(QStringLiteral("padding: 2px 3px; font-size: 10px;"));
    }
    camGrid->addWidget(bFront, 0, 0); camGrid->addWidget(b34,   0, 1); camGrid->addWidget(bSide, 0, 2); camGrid->addWidget(bBack, 0, 3);
    camGrid->addWidget(bUndo,  1, 0); camGrid->addWidget(bMirr, 1, 1); camGrid->addWidget(bCam,  1, 2); camGrid->addWidget(bPop,  1, 3);
    mainLay->addLayout(camGrid);

    auto *vp = new Sculpted3DViewport(root);
    vp->setMinimumSize(130, 185);
    mainLay->addWidget(vp, 1);

    auto *webcamProc = new QProcess(dock);
    auto *webcamTimer = new QTimer(dock);
    webcamTimer->setInterval(65);
    QObject::connect(webcamTimer, &QTimer::timeout, vp, [vp, dock, bCam, webcamTimer]() {
        const QString jsonPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + QStringLiteral("/marina_webcam_pose.json");
        QFile f(jsonPath);
        if (!f.open(QIODevice::ReadOnly)) return;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        if (o.contains(QStringLiteral("error"))) {
            webcamTimer->stop();
            bCam->setChecked(false);
            QMessageBox::information(dock, QStringLiteral("Webcam Pose — Marina Studio"), o.value(QStringLiteral("error")).toString());
            QFile::remove(jsonPath);
            return;
        }
        if (auto *a = vp->currentActor()) {
            if (!a->isExternal && o.value(QStringLiteral("ok")).toBool()) {
                a->pose.boneRot[B_HEAD].y      = static_cast<float>(o.value(QStringLiteral("headYaw")).toDouble());
                a->pose.boneRot[B_HEAD].x      = static_cast<float>(o.value(QStringLiteral("headPitch")).toDouble());
                a->pose.boneRot[B_SPINE_MID].z = static_cast<float>(o.value(QStringLiteral("spineZ")).toDouble());
                a->pose.boneRot[B_UARM_L].z    = static_cast<float>(o.value(QStringLiteral("lArmZ")).toDouble());
                a->pose.boneRot[B_UARM_R].z    = static_cast<float>(o.value(QStringLiteral("rArmZ")).toDouble());
                a->pose.boneRot[B_LARM_L].x    = static_cast<float>(o.value(QStringLiteral("lElbowX")).toDouble());
                a->pose.boneRot[B_LARM_R].x    = static_cast<float>(o.value(QStringLiteral("rElbowX")).toDouble());
                vp->markSkinDirty();
            }
        }
    });
    QObject::connect(bCam, &QPushButton::toggled, dock, [dock, bCam, webcamProc, webcamTimer](bool on) {
        if (on) {
            const QStringList candidates = {
                QCoreApplication::applicationDirPath() + QStringLiteral("/tools/webcam_pose_bridge.py"),
                QCoreApplication::applicationDirPath() + QStringLiteral("/webcam_pose_bridge.py"),
                QCoreApplication::applicationDirPath() + QStringLiteral("/../tools/webcam_pose_bridge.py")
            };
            QString script;
            for (const QString &c : candidates) { if (QFile::exists(c)) { script = c; break; } }
            if (script.isEmpty()) {
                bCam->setChecked(false);
                QMessageBox::information(dock, QStringLiteral("Webcam Pose — Marina Studio"),
                                         QStringLiteral("No se encontró tools/webcam_pose_bridge.py en la carpeta de instalación."));
                return;
            }
            webcamProc->start(QStringLiteral("python"), {script});
            if (!webcamProc->waitForStarted(1500)) {
                bCam->setChecked(false);
                QMessageBox::information(dock, QStringLiteral("Webcam Pose — Marina Studio"),
                                         QStringLiteral("Se requiere Python con opencv-python y mediapipe instalados en el sistema para el escáner por webcam."));
                return;
            }
            webcamTimer->start();
        } else {
            webcamTimer->stop();
            if (webcamProc->state() != QProcess::NotRunning) webcamProc->kill();
        }
    });

    QObject::connect(bFront, &QPushButton::clicked, vp, [vp]() { vp->camYaw = 0.0f;   vp->camPitch = -4.0f; vp->update(); });
    QObject::connect(b34,    &QPushButton::clicked, vp, [vp]() { vp->camYaw = 28.0f;  vp->camPitch = -8.0f; vp->update(); });
    QObject::connect(bSide,  &QPushButton::clicked, vp, [vp]() { vp->camYaw = 90.0f;  vp->camPitch = -4.0f; vp->update(); });
    QObject::connect(bBack,  &QPushButton::clicked, vp, [vp]() { vp->camYaw = 180.0f; vp->camPitch = -4.0f; vp->update(); });
    QObject::connect(bUndo,  &QPushButton::clicked, vp, [vp]() { vp->undoPose(); });
    QObject::connect(bMirr,  &QPushButton::clicked, vp, [vp]() { vp->mirrorActivePose(); });
    QObject::connect(bPop,   &QPushButton::clicked, dock, [dock]() {
        dock->setFloating(!dock->isFloating());
        if (dock->isFloating()) dock->resize(520, 740);
    });

    // Compact 2x2 Quick Action Grid so buttons never clip or widen the column
    auto *actGrid = new QGridLayout();
    actGrid->setSpacing(2);
    auto *btnStamp = new QPushButton(QStringLiteral("Estampar"), root);
    btnStamp->setToolTip(QStringLiteral("Estampar render 3D sombreado en el lienzo"));
    auto *btnLT    = new QPushButton(QStringLiteral("Lineart LT"), root);
    btnLT->setToolTip(QStringLiteral("Extraer Lineart LT + Trama al lienzo"));
    auto *btnPersp = new QPushButton(QStringLiteral("Persp."), root);
    btnPersp->setToolTip(QStringLiteral("Crea reglas de perspectiva reales en el lienzo desde la cámara 3D"));
    auto *btnObj   = new QPushButton(QStringLiteral("OBJ/GLB"), root);
    btnObj->setToolTip(QStringLiteral("Importar modelo 3D (.obj / .stl / .glb)"));
    for (QPushButton *b : {btnStamp, btnLT, btnPersp, btnObj}) {
        b->setMinimumWidth(40);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setStyleSheet(QStringLiteral("padding: 3px 4px; font-size: 10px;"));
    }
    actGrid->addWidget(btnStamp, 0, 0);
    actGrid->addWidget(btnLT,    0, 1);
    actGrid->addWidget(btnPersp, 1, 0);
    actGrid->addWidget(btnObj,   1, 1);
    mainLay->addLayout(actGrid);

    auto *tabs = new QTabWidget(root);
    tabs->setMaximumHeight(220);
    tabs->setUsesScrollButtons(true);
    tabs->setElideMode(Qt::ElideNone);

    auto makeSliderRow = [](QWidget *parent, const QString &label, int lo, int hi, int val) -> std::pair<QHBoxLayout *, QSlider *> {
        auto *row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(3);
        auto *lbl = new QLabel(label, parent);
        lbl->setFixedWidth(60);
        lbl->setStyleSheet(QStringLiteral("font-size: 10px;"));
        auto *sl = new QSlider(Qt::Horizontal, parent);
        sl->setRange(lo, hi); sl->setValue(val);
        sl->setMinimumWidth(40);
        auto *valLbl = new QLabel(QString::number(val), parent);
        valLbl->setFixedWidth(28);
        valLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        valLbl->setStyleSheet(QStringLiteral("font-size: 10px;"));
        QObject::connect(sl, &QSlider::valueChanged, valLbl, [valLbl](int v) { valLbl->setText(QString::number(v)); });
        row->addWidget(lbl); row->addWidget(sl, 1); row->addWidget(valLbl);
        return {row, sl};
    };

    // --- TAB 1: ESCENA MULTI-PERSONAJE ---
    auto *tabScene = new QWidget(tabs);
    auto *sLay = new QVBoxLayout(tabScene);
    sLay->setContentsMargins(6, 6, 6, 6); sLay->setSpacing(4);

    auto *actorRow = new QHBoxLayout();
    auto *cbActor = new QComboBox(tabScene);
    cbActor->addItem(QStringLiteral("Maniquí 1"));
    auto *btnAddM = new QPushButton(QStringLiteral("+ Maniquí"), tabScene);
    auto *btnDelA = new QPushButton(QStringLiteral("✕"), tabScene);
    btnDelA->setFixedWidth(26);
    actorRow->addWidget(cbActor, 1); actorRow->addWidget(btnAddM); actorRow->addWidget(btnDelA);
    sLay->addLayout(actorRow);

    auto pXPair = makeSliderRow(tabScene, QStringLiteral("Pos X (cm)"), -200, 200, 0);
    auto pZPair = makeSliderRow(tabScene, QStringLiteral("Pos Z (cm)"), -200, 200, 0);
    auto pYPair = makeSliderRow(tabScene, QStringLiteral("Girar Y °"), -180, 180, 0);
    auto pSPair = makeSliderRow(tabScene, QStringLiteral("Escala %"), 40, 180, 100);
    QSlider *slPosX = pXPair.second, *slPosZ = pZPair.second, *slYawA = pYPair.second, *slScaleA = pSPair.second;
    sLay->addLayout(pXPair.first); sLay->addLayout(pZPair.first); sLay->addLayout(pYPair.first); sLay->addLayout(pSPair.first);

    // Compact 2-row 3D Primitives + UV Texture loader grid (fits cleanly in 200px dock!)
    auto *primGrid = new QGridLayout();
    primGrid->setSpacing(2);
    auto *bCub = new QPushButton(QStringLiteral("+Cubo"), tabScene);
    auto *bSph = new QPushButton(QStringLiteral("+Esf"), tabScene);
    auto *bCol = new QPushButton(QStringLiteral("+Col"), tabScene);
    auto *bWal = new QPushButton(QStringLiteral("+Pared"), tabScene);
    auto *bTex = new QPushButton(QStringLiteral("Textura UV"), tabScene);
    for (QPushButton *b : {bCub, bSph, bCol, bWal, bTex}) {
        b->setMinimumWidth(34);
        b->setStyleSheet(QStringLiteral("padding: 2px 3px; font-size: 10px;"));
    }
    primGrid->addWidget(bCub, 0, 0); primGrid->addWidget(bSph, 0, 1); primGrid->addWidget(bCol, 0, 2);
    primGrid->addWidget(bWal, 1, 0); primGrid->addWidget(bTex, 1, 1, 1, 2);
    sLay->addLayout(primGrid);

    auto addPrim = [vp, cbActor](int kind, const QString &nm) {
        SceneActor a;
        a.name = nm;
        a.isExternal = true;
        a.extBase = buildPrimitiveMesh(kind);
        a.worldPos = Vec3(static_cast<float>(vp->actors.size()) * 0.55f, 0.0f, 0.0f);
        vp->actors.push_back(std::move(a));
        vp->activeActor = static_cast<int>(vp->actors.size()) - 1;
        cbActor->addItem(nm);
        cbActor->setCurrentIndex(vp->activeActor);
        vp->update();
    };
    QObject::connect(bCub, &QPushButton::clicked, vp, [addPrim]() { addPrim(0, QStringLiteral("Cubo 3D")); });
    QObject::connect(bSph, &QPushButton::clicked, vp, [addPrim]() { addPrim(1, QStringLiteral("Esfera 3D")); });
    QObject::connect(bCol, &QPushButton::clicked, vp, [addPrim]() { addPrim(2, QStringLiteral("Columna 3D")); });
    QObject::connect(bWal, &QPushButton::clicked, vp, [addPrim]() { addPrim(3, QStringLiteral("Pared 3D")); });
    QObject::connect(bTex, &QPushButton::clicked, dock, [dock, vp]() {
        auto *a = vp->currentActor();
        if (!a || !a->isExternal) return;
        const QString p = QFileDialog::getOpenFileName(dock, QStringLiteral("Cargar Textura UV (.png / .jpg)"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation), QStringLiteral("Imágenes (*.png *.jpg *.jpeg)"));
        if (!p.isEmpty()) { QImage t(p); if (!t.isNull()) { a->extBase.texture = t.convertToFormat(QImage::Format_ARGB32); vp->update(); } }
    });

    sLay->addStretch();
    tabs->addTab(tabScene, QStringLiteral("Esc"));

    // --- TAB 2: CUERPO Y PROPORCIONES ---
    auto *tabBody = new QWidget(tabs);
    auto *bLay = new QVBoxLayout(tabBody);
    bLay->setContentsMargins(6, 6, 6, 6); bLay->setSpacing(4);

    auto *typeRow = new QHBoxLayout();
    typeRow->addWidget(new QLabel(QStringLiteral("Tipo:"), tabBody));
    auto *cbBodyType = new QComboBox(tabBody);
    cbBodyType->addItems({QStringLiteral("Masculino (CSP)"), QStringLiteral("Femenino (CSP)"), QStringLiteral("Anime / Manga")});
    typeRow->addWidget(cbBodyType, 1);
    bLay->addLayout(typeRow);

    auto mPair = makeSliderRow(tabBody, QStringLiteral("Músculo"), 0, 100, 25);
    auto wPair = makeSliderRow(tabBody, QStringLiteral("Peso"), -100, 100, 0);
    auto hPair = makeSliderRow(tabBody, QStringLiteral("Altura %"), 80, 120, 100);
    auto hdPair = makeSliderRow(tabBody, QStringLiteral("Cabeza %"), 80, 135, 100);
    QSlider *slMuscle = mPair.second, *slWeight = wPair.second, *slHeight = hPair.second, *slHead = hdPair.second;
    bLay->addLayout(mPair.first); bLay->addLayout(wPair.first); bLay->addLayout(hPair.first); bLay->addLayout(hdPair.first);
    bLay->addStretch();
    tabs->addTab(tabBody, QStringLiteral("Cuerp"));

    // --- TAB 2B: CABEZA 3D PARAMÉTRICA Y ZONAS CORPORALES (CSP Ver.2/3) ---
    auto *tabHeadZones = new QWidget(tabs);
    auto *hzScroll = new QScrollArea(tabHeadZones);
    hzScroll->setWidgetResizable(true);
    hzScroll->setFrameShape(QFrame::NoFrame);
    auto *hzInner = new QWidget(hzScroll);
    auto *hzLay = new QVBoxLayout(hzInner);
    hzLay->setContentsMargins(4, 4, 4, 4); hzLay->setSpacing(3);

    auto *exprRow = new QHBoxLayout();
    exprRow->addWidget(new QLabel(QStringLiteral("Expresión:"), hzInner));
    auto *cbExpr = new QComboBox(hzInner);
    cbExpr->addItems({QStringLiteral("Neutral"), QStringLiteral("Sonrisa"), QStringLiteral("Sorpresa"), QStringLiteral("Enfado")});
    exprRow->addWidget(cbExpr, 1);
    hzLay->addLayout(exprRow);
    QObject::connect(cbExpr, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) {
        if (auto *a = vp->currentActor()) { a->pose.facialExpr = idx; vp->markMorphDirty(); }
    });

    auto jawPair   = makeSliderRow(hzInner, QStringLiteral("Mandíbula V"), -50, 80, 0);
    auto cranPair  = makeSliderRow(hzInner, QStringLiteral("Cráneo"),      -30, 40, 0);
    auto nosePair  = makeSliderRow(hzInner, QStringLiteral("Nariz"),       -50, 80, 0);
    auto shWPair   = makeSliderRow(hzInner, QStringLiteral("Hombros %"),    75, 130, 100);
    auto wstWPair  = makeSliderRow(hzInner, QStringLiteral("Cintura %"),    70, 135, 100);
    auto hipWPair  = makeSliderRow(hzInner, QStringLiteral("Cadera %"),     75, 135, 100);
    auto legLPair  = makeSliderRow(hzInner, QStringLiteral("Piernas %"),    85, 120, 100);
    hzLay->addLayout(jawPair.first); hzLay->addLayout(cranPair.first); hzLay->addLayout(nosePair.first);
    hzLay->addLayout(shWPair.first); hzLay->addLayout(wstWPair.first); hzLay->addLayout(hipWPair.first); hzLay->addLayout(legLPair.first);
    hzLay->addStretch();
    hzScroll->setWidget(hzInner);
    auto *hzOuter = new QVBoxLayout(tabHeadZones); hzOuter->setContentsMargins(0, 0, 0, 0); hzOuter->addWidget(hzScroll);
    tabs->addTab(tabHeadZones, QStringLiteral("Cara"));

    QObject::connect(jawPair.second,  &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.jawTaper = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(cranPair.second, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.craniumScale = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(nosePair.second, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.noseDepth = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(shWPair.second,  &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.shoulderWidth = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(wstWPair.second, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.waistWidth = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(hipWPair.second, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.hipWidth = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(legLPair.second, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.legLength = v / 100.0f; vp->markMorphDirty(); } });

    // --- TAB 3: POSE, HUESOS Y DEDOS ---
    auto *tabPose = new QWidget(tabs);
    auto *pLay = new QVBoxLayout(tabPose);
    pLay->setContentsMargins(6, 6, 6, 6); pLay->setSpacing(4);

    auto *presetRow = new QHBoxLayout();
    auto *cbPose = new QComboBox(tabPose);
    cbPose->addItems({QStringLiteral("De pie (A-Pose)"), QStringLiteral("Caminando"), QStringLiteral("Sentado"),
                      QStringLiteral("Acción / Combate"), QStringLiteral("Salto Dinámico"), QStringLiteral("Heroica")});
    auto *btnResetPose = new QPushButton(QStringLiteral("Reset"), tabPose);
    auto *btnSavePose  = new QPushButton(QStringLiteral("💾"), tabPose); btnSavePose->setFixedWidth(26); btnSavePose->setToolTip(QStringLiteral("Guardar pose en librería"));
    auto *btnLoadPose  = new QPushButton(QStringLiteral("📂"), tabPose); btnLoadPose->setFixedWidth(26); btnLoadPose->setToolTip(QStringLiteral("Cargar pose guardada"));
    presetRow->addWidget(cbPose, 1); presetRow->addWidget(btnSavePose); presetRow->addWidget(btnLoadPose); presetRow->addWidget(btnResetPose);
    pLay->addLayout(presetRow);

    const QString poseLibPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/marina_poses_3d.json");
    QObject::connect(btnSavePose, &QPushButton::clicked, dock, [dock, vp, poseLibPath]() {
        auto *a = vp->currentActor(); if (!a || a->isExternal) return;
        bool ok = false;
        const QString nm = QInputDialog::getText(dock, QStringLiteral("Guardar Pose 3D"), QStringLiteral("Nombre de la pose:"), QLineEdit::Normal, QStringLiteral("Mi Pose"), &ok);
        if (!ok || nm.trimmed().isEmpty()) return;
        QDir().mkpath(QFileInfo(poseLibPath).absolutePath());
        QJsonObject db;
        { QFile rf(poseLibPath); if (rf.open(QIODevice::ReadOnly)) db = QJsonDocument::fromJson(rf.readAll()).object(); }
        QJsonArray rots;
        for (int b = 0; b < B_COUNT; ++b) { rots.append(a->pose.boneRot[b].x); rots.append(a->pose.boneRot[b].y); rots.append(a->pose.boneRot[b].z); }
        db.insert(nm.trimmed(), rots);
        QFile wf(poseLibPath); if (wf.open(QIODevice::WriteOnly)) wf.write(QJsonDocument(db).toJson(QJsonDocument::Compact));
    });
    QObject::connect(btnLoadPose, &QPushButton::clicked, dock, [dock, vp, poseLibPath]() {
        auto *a = vp->currentActor(); if (!a || a->isExternal) return;
        QFile rf(poseLibPath); if (!rf.open(QIODevice::ReadOnly)) return;
        const QJsonObject db = QJsonDocument::fromJson(rf.readAll()).object();
        const QStringList names = db.keys();
        if (names.isEmpty()) return;
        bool ok = false;
        const QString chosen = QInputDialog::getItem(dock, QStringLiteral("Librería de Poses 3D"), QStringLiteral("Elige pose:"), names, 0, false, &ok);
        if (!ok || !db.contains(chosen)) return;
        const QJsonArray rots = db.value(chosen).toArray();
        if (rots.size() >= B_COUNT * 3) {
            vp->pushUndo();
            for (int b = 0; b < B_COUNT; ++b)
                a->pose.boneRot[b] = {static_cast<float>(rots[b * 3].toDouble()), static_cast<float>(rots[b * 3 + 1].toDouble()), static_cast<float>(rots[b * 3 + 2].toDouble())};
            vp->markSkinDirty();
            if (vp->onSelectionOrPoseChanged) vp->onSelectionOrPoseChanged();
        }
    });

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
    cbBone->setCurrentIndex(5);
    boneRow->addWidget(cbBone, 1);
    pLay->addLayout(boneRow);

    auto rXPair = makeSliderRow(tabPose, QStringLiteral("Rot X (Rojo)"), -160, 160, 0);
    auto rYPair = makeSliderRow(tabPose, QStringLiteral("Rot Y (Verde)"), -160, 160, 0);
    auto rZPair = makeSliderRow(tabPose, QStringLiteral("Rot Z (Azul)"), -160, 160, 0);
    QSlider *slRotX = rXPair.second, *slRotY = rYPair.second, *slRotZ = rZPair.second;
    pLay->addLayout(rXPair.first); pLay->addLayout(rYPair.first); pLay->addLayout(rZPair.first);

    auto *handRow = new QHBoxLayout();
    QStringList handNames = {QStringLiteral("Relajada"), QStringLiteral("Abierta"), QStringLiteral("Puño"),
                             QStringLiteral("Señalar"), QStringLiteral("Paz (V)"), QStringLiteral("Agarrar")};
    handRow->addWidget(new QLabel(QStringLiteral("M.I:"), tabPose));
    auto *cbHandL = new QComboBox(tabPose); cbHandL->addItems(handNames); handRow->addWidget(cbHandL, 1);
    handRow->addWidget(new QLabel(QStringLiteral("M.D:"), tabPose));
    auto *cbHandR = new QComboBox(tabPose); cbHandR->addItems(handNames); handRow->addWidget(cbHandR, 1);
    pLay->addLayout(handRow);

    // Individual 5-Finger Curl controls (Thumb, Index, Middle, Ring, Pinky)
    auto *fingRow = new QHBoxLayout();
    fingRow->setSpacing(2);
    auto *cbFingSide = new QComboBox(tabPose);
    cbFingSide->addItems({QStringLiteral("Dedos I"), QStringLiteral("Dedos D")});
    cbFingSide->setFixedWidth(68);
    auto *cbFingWhich = new QComboBox(tabPose);
    cbFingWhich->addItems({QStringLiteral("Pulgar"), QStringLiteral("Índice"), QStringLiteral("Corazón"), QStringLiteral("Anular"), QStringLiteral("Meñique")});
    auto *slFingCurl = new QSlider(Qt::Horizontal, tabPose);
    slFingCurl->setRange(-15, 100);
    slFingCurl->setValue(18);
    fingRow->addWidget(cbFingSide);
    fingRow->addWidget(cbFingWhich);
    fingRow->addWidget(slFingCurl, 1);
    pLay->addLayout(fingRow);
    QObject::connect(slFingCurl, &QSlider::valueChanged, vp, [vp, cbFingSide, cbFingWhich](int v) {
        if (auto *a = vp->currentActor()) {
            a->pose.setSingleFingerCurl(cbFingSide->currentIndex() == 0, cbFingWhich->currentIndex(), static_cast<float>(v));
            vp->markSkinDirty();
        }
    });

    tabs->addTab(tabPose, QStringLiteral("Pose"));

    // --- TAB 4: LUZ Y CÁMARA ---
    auto *tabLight = new QWidget(tabs);
    auto *lLay = new QVBoxLayout(tabLight);
    lLay->setContentsMargins(6, 6, 6, 6); lLay->setSpacing(4);

    auto *shadeRow = new QHBoxLayout();
    shadeRow->addWidget(new QLabel(QStringLiteral("Estilo:"), tabLight));
    auto *cbShade = new QComboBox(tabLight);
    cbShade->addItems({QStringLiteral("Arcilla CSP"), QStringLiteral("Cel-Shading Anime"), QStringLiteral("Alto Contraste LT")});
    shadeRow->addWidget(cbShade, 1);
    lLay->addLayout(shadeRow);

    auto laPair = makeSliderRow(tabLight, QStringLiteral("Luz Azimut"), -180, 180, 35);
    auto lePair = makeSliderRow(tabLight, QStringLiteral("Luz Altura"), -45, 85, 42);
    auto fvPair = makeSliderRow(tabLight, QStringLiteral("FOV Manga"), 20, 85, 42);
    auto exPair = makeSliderRow(tabLight, QStringLiteral("Escorzo %"), 0, 100, 0);
    lLay->addLayout(laPair.first); lLay->addLayout(lePair.first); lLay->addLayout(fvPair.first); lLay->addLayout(exPair.first);
    QObject::connect(exPair.second, &QSlider::valueChanged, vp, [vp](int v) { vp->mangaExaggeration = v / 100.0f; vp->update(); });

    auto *chkRow = new QHBoxLayout();
    auto *chkHandles = new QCheckBox(QStringLiteral("Nodos IK"), tabLight); chkHandles->setChecked(true);
    auto *chkGuides  = new QCheckBox(QStringLiteral("Guía Cara"), tabLight); chkGuides->setChecked(true);
    auto *chkTone    = new QCheckBox(QStringLiteral("Trama LT"), tabLight); chkTone->setChecked(true);
    chkRow->addWidget(chkHandles); chkRow->addWidget(chkGuides); chkRow->addWidget(chkTone);
    lLay->addLayout(chkRow);
    lLay->addStretch();
    tabs->addTab(tabLight, QStringLiteral("Luz"));

    tabs->setCurrentIndex(2); // Start on Pose/Dedos
    mainLay->addWidget(tabs);
    scroll->setWidget(root);
    dock->setWidget(scroll);

    auto syncAllUI = [vp, cbActor, slPosX, slPosZ, slYawA, slScaleA, cbBodyType, slMuscle, slWeight, slHeight, slHead,
                      cbExpr, slJaw = jawPair.second, slCran = cranPair.second, slNose = nosePair.second,
                      slShW = shWPair.second, slWstW = wstWPair.second, slHipW = hipWPair.second, slLegL = legLPair.second,
                      cbBone, slRotX, slRotY, slRotZ, cbHandL, cbHandR]() {
        cbActor->blockSignals(true);
        cbActor->clear();
        for (const auto &a : vp->actors) cbActor->addItem(a.name);
        cbActor->setCurrentIndex(vp->activeActor);
        cbActor->blockSignals(false);

        SceneActor *cur = vp->currentActor();
        if (!cur) return;
        auto setSl = [](QSlider *s, int v) { s->blockSignals(true); s->setValue(v); s->blockSignals(false); };
        setSl(slPosX,   static_cast<int>(std::round(cur->worldPos.x * 100.0f)));
        setSl(slPosZ,   static_cast<int>(std::round(cur->worldPos.z * 100.0f)));
        setSl(slYawA,   static_cast<int>(std::round(cur->worldYaw)));
        setSl(slScaleA, static_cast<int>(std::round(cur->worldScale * 100.0f)));

        cbBodyType->blockSignals(true); cbBodyType->setCurrentIndex(cur->pose.bodyType); cbBodyType->blockSignals(false);
        setSl(slMuscle, static_cast<int>(std::round(cur->pose.muscle * 100.0f)));
        setSl(slWeight, static_cast<int>(std::round(cur->pose.weight * 100.0f)));
        setSl(slHeight, static_cast<int>(std::round(cur->pose.heightScale * 100.0f)));
        setSl(slHead,   static_cast<int>(std::round(cur->pose.headScale * 100.0f)));

        cbExpr->blockSignals(true); cbExpr->setCurrentIndex(cur->pose.facialExpr); cbExpr->blockSignals(false);
        setSl(slJaw,  static_cast<int>(std::round(cur->pose.jawTaper * 100.0f)));
        setSl(slCran, static_cast<int>(std::round(cur->pose.craniumScale * 100.0f)));
        setSl(slNose, static_cast<int>(std::round(cur->pose.noseDepth * 100.0f)));
        setSl(slShW,  static_cast<int>(std::round(cur->pose.shoulderWidth * 100.0f)));
        setSl(slWstW, static_cast<int>(std::round(cur->pose.waistWidth * 100.0f)));
        setSl(slHipW, static_cast<int>(std::round(cur->pose.hipWidth * 100.0f)));
        setSl(slLegL, static_cast<int>(std::round(cur->pose.legLength * 100.0f)));

        cbHandL->blockSignals(true); cbHandL->setCurrentIndex(cur->pose.lHandPreset); cbHandL->blockSignals(false);
        cbHandR->blockSignals(true); cbHandR->setCurrentIndex(cur->pose.rHandPreset); cbHandR->blockSignals(false);

        const int b = vp->selectedBone;
        for (int i = 0; i < cbBone->count(); ++i) {
            if (cbBone->itemData(i).toInt() == b) { cbBone->blockSignals(true); cbBone->setCurrentIndex(i); cbBone->blockSignals(false); break; }
        }
        const Vec3 &r = cur->pose.boneRot[b];
        setSl(slRotX, static_cast<int>(std::round(r.x)));
        setSl(slRotY, static_cast<int>(std::round(r.y)));
        setSl(slRotZ, static_cast<int>(std::round(r.z)));
    };
    vp->onSelectionOrPoseChanged = syncAllUI;

    // Scene connections
    QObject::connect(cbActor, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp, syncAllUI](int idx) {
        if (idx >= 0 && idx < static_cast<int>(vp->actors.size())) { vp->activeActor = idx; syncAllUI(); vp->update(); }
    });
    QObject::connect(btnAddM, &QPushButton::clicked, vp, [vp, syncAllUI]() {
        const float offX = static_cast<float>(vp->actors.size()) * 0.65f * ((vp->actors.size() % 2 == 1) ? 1.0f : -1.0f);
        vp->addMannequinActor(QStringLiteral("Maniquí %1").arg(vp->actors.size() + 1), Vec3(offX, 0.0f, 0.0f));
        syncAllUI();
    });
    QObject::connect(btnDelA, &QPushButton::clicked, vp, [vp, syncAllUI]() {
        if (vp->actors.size() <= 1) return;
        vp->actors.erase(vp->actors.begin() + vp->activeActor);
        vp->activeActor = std::max(0, vp->activeActor - 1);
        syncAllUI(); vp->update();
    });
    QObject::connect(slPosX, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->worldPos.x = v / 100.0f; vp->markSkinDirty(); } });
    QObject::connect(slPosZ, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->worldPos.z = v / 100.0f; vp->markSkinDirty(); } });
    QObject::connect(slYawA, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->worldYaw = static_cast<float>(v); vp->markSkinDirty(); } });
    QObject::connect(slScaleA, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->worldScale = v / 100.0f; vp->markSkinDirty(); } });

    // Body connections
    QObject::connect(cbBodyType, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) { if (auto *a = vp->currentActor()) { a->pose.bodyType = idx; vp->markMorphDirty(); } });
    QObject::connect(slMuscle, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.muscle = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(slWeight, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.weight = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(slHeight, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.heightScale = v / 100.0f; vp->markMorphDirty(); } });
    QObject::connect(slHead,   &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.headScale = v / 100.0f; vp->markMorphDirty(); } });

    // Pose connections
    QObject::connect(cbPose, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp, syncAllUI](int idx) {
        if (auto *a = vp->currentActor()) { applyBodyPreset(a->pose, idx); vp->markSkinDirty(); syncAllUI(); }
    });
    QObject::connect(btnResetPose, &QPushButton::clicked, vp, [vp, cbPose, syncAllUI]() {
        if (auto *a = vp->currentActor()) { a->pose.lHandPreset = 0; a->pose.rHandPreset = 0; a->pose.resetPose(); }
        vp->camYaw = 18.0f; vp->camPitch = -6.0f; vp->camDist = 2.75f; vp->camPanX = 0.0f; vp->camPanY = 0.88f;
        cbPose->blockSignals(true); cbPose->setCurrentIndex(0); cbPose->blockSignals(false);
        vp->markSkinDirty(); syncAllUI();
    });
    QObject::connect(cbBone, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp, cbBone, syncAllUI](int idx) {
        vp->selectedBone = cbBone->itemData(idx).toInt(); syncAllUI(); vp->update();
    });
    QObject::connect(slRotX, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.boneRot[vp->selectedBone].x = static_cast<float>(v); vp->markSkinDirty(); } });
    QObject::connect(slRotY, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.boneRot[vp->selectedBone].y = static_cast<float>(v); vp->markSkinDirty(); } });
    QObject::connect(slRotZ, &QSlider::valueChanged, vp, [vp](int v) { if (auto *a = vp->currentActor()) { a->pose.boneRot[vp->selectedBone].z = static_cast<float>(v); vp->markSkinDirty(); } });
    QObject::connect(cbHandL, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) { if (auto *a = vp->currentActor()) { a->pose.applyHandPreset(true, idx); vp->markSkinDirty(); } });
    QObject::connect(cbHandR, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) { if (auto *a = vp->currentActor()) { a->pose.applyHandPreset(false, idx); vp->markSkinDirty(); } });

    // Light/Camera connections
    QObject::connect(cbShade, QOverload<int>::of(&QComboBox::currentIndexChanged), vp, [vp](int idx) { vp->shadingMode = idx; vp->update(); });
    QObject::connect(laPair.second, &QSlider::valueChanged, vp, [vp](int v) { vp->lightAzimuth = static_cast<float>(v); vp->update(); });
    QObject::connect(lePair.second, &QSlider::valueChanged, vp, [vp](int v) { vp->lightElevation = static_cast<float>(v); vp->update(); });
    QObject::connect(fvPair.second, &QSlider::valueChanged, vp, [vp](int v) { vp->fovDeg = static_cast<float>(v); vp->update(); });
    QObject::connect(chkHandles, &QCheckBox::toggled, vp, [vp](bool on) { vp->showHandles = on; vp->update(); });
    QObject::connect(chkGuides,  &QCheckBox::toggled, vp, [vp](bool on) { vp->showHeadGuides = on; vp->update(); });

    // Actions (scale proportionally to active canvas resolution & notify if no document open)
    auto renderForCanvas = [vp](const QSize &docSz, bool ltMode, bool withTone) -> QImage {
        const double sc = std::min(1.0, 1800.0 / std::max(1, std::max(docSz.width(), docSz.height())));
        const int rw = std::max(64, static_cast<int>(std::round(docSz.width() * sc)));
        const int rh = std::max(64, static_cast<int>(std::round(docSz.height() * sc)));
        QImage r = ltMode ? vp->renderLTLineart(rw, rh, withTone) : vp->renderFrame(rw, rh, true, false, false);
        if (r.size() != docSz) {
            r = r.scaled(docSz, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        return r;
    };
    QObject::connect(btnStamp, &QPushButton::clicked, dock, [dock, viewManager, renderForCanvas]() {
        if (!viewManager || !viewManager->image()) {
            QMessageBox::information(dock, QStringLiteral("Estudio 3D — Marina Studio"),
                                     QStringLiteral("Abre o crea primero un lienzo para estampar la escena 3D."));
            return;
        }
        MarinaComicStudio::addQImageAsNewLayer(viewManager, renderForCanvas(viewManager->image()->size(), false, false),
                                               QStringLiteral("Escena 3D (Referencia)"));
    });
    QObject::connect(btnLT, &QPushButton::clicked, dock, [dock, viewManager, chkTone, renderForCanvas]() {
        if (!viewManager || !viewManager->image()) {
            QMessageBox::information(dock, QStringLiteral("Extraer Lineart LT — Marina Studio"),
                                     QStringLiteral("Abre o crea primero un lienzo para extraer Lineart LT."));
            return;
        }
        MarinaComicStudio::addQImageAsNewLayer(viewManager, renderForCanvas(viewManager->image()->size(), true, chkTone->isChecked()),
                                               QStringLiteral("Lineart LT 3D"));
    });
    QObject::connect(btnPersp, &QPushButton::clicked, dock, [dock, vp, viewManager]() {
        if (!viewManager || !viewManager->image()) {
            QMessageBox::information(dock, QStringLiteral("Regla de Perspectiva 3D — Marina Studio"),
                                     QStringLiteral("Abre o crea primero un lienzo para crear reglas de perspectiva."));
            return;
        }
        vp->createPerspectiveRulerOnCanvas(viewManager);
    });
    QObject::connect(btnObj, &QPushButton::clicked, dock, [vp, syncAllUI]() {
        const QString p = QFileDialog::getOpenFileName(
            vp, QStringLiteral("Añadir modelo 3D a la escena (.obj / .stl / .glb)"),
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
            QStringLiteral("Modelos 3D (*.obj *.stl *.glb)"));
        if (!p.isEmpty() && vp->loadExternalModelAsActor(p)) syncAllUI();
    });

    return dock;
}

} // namespace Marina3DStudio

#endif // MARINASTUDIO_3D_STUDIO_H
