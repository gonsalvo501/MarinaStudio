/*
 *  Marina Studio — About Application Dialog (Zero external branding, GPLv3)
 *  SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "kis_about_application.h"

#include <KAboutData>
#include <KLocalizedString>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

#include <kis_debug.h>

#include "kis_splash_screen.h"
#include "ui_wdgaboutapplication.h"

class Q_DECL_HIDDEN WdgAboutApplication : public QWidget, public Ui::WdgAboutApplication
{
public:
    WdgAboutApplication(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setupUi(this);
    }
};

KisAboutApplication::KisAboutApplication(QWidget *parent)
    : KoDialog(parent)
{
    setWindowTitle(QStringLiteral("Acerca de Marina Studio"));
    setButtons(KoDialog::Close);

    WdgAboutApplication *wdgTab = new WdgAboutApplication(this);

    KisSplashScreen *splash = new KisSplashScreen(true);
    splash->setWindowFlags(Qt::Widget);
    splash->displayLinks(true);

    wdgTab->aboutTab->layout()->addWidget(splash);

    wdgTab->lblAuthors->setText(QStringLiteral(
        "<html><head/><body>"
        "<h1 align=\"center\">Marina Studio</h1>"
        "<p align=\"center\">Estudio independiente de ilustración digital, cómic/manga, modelado 3D de referencia y animación 2D ilimitada, 100 % libre y sin suscripciones.</p>"
        "<p align=\"center\"><a href=\"https://gonsalvo501.github.io/MarinaStudio/\">Manual Oficial de Marina Studio</a> · "
        "<a href=\"https://github.com/gonsalvo501/MarinaStudio\">Repositorio en GitHub</a></p>"
        "</body></html>"));

    wdgTab->lblTranslators->setText(QStringLiteral(
        "<html><head/><body>"
        "<h1 align=\"center\"><b>Idiomas</b></h1>"
        "<p align=\"center\">Marina Studio incluye interfaz y documentación oficial completa en español y soporte multilingüe.</p>"
        "</body></html>"));

    wdgTab->lblKickstarter->setText(QStringLiteral(
        "<html><head/><body>"
        "<h1 align=\"center\">Software Libre sin Suscripciones</h1>"
        "<p align=\"center\">Marina Studio es gratuito para uso personal y comercial sin DRM, sin cuentas obligatorias y sin límites de fotogramas ni exportación.</p>"
        "</body></html>"));

    wdgTab->lblCredits->setText(QStringLiteral(
        "<html><head/><body>"
        "<h1 align=\"center\">Créditos</h1>"
        "<p align=\"center\">Desarrollado sobre tecnologías gráficas de código abierto bajo licencia GNU GPLv3, junto con el motor nativo de Marina Studio Pro/EX (Estudio 3D, Vector Lineart, Editorial Manga y Animación EX).</p>"
        "</body></html>"));

    QString license = QStringLiteral(
        "<html><head/><body>"
        "<h1 align=\"center\"><b>Tus Derechos (GNU GPLv3)</b></h1>"
        "<p>Marina Studio se distribuye bajo la Licencia Pública General GNU (GPL versión 3 o posterior).</p>"
        "<ul>"
        "<li>Eres libre de usar Marina Studio para cualquier propósito, incluido uso comercial.</li>"
        "<li>Tus ilustraciones, cómics y animaciones son 100 % de tu propiedad exclusiva.</li>"
        "<li>Puedes estudiar, modificar y redistribuir el código fuente libremente bajo GPLv3.</li>"
        "</ul><br/><hr/><pre>");

    QFile licenseFile(":/LICENSE");
    if (licenseFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream licenseText(&licenseFile);
        licenseText.setCodec("UTF-8");
        license.append(licenseText.readAll());
    }
    license.append(QStringLiteral("</pre></body></html>"));
    wdgTab->lblLicense->setText(license);

    QString thirdPartyHtml = QStringLiteral(
        "<html><head/><body>"
        "<h1 align=\"center\"><b>Bibliotecas de Código Abierto</b></h1>"
        "<p>Marina Studio integra bibliotecas libres de alto rendimiento (Qt, FFmpeg, LittleCMS, Eigen, Boost, OpenEXR, HarfBuzz, FreeType).</p>"
        "</body></html>");
    wdgTab->lblThirdParty->setText(thirdPartyHtml);

    setMainWidget(wdgTab);
    setMinimumSize(sizeHint());
    Q_ASSERT(layout());
    layout()->setSizeConstraint(QLayout::SetFixedSize);
}
