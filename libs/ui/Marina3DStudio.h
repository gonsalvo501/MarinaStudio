/*
 * Marina Studio — Anatomical 3D Pose & Reference Studio Pro (v1.6.0)
 * Clip Studio Paint-style smooth anatomical 3D mannequin:
 *   - Smooth sculpted ellipsoids & tapered limbs (zero blocky boxes, zero black wireframe)
 *   - True parent->child Forward Kinematics skeleton (limbs stay 100% connected in all poses)
 *   - Interactive Mouse IK dragging on Head, Hands & Feet
 *   - 3 Body Types: Estándar / Femenino / Anime + Proportion & Manga FOV sliders
 *   - 3D perspective floor grid + 3-point clay studio lighting + Facial guide lines
 *   - Photo Pose Scanner + .OBJ/.STL loader + 1-click Stamp 3D & LT Lineart (Sobel)
 */

#ifndef MARINASTUDIO_3D_STUDIO_H
#define MARINASTUDIO_3D_STUDIO_H

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include <QColor>
#include <QComboBox>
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
#include <QPolygonF>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStandardPaths>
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

struct Tri3D {
    QVector3D a, b, c;
    QColor baseColor;
};

struct MannequinRig {
    int bodyType = 0; // 0 = Estándar, 1 = Femenino, 2 = Anime
    float headYaw = 0.0f;
    float headPitch = 0.0f;
    float torsoBend = 0.0f;
    float lArmPitch = 8.0f;
    float lArmSpread = -10.0f;
    float lElbowBend = 14.0f;
    float rArmPitch = 8.0f;
    float rArmSpread = 10.0f;
    float rElbowBend = 14.0f;
    float lLegPitch = 0.0f;
    float lKneeBend = 4.0f;
    float rLegPitch = 0.0f;
    float rKneeBend = 4.0f;
    float heightScale = 1.0f;
    float shoulderScale = 1.0f;
};

struct SkeletonJoints {
    QVector3D pelvis, waist, chest, neck, head;
    QVector3D lShoulder, lElbow, lWrist, lHand;
    QVector3D rShoulder, rElbow, rWrist, rHand;
    QVector3D lHip, lKnee, lAnkle, lFoot;
    QVector3D rHip, rKnee, rAnkle, rFoot;
};

inline QVector3D rotX(const QVector3D &v, float deg)
{
    const float r = deg * static_cast<float>(M_PI / 180.0);
    const float c = std::cos(r), s = std::sin(r);
    return QVector3D(v.x(), v.y() * c - v.z() * s, v.y() * s + v.z() * c);
}

inline QVector3D rotY(const QVector3D &v, float deg)
{
    const float r = deg * static_cast<float>(M_PI / 180.0);
    const float c = std::cos(r), s = std::sin(r);
    return QVector3D(v.x() * c + v.z() * s, v.y(), -v.x() * s + v.z() * c);
}

inline QVector3D rotZ(const QVector3D &v, float deg)
{
    const float r = deg * static_cast<float>(M_PI / 180.0);
    const float c = std::cos(r), s = std::sin(r);
    return QVector3D(v.x() * c - v.y() * s, v.x() * s + v.y() * c, v.z());
}

inline QVector3D applyEuler(const QVector3D &v, float rx, float ry, float rz)
{
    return rotZ(rotY(rotX(v, rx), ry), rz);
}

