// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QWidget>
#include <map>
#include <memory>

class AudioLevels final : public QWidget {
public:
 explicit AudioLevels(QWidget *parent);
 ~AudioLevels() override;
 static QJsonArray sources();
 void selectSources(const QStringList &ids);
 void setDbScaleVisible(bool visible);
 bool dbScaleVisible() const { return showDbScale_; }
 QJsonArray readings(bool includeLevels=true) const;
 QJsonObject meterLevels() const;
 bool hasMeters() const { return !meters_.empty(); }
 QSize sizeHint() const override;
 int heightForWidth(int width) const override;

protected:
 void paintEvent(QPaintEvent *) override;

private:
 struct Meter;
 std::map<QString,std::unique_ptr<Meter>> meters_;
 bool showDbScale_=false;
};
