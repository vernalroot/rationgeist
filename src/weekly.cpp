#include "weekly.h"
#include <QCryptographicHash>
#include <cmath>

QString Reading::percent() const {
    if (left > 0 && left < 1)
        return "<1";
    return QString::number(int(std::floor(left)));
}

Reading parseWeekly(const QJsonObject &result) {
    auto bucket = result["rateLimitsByLimitId"].toObject()["codex"].toObject();
    if (bucket.isEmpty())
        bucket = result["rateLimits"].toObject();
    const auto id = bucket["limitId"].toString();
    if (!id.isEmpty() && id != "codex")
        return {};
    for (auto name : {"primary", "secondary"}) {
        const auto w = bucket[name].toObject();
        if (w["windowDurationMins"].toInt() != 7 * 24 * 60)
            continue;
        const double used = w["usedPercent"].toDouble(-1);
        const qint64 reset = w["resetsAt"].toInteger();
        if (!std::isfinite(used) || used < 0 || reset <= 0 || reset > 253402300799LL)
            continue;
        const auto key = result["accountId"].toString().toUtf8();
        const auto hash = QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().left(24);
        return {qMax(0.0, 100.0 - used), reset, QString::fromLatin1(hash)};
    }
    return {};
}

QString countdown(qint64 s) {
    if (s <= 0)
        return "Due now";
    if (s < 3600)
        return QString("%1 min").arg((s + 59) / 60);
    if (s >= 86400)
        return QString("%1d %2h").arg(s / 86400).arg(s / 3600 % 24);
    return QString("%1h %2m").arg(s / 3600).arg(s / 60 % 60);
}

qint64 nextMinuteMs(qint64 reset, qint64 nowMs) {
    const auto diff = reset * 1000 - nowMs;
    // Aligned to the provider's reset second, including after suspend.
    if (diff <= 0)
        return 60000;
    const qint64 phase = (diff - 1) % 60000 + 1;
    if (diff >= 3600000)
        return (diff + 999) % 60000 + 1;
    return phase;
}

double weekPercentLeft(qint64 seconds) { return qBound(0., seconds / 604800. * 100., 100.); }

QString pace(const Reading &r, qint64 now) {
    if (now >= r.reset)
        return "Reset due · waiting for Codex";
    if (r.left == 0)
        return "Weekly limit reached";
    const int week = qRound(weekPercentLeft(r.reset - now));
    // Compare the displayed percentages. Using more than the elapsed share is ahead.
    const int delta = week - int(r.left);
    QString status = "On pace";
    if (delta != 0)
        status = QString("%1% %2 pace").arg(qAbs(delta)).arg(delta > 0 ? "ahead of" : "behind");
    return status + QString("\n%1% left · %2% of week left").arg(r.percent()).arg(week);
}

int cadence(const Preferences &p, bool empty, bool conserving) {
    const int normal = empty ? p.exhausted : p.active;
    return conserving ? qMax(normal, 30) : normal;
}

int AlertHistory::advance(const Reading &r, const QList<int> &levels) {
    if (!r.valid())
        return -1;
    if (r.reset != reset) {
        reset = r.reset;
        lowest = 101;
    }
    int trigger = lowest;
    for (int level : levels)
        if (r.left <= level)
            trigger = qMin(level, trigger);
    if (r.left == 0)
        trigger = 0;
    if (trigger >= lowest)
        return -1;
    lowest = trigger;
    return trigger;
}

QPoint fitPosition(QPoint p, QSize size, QRect a) {
    return {qBound(a.x(), p.x(), a.x() + qMax(0, a.width() - size.width())),
            qBound(a.y(), p.y(), a.y() + qMax(0, a.height() - size.height()))};
}