// Compute connected parent->child 3D joint positions (Forward Kinematics)
inline SkeletonJoints solveSkeleton(const MannequinRig &r)
{
    SkeletonJoints j;
    const float hs = r.heightScale;
    const float ss = r.shoulderScale * (r.bodyType == 1 ? 0.86f : (r.bodyType == 2 ? 0.88f : 1.0f));
    const float hipW = (r.bodyType == 1 ? 0.115f : 0.095f) * r.shoulderScale;
    const float legLenScale = (r.bodyType == 2 ? 1.08f : 1.0f) * hs;

    j.pelvis = QVector3D(0.0f, 0.0f, 0.0f);
    j.waist  = j.pelvis + rotX(QVector3D(0.0f, 0.14f * hs, 0.0f), r.torsoBend * 0.45f);
    j.chest  = j.waist  + rotX(QVector3D(0.0f, 0.23f * hs, 0.0f), r.torsoBend);
    j.neck   = j.chest  + rotX(QVector3D(0.0f, 0.14f * hs, 0.0f), r.torsoBend * 0.8f);
    j.head   = j.neck   + rotX(QVector3D(0.0f, 0.15f * hs, 0.0f), r.torsoBend * 0.5f + r.headPitch);

    // Shoulders attached directly to chest
    j.lShoulder = j.chest + QVector3D(-0.19f * ss, 0.07f * hs, 0.0f);
    j.rShoulder = j.chest + QVector3D( 0.19f * ss, 0.07f * hs, 0.0f);

    // Left Arm chain: Shoulder -> Elbow -> Wrist -> Hand
    const QVector3D lUpperVec = applyEuler(QVector3D(0.0f, -0.25f * hs, 0.0f), r.lArmPitch, 0.0f, r.lArmSpread);
    j.lElbow = j.lShoulder + lUpperVec;
    const QVector3D lForeVec  = applyEuler(QVector3D(0.0f, -0.23f * hs, 0.0f), r.lArmPitch + r.lElbowBend, 0.0f, r.lArmSpread * 0.85f);
    j.lWrist = j.lElbow + lForeVec;
    j.lHand  = j.lWrist + applyEuler(QVector3D(0.0f, -0.09f * hs, 0.0f), r.lArmPitch + r.lElbowBend, 0.0f, r.lArmSpread * 0.85f);

    // Right Arm chain: Shoulder -> Elbow -> Wrist -> Hand
    const QVector3D rUpperVec = applyEuler(QVector3D(0.0f, -0.25f * hs, 0.0f), r.rArmPitch, 0.0f, r.rArmSpread);
    j.rElbow = j.rShoulder + rUpperVec;
    const QVector3D rForeVec  = applyEuler(QVector3D(0.0f, -0.23f * hs, 0.0f), r.rArmPitch + r.rElbowBend, 0.0f, r.rArmSpread * 0.85f);
    j.rWrist = j.rElbow + rForeVec;
    j.rHand  = j.rWrist + applyEuler(QVector3D(0.0f, -0.09f * hs, 0.0f), r.rArmPitch + r.rElbowBend, 0.0f, r.rArmSpread * 0.85f);

    // Left Leg chain: Hip -> Knee -> Ankle -> Foot
    j.lHip   = j.pelvis + QVector3D(-hipW, -0.05f * hs, 0.0f);
    j.lKnee  = j.lHip   + rotX(QVector3D(0.0f, -0.36f * legLenScale, 0.0f), r.lLegPitch);
    j.lAnkle = j.lKnee  + rotX(QVector3D(0.0f, -0.35f * legLenScale, 0.0f), r.lLegPitch - r.lKneeBend);
    j.lFoot  = j.lAnkle + rotX(QVector3D(0.0f, -0.04f * hs, 0.11f * hs), (r.lLegPitch - r.lKneeBend) * 0.3f);

    // Right Leg chain: Hip -> Knee -> Ankle -> Foot
    j.rHip   = j.pelvis + QVector3D( hipW, -0.05f * hs, 0.0f);
    j.rKnee  = j.rHip   + rotX(QVector3D(0.0f, -0.36f * legLenScale, 0.0f), r.rLegPitch);
    j.rAnkle = j.rKnee  + rotX(QVector3D(0.0f, -0.35f * legLenScale, 0.0f), r.rLegPitch - r.rKneeBend);
    j.rFoot  = j.rAnkle + rotX(QVector3D(0.0f, -0.04f * hs, 0.11f * hs), (r.rLegPitch - r.rKneeBend) * 0.3f);

    return j;
}

// Smooth UV ellipsoid generator (for head, ribcage, pelvis, joints, hands)
inline void addEllipsoid(std::vector<Tri3D> &mesh, const QVector3D &center, const QVector3D &radii,
                         float rx, float ry, float rz, int rings, int segs, const QColor &col)
{
    std::vector<QVector3D> pts;
    pts.reserve((rings + 1) * segs);
    for (int i = 0; i <= rings; ++i) {
        const float phi = static_cast<float>(M_PI) * i / rings;
        const float sp = std::sin(phi), cp = std::cos(phi);
        for (int s = 0; s < segs; ++s) {
            const float th = static_cast<float>(2.0 * M_PI) * s / segs;
            QVector3D p(radii.x() * sp * std::cos(th), radii.y() * cp, radii.z() * sp * std::sin(th));
            pts.push_back(applyEuler(p, rx, ry, rz) + center);
        }
    }
    for (int i = 0; i < rings; ++i) {
        for (int s = 0; s < segs; ++s) {
            const int sNext = (s + 1) % segs;
            const int a = i * segs + s;
            const int b = i * segs + sNext;
            const int c = (i + 1) * segs + s;
            const int d = (i + 1) * segs + sNext;
            if (i > 0)        mesh.push_back({pts[a], pts[c], pts[b], col});
            if (i < rings - 1) mesh.push_back({pts[b], pts[c], pts[d], col});
        }
    }
}

// Smooth tapered anatomical cylinder between any two connected 3D joints
inline void addTaperedLimb(std::vector<Tri3D> &mesh, const QVector3D &p0, const QVector3D &p1,
                           float r0, float r1, int segs, const QColor &col)
{
    const QVector3D axis = p1 - p0;
    if (axis.lengthSquared() < 1e-6f) return;
    const QVector3D dir = axis.normalized();
    const QVector3D ref = (std::abs(dir.y()) < 0.9f) ? QVector3D(0, 1, 0) : QVector3D(1, 0, 0);
    const QVector3D u = QVector3D::crossProduct(dir, ref).normalized();
    const QVector3D v = QVector3D::crossProduct(dir, u).normalized();

    std::vector<QVector3D> ring0(segs), ring1(segs);
    for (int i = 0; i < segs; ++i) {
        const float th = static_cast<float>(2.0 * M_PI) * i / segs;
        const QVector3D radial = u * std::cos(th) + v * std::sin(th);
        ring0[i] = p0 + radial * r0;
        ring1[i] = p1 + radial * r1;
    }

    for (int i = 0; i < segs; ++i) {
        const int next = (i + 1) % segs;
        mesh.push_back({ring0[i], ring1[i], ring0[next], col});
        mesh.push_back({ring0[next], ring1[i], ring1[next], col});
    }
}

