#include "widget.h"
#include "dial.h"
#include "geometry.h"
#include <QApplication>
#include <QDateTime>
#include <QMenu>
#include <QMouseEvent>
#include <QScreen>
#include <QToolTip>

static qint64 now() { return QDateTime::currentSecsSinceEpoch(); }

Widget::Widget(const QString &initialScreen) : prefs(loadPreferences(store)) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint |
                   (prefs.pinned ? Qt::WindowStaysOnTopHint : Qt::Widget));
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_AlwaysShowToolTips);
    setWindowTitle("Rationgeist");
    setAccessibleName("Weekly Codex allowance");
    setMouseTracking(true);
    setStyleSheet(
        "QToolTip, QMenu{background:#180f27;color:#f4e8ff;border:1px solid "
        "#9472b6;padding:7px;}QMenu::item{padding:6px 11px;}QMenu::item:selected{background:#5b376c;}");
    paceTip.setAttribute(Qt::WA_ShowWithoutActivating);
    paceTip.setAttribute(Qt::WA_TranslucentBackground);
    // Keep stylesheet painting enabled on the translucent top-level label.
    paceTip.setAttribute(Qt::WA_NoSystemBackground, false);
    paceTip.setTextFormat(Qt::RichText);
    paceTip.setWindowTitle("Weekly pace");
    auto font = QToolTip::font();
    if (font.pointSizeF() > 0)
        font.setPointSizeF(font.pointSizeF() * 1.25);
    else
        font.setPixelSize(qRound(font.pixelSize() * 1.25));
    paceTip.setFont(font);
    paceTip.setStyleSheet("QLabel{background:#180f27;color:#f4e8ff;border:1px solid #9472b6;"
                          "border-radius:10px;padding:14px;}");
    restorePosition(initialScreen);
    moved.setSingleShot(true);
    connect(&moved, &QTimer::timeout, this, &Widget::savePosition);
    connect(qApp, &QApplication::aboutToQuit, this, &Widget::savePosition);
    rearranged.setSingleShot(true);
    connect(&rearranged, &QTimer::timeout, this, [this] { restorePosition(); });
    for (auto *s : qApp->screens())
        watchScreen(s);
    connect(qApp, &QGuiApplication::screenRemoved, this, [this] { rearranged.start(200); });
    connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen *s) {
        watchScreen(s);
        rearranged.start(200);
    });
    clock.setSingleShot(true);
    clock.setTimerType(Qt::PreciseTimer);
    connect(&clock, &QTimer::timeout, this, &Widget::tick);
    connect(&codex, &Codex::ready, this, &Widget::received);
    connect(&updates, &Updates::changed, this, [this] { update(); });
    connect(&updates, &Updates::preparingRestart, this, [this] {
        savePosition();
        savePreferences(store, prefs);
    });
    motion.start();
    animation.setInterval(40);
    connect(&animation, &QTimer::timeout, this, [this] {
        update();
        if (!codex.busy() &&
            !((reading.left > 0 && reading.left <= 25) || (fade.isValid() && fade.elapsed() < 1150)))
            animation.stop();
    });
    conserve = desktop.idle || desktop.saving;
    prevented = desktop.locked;
    connect(&desktop, &Desktop::changed, this, [this] {
        bool resume = prevented || (conserve && !desktop.idle && !desktop.saving);
        conserve = desktop.idle || desktop.saving;
        prevented = desktop.locked;
        if (resume && !prevented)
            attempt = 0;
        tick();
    });
    connect(&watch, &QTimer::timeout, this, [this] {
        desktop.poll();
        tick();
    });
    watch.start(15000);
    QTimer::singleShot(0, this, &Widget::tick);
}
void Widget::watchScreen(QScreen *screen) {
    connect(screen, &QScreen::availableGeometryChanged, this, [this] { rearranged.start(200); });
    connect(screen, &QScreen::geometryChanged, this, [this] { rearranged.start(200); });
}
void Widget::setDialGeometry(QRect bounds) {
    // Keep native edge resizing disabled. Only a corner drag changes both dimensions.
    if (size() != bounds.size())
        setFixedSize(bounds.size());
    if (pos() != bounds.topLeft())
        move(bounds.topLeft());
}
void Widget::restorePosition(const QString &initial) {
    QString name = initial.isEmpty() ? store.value("monitor").toString() : initial;
    auto *target = qApp->primaryScreen();
    for (auto *s : qApp->screens())
        if (s->name() == name)
            target = s;
    auto area = target->availableGeometry();
    const bool same = initial.isEmpty() && target->name() == name;
    const QSize previous = same ? store.value("workArea").toSize() : QSize{};
    int width = store.value("dialWidth", DialGeometry::original.width()).toInt();
    if (width <= 0 || width > QWIDGETSIZE_MAX)
        width = DialGeometry::original.width();
    QPoint offset(area.width() - width - 28, 28);
    if (same)
        offset = store.value("offset", offset).toPoint();
    setDialGeometry(DialGeometry::restore(area, previous, offset, width));
}
void Widget::savePosition() {
    if (dragging || rearranged.isActive())
        return;
    auto *s = qApp->screenAt(frameGeometry().center());
    if (!s)
        s = screen();
    if (s) {
        store.setValue("monitor", s->name());
        store.setValue("offset", pos() - s->availableGeometry().topLeft());
        store.setValue("workArea", s->availableGeometry().size());
        store.setValue("dialWidth", width());
        store.sync();
    }
}
void Widget::moveEvent(QMoveEvent *e) {
    QWidget::moveEvent(e);
    paceTip.hide();
    moved.start(300);
}
void Widget::reveal() {
    showNormal();
    raise();
    activateWindow();
}
void Widget::refresh() {
    if (desktop.locked || codex.busy())
        return;
    attempt = now();
    if (reading.valid() && reading.reset <= attempt)
        expired = reading.reset;
    requestedPath = prefs.codexPath;
    spin.start();
    codex.fetch(requestedPath);
    if (codex.busy()) {
        if (prefs.motion && !conserve)
            animation.start();
        // Keep the countdown running even if the quota request is slow.
        clock.start(int(nextMinuteMs(reading.reset, QDateTime::currentMSecsSinceEpoch())));
    }
    if (paceTip.isVisible())
        showPaceTip();
    update();
}
void Widget::received(Reading r, const QString &failure) {
    if (requestedPath != prefs.codexPath) {
        refresh();
        return;
    }
    if (desktop.locked) {
        attempt = 0;
        return;
    }
    if (!r.valid()) {
        problem = failure;
        if (reading.valid() && reading.reset <= now())
            expired = reading.reset;
    } else if (r.reset <= now()) {
        // A response immediately at the boundary can still contain the old window.
        expired = reading.valid() ? reading.reset : r.reset;
        problem = "Waiting for Codex to confirm the reset.";
    } else {
        if (r.left == 0 && reading.left > 0 && reading.left <= 10)
            fade.start();
        reading = r;
        checked = now();
        problem.clear();
        expired = 0;
        store.beginGroup("alerts/" + r.account);
        AlertHistory history{store.value("reset").toLongLong(), store.value("lowest", 101).toInt()};
        int level = history.advance(r, prefs.alerts);
        store.setValue("reset", history.reset);
        store.setValue("lowest", history.lowest);
        store.endGroup();
        store.sync();
        if (level >= 0 && prefs.notify)
            notifyLimit(r, checked);
    }
    tick();
}
void Widget::tick() {
    if (desktop.locked) {
        paceTip.hide();
        clock.stop();
        animation.stop();
        return;
    }
    if (!conserve)
        updates.checkIfDue();
    const qint64 ms = QDateTime::currentMSecsSinceEpoch();
    const bool past = reading.valid() && reading.reset * 1000 <= ms;
    const bool warning = reading.left > 0 && reading.left <= 25 && !past;
    if (prefs.motion && !conserve &&
        (warning || codex.busy() || (fade.isValid() && fade.elapsed() < 1150))) {
        if (!animation.isActive())
            animation.start();
    } else
        animation.stop();
    const int interval = cadence(prefs, reading.left == 0, conserve);
    qint64 due = attempt + interval * 60;
    if (expired && !conserve)
        due = qMin(due, attempt + 60);
    if (!codex.busy() && (attempt == 0 || due * 1000 <= ms || (past && expired != reading.reset))) {
        refresh();
        return;
    }
    // Independent of network traffic, always wake on the next reset-relative minute.
    qint64 delay = nextMinuteMs(reading.reset, ms);
    if (!codex.busy())
        delay = qMin(delay, due * 1000 - ms);
    clock.start(int(qBound(1LL, delay, 60000LL)));
    if (paceTip.isVisible())
        showPaceTip();
    update();
}
QString Widget::status() const {
    if (!problem.isEmpty())
        return (reading.valid() ? "Last reading may be stale. " : "") + problem;
    if (!reading.valid())
        return "Checking your Codex sign-in…";
    const QString stamp = QDateTime::fromSecsSinceEpoch(checked).toString("h:mm AP");
    return QString("Checked %1 · %2")
        .arg(stamp, codex.busy() ? "Refreshing"
                    : conserve   ? "Power saving"
                                 : "Weekly allowance");
}
void Widget::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    const double scale = double(width()) / DialGeometry::original.width();
    painter.scale(scale, scale);
    Frame f;
    auto left = reading.reset - now();
    f.error = !problem.isEmpty();
    f.updateAvailable = !updates.available().isEmpty();
    f.left = reading.left;
    if (reading.valid() && left > 0)
        f.weekLeft = weekPercentLeft(left);
    f.hover = hovered;
    f.time = reading.valid() ? countdown(left)
                             : (codex.busy() ? QString("Checking") : QString("See settings"));
    if (reading.valid() && left <= 0) {
        f.left = -1;
        f.time = codex.busy() ? "Checking" : "Reset due";
    }
    if (prefs.motion && !conserve) {
        f.pulse = pulseAt(f.left, motion.elapsed());
        if (codex.busy())
            f.rotation = spin.elapsed() * .42;
        if (fade.isValid())
            f.fading = qMax(0., 1. - fade.elapsed() / 1150.);
    }
    drawDial(painter, prefs, f);
}
int Widget::hit(QPoint pt) const {
    pt = DialGeometry::logicalPoint(size(), pt).toPoint();
    if (pt.y() >= 144 && pt.y() <= 180)
        for (int i = 0; i < 3; i++)
            if (qAbs(pt.x() - 39 - 45 * i) <= 19)
                return i;
    return -1;
}
void Widget::mousePressEvent(QMouseEvent *e) {
    paceTip.hide();
    if (e->button() != Qt::LeftButton)
        return;
    resizeCorner = DialGeometry::cornerAt(size(), e->pos());
    pressed = resizeCorner ? -1 : hit(e->pos());
    dragging = pressed < 0;
    pressPoint = e->globalPosition().toPoint();
    startBounds = geometry();
    updateCursor(e->pos());
    QToolTip::hideText();
}
void Widget::dragTo(QPoint global) {
    const auto delta = global - pressPoint;
    if (resizeCorner)
        setDialGeometry(DialGeometry::resizeFrom(startBounds, resizeCorner, delta));
    else
        move(startBounds.topLeft() + delta);
}
void Widget::mouseMoveEvent(QMouseEvent *e) {
    if (dragging && (e->buttons() & Qt::LeftButton)) {
        dragTo(e->globalPosition().toPoint());
        return;
    }
    updateCursor(e->pos());
}
void Widget::updateCursor(QPoint pt) {
    if (!DialGeometry::onDial(size(), pt))
        paceTip.hide();
    const auto edges = DialGeometry::cornerAt(size(), pt);
    const int h = edges ? -1 : hit(pt);
    Qt::CursorShape shape = h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor;
    if (edges)
        shape = edges.testFlag(Qt::TopEdge) == edges.testFlag(Qt::LeftEdge) ? Qt::SizeFDiagCursor
                                                                            : Qt::SizeBDiagCursor;
    if (cursor().shape() != shape) {
        setCursor(shape);
        QToolTip::hideText();
    }
    if (h != hovered) {
        hovered = h;
        update();
        QToolTip::hideText();
    }
}
void Widget::leaveEvent(QEvent *) {
    paceTip.hide();
    if (dragging)
        return;
    hovered = -1;
    unsetCursor();
    update();
}
void Widget::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    const int action = pressed;
    pressed = -1;
    if (dragging) {
        const auto global = e->globalPosition().toPoint();
        dragTo(global);
        dragging = false;
        if (!resizeCorner) {
            auto *screen = qApp->screenAt(global);
            if (!screen)
                screen = qApp->primaryScreen();
            move(fitPosition(pos(), size(), screen->availableGeometry()));
        }
        resizeCorner = {};
        updateCursor(mapFromGlobal(global));
        savePosition();
    } else if (hit(e->pos()) == action) {
        if (action == 0)
            refresh();
        if (action == 1)
            togglePin();
        if (action == 2)
            settings();
    }
}
void Widget::togglePin() {
    auto saved = pos();
    prefs.pinned = !prefs.pinned;
    setWindowFlag(Qt::WindowStaysOnTopHint, prefs.pinned);
    move(saved);
    show();
    savePreferences(store, prefs);
}
void Widget::settings() {
    Settings dialog(prefs, status(), updates, this);
    auto *s = qApp->screenAt(frameGeometry().center());
    if (!s)
        s = qApp->primaryScreen();
    const QRect area = s->availableGeometry();
    auto point = pos() + QPoint(width() + 12, (height() - dialog.height()) / 2);
    if (point.x() + dialog.width() > area.right())
        point.setX(x() - dialog.width() - 12);
    dialog.move(fitPosition(point, dialog.size(), area));
    connect(&dialog, &Settings::edited, this, [this] { tick(); });
    const auto oldPath = prefs.codexPath;
    dialog.exec();
    savePreferences(store, prefs);
    if (oldPath != prefs.codexPath) {
        reading = {};
        problem.clear();
        expired = 0;
        refresh();
    }
    tick();
}
void Widget::contextMenuEvent(QContextMenuEvent *e) {
    QMenu menu(this);
    auto *update = menu.addAction("Refresh");
    auto *pin = menu.addAction("Always on top");
    pin->setCheckable(true);
    pin->setChecked(prefs.pinned);
    auto *reset = menu.addAction("Reset si&ze");
    auto *options = menu.addAction("Settings…");
    menu.addSeparator();
    auto *exit = menu.addAction("Quit Rationgeist");
    auto *picked = menu.exec(e->globalPos());
    if (picked == update)
        refresh();
    else if (picked == pin)
        togglePin();
    else if (picked == reset) {
        const auto area = screen()->availableGeometry();
        const auto size = DialGeometry::original;
        setDialGeometry({fitPosition(pos(), size, area), size});
        savePosition();
    } else if (picked == options)
        settings();
    else if (picked == exit)
        qApp->quit();
}
void Widget::showPaceTip() {
    QStringList lines;
    if (reading.valid()) {
        lines = pace(reading, now()).toHtmlEscaped().split('\n');
        lines.first() = "<b>" + lines.first() + "</b>";
        lines << "Resets " +
                     QDateTime::fromSecsSinceEpoch(reading.reset).toString("ddd, MMM d · h:mm AP");
    }
    lines << status().toHtmlEscaped();
    paceTip.setText("<p style=\"line-height:120%\">" + lines.join("<br>") + "</p>");
    const auto area = screen()->availableGeometry();
    paceTip.setWordWrap(false);
    // Wrap long status messages before Qt can clip a top-level window to the screen.
    QSize tipSize = paceTip.sizeHint();
    const int maxWidth = qMin(area.width(), 32 * paceTip.fontMetrics().height());
    if (tipSize.width() > maxWidth) {
        paceTip.setWordWrap(true);
        tipSize = QSize(maxWidth, paceTip.heightForWidth(maxWidth));
    }
    paceTip.setGeometry(QRect(DialGeometry::tipPosition(geometry(), tipSize, area), tipSize));
    paceTip.show();
}

bool Widget::event(QEvent *e) {
    if (e->type() == QEvent::Hide)
        paceTip.hide();
    if (e->type() == QEvent::ToolTip) {
        auto *h = static_cast<QHelpEvent *>(e);
        QString tip;
        if (dragging || desktop.locked || DialGeometry::cornerAt(size(), h->pos()))
            return true;
        switch (hit(h->pos())) {
        case 0:
            tip = "Refresh now";
            break;
        case 1:
            tip = prefs.pinned ? "Unpin" : "Always on top";
            break;
        case 2:
            tip = updates.available().isEmpty() ? "Settings"
                                                : "Settings · " + updates.available() + " available";
            break;
        default:
            if (DialGeometry::onDial(size(), h->pos()))
                showPaceTip();
            return true;
        }
        QToolTip::showText(h->globalPos(), tip, this);
        return true;
    }
    return QWidget::event(e);
}
