// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QFile>
#include <QPainter>
#include <QQuickImageProvider>
#include <QRegularExpression>
#include <QSvgRenderer>

class Glyphs final : public QQuickImageProvider {
public:
 Glyphs() : QQuickImageProvider(Image) {}

 QImage requestImage(const QString &id, QSize *size, const QSize &requested) override
 {
  const auto fields=id.split('/');
  const QString name=fields.value(0);
  static const QRegularExpression safe("^[a-z-]+$");
  if(!safe.match(name).hasMatch())return {};

  const QSize target=requested.isValid()?requested:QSize(96,96);
  if(size)*size=target;
  QImage image(target.boundedTo(QSize(512,512)),QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  const QString theme=fields.value(2)=="dark"?"dark/":"light/";
  const QString shared=":/quick/settings-icons/"+name+".svg";
  const QString themed=":/lookout/icons/"+theme+name+".svg";
  QSvgRenderer svg(QFile::exists(shared)?shared:QFile::exists(themed)?themed:":/lookout/icons/"+name+".svg");
  QPainter painter(&image);
  painter.setRenderHint(QPainter::Antialiasing);
  svg.render(&painter);
  const QColor color('#'+fields.value(1));
  if(color.isValid()){
   painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
   painter.fillRect(image.rect(),color);
  }
  return image;
 }
};