inline MannequinRig presetRig(int poseIndex, int bodyType = 0)
{
    MannequinRig r;
    r.bodyType = bodyType;
    if (poseIndex == 1) { // Acción / Corriendo
        r.lArmPitch = -50; r.lArmSpread = -16; r.lElbowBend = 75;
        r.rArmPitch =  58; r.rArmSpread =  16; r.rElbowBend = 65;
        r.lLegPitch =  46; r.lKneeBend  =  35;
        r.rLegPitch = -36; r.rKneeBend  =  62;
        r.torsoBend =  16; r.headYaw    = -10;
    } else if (poseIndex == 2) { // Sentado
        r.lArmPitch =  22; r.lArmSpread = -14; r.lElbowBend = 42;
        r.rArmPitch =  22; r.rArmSpread =  14; r.rElbowBend = 42;
        r.lLegPitch =  86; r.lKneeBend  =  88;
        r.rLegPitch =  86; r.rKneeBend  =  88;
        r.torsoBend =  -4;
    } else if (poseIndex == 3) { // Salto dinámico
        r.lArmPitch = -132; r.lArmSpread = -32; r.lElbowBend = 25;
        r.rArmPitch = -118; r.rArmSpread =  32; r.rElbowBend = 30;
        r.lLegPitch =  40;  r.lKneeBend  =  75;
        r.rLegPitch = -22;  r.rKneeBend  =  30;
        r.torsoBend = -10;
    } else if (poseIndex == 4) { // Guardia / Combate
        r.lArmPitch =  68; r.lArmSpread = -20; r.lElbowBend = 85;
        r.rArmPitch =  48; r.rArmSpread =  24; r.rElbowBend = 78;
        r.lLegPitch =  24; r.lKneeBend  =  26;
        r.rLegPitch = -20; r.rKneeBend  =  22;
        r.torsoBend =  12; r.headYaw    =  18;
    }
    return r;
}

inline std::vector<Tri3D> buildAnatomicalMannequin(const MannequinRig &r)
{
    std::vector<Tri3D> m;
    const SkeletonJoints j = solveSkeleton(r);
    const QColor clay(214, 219, 226);
    const QColor jointClay(184, 192, 204);
    const QColor headClay(222, 226, 232);

    const float hs = r.heightScale;
    const float ss = r.shoulderScale * (r.bodyType == 1 ? 0.86f : (r.bodyType == 2 ? 0.88f : 1.0f));
    const float headMul = (r.bodyType == 2 ? 1.18f : 1.0f);

    // 1. Sculpted Head (cranium + chin/jaw) & Neck
    addEllipsoid(m, j.head + QVector3D(0, 0.02f * headMul, 0),
                 QVector3D(0.105f * headMul, 0.135f * headMul, 0.115f * headMul),
                 r.torsoBend * 0.4f + r.headPitch, r.headYaw, 0, 8, 12, headClay);
    addEllipsoid(m, j.head + QVector3D(0, -0.05f * headMul, 0.025f * headMul),
                 QVector3D(0.072f * headMul, 0.085f * headMul, 0.085f * headMul),
                 r.torsoBend * 0.4f + r.headPitch, r.headYaw, 0, 6, 10, headClay);
    addTaperedLimb(m, j.chest + QVector3D(0, 0.09f * hs, 0), j.head + QVector3D(0, -0.09f * headMul, 0), 0.050f, 0.044f, 10, clay);

    // 2. Anatomical Torso (Ribcage + Waist + Pelvis)
    const float waistW = (r.bodyType == 1 ? 0.115f : 0.138f) * r.shoulderScale;
    const float pelvisW = (r.bodyType == 1 ? 0.172f : 0.155f) * r.shoulderScale;
    addEllipsoid(m, j.chest,  QVector3D(0.175f * ss, 0.165f * hs, 0.105f), r.torsoBend, 0, 0, 8, 12, clay);
    addTaperedLimb(m, j.pelvis, j.chest, pelvisW * 0.78f, waistW, 12, clay);
    addEllipsoid(m, j.pelvis, QVector3D(pelvisW, 0.11f * hs, 0.105f), 0, 0, 0, 7, 12, jointClay);

    // 3. Connected Arms (Shoulder -> Upper Arm -> Elbow -> Forearm -> Wrist -> Sculpted Hand)
    auto buildArm = [&](const QVector3D &sh, const QVector3D &el, const QVector3D &wr, const QVector3D &ha) {
        addEllipsoid(m, sh, QVector3D(0.058f, 0.058f, 0.058f), 0, 0, 0, 6, 10, jointClay);
        addTaperedLimb(m, sh, el, 0.052f, 0.042f, 10, clay);
        addEllipsoid(m, el, QVector3D(0.043f, 0.043f, 0.043f), 0, 0, 0, 5, 10, jointClay);
        addTaperedLimb(m, el, wr, 0.041f, 0.030f, 10, clay);
        addEllipsoid(m, wr, QVector3D(0.030f, 0.030f, 0.030f), 0, 0, 0, 5, 8, jointClay);
        addEllipsoid(m, (wr + ha) * 0.5f, QVector3D(0.026f, 0.052f, 0.036f), 0, 0, 0, 5, 8, headClay);
    };
    buildArm(j.lShoulder, j.lElbow, j.lWrist, j.lHand);
    buildArm(j.rShoulder, j.rElbow, j.rWrist, j.rHand);

    // 4. Connected Legs (Hip -> Thigh -> Knee -> Calf -> Ankle -> Sculpted Foot)
    auto buildLeg = [&](const QVector3D &hi, const QVector3D &kn, const QVector3D &an, const QVector3D &fo) {
        addEllipsoid(m, hi, QVector3D(0.072f, 0.072f, 0.072f), 0, 0, 0, 6, 10, jointClay);
        addTaperedLimb(m, hi, kn, 0.074f, 0.052f, 12, clay);
        addEllipsoid(m, kn, QVector3D(0.053f, 0.053f, 0.053f), 0, 0, 0, 5, 10, jointClay);
        addTaperedLimb(m, kn, an, 0.052f, 0.035f, 12, clay);
        addEllipsoid(m, an, QVector3D(0.036f, 0.036f, 0.036f), 0, 0, 0, 5, 8, jointClay);
        addTaperedLimb(m, an, fo, 0.034f, 0.028f, 10, headClay);
        addEllipsoid(m, fo, QVector3D(0.036f, 0.024f, 0.045f), 0, 0, 0, 5, 8, headClay);
    };
    buildLeg(j.lHip, j.lKnee, j.lAnkle, j.lFoot);
    buildLeg(j.rHip, j.rKnee, j.rAnkle, j.rFoot);

    return m;
}

