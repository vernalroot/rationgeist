#include "dial.h"
#include "geometry.h"
#include <QPainterPath>
#include <cmath>

const QList<Theme> &themes() {
    static const QList<Theme> all{
        {"Nightshade", "#16051f", "#ddb3ff", "#e2caff", "#953aff", "#fa73ff", "#f0ddff"},
        {"Moonstone", "#0e111a", "#d5e2ff", "#f9fcff", "#b1c8ff", "#ffffff", "#f2f5ff"},
        {"Absinthe", "#011b0d", "#baf6a4", "#faff54", "#91ff00", "#02ff8a", "#e5ffdd"},
        {"Glacier", "#041e35", "#abe4ff", "#a7efff", "#39e1ff", "#48ffae", "#dbf4ff"}};
    return all;
}
Theme themeFor(const QString &name) {
    for (const auto &t : themes())
        if (t.name == name)
            return t;
    return themes().first();
}
static QColor alpha(QColor c, double a) {
    c.setAlphaF(qBound(0., a, 1.));
    return c;
}
double pulseAt(double remaining, qint64 ms) {
    if (remaining <= 0 || remaining > 25)
        return 0;
    if (remaining <= 5) {
        const auto phase = (ms % 1700) / 1700.;
        auto beat = [phase](double peak) { return std::exp(-std::pow((phase - peak) / .083, 2)); };
        return beat(.17) + .73 * beat(.39);
    }
    return .5 - .5 * std::cos(2 * M_PI * ms / (remaining <= 10 ? 2300. : 4400.));
}

