#pragma once
#include "weekly.h"
#include <QPainter>

struct Theme {
    QString name;
    QColor glass, rim, top, middle, tip, ink;
};
const QList<Theme> &themes();
Theme themeFor(const QString &name);

struct Frame {
    double left = -1;
    double weekLeft = -1;
    QString time;
    bool error = false;
    int hover = -1;
    double pulse = 0.5;
    double rotation = 0;
    double fading = 0;
    bool updateAvailable = false;
};
void drawDial(QPainter &p, const Preferences &prefs, const Frame &frame);
double pulseAt(double remaining, qint64 ms);