inline MannequinRig estimatePoseFromPhoto(const QImage &photo, int bodyType)
{
    MannequinRig rig;
    rig.bodyType = bodyType;
    if (photo.isNull()) return rig;
    QImage img = photo.scaled(120, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);
    const int W = img.width(), H = img.height();
    const QColor bg = QColor(img.pixel(1, 1));
    auto isFg = [&](int x, int y) {
        const QRgb px = img.pixel(x, y);
        if (qAlpha(px) < 40) return false;
        return (std::abs(qRed(px) - bg.red()) + std::abs(qGreen(px) - bg.green()) + std::abs(qBlue(px) - bg.blue())) > 55;
    };

    double lArmY = 0, lArmC = 0, rArmY = 0, rArmC = 0, topX = 0, topC = 0, botX = 0, botC = 0;
    int lLegMinX = W, rLegMaxX = 0;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (!isFg(x, y)) continue;
            const double ny = static_cast<double>(y) / H, nx = static_cast<double>(x) / W;
            if (ny < 0.28) { topX += nx; ++topC; }
            if (ny > 0.20 && ny < 0.62) {
                if (nx < 0.38) { lArmY += ny; ++lArmC; }
                if (nx > 0.62) { rArmY += ny; ++rArmC; }
            }
            if (ny > 0.62) {
                botX += nx; ++botC;
                if (nx < 0.50) lLegMinX = std::min(lLegMinX, x);
                if (nx >= 0.50) rLegMaxX = std::max(rLegMaxX, x);
            }
        }
    }
    if (lArmC > 8) {
        rig.lArmPitch = static_cast<float>(std::max(-140.0, std::min(75.0, (lArmY / lArmC - 0.42) * 320.0)));
        rig.lArmSpread = -32.0f; rig.lElbowBend = 35.0f;
    }
    if (rArmC > 8) {
        rig.rArmPitch = static_cast<float>(std::max(-140.0, std::min(75.0, (rArmY / rArmC - 0.42) * 320.0)));
        rig.rArmSpread = 32.0f; rig.rElbowBend = 35.0f;
    }
    if (topC > 5 && botC > 5) {
        const double lean = (topX / topC) - (botX / botC);
        rig.torsoBend = static_cast<float>(std::max(-35.0, std::min(35.0, lean * 120.0)));
        rig.headYaw   = static_cast<float>(std::max(-45.0, std::min(45.0, lean * 150.0)));
    }
    if (static_cast<double>(std::max(0, rLegMaxX - lLegMinX)) / std::max(1, W) > 0.32) {
        rig.lLegPitch = 30.0f; rig.lKneeBend = 25.0f;
        rig.rLegPitch = -28.0f; rig.rKneeBend = 25.0f;
    }
    return rig;
}

inline void normalizeMesh(std::vector<Tri3D> &tris)
{
    if (tris.empty()) return;
    QVector3D minV(1e9f, 1e9f, 1e9f), maxV(-1e9f, -1e9f, -1e9f);
    for (const auto &t : tris) {
        for (const QVector3D &v : {t.a, t.b, t.c}) {
            minV.setX(std::min(minV.x(), v.x())); minV.setY(std::min(minV.y(), v.y())); minV.setZ(std::min(minV.z(), v.z()));
            maxV.setX(std::max(maxV.x(), v.x())); maxV.setY(std::max(maxV.y(), v.y())); maxV.setZ(std::max(maxV.z(), v.z()));
        }
    }
    const QVector3D center = (minV + maxV) * 0.5f;
    const QVector3D span = maxV - minV;
    const float scale = 1.55f / std::max({0.001f, span.x(), span.y(), span.z()});
    for (auto &t : tris) {
        t.a = (t.a - center) * scale; t.b = (t.b - center) * scale; t.c = (t.c - center) * scale;
    }
}

