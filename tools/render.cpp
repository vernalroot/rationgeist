// Generate the README illustrations using the actual widget and settings views.
// Run with QT_QPA_PLATFORM=offscreen and an empty XDG_CONFIG_HOME.
#include "dial.h"
#include "settings.h"
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QPainterPath>
#include <cmath>

static void glow(QPainter &p, QPointF point, int radius, QColor color, int opacity) {
    QRadialGradient g(point, radius);
    color.setAlpha(opacity);
    g.setColorAt(0, color);
    color.setAlpha(0);
    g.setColorAt(1, color);
    p.fillRect(QRectF(point.x() - radius, point.y() - radius, radius * 2, radius * 2), g);
}
static void silk(QPainter &p, QRect rect, const Theme &t) {
    p.save();
    p.setClipRect(rect);
    p.translate(rect.topLeft());
    p.scale(rect.width() / 800., rect.height() / 260.);
    p.fillRect(QRect(0, 0, 800, 260), t.glass.darker(162));
    glow(p, {530, 127}, 324, t.middle, 58);
    glow(p, {167, 260}, 170, t.tip, 18);
    glow(p, {706, -50}, 180, t.tip, 38);
    for (int band = 0; band < 3; band++) {
        for (int i = 0; i < 80; i++) {
            const auto color = band == 0 ? t.tip : (band == 1 ? t.middle : t.top);
            QPainterPath curve;
            double s = i / 80.;
            if (band == 0) {
                curve.moveTo(-50, 320 - 40 * s);
                curve.cubicTo(362, 370 - 140 * s, 580, 106 + 70 * s, 840, -76 + 130 * s);
            } else if (band == 1) {
                curve.moveTo(50, 335);
                curve.cubicTo(438, 230 - 51 * s, 431, 122 - 100 * s, 658, -45);
            } else {
                curve.moveTo(350, 320);
                curve.cubicTo(563, 129 + 143 * s, 604, 303 - 34 * s, 860, 42 + 127 * s);
            }
            auto ink = color;
            ink.setAlphaF((i == 0 ? .31 : .022) * (1 - s));
            p.setPen(QPen(ink, i == 0 ? .7 : 1.2));
            p.drawPath(curve);
        }
    }
    p.restore();
}
static void dial(QPainter &p, int x, int y, double scale, QString skin, double value = 68,
                 int seconds = 62 * 3600) {
    p.save();
    p.translate(x, y);
    p.scale(scale, scale);
    Preferences preferences;
    preferences.theme = skin;
    Frame frame;
    frame.left = value;
    frame.time = countdown(seconds);
    frame.weekLeft = weekPercentLeft(seconds);
    frame.pulse = .92;
    drawDial(p, preferences, frame);
    p.restore();
}
static void text(QPainter &p, QRect r, int px, QString content, QString color,
                 int flags = Qt::AlignCenter, bool strong = false) {
    QFont font("DejaVu Sans");
    font.setPixelSize(px);
    font.setBold(strong);
    if (px >= 40)
        font.setLetterSpacing(QFont::AbsoluteSpacing, -2.5);
    p.setFont(font);
    p.setPen(QColor(color));
    p.drawText(r, flags, content);
}
static QImage canvas(int w, int h) {
    QImage image(2 * w, 2 * h, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(2);
    image.fill(Qt::transparent);
    return image;
}
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setWindowIcon(QIcon(":/rationgeist.png"));
    QDir().mkpath("docs/images");
    auto theme = themes().first();
    auto banner = canvas(800, 260);
    {
        QPainter p(&banner);
        p.setRenderHint(QPainter::Antialiasing);
        silk(p, {0, 0, 800, 260}, theme);
        p.drawImage(QRect(49, 40, 44, 44), QImage(":/rationgeist.png"));
        text(p, {49, 95, 490, 69}, 59, "Rationgeist", "#fff7ff", Qt::AlignVCenter, true);
        text(p, {52, 165, 450, 34}, 20, "Your Codex week, at a glance.", "#ddc5f6", Qt::AlignVCenter);
        dial(p, 539, 28, 1.08, theme.name);
    }
    banner.save("docs/images/rationgeist.png");
    auto gallery = canvas(800, 248);
    {
        QPainter p(&gallery);
        p.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < 4; i++) {
            auto t = themes()[i];
            const int x = i * 200;
            silk(p, {x, 0, 200, 248}, t);
            dial(p, x + 19, 16, .96, t.name);
            text(p, {x, 205, 200, 25}, 14, t.name, t.ink.name());
        }
    }
    gallery.save("docs/images/themes.png");
    auto warnings = canvas(800, 211);
    {
        QPainter p(&warnings);
        p.setRenderHint(QPainter::Antialiasing);
        silk(p, {0, 0, 800, 211}, theme);
        for (int i = 0; i < 4; i++)
            dial(p, i * 200 + 19, 15, .96, theme.name, QList<int>{25, 10, 5, 0}[i],
                 i == 3 ? 42 * 60 : 27 * 3600);
    }
    warnings.save("docs/images/thresholds.png");
    if (app.arguments().contains("--motion")) {
        QDir().mkpath("build/motion");
        for (int i = 0; i < 180; ++i) {
            const int ms = i * 1000 / 15;
            const int level = ms < 3800 ? 25 : ms < 6500 ? 10 : ms < 9900 ? 5 : 0;
            auto frame = canvas(240, 240);
            QPainter painter(&frame);
            painter.setRenderHint(QPainter::Antialiasing);
            silk(painter, {0, 0, 240, 240}, theme);
            painter.translate(36, 26);
            Frame view;
            view.left = level;
            view.time = "42 min";
            view.weekLeft = weekPercentLeft(42 * 60);
            view.pulse = pulseAt(level, ms);
            if (!level)
                view.fading = qMax(0., 1. - (ms - 9900) / 1150.);
            drawDial(painter, {}, view);
            painter.end();
            frame.save(QString("build/motion/%1.png").arg(i, 3, 10, QChar('0')));
        }
    }
    Preferences prefs;
    app.setApplicationVersion(RG_VERSION);
    QSettings store;
    Updates updates(store);
    Settings settings(prefs, "Checked 9:41 AM · Weekly allowance", updates, nullptr);
    settings.show();
    app.processEvents();
    auto controls = canvas(settings.width() + 40, settings.height() + 40);
    {
        QPainter p(&controls);
        p.setRenderHint(QPainter::Antialiasing);
        silk(p, {0, 0, controls.width() / 2, controls.height() / 2}, theme);
        settings.render(&p, {20, 20});
    }
    controls.save("docs/images/settings.png");
}
