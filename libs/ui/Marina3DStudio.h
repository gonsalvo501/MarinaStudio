/*
 * Marina Studio — Interactive 3D Pose & Reference Studio + LT Lineart Converter
 * Features:
 *   - Articulated 3D human mannequin with 5 presets + manual joint sliders
 *   - Body proportions (height / shoulder width / head scale) & Manga Perspective FOV
 *   - Wavefront .obj 3D model loader
 *   - 360° mouse orbit + zoom + adjustable directional lighting
 *   - 1-click "Estampar 3D" & "Convertir a Lineart (LT)" (Sobel edge extraction)
 */

#ifndef MARINASTUDIO_3D_STUDIO_H
#define MARINASTUDIO_3D_STUDIO_H

#include <algorithm>
#include <cmath>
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
    float rArmPitch = 0.0f;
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
    if (poseIndex == 1) { // Acción / Corriendo
        r.lArmPitch = -48; r.rArmPitch = 52; r.lLegPitch = 42; r.rLegPitch = -38; r.torsoBend = 14; r.headYaw = -12;
    } else if (poseIndex == 2) { // Sentado
        r.lArmPitch = 25; r.rArmPitch = 25; r.lLegPitch = 82; r.rLegPitch = 82; r.torsoBend = -5;
    } else if (poseIndex == 3) { // Salto dinámico
        r.lArmPitch = -125; r.rArmPitch = -110; r.lLegPitch = 36; r.rLegPitch = -26; r.torsoBend = -12;
    } else if (poseIndex == 4) { // Guardia / Combate
        r.lArmPitch = 65; r.rArmPitch = 45; r.lLegPitch = 22; r.rLegPitch = -22; r.torsoBend = 10; r.headYaw = 18;
    }
    return r;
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
    addBox(m, QVector3D(-armX, 0.34f * hs, 0.0f), QVector3D(0.065f, 0.17f * hs, 0.065f), QVector3D(r.lArmPitch, 0, -12), body);
    addBox(m, QVector3D(-armX - 0.04f, 0.02f * hs, std::sin(r.lArmPitch * 0.0174f) * 0.24f), QVector3D(0.055f, 0.16f * hs, 0.055f), QVector3D(r.lArmPitch * 1.15f, 0, -12), headCol);

    addBox(m, QVector3D( armX, 0.34f * hs, 0.0f), QVector3D(0.065f, 0.17f * hs, 0.065f), QVector3D(r.rArmPitch, 0, 12), body);
    addBox(m, QVector3D( armX + 0.04f, 0.02f * hs, std::sin(r.rArmPitch * 0.0174f) * 0.24f), QVector3D(0.055f, 0.16f * hs, 0.055f), QVector3D(r.rArmPitch * 1.15f, 0, 12), headCol);

    addBox(m, QVector3D(-0.11f * ss, -0.28f * hs, std::sin(r.lLegPitch * 0.0174f) * 0.15f), QVector3D(0.08f, 0.21f * hs, 0.08f), QVector3D(r.lLegPitch, 0, 0), body);
    addBox(m, QVector3D(-0.11f * ss, -0.68f * hs, std::sin(r.lLegPitch * 0.0174f) * 0.28f), QVector3D(0.065f, 0.20f * hs, 0.065f), QVector3D(r.lLegPitch * 0.5f, 0, 0), joint);

    addBox(m, QVector3D( 0.11f * ss, -0.28f * hs, std::sin(r.rLegPitch * 0.0174f) * 0.15f), QVector3D(0.08f, 0.21f * hs, 0.08f), QVector3D(r.rLegPitch, 0, 0), body);
    addBox(m, QVector3D( 0.11f * ss, -0.68f * hs, std::sin(r.rLegPitch * 0.0174f) * 0.28f), QVector3D(0.065f, 0.20f * hs, 0.065f), QVector3D(r.rLegPitch * 0.5f, 0, 0), joint);

    return m;
}