inline bool load3DModelFile(const QString &filePath, std::vector<Tri3D> &outMesh)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;

    std::vector<Tri3D> tris;
    if (filePath.endsWith(QStringLiteral(".stl"), Qt::CaseInsensitive)) {
        const QByteArray bytes = f.readAll();
        if (bytes.size() >= 84) {
            quint32 triCount = 0;
            std::memcpy(&triCount, bytes.constData() + 80, 4);
            if (84 + static_cast<qint64>(triCount) * 50 <= bytes.size() && triCount > 0 && triCount < 500000) {
                tris.reserve(triCount);
                for (quint32 i = 0; i < triCount; ++i) {
                    const char *ptr = bytes.constData() + 84 + i * 50 + 12;
                    float c[9]; std::memcpy(c, ptr, 36);
                    tris.push_back({QVector3D(c[0], c[1], c[2]), QVector3D(c[3], c[4], c[5]), QVector3D(c[6], c[7], c[8]), QColor(214, 219, 226)});
                }
            }
        }
    } else {
        std::vector<QVector3D> verts;
        QTextStream in(&f);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QStringLiteral("v "))) {
                const QStringList parts = line.split(QRegExp(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                if (parts.size() >= 4) verts.push_back(QVector3D(parts[1].toFloat(), parts[2].toFloat(), parts[3].toFloat()));
            } else if (line.startsWith(QStringLiteral("f "))) {
                const QStringList parts = line.split(QRegExp(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                std::vector<int> idx;
                for (int i = 1; i < parts.size(); ++i) {
                    const int vi = parts[i].section(QLatin1Char('/'), 0, 0).toInt();
                    if (vi > 0 && vi <= static_cast<int>(verts.size())) idx.push_back(vi - 1);
                }
                for (size_t i = 1; i + 1 < idx.size(); ++i) {
                    tris.push_back({verts[idx[0]], verts[idx[i]], verts[idx[i + 1]], QColor(214, 219, 226)});
                }
            }
        }
    }
    if (tris.empty()) return false;
    normalizeMesh(tris);
    outMesh = std::move(tris);
    return true;
}

inline QImage extractSobelLineart(const QImage &src)
{
    const int w = src.width(), h = src.height();
    QImage gray = src.convertToFormat(QImage::Format_ARGB32);
    QImage out(w, h, QImage::Format_ARGB32);
    out.fill(Qt::transparent);

    auto lum = [&](int x, int y) -> int {
        const QRgb px = gray.pixel(x, y);
        if (qAlpha(px) < 10) return 255;
        return (qRed(px) * 30 + qGreen(px) * 59 + qBlue(px) * 11) / 100;
    };

    for (int y = 1; y < h - 1; ++y) {
        QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 1; x < w - 1; ++x) {
            const int gx = -lum(x - 1, y - 1) - 2 * lum(x - 1, y) - lum(x - 1, y + 1)
                           + lum(x + 1, y - 1) + 2 * lum(x + 1, y) + lum(x + 1, y + 1);
            const int gy = -lum(x - 1, y - 1) - 2 * lum(x, y - 1) - lum(x + 1, y - 1)
                           + lum(x - 1, y + 1) + 2 * lum(x, y + 1) + lum(x + 1, y + 1);
            const int mag = std::min(255, static_cast<int>(std::sqrt(static_cast<double>(gx * gx + gy * gy))));
            if (mag > 36) {
                dst[x] = qRgba(12, 12, 16, std::min(255, (mag - 24) * 2));
            }
        }
    }
    return out;
}

class Marina3DViewport : public QWidget
{
public:
    explicit Marina3DViewport(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumHeight(235);
        setMouseTracking(true);
        setToolTip(QStringLiteral(
            "Arrastra el fondo: orbitar cámara 360°\n"
            "Arrastra los puntos azules (IK): mover cabeza, manos o pies directamente\n"
            "Rueda del ratón: Zoom"));
        m_rig = presetRig(0, 0);
        m_mesh = buildAnatomicalMannequin(m_rig);
    }

    MannequinRig &rig() { return m_rig; }

    void rebuildMannequin()
    {
        m_customMesh = false;
        m_mesh = buildAnatomicalMannequin(m_rig);
        update();
    }

    void setPose(int poseIdx)
    {
        const float hs = m_rig.heightScale, ss = m_rig.shoulderScale;
        const int bt = m_rig.bodyType;
        m_rig = presetRig(poseIdx, bt);
        m_rig.heightScale = hs; m_rig.shoulderScale = ss;
        rebuildMannequin();
    }

    void setBodyType(int bt)
    {
        m_rig.bodyType = bt;
        rebuildMannequin();
    }

    void applyRig(const MannequinRig &newRig)
    {
        m_rig = newRig;
        rebuildMannequin();
    }

    bool loadModel(const QString &path)
    {
        std::vector<Tri3D> loaded;
        if (load3DModelFile(path, loaded)) {
            m_mesh = std::move(loaded);
            m_customMesh = true;
            update();
            return true;
        }
        return false;
    }

    void setLightAzimuth(float deg) { m_lightAzimuth = deg; update(); }
    void setMangaFov(float camDist) { m_camDist = camDist; update(); }

    QImage renderToImage(int targetW, int targetH, bool transparentBg, bool drawStudioGuides = false) const
    {
        QImage img(targetW, targetH, QImage::Format_ARGB32);
        img.fill(transparentBg ? Qt::transparent : QColor(34, 36, 42));

        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);

