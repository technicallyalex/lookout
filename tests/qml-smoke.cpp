// SPDX-License-Identifier: GPL-2.0-or-later
#include "glyph-provider.hpp"
#include "shared-preview.hpp"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItemGrabResult>
#include <QQuickStyle>
#include <QtQuickTest/quicktest.h>

class SmokeSetup final : public QObject {
 Q_OBJECT
public:
 Q_INVOKABLE QColor pixel(QObject *snapshot, int x, int y) const
 {
  const auto *result = qobject_cast<QQuickItemGrabResult *>(snapshot);
  if (!result)
   return {};
  const auto image = result->image();
  return image.valid(x, y) ? image.pixelColor(x, y) : QColor();
 }

public slots:
 void applicationAvailable()
 {
  QQuickStyle::setStyle("Fusion");
  qmlRegisterType<SharedPreview>("Lookout", 1, 0, "SharedPreview");
 }

 void qmlEngineAvailable(QQmlEngine *engine)
 {
  engine->addImageProvider("glyph", new Glyphs);
  engine->rootContext()->setContextProperty("qaImage", this);
  const auto snapshotDirectory=qEnvironmentVariable("LOOKOUT_QA_SNAPSHOTS");
  engine->rootContext()->setContextProperty("snapshotDirectory",snapshotDirectory);
  QFile paletteFixtures(QDir(snapshotDirectory).filePath("panel-theme-fixtures.json"));
  const auto themes=!snapshotDirectory.isEmpty() && paletteFixtures.open(QIODevice::ReadOnly)
   ?QJsonDocument::fromJson(paletteFixtures.readAll()).toVariant():QVariant(QVariantList{});
  engine->rootContext()->setContextProperty("panelThemeFixtures",themes);
 }
};

QUICK_TEST_MAIN_WITH_SETUP(lookout_qml, SmokeSetup)

#include "qml-smoke.moc"
