#include "weekly.h"
#include "geometry.h"
#include <QDebug>

#define CHECK(expr)                                                                                    \
    do {                                                                                               \
        if (!(expr)) {                                                                                 \
            qCritical() << "Failed at" << __LINE__ << #expr;                                           \
            return 1;                                                                                  \
        }                                                                                              \
    } while (false)
int main() {
    const qint64 t = 1893456017;
    QJsonObject week{{"usedPercent", 32}, {"windowDurationMins", 10080}, {"resetsAt", t}};
    QJsonObject shortWindow{{"usedPercent", 6}, {"windowDurationMins", 300}, {"resetsAt", t}};
    QJsonObject raw{{"rateLimits", QJsonObject{{"primary", week}}}};
    CHECK(parseWeekly(raw).left == 68);
    QJsonObject codex{{"primary", shortWindow}, {"secondary", week}};
    raw["rateLimits"] = QJsonObject{{"primary", shortWindow}};
    CHECK(!parseWeekly(raw).valid());
    raw["rateLimitsByLimitId"] = QJsonObject{{"codex", codex}};
    auto r = parseWeekly(raw);
    CHECK(r.left == 68 && r.reset == t);
    CHECK(pace(r, t - 62 * 3600).startsWith("31% behind pace"));
    r.left = 25;
    CHECK(pace(r, t - 62 * 3600).startsWith("12% ahead of pace"));
    const qint64 eightyFour = 604800 * 84 / 100;
    CHECK(weekPercentLeft(eightyFour) == 84);
    CHECK(weekPercentLeft(-1) == 0 && weekPercentLeft(604801) == 100);
    CHECK(weekPercentLeft(1512) == .25);
    r.left = 80;
    CHECK(pace(r, t - eightyFour) == "4% ahead of pace\n80% left · 84% of week left");
    r.left = 88;
    CHECK(pace(r, t - eightyFour) == "4% behind pace\n88% left · 84% of week left");
    r.left = 84;
    CHECK(pace(r, t - eightyFour).startsWith("On pace"));
    CHECK(pace(r, t) == "Reset due · waiting for Codex");
    r.left = 0;
    CHECK(pace(r, t - eightyFour) == "Weekly limit reached");
    r.left = 50;
    CHECK(pace(r, t - 302400).startsWith("On pace"));
    week.remove("resetsAt");
    CHECK(!parseWeekly({{"rateLimits", QJsonObject{{"primary", week}}}}).valid());
    CHECK(countdown(223200) == "2d 14h");
    CHECK(countdown(3600) == "1h 0m");
    CHECK(countdown(3599) == "60 min");
    CHECK(countdown(2470) == "42 min");
    CHECK(countdown(60) == "1 min");
    CHECK(countdown(1) == "1 min");
    CHECK(countdown(0) == "Due now");
    CHECK(nextMinuteMs(t, t * 1000 - 61947) == 1947);
    CHECK(nextMinuteMs(t, t * 1000 - 60000) == 60000);
    CHECK(nextMinuteMs(t, t * 1000 - 60) == 60);
    CHECK(nextMinuteMs(t, t * 1000 - 3600000) == 1000);
    Preferences p;
    CHECK(cadence(p, true, false) == 15);
    CHECK(cadence(p, false, true) == 30);
    p.exhausted = 45;
    CHECK(cadence(p, true, true) == 45);
    CHECK(cadence(p, false, false) == 5);
    AlertHistory h;
    CHECK(h.advance(r, p.alerts) == 50);
    CHECK(h.advance(r, p.alerts) == -1);
    r.left = 8;
    CHECK(h.advance(r, p.alerts) == 10);
    r.left = 5;
    CHECK(h.advance(r, p.alerts) == 5);
    r.left = 0;
    CHECK(h.advance(r, p.alerts) == 0);
    CHECK(h.advance(r, p.alerts) == -1);
    r.reset += 604800;
    r.left = 24;
    CHECK(h.advance(r, p.alerts) == 25);
    CHECK(fitPosition({3000, -20}, {168, 188}, {-1920, 20, 1920, 1060}) == QPoint(-168, 20));
    CHECK(fitPosition({1900, 990}, {168, 188}, {0, 0, 1920, 1080}) == QPoint(1752, 892));
    using namespace DialGeometry;
    const QRect base(420, 300, 168, 188);
    CHECK(sizeForWidth(1) == QSize(126, 141));
    CHECK(sizeForWidth(1680) == QSize(1680, 1880));
    CHECK(logicalPoint({252, 282}, {126, 114}) == QPointF(84, 76));
    for (double scale : {.75, 1., 1.5, 3.5}) {
        const auto size = sizeForWidth(qRound(original.width() * scale));
        for (auto pt : {center, QPointF(84, 101), QPointF(22, 76), QPointF(84, 14), QPointF(125, 120)})
            CHECK(onDial(size, pt * scale));
        for (auto pt : {QPointF(21, 76), QPointF(30, 22), QPointF(84, 161)})
            CHECK(!onDial(size, pt * scale));
    }
    const QSize tip(300, 110);
    const QRect area(0, 0, 1024, 768);
    CHECK(tipPosition(base, tip, area) == QPoint(600, 321));
    CHECK(tipPosition({850, 0, 168, 188}, tip, area) == QPoint(538, 21));
    const QRect narrow(-400, 0, 400, 768);
    for (int y : {0, 580}) {
        const QRect widget(-280, y, 168, 188);
        const QRect popup(tipPosition(widget, tip, narrow), tip);
        CHECK(narrow.contains(popup) && !widget.intersects(popup));
    }
    for (auto side : {QPoint(0, 94), QPoint(168, 94), QPoint(84, 0), QPoint(84, 188)})
        CHECK(!cornerAt(original, side));
    for (int x : {-1, 1})
        for (int y : {-1, 1}) {
            const auto corner = cornerAt(original, {84. + x * 74, 94. + y * 84});
            CHECK(corner ==
                  ((x < 0 ? Qt::LeftEdge : Qt::RightEdge) | (y < 0 ? Qt::TopEdge : Qt::BottomEdge)));
            CHECK(resizeFrom(base, corner, {x * 84, y * 94}) ==
                  QRect(x < 0 ? 336 : 420, y < 0 ? 206 : 300, 252, 282));
            CHECK(resizeFrom(base, corner, {-x * 500, -y * 500}) ==
                  QRect(x < 0 ? 462 : 420, y < 0 ? 347 : 300, 126, 141));
        }
    const QRect monitor(-1024, 20, 1024, 752);
    CHECK(restore(monitor, {1920, 1080}, {1200, 900}, 1680) == QRect(-672, 20, 672, 752));
    CHECK(restore(monitor, monitor.size(), {-500, 450}, 1680) == QRect(-1024, 20, 1680, 1880));
    return 0;
}