        const float lr = m_lightAzimuth * static_cast<float>(M_PI / 180.0);
        const QVector3D keyLight = QVector3D(std::cos(lr), 0.72f, std::sin(lr)).normalized();
        const QVector3D fillLight = QVector3D(-std::cos(lr), 0.35f, 0.55f).normalized();
        const QVector3D viewDir(0.0f, 0.0f, 1.0f);
        const QVector3D halfVec = (keyLight + viewDir).normalized();

        const float scale = std::min(targetW, targetH) * 0.44f * m_zoom;
        const float cx = targetW * 0.5f;
        const float cy = targetH * 0.52f;

        auto xform = [&](const QVector3D &v) { return rotX(rotY(v, m_yaw), m_pitch); };
        auto proj = [&](const QVector3D &v) {
            const float z = std::max(0.45f, m_camDist - v.z());
            const float f = m_camDist / z;
            return QPointF(cx + v.x() * scale * f, cy - v.y() * scale * f);
        };

        // 1. CSP-style 3D perspective floor grid
        if (drawStudioGuides) {
            p.setPen(QPen(QColor(72, 78, 92, 120), 1));
            const float floorY = -0.86f * m_rig.heightScale;
            for (int g = -4; g <= 4; ++g) {
                const float v = g * 0.28f;
                p.drawLine(proj(xform(QVector3D(v, floorY, -1.12f))), proj(xform(QVector3D(v, floorY,  1.12f))));
                p.drawLine(proj(xform(QVector3D(-1.12f, floorY, v))), proj(xform(QVector3D( 1.12f, floorY, v))));
            }
        }

        // 2. Smooth 3-point clay shaded triangles (NO black wireframe edges!)
        struct ProjectedTri { QPolygonF poly; float depth; QColor color; };
        std::vector<ProjectedTri> drawList;
        drawList.reserve(m_mesh.size());

        for (const auto &tri : m_mesh) {
            const QVector3D va = xform(tri.a), vb = xform(tri.b), vc = xform(tri.c);
            const QVector3D n = QVector3D::crossProduct(vb - va, vc - va).normalized();
            if (n.z() < -0.10f) continue;

            const float ndl = std::max(0.0f, QVector3D::dotProduct(n, keyLight));
            const float fill = std::max(0.0f, QVector3D::dotProduct(n, fillLight)) * 0.26f;
            const float spec = std::pow(std::max(0.0f, QVector3D::dotProduct(n, halfVec)), 22.0f) * 0.28f;
            const float rim  = std::pow(1.0f - std::max(0.0f, n.z()), 2.4f) * 0.20f;
            const float shade = std::min(1.0f, 0.24f + 0.62f * ndl + fill + spec + rim);

            const QColor shaded(
                std::min(255, static_cast<int>(tri.baseColor.red() * shade + spec * 55)),
                std::min(255, static_cast<int>(tri.baseColor.green() * shade + spec * 58)),
                std::min(255, static_cast<int>(tri.baseColor.blue() * shade + spec * 65)));

            QPolygonF poly;
            poly << proj(va) << proj(vb) << proj(vc);
            drawList.push_back({poly, (va.z() + vb.z() + vc.z()) / 3.0f, shaded});
        }

        std::sort(drawList.begin(), drawList.end(), [](const ProjectedTri &a, const ProjectedTri &b) {
            return a.depth < b.depth;
        });

        for (const auto &d : drawList) {
            // Matching pen color eliminates sub-pixel seams while keeping smooth clay look (zero black mesh lines!)
            p.setPen(QPen(d.color, 0.6));
            p.setBrush(d.color);
            p.drawPolygon(d.poly);
        }