static void button(QPainter &p, int i, const QColor &ink, bool pin, bool hover, double rotation) {
    p.save();
    p.translate(39 + 45 * i, 161);
    p.setPen(Qt::NoPen);
    if (hover || pin) {
        p.setBrush(alpha(ink, hover ? .14 : .09));
        p.drawRoundedRect(QRectF(-17, -15, 34, 30), 9, 9);
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(hover ? QColor(Qt::white) : ink, 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (i == 0) {
        p.rotate(rotation);
        p.drawArc(QRectF(-6.75, -6.75, 13.5, 13.5), 22 * 16, 310 * 16);
        p.drawPolyline(QPolygonF{{2, -2}, {6.5, -2}, {6.5, -6.5}});
    } else if (i == 1) {
        p.rotate(45);
        if (pin)
            p.setBrush(alpha(ink, .55));
        p.drawPolygon(
            QPolygonF{{-4.7, -8}, {4.7, -8}, {3, -5.5}, {3, 0}, {6, 3}, {-6, 3}, {-3, 0}, {-3, -5.5}});
        p.drawLine(QPointF(0, 3), QPointF(0, 10));
    } else {
        QPainterPath path;
        for (int j = 0; j < 8; j++) {
            for (int k = 0; k < 4; k++) {
                const double a = (j * 45 + (k - 1.5) * 10) * M_PI / 180;
                const double r = (k == 1 || k == 2) ? 8.8 : 6.7;
                const QPointF v(r * std::cos(a), r * std::sin(a));
                if (path.isEmpty() && j == 0 && k == 0)
                    path.moveTo(v);
                else
                    path.lineTo(v);
            }
        }
        path.closeSubpath();
        p.drawPath(path);
        p.drawEllipse(QPointF(0, 0), 2.9, 2.9);
    }
    p.restore();
}

static QPointF onTrack(double percent) {
    const double angle = percent * .02 * M_PI;
    return DialGeometry::trackRadius * QPointF(std::sin(angle), -std::cos(angle));
}

static void paceStar(QPainter &p, double percent) {
    p.save();
    p.translate(onTrack(percent));
    QPainterPath star;
    star.moveTo(0, -4.35);
    star.cubicTo(.55, -1.37, 1.27, -.5, 3.78, 0);
    star.cubicTo(1.27, .5, .55, 1.37, 0, 4.35);
    star.cubicTo(-.55, 1.37, -1.27, .5, -3.78, 0);
    star.cubicTo(-1.27, -.5, -.55, -1.37, 0, -4.35);
    star.closeSubpath();
    // The same marker must read against both the dim track and the bright arc.
    p.setBrush(Qt::white);
    p.setPen(QPen(QColor(18, 10, 32, 170), 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(star);
    p.setPen(QPen(Qt::white, .32, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(star);
    p.restore();
}

static QFont face(int px) {
    QFont f("DejaVu Sans");
    f.setPixelSize(px);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

void drawDial(QPainter &p, const Preferences &prefs, const Frame &f) {
    p.save();
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    Theme t = themeFor(prefs.theme);
    const bool empty = f.left == 0;
    const bool alert = f.left > 0 && f.left <= 25;
    const bool danger = alert && f.left <= 10;
    const bool critical = danger && f.left <= 5;
    if (empty) {
        t.glass = "#13151c";
        t.ink = "#b8becd";
        t.rim = "#a1a7bd";
    } else if (critical) {
        t.top = "#ff174a";
        t.middle = "#ff0035";
        t.tip = "#dc002a";
    } else if (danger) {
        t.top = "#ff794c";
        t.middle = "#ff4128";
        t.tip = "#ff2f12";
    } else if (alert) {
        t.top = "#ffc251";
        t.middle = "#ff850a";
        t.tip = "#ff6508";
    }
    const QRectF glass(.85, .85, 166.3, 186.3);
    QLinearGradient edge(18, 0, 145, 188);
    edge.setColorAt(0, Qt::white);
    edge.setColorAt(.17, alpha(t.rim, .7));
    edge.setColorAt(.5, alpha(t.rim, .25));
    edge.setColorAt(.89, alpha(t.rim, .66));
    edge.setColorAt(1, alpha(t.rim, .32));
    p.setPen(QPen(edge, 1.2));
    p.setBrush(alpha(t.glass, prefs.opacity / 100.));
    p.drawRoundedRect(glass, 31, 31);
    QRadialGradient gloss(21, -13, 104);
    gloss.setColorAt(0, alpha(Qt::white, .26));
    gloss.setColorAt(.56, alpha(t.rim, .04));
    gloss.setColorAt(1, Qt::transparent);
    p.setPen(Qt::NoPen);
    p.setBrush(gloss);
    p.drawRoundedRect(glass, 31, 31);
    p.setBrush(Qt::NoBrush);
    for (int i = 1; i <= 7; i++) {
        p.setPen(QPen(alpha(t.rim, .11 / (i * .85)), 1.05));
        p.drawRoundedRect(glass.adjusted(i, i, -i, -i), 31 - i, 31 - i);
    }
    p.save();
    p.translate(DialGeometry::center);
    auto ring = [&](QBrush brush, double width, double radius = DialGeometry::trackRadius,
                    double percent = 100.) {
        p.setPen(QPen(brush, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawArc(QRectF(-radius, -radius, 2 * radius, 2 * radius), 90 * 16,
                  -qRound(360 * 16 * percent / 100));
    };
    ring(alpha(danger ? t.middle : t.rim, empty ? .12 : .215), DialGeometry::trackWidth);
    if (alert || f.fading > 0) {
        const double intensity = empty ? .44 * f.fading
                                       : (critical ? .53
                                          : danger ? .30
                                                   : .14) *
                                             (.24 + .76 * f.pulse);
        for (int i = 0; i < 10; i++)
            ring(alpha(empty ? QColor("#ff0035") : t.middle, intensity * .11), 9 + 2 * i);
    }
    p.save();
    p.setPen(QPen(alpha(t.ink, empty ? .42 : .88), .94, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < prefs.dialNotches; i++) {
        p.drawLine(QPointF(0, -53), QPointF(0, -49));
        p.rotate(360.0 / prefs.dialNotches);
    }
    p.restore();
    if (f.left > 0) {
        QLinearGradient color(0, -59, 0, 59);
        color.setColorAt(0, t.top);
        color.setColorAt(.38, t.middle);
        color.setColorAt(1, t.tip);
        const double bloom = alert ? .52 + f.pulse * .52 : .76;
        for (int i = 0; i < 7; i++) {
            p.setOpacity(.17 * bloom * (1. - i / 8.));
            ring(color, 9 + 2 * i, DialGeometry::trackRadius, f.left);
        }
        p.setOpacity(1);
        ring(color, DialGeometry::trackWidth, DialGeometry::trackRadius, f.left);
        ring(alpha(Qt::white, .61), .85, 61.55, f.left);
        ring(alpha(Qt::white, .30), .65, 56.5, f.left);
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(Qt::white, .84));
        p.drawEllipse(onTrack(f.left), 2.3, 2.3);
        if (f.weekLeft >= 0)
            paceStar(p, f.weekLeft);
    }
    p.setPen(empty ? QColor("#d2d6df") : Qt::white);
    if (f.left > 0) {
        const QString digits = Reading{f.left, 0, {}}.percent();
        QFont font = face(digits.length() > 2 ? 34 : 41);
        font.setLetterSpacing(QFont::AbsoluteSpacing, -2.0);
        const QFont small = face(23);
        const double x = QFontMetricsF(font).horizontalAdvance(digits);
        const double start = -(x + QFontMetricsF(small).horizontalAdvance("%") + 1) / 2;
        p.setFont(font);
        p.drawText(QPointF(start, 7), digits);
        p.setFont(small);
        p.drawText(QPointF(start + x + 1, 7), "%");
    } else {
        p.setFont(face(empty ? 24 : 28));
        p.drawText(QRectF(-58, empty ? -8 : -30, 116, 36), Qt::AlignCenter, empty ? f.time : "—");
    }
    const auto label = empty ? QString("Resets in") : f.time;
    p.setFont(face(empty ? 11 : 12));
    const double left = -(p.fontMetrics().horizontalAdvance(label) + (f.left >= 0 ? 17 : 0)) / 2.;
    const double cy = empty ? -14 : 25;
    p.setPen(t.ink);
    if (f.left >= 0) {
        const QPointF c(left + 6, cy);
        p.setPen(QPen(t.ink, 1.15, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, 5.9, 5.9);
        p.drawPolyline(QPolygonF{c + QPointF(0, -3.25), c, c + QPointF(3, 0)});
    }
    p.drawText(QPointF(left + (f.left >= 0 ? 17 : 0), cy + 4.3), label);
    p.restore();
    for (int i = 0; i < 3; i++) {
        bool pin = i == 1 && prefs.pinned;
        button(p, i, pin ? t.top : t.ink, pin, f.hover == i, f.rotation);
    }
    if (f.updateAvailable) {
        p.setPen(QPen(t.glass, 1.25));
        p.setBrush(QColor("#72ffe0"));
        p.drawEllipse(QPointF(139, 152), 4., 4.);
    }
    if (f.error) {
        p.setPen(QPen(t.glass, 1));
        p.setBrush(QColor("#ffb665"));
        p.drawEllipse(QPointF(49, 153), 3.65, 3.65);
    }
    p.restore();
}
