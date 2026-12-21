#pragma once
#include <QJsonObject>
#include <QList>
#include <QRect>
#include <QString>

struct Reading {
    double left = -1;
    qint64 reset = 0; // UTC, seconds since epoch
    QString account;
    bool valid() const { return left >= 0 && reset > 0; }
    QString percent() const;
};

struct Preferences {
    QString theme = "Nightshade";
    int dialNotches = 7;
    int opacity = 70;
    int active = 5;
    int exhausted = 15;
    QList<int> alerts{50, 25, 10, 5};
    bool notify = true;
    bool pinned = false;
    bool motion = true;
    QString codexPath;
};

Reading parseWeekly(const QJsonObject &result);
QString countdown(qint64 seconds);
double weekPercentLeft(qint64 seconds);
QString pace(const Reading &r, qint64 now);
int cadence(const Preferences &p, bool empty, bool conserving);
qint64 nextMinuteMs(qint64 reset, qint64 nowMs);
QPoint fitPosition(QPoint point, QSize size, QRect workArea);

// Record the lowest threshold reached for each account and reset. A jump
// across several thresholds produces only the most urgent notification.
struct AlertHistory {
    qint64 reset = 0;
    int lowest = 101;
    int advance(const Reading &r, const QList<int> &levels);
};
