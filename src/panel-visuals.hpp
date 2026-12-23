// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QColor>
#include <QPainter>
#include <QStringList>
#include <QWidget>
namespace LookoutVisuals {
constexpr int PanelRadius=8;
constexpr double BorderWidth=1.0;
constexpr int PreviewRadius=8;
QStringList themeIds();
QStringList themeNames();
QString themeId(const QString &saved,int legacyIndex);
QStringList chartStyleIds();
QStringList chartStyleNames();
QString chartStyleId(const QString &saved);
QPalette panelPalette(const QPalette &native,int design,bool dark);
QPalette overlayTheme(const QString &id,bool dark);
void paintCardSurface(QPainter &painter,const QRectF &rect,const QPalette &palette,int design,double opacity);
void roundWidget(QWidget *widget,int radius);
}
