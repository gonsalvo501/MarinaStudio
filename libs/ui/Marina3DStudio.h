/*
 * Marina Studio — 3D Pose & Reference Studio Pro (v1.3.0)
 * Features:
 *   - Interactive Mouse IK dragging directly on Head, Hands & Feet handles
 *   - Articulated 3D mannequin with 5 presets + manual joint & proportion sliders
 *   - Photo Pose Scanner (analyzes a reference photo silhouette to auto-pose the 3D rig)
 *   - PBR-style Diffuse + Specular + Rim lighting & Manga Perspective FOV
 *   - Wavefront .OBJ and Binary .STL 3D model loader
 *   - 1-click "Estampar 3D" & "Lineart (LT)" (Sobel edge extraction)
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
    float headYaw = 0.0f;
    float torsoBend = 0.0f;
    float lArmPitch = 0.0f;
    float lArmSpread = -12.0f;
    float rArmPitch = 0.0f;
    float rArmSpread = 12.0f;
    float lLegPitch = 0.0f;
    float rLegPitch = 0.0f;
    float heightScale = 1.0f;
    float shoulderScale = 1.0f;
    float headScale = 1.0f;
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

inline void addBox(std::vector<Tri3D> &mesh, const QVector3D &center, const QVector3D &halfExt,
                   const QVector3D &eulerDeg, const QColor &col)
{
    const QVector3D local[8] = {
        {-halfExt.x(), -halfExt.y(), -halfExt.z()},
        { halfExt.x(), -halfExt.y(), -halfExt.z()},
        { halfExt.x(),  halfExt.y(), -halfExt.z()},
        {-halfExt.x(),  halfExt.y(), -halfExt.z()},
        {-halfExt.x(), -halfExt.y(),  halfExt.z()},
        { halfExt.x(), -halfExt.y(),  halfExt.z()},
        { halfExt.x(),  halfExt.y(),  halfExt.z()},
        {-halfExt.x(),  halfExt.y(),  halfExt.z()},
    };

    QVector3D v[8];
    for (int i = 0; i < 8; ++i) {
        QVector3D p = rotX(local[i], eulerDeg.x());
        p = rotY(p, eulerDeg.y());
        p = rotZ(p, eulerDeg.z());
        v[i] = p + center;
    }

    const int faces[12][3] = {
        {0, 2, 1}, {0, 3, 2},
        {4, 5, 6}, {4, 6, 7},
        {0, 1, 5}, {0, 5, 4},
        {3, 7, 6}, {3, 6, 2},
        {0, 4, 7}, {0, 7, 3},
        {1, 2, 6}, {1, 6, 5},
    };

    for (const auto &f : faces) {
        mesh.push_back({v[f[0]], v[f[1]], v[f[2]], col});
    }
}

inline MannequinRig presetRig(int poseIndex)
{
    MannequinRig r;
    if (poseIndex == 1) {
        r.lArmPitch = -48; r.lArmSpread = -20; r.rArmPitch = 52; r.rArmSpread = 20; r.lLegPitch = 42; r.rLegPitch = -38; r.torsoBend = 14; r.headYaw = -12;
    } else if (poseIndex == 2) {
        r.lArmPitch = 25; r.rArmPitch = 25; r.lLegPitch = 82; r.rLegPitch = 82; r.torsoBend = -5;
    } else if (poseIndex == 3) {
        r.lArmPitch = -125; r.lArmSpread = -38; r.rArmPitch = -110; r.rArmSpread = 38; r.lLegPitch = 36; r.rLegPitch = -26; r.torsoBend = -12;
    } else if (poseIndex == 4) {
        r.lArmPitch = 65; r.lArmSpread = -25; r.rArmPitch = 45; r.rArmSpread = 22; r.lLegPitch = 22; r.rLegPitch = -22; r.torsoBend = 10; r.headYaw = 18;
    }
    return r;
}

struct IKHandles3D {
    QVector3D head, lHand, rHand, lFoot, rFoot;
};

inline IKHandles3D computeIKHandles(const MannequinRig &r)
{
    const float hs = r.heightScale;
    const float ss = r.shoulderScale;
    const float armX = 0.29f * ss;
    IKHandles3D h;
    h.head  = QVector3D(0.0f, 0.78f * hs, 0.0f);
    h.lHand = QVector3D(-armX - 0.05f + std::sin(r.lArmSpread * 0.0174f) * 0.30f,
                         0.02f * hs - std::cos(r.lArmPitch * 0.0174f) * 0.16f,
                         std::sin(r.lArmPitch * 0.0174f) * 0.35f);
    h.rHand = QVector3D( armX + 0.05f + std::sin(r.rArmSpread * 0.0174f) * 0.30f,
                         0.02f * hs - std::cos(r.rArmPitch * 0.0174f) * 0.16f,
                         std::sin(r.rArmPitch * 0.0174f) * 0.35f);
    h.lFoot = QVector3D(-0.11f * ss, -0.82f * hs, std::sin(r.lLegPitch * 0.0174f) * 0.36f);
    h.rFoot = QVector3D( 0.11f * ss, -0.82f * hs, std::sin(r.rLegPitch * 0.0174f) * 0.36f);
    return h;
}

inline std::vector<Tri3D> buildMannequinFromRig(const MannequinRig &r)
{
    std::vector<Tri3D> m;
    const QColor body(205, 212, 222);
    const QColor joint(150, 165, 185);
    const QColor headCol(220, 224, 232);

    const float hs = r.heightScale;
    const float ss = r.shoulderScale;
    const float hd = r.headScale;

    addBox(m, QVector3D(0.0f,  0.76f * hs, 0.0f), QVector3D(0.13f * hd, 0.16f * hd, 0.14f * hd), QVector3D(r.torsoBend * 0.4f, r.headYaw, 0), headCol);
    addBox(m, QVector3D(0.0f,  0.56f * hs, 0.0f), QVector3D(0.06f, 0.06f * hs, 0.06f), QVector3D(0, 0, 0), joint);
    addBox(m, QVector3D(0.0f,  0.30f * hs, 0.0f), QVector3D(0.21f * ss, 0.22f * hs, 0.12f), QVector3D(r.torsoBend, 0, 0), body);
    addBox(m, QVector3D(0.0f,  0.00f,      0.0f), QVector3D(0.18f * ss, 0.10f * hs, 0.11f), QVector3D(0, 0, 0), joint);

    const float armX = 0.29f * ss;
    addBox(m, QVector3D(-armX, 0.34f * hs, 0.0f), QVector3D(0.065f, 0.17f * hs, 0.065f), QVector3D(r.lArmPitch, 0, r.lArmSpread), body);
    addBox(m, QVector3D(-armX - 0.04f + std::sin(r.lArmSpread * 0.0174f) * 0.20f, 0.02f * hs, std::sin(r.lArmPitch * 0.0174f) * 0.24f),
           QVector3D(0.055f, 0.16f * hs, 0.055f), QVector3D(r.lArmPitch * 1.15f, 0, r.lArmSpread), headCol);

    addBox(m, QVector3D( armX, 0.34f * hs, 0.0f), QVector3D(0.065f, 0.17f * hs, 0.065f), QVector3D(r.rArmPitch, 0, r.rArmSpread), body);
    addBox(m, QVector3D( armX + 0.04f + std::sin(r.rArmSpread * 0.0174f) * 0.20f, 0.02f * hs, std::sin(r.rArmPitch * 0.0174f) * 0.24f),
           QVector3D(0.055f, 0.16f * hs, 0.055f), QVector3D(r.rArmPitch * 1.15f, 0, r.rArmSpread), headCol);

    addBox(m, QVector3D(-0.11f * ss, -0.28f * hs, std::sin(r.lLegPitch * 0.0174f) * 0.15f), QVector3D(0.08f, 0.21f * hs, 0.08f), QVector3D(r.lLegPitch, 0, 0), body);
    addBox(m, QVector3D(-0.11f * ss, -0.68f * hs, std::sin(r.lLegPitch * 0.0174f) * 0.28f), QVector3D(0.065f, 0.20f * hs, 0.065f), QVector3D(r.lLegPitch * 0.5f, 0, 0), joint);

    addBox(m, QVector3D( 0.11f * ss, -0.28f * hs, std::sin(r.rLegPitch * 0.0174f) * 0.15f), QVector3D(0.08f, 0.21f * hs, 0.08f), QVector3D(r.rLegPitch, 0, 0), body);
    addBox(m, QVector3D( 0.11f * ss, -0.68f * hs, std::sin(r.rLegPitch * 0.0174f) * 0.28f), QVector3D(0.065f, 0.20f * hs, 0.065f), QVector3D(r.rLegPitch * 0.5f, 0, 0), joint);

    return m;
}

// Photo Pose Scanner: analyzes foreground silhouette distribution to estimate arm/leg/torso pose
inline MannequinRig estimatePoseFromPhoto(const QImage &photo)
{
    MannequinRig rig;
    if (photo.isNull()) return rig;
    QImage img = photo.scaled(120, 160, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);
    const int W = img.width(), H = img.height();

    // Sample corner background color
    const QColor bg = QColor(img.pixel(1, 1));
    auto isFg = [&](int x, int y) {
        const QRgb px = img.pixel(x, y);
        if (qAlpha(px) < 40) return false;
        const int diff = std::abs(qRed(px) - bg.red()) + std::abs(qGreen(px) - bg.green()) + std::abs(qBlue(px) - bg.blue());
        return diff > 55;
    };

    double lArmY = 0, lArmC = 0, rArmY = 0, rArmC = 0;
    double topX = 0, topC = 0, botX = 0, botC = 0;
    int lLegMinX = W, rLegMaxX = 0;

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (!isFg(x, y)) continue;
            const double ny = static_cast<double>(y) / H;
            const double nx = static_cast<double>(x) / W;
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
        const double avgY = lArmY / lArmC; // higher arm -> smaller ny -> more negative pitch
        rig.lArmPitch = static_cast<float>(std::max(-140.0, std::min(75.0, (avgY - 0.42) * 320.0)));
        rig.lArmSpread = -32.0f;
    }
    if (rArmC > 8) {
        const double avgY = rArmY / rArmC;
        rig.rArmPitch = static_cast<float>(std::max(-140.0, std::min(75.0, (avgY - 0.42) * 320.0)));
        rig.rArmSpread = 32.0f;
    }
    if (topC > 5 && botC > 5) {
        const double lean = (topX / topC) - (botX / botC);
        rig.torsoBend = static_cast<float>(std::max(-35.0, std::min(35.0, lean * 120.0)));
        rig.headYaw   = static_cast<float>(std::max(-45.0, std::min(45.0, lean * 150.0)));
    }
    const double legSpan = static_cast<double>(std::max(0, rLegMaxX - lLegMinX)) / std::max(1, W);
    if (legSpan > 0.32) {
        rig.lLegPitch = 30.0f;
        rig.rLegPitch = -28.0f;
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
    const float maxDim = std::max({0.001f, span.x(), span.y(), span.z()});
    const float scale = 1.6f / maxDim;
    for (auto &t : tris) {
        t.a = (t.a - center) * scale;
        t.b = (t.b - center) * scale;
        t.c = (t.c - center) * scale;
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
                    const char *ptr = bytes.constData() + 84 + i * 50 + 12; // skip normal
                    float coords[9];
                    std::memcpy(coords, ptr, 36);
                    tris.push_back({
                        QVector3D(coords[0], coords[1], coords[2]),
                        QVector3D(coords[3], coords[4], coords[5]),
                        QVector3D(coords[6], coords[7], coords[8]),
                        QColor(210, 216, 226)
                    });
                }
            }
        }
    } else {
        // Wavefront .OBJ
        std::vector<QVector3D> verts;
        QTextStream in(&f);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QStringLiteral("v "))) {
                const QStringList parts = line.split(QRegExp(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                if (parts.size() >= 4) {
                    verts.push_back(QVector3D(parts[1].toFloat(), parts[2].toFloat(), parts[3].toFloat()));
                }
            } else if (line.startsWith(QStringLiteral("f "))) {
                const QStringList parts = line.split(QRegExp(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
                std::vector<int> idx;
                for (int i = 1; i < parts.size(); ++i) {
                    const int vi = parts[i].section(QLatin1Char('/'), 0, 0).toInt();
                    if (vi > 0 && vi <= static_cast<int>(verts.size())) idx.push_back(vi - 1);
                }
                for (size_t i = 1; i + 1 < idx.size(); ++i) {
                    tris.push_back({verts[idx[0]], verts[idx[i]], verts[idx[i + 1]], QColor(208, 214, 224)});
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
            if (mag > 42) {
                dst[x] = qRgba(12, 12, 16, std::min(255, (mag - 30) * 2));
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
        setMinimumHeight(195);
        setMouseTracking(true);
        setToolTip(QStringLiteral(
            "Arrastra el fondo: orbitar cámara 360°\n"
            "Arrastra los puntos azules (IK): mover cabeza, manos o pies directamente\n"
            "Rueda del ratón: Zoom"));
        m_rig = presetRig(0);
        m_mesh = buildMannequinFromRig(m_rig);
    }

    MannequinRig &rig() { return m_rig; }

    void rebuildMannequin()
    {
        m_customMesh = false;
        m_mesh = buildMannequinFromRig(m_rig);
        update();
    }

    void setPose(int poseIdx)
    {
        const float hs = m_rig.heightScale, ss = m_rig.shoulderScale, hd = m_rig.headScale;
        m_rig = presetRig(poseIdx);
        m_rig.heightScale = hs; m_rig.shoulderScale = ss; m_rig.headScale = hd;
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

    QImage renderToImage(int targetW, int targetH, bool transparentBg, bool drawIKHandles = false) const
    {
        QImage img(targetW, targetH, QImage::Format_ARGB32);
        img.fill(transparentBg ? Qt::transparent : QColor(30, 32, 38));

        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);

        const float lr = m_lightAzimuth * static_cast<float>(M_PI / 180.0);
        const QVector3D lightDir = QVector3D(std::cos(lr), 0.7f, std::sin(lr)).normalized();
        const QVector3D viewDir(0.0f, 0.0f, 1.0f);
        const QVector3D halfVec = (lightDir + viewDir).normalized();

        struct ProjectedTri { QPolygonF poly; float depth; QColor color; };
        std::vector<ProjectedTri> drawList;
        drawList.reserve(m_mesh.size());

        const float scale = std::min(targetW, targetH) * 0.44f * m_zoom;
        const float cx = targetW * 0.5f, cy = targetH * 0.5f;

        auto xform = [&](const QVector3D &v) { return rotX(rotY(v, m_yaw), m_pitch); };
        auto proj = [&](const QVector3D &v) {
            const float z = std::max(0.45f, m_camDist - v.z());
            const float f = m_camDist / z;
            return QPointF(cx + v.x() * scale * f, cy - v.y() * scale * f);
        };

        for (const auto &tri : m_mesh) {
            const QVector3D va = xform(tri.a), vb = xform(tri.b), vc = xform(tri.c);
            const QVector3D n = QVector3D::crossProduct(vb - va, vc - va).normalized();
            if (n.z() < -0.15f) continue;

            // PBR-style Diffuse + Blinn-Phong Specular + Fresnel Rim highlight
            const float ndl = std::max(0.0f, QVector3D::dotProduct(n, lightDir));
            const float spec = std::pow(std::max(0.0f, QVector3D::dotProduct(n, halfVec)), 18.0f) * 0.35f;
            const float rim  = std::pow(1.0f - std::max(0.0f, n.z()), 2.2f) * 0.18f;
            const float shade = std::min(1.0f, 0.22f + 0.72f * ndl + spec + rim);

            const QColor shaded(
                std::min(255, static_cast<int>(tri.baseColor.red() * shade + spec * 70)),
                std::min(255, static_cast<int>(tri.baseColor.green() * shade + spec * 75)),
                std::min(255, static_cast<int>(tri.baseColor.blue() * shade + spec * 85)));

            QPolygonF poly;
            poly << proj(va) << proj(vb) << proj(vc);
            drawList.push_back({poly, (va.z() + vb.z() + vc.z()) / 3.0f, shaded});
        }

        std::sort(drawList.begin(), drawList.end(), [](const ProjectedTri &a, const ProjectedTri &b) {
            return a.depth < b.depth;
        });

        p.setPen(QPen(QColor(22, 24, 30, 130), 1));
        for (const auto &d : drawList) {
            p.setBrush(d.color);
            p.drawPolygon(d.poly);
        }

        // Draw interactive IK control spheres in viewport
        if (drawIKHandles && !m_customMesh) {
            const IKHandles3D h = computeIKHandles(m_rig);
            const QVector3D pts[5] = {h.head, h.lHand, h.rHand, h.lFoot, h.rFoot};
            for (int i = 0; i < 5; ++i) {
                const QPointF sp = proj(xform(pts[i]));
                p.setPen(QPen(Qt::white, 1.5));
                p.setBrush(i == m_activeHandle ? QColor(245, 166, 35) : QColor(74, 158, 240, 215));
                p.drawEllipse(sp, 5.5, 5.5);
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
            const float cx = width() * 0.5f, cy = height() * 0.5f;
            const IKHandles3D h = computeIKHandles(m_rig);
            const QVector3D pts[5] = {h.head, h.lHand, h.rHand, h.lFoot, h.rFoot};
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
            // Direct IK joint dragging
            if (m_activeHandle == 0) { // Head
                m_rig.headYaw = std::max(-75.0f, std::min(75.0f, m_rig.headYaw + delta.x() * 1.1f));
                m_rig.torsoBend = std::max(-45.0f, std::min(45.0f, m_rig.torsoBend + delta.y() * 0.7f));
            } else if (m_activeHandle == 1) { // Left Hand
                m_rig.lArmPitch  = std::max(-150.0f, std::min(90.0f, m_rig.lArmPitch + delta.y() * 1.4f));
                m_rig.lArmSpread = std::max(-85.0f,  std::min(25.0f, m_rig.lArmSpread + delta.x() * 1.1f));
            } else if (m_activeHandle == 2) { // Right Hand
                m_rig.rArmPitch  = std::max(-150.0f, std::min(90.0f, m_rig.rArmPitch + delta.y() * 1.4f));
                m_rig.rArmSpread = std::max(-25.0f,  std::min(85.0f, m_rig.rArmSpread + delta.x() * 1.1f));
            } else if (m_activeHandle == 3) { // Left Foot
                m_rig.lLegPitch = std::max(-75.0f, std::min(95.0f, m_rig.lLegPitch - delta.y() * 1.2f));
            } else if (m_activeHandle == 4) { // Right Foot
                m_rig.rLegPitch = std::max(-75.0f, std::min(95.0f, m_rig.rLegPitch - delta.y() * 1.2f));
            }
            rebuildMannequin();
            return;
        }

        // Orbit camera
        m_yaw += delta.x() * 0.7f;
        m_pitch = std::max(-85.0f, std::min(85.0f, m_pitch + delta.y() * 0.7f));
        update();
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_activeHandle = -1;
        update();
    }

    void wheelEvent(QWheelEvent *e) override
    {
        const float factor = (e->angleDelta().y() > 0) ? 1.1f : 0.9f;
        m_zoom = std::max(0.35f, std::min(3.0f, m_zoom * factor));
        update();
    }

private:
    MannequinRig m_rig;
    std::vector<Tri3D> m_mesh;
    bool m_customMesh = false;
    int m_activeHandle = -1;
    float m_yaw = 22.0f;
    float m_pitch = 8.0f;
    float m_zoom = 1.0f;
    float m_camDist = 3.2f;
    float m_lightAzimuth = 40.0f;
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

    auto *poseRow = new QHBoxLayout();
    auto *cbPose = new QComboBox(root);
    cbPose->addItems({
        QStringLiteral("Pose: De pie"),
        QStringLiteral("Pose: Acción / Corriendo"),
        QStringLiteral("Pose: Sentado"),
        QStringLiteral("Pose: Salto dinámico"),
        QStringLiteral("Pose: Guardia / Combate")
    });
    auto *btnObj = new QPushButton(QStringLiteral(".OBJ/.STL"), root);
    poseRow->addWidget(cbPose, 1);
    poseRow->addWidget(btnObj);
    layout->addLayout(poseRow);

    auto *scanRow = new QHBoxLayout();
    auto *btnPhotoPose = new QPushButton(QStringLiteral("Escáner Foto → Pose"), root);
    btnPhotoPose->setToolTip(QStringLiteral("Analiza una foto de referencia y ajusta la pose del maniquí 3D"));
    scanRow->addWidget(btnPhotoPose);
    layout->addLayout(scanRow);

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
    addMiniSlider(QStringLiteral("Brazo Izq"), -150,  90,   0, [viewport](int v) { viewport->rig().lArmPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Brazo Der"), -150,  90,   0, [viewport](int v) { viewport->rig().rArmPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Pierna Izq"), -70,  95,   0, [viewport](int v) { viewport->rig().lLegPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Pierna Der"), -70,  95,   0, [viewport](int v) { viewport->rig().rLegPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Altura"),      70, 130, 100, [viewport](int v) { viewport->rig().heightScale = v / 100.0f; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Hombros"),     70, 140, 100, [viewport](int v) { viewport->rig().shoulderScale = v / 100.0f; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Persp.Manga"), 14,  50,  32, [viewport](int v) { viewport->setMangaFov(v / 10.0f); });
    addMiniSlider(QStringLiteral("Luz °"),        0, 360,  40, [viewport](int v) { viewport->setLightAzimuth(static_cast<float>(v)); });

    layout->addWidget(rigBox);
    layout->addStretch(1);

    QObject::connect(cbPose, QOverload<int>::of(&QComboBox::currentIndexChanged), dock, [viewport](int idx) {
        viewport->setPose(idx);
    });
    QObject::connect(btnObj, &QPushButton::clicked, dock, [win, viewport]() {
        const QString path = QFileDialog::getOpenFileName(
            win, QStringLiteral("Cargar modelo 3D (.obj / .stl) — Marina Studio"),
            QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
            QStringLiteral("Modelos 3D (*.obj *.stl)"));
        if (!path.isEmpty()) {
            viewport->loadModel(path);
        }
    });
    QObject::connect(btnPhotoPose, &QPushButton::clicked, dock, [win, viewport]() {
        const QString path = QFileDialog::getOpenFileName(
            win, QStringLiteral("Seleccionar foto de pose — Marina Studio"),
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            QStringLiteral("Imágenes (*.png *.jpg *.jpeg *.webp)"));
        if (!path.isEmpty()) {
            QImage photo(path);
            if (!photo.isNull()) {
                viewport->applyRig(estimatePoseFromPhoto(photo));
            }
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