inline bool loadObjFile(const QString &filePath, std::vector<Tri3D> &outMesh)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    std::vector<QVector3D> verts;
    std::vector<Tri3D> tris;
    QTextStream in(&f);

    QVector3D minV(1e9f, 1e9f, 1e9f), maxV(-1e9f, -1e9f, -1e9f);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(QStringLiteral("v "))) {
            const QStringList parts = line.split(QRegExp(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 4) {
                QVector3D v(parts[1].toFloat(), parts[2].toFloat(), parts[3].toFloat());
                verts.push_back(v);
                minV.setX(std::min(minV.x(), v.x())); minV.setY(std::min(minV.y(), v.y())); minV.setZ(std::min(minV.z(), v.z()));
                maxV.setX(std::max(maxV.x(), v.x())); maxV.setY(std::max(maxV.y(), v.y())); maxV.setZ(std::max(maxV.z(), v.z()));
            }
        } else if (line.startsWith(QStringLiteral("f "))) {
            const QStringList parts = line.split(QRegExp(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            std::vector<int> idx;
            for (int i = 1; i < parts.size(); ++i) {
                const int vi = parts[i].section(QLatin1Char('/'), 0, 0).toInt();
                if (vi > 0 && vi <= static_cast<int>(verts.size())) {
                    idx.push_back(vi - 1);
                }
            }
            for (size_t i = 1; i + 1 < idx.size(); ++i) {
                tris.push_back({verts[idx[0]], verts[idx[i]], verts[idx[i + 1]], QColor(208, 214, 224)});
            }
        }
    }

    if (tris.empty()) {
        return false;
    }

    const QVector3D center = (minV + maxV) * 0.5f;
    const QVector3D span = maxV - minV;
    const float maxDim = std::max({0.001f, span.x(), span.y(), span.z()});
    const float scale = 1.6f / maxDim;

    outMesh.clear();
    outMesh.reserve(tris.size());
    for (const auto &t : tris) {
        outMesh.push_back({(t.a - center) * scale, (t.b - center) * scale, (t.c - center) * scale, t.baseColor});
    }
    return true;
}

inline QImage extractSobelLineart(const QImage &src)
{
    const int w = src.width();
    const int h = src.height();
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
                const int alpha = std::min(255, (mag - 30) * 2);
                dst[x] = qRgba(12, 12, 16, alpha);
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
        setMinimumHeight(185);
        setMouseTracking(true);
        m_rig = presetRig(0);
        m_mesh = buildMannequinFromRig(m_rig);
    }

    MannequinRig &rig() { return m_rig; }

    void rebuildMannequin()
    {
        m_customObj = false;
        m_mesh = buildMannequinFromRig(m_rig);
        update();
    }

    void setPose(int poseIdx)
    {
        const float hs = m_rig.heightScale;
        const float ss = m_rig.shoulderScale;
        const float hd = m_rig.headScale;
        m_rig = presetRig(poseIdx);
        m_rig.heightScale = hs;
        m_rig.shoulderScale = ss;
        m_rig.headScale = hd;
        rebuildMannequin();
    }

    bool loadObj(const QString &path)
    {
        std::vector<Tri3D> loaded;
        if (loadObjFile(path, loaded)) {
            m_mesh = std::move(loaded);
            m_customObj = true;
            update();
            return true;
        }
        return false;
    }

    void setLightAzimuth(float deg) { m_lightAzimuth = deg; update(); }
    void setMangaFov(float camDist) { m_camDist = camDist; update(); }

    QImage renderToImage(int targetW, int targetH, bool transparentBg) const
    {
        QImage img(targetW, targetH, QImage::Format_ARGB32);
        img.fill(transparentBg ? Qt::transparent : QColor(30, 32, 38));

        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);

        const float lr = m_lightAzimuth * static_cast<float>(M_PI / 180.0);
        const QVector3D lightDir = QVector3D(std::cos(lr), 0.7f, std::sin(lr)).normalized();

        struct ProjectedTri {
            QPolygonF poly;
            float depth;
            QColor color;
        };

        std::vector<ProjectedTri> drawList;
        drawList.reserve(m_mesh.size());

        const float scale = std::min(targetW, targetH) * 0.44f * m_zoom;
        const float cx = targetW * 0.5f;
        const float cy = targetH * 0.5f;

        auto xform = [&](const QVector3D &v) {
            return rotX(rotY(v, m_yaw), m_pitch);
        };

        for (const auto &tri : m_mesh) {
            const QVector3D va = xform(tri.a);
            const QVector3D vb = xform(tri.b);
            const QVector3D vc = xform(tri.c);

            const QVector3D n = QVector3D::crossProduct(vb - va, vc - va).normalized();
            if (n.z() < -0.15f) {
                continue;
            }

            const float diff = std::max(0.18f, std::min(1.0f, 0.25f + 0.75f * std::max(0.0f, QVector3D::dotProduct(n, lightDir))));
            const QColor shaded(
                static_cast<int>(tri.baseColor.red() * diff),
                static_cast<int>(tri.baseColor.green() * diff),
                static_cast<int>(tri.baseColor.blue() * diff));

            auto proj = [&](const QVector3D &v) {
                const float z = std::max(0.45f, m_camDist - v.z());
                const float f = m_camDist / z;
                return QPointF(cx + v.x() * scale * f, cy - v.y() * scale * f);
            };

            QPolygonF poly;
            poly << proj(va) << proj(vb) << proj(vc);
            const float avgZ = (va.z() + vb.z() + vc.z()) / 3.0f;
            drawList.push_back({poly, avgZ, shaded});
        }

        std::sort(drawList.begin(), drawList.end(), [](const ProjectedTri &a, const ProjectedTri &b) {
            return a.depth < b.depth;
        });

        p.setPen(QPen(QColor(22, 24, 30, 140), 1));
        for (const auto &d : drawList) {
            p.setBrush(d.color);
            p.drawPolygon(d.poly);
        }
        p.end();
        return img;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.drawImage(0, 0, renderToImage(width(), height(), false));
    }

    void mousePressEvent(QMouseEvent *e) override { m_lastPos = e->pos(); }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (e->buttons() & Qt::LeftButton) {
            const QPoint delta = e->pos() - m_lastPos;
            m_yaw += delta.x() * 0.7f;
            m_pitch = std::max(-85.0f, std::min(85.0f, m_pitch + delta.y() * 0.7f));
            m_lastPos = e->pos();
            update();
        }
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
    bool m_customObj = false;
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

    auto *dock = new QDockWidget(QStringLiteral("Estudio 3D + LT"), win);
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
    auto *btnObj = new QPushButton(QStringLiteral(".OBJ"), root);
    poseRow->addWidget(cbPose, 1);
    poseRow->addWidget(btnObj);
    layout->addLayout(poseRow);

    auto *actRow = new QHBoxLayout();
    auto *btnStamp = new QPushButton(QStringLiteral("Estampar 3D"), root);
    auto *btnLT    = new QPushButton(QStringLiteral("Lineart (LT)"), root);
    actRow->addWidget(btnStamp);
    actRow->addWidget(btnLT);
    layout->addLayout(actRow);

    // Interactive joint & proportion controls
    auto *rigBox = new QGroupBox(QStringLiteral("Huesos, Proporciones y Perspectiva"), root);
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

    addMiniSlider(QStringLiteral("Cabeza"),    -70,  70,  0, [viewport](int v) { viewport->rig().headYaw = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Torso"),     -45,  45,  0, [viewport](int v) { viewport->rig().torsoBend = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Brazo Izq"), -150, 90,  0, [viewport](int v) { viewport->rig().lArmPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Brazo Der"), -150, 90,  0, [viewport](int v) { viewport->rig().rArmPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Pierna Izq"),-70,  95,  0, [viewport](int v) { viewport->rig().lLegPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Pierna Der"),-70,  95,  0, [viewport](int v) { viewport->rig().rLegPitch = v; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Altura"),     70, 130, 100,[viewport](int v) { viewport->rig().heightScale = v / 100.0f; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Hombros"),    70, 140, 100,[viewport](int v) { viewport->rig().shoulderScale = v / 100.0f; viewport->rebuildMannequin(); });
    addMiniSlider(QStringLiteral("Persp.Manga"),14,  50,  32,[viewport](int v) { viewport->setMangaFov(v / 10.0f); });
    addMiniSlider(QStringLiteral("Luz °"),       0, 360,  40,[viewport](int v) { viewport->setLightAzimuth(static_cast<float>(v)); });

    layout->addWidget(rigBox);
    layout->addStretch(1);

    QObject::connect(cbPose, QOverload<int>::of(&QComboBox::currentIndexChanged), dock, [viewport](int idx) {
        viewport->setPose(idx);
    });
    QObject::connect(btnObj, &QPushButton::clicked, dock, [win, viewport]() {
        const QString path = QFileDialog::getOpenFileName(
            win, QStringLiteral("Cargar modelo 3D (.obj) — Marina Studio"),
            QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
            QStringLiteral("Modelos 3D OBJ (*.obj)"));
        if (!path.isEmpty()) {
            viewport->loadObj(path);
        }
    });
    QObject::connect(btnStamp, &QPushButton::clicked, dock, [vm, viewport]() {
        if (!vm || !vm->image()) return;
        QImage render = viewport->renderToImage(vm->image()->width(), vm->image()->height(), true);
        MarinaComicStudio::addQImageAsNewLayer(vm, render, QStringLiteral("Referencia 3D"));
    });
    QObject::connect(btnLT, &QPushButton::clicked, dock, [vm, viewport]() {
        if (!vm || !vm->image()) return;
        QImage render = viewport->renderToImage(vm->image()->width(), vm->image()->height(), true);
        QImage lineart = extractSobelLineart(render);
        MarinaComicStudio::addQImageAsNewLayer(vm, lineart, QStringLiteral("Lineart 3D (LT)"));
    });

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

} // namespace Marina3DStudio

#endif // MARINASTUDIO_3D_STUDIO_H