        // 3. CSP-style subtle facial centerline & eye-line guide on head + IK handles
        if (!m_customMesh) {
            const SkeletonJoints j = solveSkeleton(m_rig);
            const float headMul = (m_rig.bodyType == 2 ? 1.18f : 1.0f);
            const QVector3D fTop = j.head + applyEuler(QVector3D(0,  0.11f * headMul, 0.118f * headMul), m_rig.torsoBend * 0.4f + m_rig.headPitch, m_rig.headYaw, 0);
            const QVector3D fBot = j.head + applyEuler(QVector3D(0, -0.09f * headMul, 0.105f * headMul), m_rig.torsoBend * 0.4f + m_rig.headPitch, m_rig.headYaw, 0);
            const QVector3D eL   = j.head + applyEuler(QVector3D(-0.08f * headMul, 0.01f * headMul, 0.105f * headMul), m_rig.torsoBend * 0.4f + m_rig.headPitch, m_rig.headYaw, 0);
            const QVector3D eR   = j.head + applyEuler(QVector3D( 0.08f * headMul, 0.01f * headMul, 0.105f * headMul), m_rig.torsoBend * 0.4f + m_rig.headPitch, m_rig.headYaw, 0);
            p.setPen(QPen(QColor(110, 125, 148, 175), 1.1));
            p.drawLine(proj(xform(fTop)), proj(xform(fBot)));
            p.drawLine(proj(xform(eL)), proj(xform(eR)));

            if (drawStudioGuides) {
                const QVector3D pts[5] = {j.head, j.lHand, j.rHand, j.lFoot, j.rFoot};
                for (int i = 0; i < 5; ++i) {
                    const QPointF sp = proj(xform(pts[i]));
                    p.setPen(QPen(Qt::white, 1.4));
                    p.setBrush(i == m_activeHandle ? QColor(245, 166, 35) : QColor(74, 158, 240, 210));
                    p.drawEllipse(sp, 5.0, 5.0);
                }
            }
        }
        p.end();
        return img;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.drawImage(0, 0, renderToImage(width(), height(), false, true));
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        m_lastPos = e->pos();
        m_activeHandle = -1;
        if (!m_customMesh && (e->buttons() & Qt::LeftButton)) {
            const float scale = std::min(width(), height()) * 0.44f * m_zoom;
            const float cx = width() * 0.5f, cy = height() * 0.52f;
            const SkeletonJoints j = solveSkeleton(m_rig);
            const QVector3D pts[5] = {j.head, j.lHand, j.rHand, j.lFoot, j.rFoot};
            for (int i = 0; i < 5; ++i) {
                const QVector3D tv = rotX(rotY(pts[i], m_yaw), m_pitch);
                const float f = m_camDist / std::max(0.45f, m_camDist - tv.z());
                const QPointF sp(cx + tv.x() * scale * f, cy - tv.y() * scale * f);
                if (std::hypot(sp.x() - e->pos().x(), sp.y() - e->pos().y()) < 13.0) {
                    m_activeHandle = i;
                    update();
                    return;
                }
            }
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton)) return;
        const QPoint delta = e->pos() - m_lastPos;
        m_lastPos = e->pos();

        if (m_activeHandle >= 0 && !m_customMesh) {
            if (m_activeHandle == 0) {
                m_rig.headYaw = std::max(-75.0f, std::min(75.0f, m_rig.headYaw + delta.x() * 1.1f));
                m_rig.headPitch = std::max(-40.0f, std::min(40.0f, m_rig.headPitch + delta.y() * 0.8f));
            } else if (m_activeHandle == 1) {
                m_rig.lArmPitch  = std::max(-155.0f, std::min(90.0f, m_rig.lArmPitch + delta.y() * 1.3f));
                m_rig.lArmSpread = std::max(-90.0f,  std::min(25.0f, m_rig.lArmSpread + delta.x() * 1.0f));
            } else if (m_activeHandle == 2) {
                m_rig.rArmPitch  = std::max(-155.0f, std::min(90.0f, m_rig.rArmPitch + delta.y() * 1.3f));
                m_rig.rArmSpread = std::max(-25.0f,  std::min(90.0f, m_rig.rArmSpread + delta.x() * 1.0f));
            } else if (m_activeHandle == 3) {
                m_rig.lLegPitch = std::max(-75.0f, std::min(95.0f, m_rig.lLegPitch - delta.y() * 1.2f));
                m_rig.lKneeBend = std::max(0.0f,   std::min(120.0f, m_rig.lKneeBend + delta.x() * 0.8f));
            } else if (m_activeHandle == 4) {
                m_rig.rLegPitch = std::max(-75.0f, std::min(95.0f, m_rig.rLegPitch - delta.y() * 1.2f));
                m_rig.rKneeBend = std::max(0.0f,   std::min(120.0f, m_rig.rKneeBend - delta.x() * 0.8f));
            }
            rebuildMannequin();
            return;
        }

        m_yaw += delta.x() * 0.7f;
        m_pitch = std::max(-85.0f, std::min(85.0f, m_pitch + delta.y() * 0.7f));
        update();
    }

    void mouseReleaseEvent(QMouseEvent *) override { m_activeHandle = -1; update(); }

    void wheelEvent(QWheelEvent *e) override
    {
        const float factor = (e->angleDelta().y() > 0) ? 1.1f : 0.9f;
        m_zoom = std::max(0.4f, std::min(3.0f, m_zoom * factor));
        update();
    }

private:
    MannequinRig m_rig;
    std::vector<Tri3D> m_mesh;
    bool m_customMesh = false;
    int m_activeHandle = -1;
    float m_yaw = 18.0f;
    float m_pitch = 6.0f;
    float m_zoom = 0.92f;
    float m_camDist = 3.4f;
    float m_lightAzimuth = 38.0f;
    QPoint m_lastPos;
};

inline QDockWidget *create3DStudioDocker(KisMainWindow *win, KisViewManager *vm)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("Marina3DStudioDocker"))) {
        return existing;
    }

    auto *dock = new QDockWidget(QStringLiteral("Estudio 3D + IK + LT"), win);
    dock->setObjectName(QStringLiteral("Marina3DStudioDocker"));

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *root = new QWidget(scroll);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    auto *viewport = new Marina3DViewport(root);
    layout->addWidget(viewport);

    auto *bodyRow = new QHBoxLayout();
    auto *cbBody = new QComboBox(root);
    cbBody->addItems({QStringLiteral("Cuerpo: Estándar"), QStringLiteral("Cuerpo: Femenino"), QStringLiteral("Cuerpo: Anime")});
    auto *btnObj = new QPushButton(QStringLiteral(".OBJ/.STL"), root);
    bodyRow->addWidget(cbBody, 1);
    bodyRow->addWidget(btnObj);
    layout->addLayout(bodyRow);

    auto *poseRow = new QHBoxLayout();
    auto *cbPose = new QComboBox(root);
    cbPose->addItems({
        QStringLiteral("Pose: De pie"),
        QStringLiteral("Pose: Acción / Corriendo"),
        QStringLiteral("Pose: Sentado"),
        QStringLiteral("Pose: Salto dinámico"),
        QStringLiteral("Pose: Guardia / Combate")
    });
    auto *btnPhotoPose = new QPushButton(QStringLiteral("Foto→Pose"), root);
    poseRow->addWidget(cbPose, 1);
    poseRow->addWidget(btnPhotoPose);
    layout->addLayout(poseRow);

    auto *actRow = new QHBoxLayout();
    auto *btnStamp = new QPushButton(QStringLiteral("Estampar 3D"), root);
    auto *btnLT    = new QPushButton(QStringLiteral("Lineart (LT)"), root);
    actRow->addWidget(btnStamp);
    actRow->addWidget(btnLT);
    layout->addLayout(actRow);

    auto *rigBox = new QGroupBox(QStringLiteral("Huesos (o arrastra puntos IK), Proporciones y FOV"), root);
    auto *rigLay = new QVBoxLayout(rigBox);
    rigLay->setContentsMargins(4, 6, 4, 4);
    rigLay->setSpacing(3);

    auto addMiniSlider = [&](const QString &lbl, int minV, int maxV, int initV, auto onChange) {
        auto *row = new QHBoxLayout();
        auto *l = new QLabel(lbl, rigBox);
        l->setFixedWidth(72);
        auto *sl = new QSlider(Qt::Horizontal, rigBox);
        sl->setRange(minV, maxV);
        sl->setValue(initV);
        row->addWidget(l);
        row->addWidget(sl, 1);
        rigLay->addLayout(row);
        QObject::connect(sl, &QSlider::valueChanged, dock, onChange);
        return sl;
    };

    addMiniSlider(QStringLiteral("Cabeza"),     -70,  70,   0, [viewport](int v) { viewport->rig().headYaw = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Torso"),      -45,  45,   0, [viewport](int v) { viewport->rig().torsoBend = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Brazo Izq"), -150,  90,   8, [viewport](int v) { viewport->rig().lArmPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Codo Izq"),     0, 125,  14, [viewport](int v) { viewport->rig().lElbowBend = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Brazo Der"), -150,  90,   8, [viewport](int v) { viewport->rig().rArmPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Codo Der"),     0, 125,  14, [viewport](int v) { viewport->rig().rElbowBend = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Pierna Izq"), -70,  95,   0, [viewport](int v) { viewport->rig().lLegPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Pierna Der"), -70,  95,   0, [viewport](int v) { viewport->rig().rLegPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Altura"),      70, 130, 100, [viewport](int v) { viewport->rig().heightScale = v / 100.0f; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Hombros"),     70, 140, 100, [viewport](int v) { viewport->rig().shoulderScale = v / 100.0f; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Persp.Manga"), 16,  52,  34, [viewport](int v) { viewport->setMangaFov(v / 10.0f); });
    addMiniSlider(QStringLiteral("Luz °"),        0, 360,  38, [viewport](int v) { viewport->setLightAzimuth(static_cast<float>(v)); });

    layout->addWidget(rigBox);
    layout->addStretch(1);

    QObject::connect(cbBody, QOverload<int>::of(&QComboBox::currentIndexChanged), dock, [viewport](int idx) { viewport->setBodyType(idx); });
    QObject::connect(cbPose, QOverload<int>::of(&QComboBox::currentIndexChanged), dock, [viewport](int idx) { viewport->setPose(idx); });
    QObject::connect(btnObj, &QPushButton::clicked, dock, [win, viewport]() {
        const QString path = QFileDialog::getOpenFileName(
            win, QStringLiteral("Cargar modelo 3D (.obj / .stl) — Marina Studio"),
            QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
            QStringLiteral("Modelos 3D (*.obj *.stl)"));
        if (!path.isEmpty()) viewport->loadModel(path);
    });
    QObject::connect(btnPhotoPose, &QPushButton::clicked, dock, [win, viewport, cbBody]() {
        const QString path = QFileDialog::getOpenFileName(
            win, QStringLiteral("Seleccionar foto de pose — Marina Studio"),
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            QStringLiteral("Imágenes (*.png *.jpg *.jpeg *.webp)"));
        if (!path.isEmpty()) {
            QImage photo(path);
            if (!photo.isNull()) viewport->applyRig(estimatePoseFromPhoto(photo, cbBody->currentIndex()));
        }
    });
    QObject::connect(btnStamp, &QPushButton::clicked, dock, [vm, viewport]() {
        if (!vm || !vm->image()) return;
        QImage render = viewport->renderToImage(vm->image()->width(), vm->image()->height(), true, false);
        MarinaComicStudio::addQImageAsNewLayer(vm, render, QStringLiteral("Referencia 3D"));
    });
    QObject::connect(btnLT, &QPushButton::clicked, dock, [vm, viewport]() {
        if (!vm || !vm->image()) return;
        QImage render = viewport->renderToImage(vm->image()->width(), vm->image()->height(), true, false);
        QImage lineart = extractSobelLineart(render);
        MarinaComicStudio::addQImageAsNewLayer(vm, lineart, QStringLiteral("Lineart 3D (LT)"));
    });

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

} // namespace Marina3DStudio

#endif // MARINASTUDIO_3D_STUDIO_H
