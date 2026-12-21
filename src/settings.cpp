#include "settings.h"
#include "codex.h"
#include "desktop.h"
#include "dial.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFrame>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

static const QList<int> notchCounts{7, 8, 10};

Preferences loadPreferences(QSettings &s) {
    Preferences p;
    p.theme = themeFor(s.value("theme", p.theme).toString()).name;
    const int count = s.value("dialNotches").toInt();
    if (notchCounts.contains(count))
        p.dialNotches = count;
    auto read = [&](QString key, int def, int low, int high) {
        return qBound(low, s.value(key, def).toInt(), high);
    };
    p.opacity = read("opacity", 70, 10, 100);
    p.active = read("active", 5, 1, 120);
    p.exhausted = read("exhausted", 15, 1, 120);
    p.notify = s.value("notify", true).toBool();
    p.pinned = s.value("pinned", false).toBool();
    p.motion = s.value("motion", true).toBool();
    p.codexPath = s.value("codexPath").toString();
    for (int i = 0; i < 4; i++)
        p.alerts[i] = read("alert" + QString::number(i), p.alerts[i], 1, 99);
    return p;
}
void savePreferences(QSettings &s, const Preferences &p) {
    s.setValue("theme", p.theme);
    s.setValue("dialNotches", p.dialNotches);
    s.setValue("opacity", p.opacity);
    s.setValue("active", p.active);
    s.setValue("exhausted", p.exhausted);
    s.setValue("pinned", p.pinned);
    s.setValue("notify", p.notify);
    s.setValue("motion", p.motion);
    s.setValue("codexPath", p.codexPath);
    for (int i = 0; i < 4; i++)
        s.setValue("alert" + QString::number(i), p.alerts[i]);
    s.sync();
}

Settings::Settings(Preferences &p, const QString &status, Updates &updates, QWidget *parent)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle("Rationgeist settings");
    setFixedWidth(348);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *panel = new QFrame;
    panel->setObjectName("panel");
    outer->addWidget(panel);
    auto *box = new QVBoxLayout(panel);
    box->setContentsMargins(19, 17, 19, 17);
    box->setSpacing(11);
    auto row = [&]() {
        auto *layout = new QHBoxLayout;
        layout->setSpacing(8);
        box->addLayout(layout);
        return layout;
    };
    auto *title = row();
    auto *ghost = new QLabel;
    ghost->setPixmap(qApp->windowIcon().pixmap(QSize(32, 32), 2.));
    title->addWidget(ghost);
    auto *label = new QLabel("Rationgeist");
    label->setObjectName("title");
    title->addWidget(label, 1);
    auto *done = new QPushButton("Done");
    done->setDefault(true);
    title->addWidget(done);
    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    auto *state = new QLabel(status);
    state->setObjectName("status");
    state->setWordWrap(true);
    state->setTextFormat(Qt::PlainText);
    box->addWidget(state);
    auto *style = row();
    style->addWidget(new QLabel("Theme"), 1);
    auto *skins = new QComboBox;
    for (auto &t : themes())
        skins->addItem(t.name);
    skins->setCurrentText(p.theme);
    style->addWidget(skins);
    auto restyle = [this, &p] {
        auto t = themeFor(p.theme);
        setStyleSheet(QString(R"(
        QWidget{font:13px 'DejaVu Sans';color:%1;}
        #panel{background:%2;border:1px solid %3;border-radius:22px;}
        #title{font-size:17px;font-weight:600;color:#fff;}
        #status{font-size:12px;color:%3;padding:1px 0 5px;}
        QPushButton,QSpinBox,QComboBox{padding:5px 7px;border-radius:7px;background:rgba(255,255,255,21);border:1px solid rgba(255,255,255,34);}
        QPushButton:hover,QComboBox:hover,QSpinBox:focus{border-color:%3;background:rgba(255,255,255,35);}
        QPushButton:default{color:%2;background:%3;padding:5px 12px;font-weight:600;}
        QComboBox{min-width:119px;}QComboBox::drop-down{border:none;width:24px;}QComboBox::down-arrow{image:url(:/down.png);width:12px;height:12px;}QComboBox QAbstractItemView{background:%2;selection-background-color:%3;selection-color:%2;}
        #version{font-size:12px;color:%3;}
        #release{font-size:12px;color:%3;background:transparent;border:none;padding:0;}
        #release:hover{text-decoration:underline;}
        QPushButton:disabled{color:%3;}
        #quit{color:#ffa5ac;}QCheckBox{spacing:8px;}QCheckBox::indicator{width:14px;height:14px;border:1px solid %3;border-radius:5px;}
        QCheckBox::indicator:checked{background:%3;image:url(:/check.png);border:1px solid %3;}
        QSlider::groove:horizontal{height:4px;border-radius:2px;background:rgba(255,255,255,55);}
        QSlider::sub-page:horizontal{background:%3;border-radius:2px;}
        QSlider::handle:horizontal{background:white;width:13px;margin:-5px 0;border-radius:6px;}
        )")
                          .arg(t.ink.name(), t.glass.lighter(145).name(), t.rim.name()));
    };
    restyle();
    connect(skins, &QComboBox::currentTextChanged, this, [this, &p, restyle](const QString &name) {
        p.theme = name;
        restyle();
        emit edited();
    });
    auto *notches = row();
    auto *count = new QComboBox;
    count->setAccessibleName("Dial notches");
    count->setToolTip("Seven notches divide the week into days.");
    for (int n : notchCounts)
        count->addItem(QString::number(n), n);
    count->setCurrentIndex(count->findData(p.dialNotches));
    notches->addWidget(new QLabel("Dial notches"), 1);
    notches->addWidget(count);
    connect(count, &QComboBox::currentIndexChanged, this, [this, &p, count] {
        p.dialNotches = count->currentData().toInt();
        emit edited();
    });
    auto *opacity = row();
    opacity->addWidget(new QLabel("Glass opacity"));
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(10, 100);
    slider->setValue(p.opacity);
    auto *percent = new QLabel(QString::number(p.opacity) + "%");
    percent->setFixedWidth(41);
    opacity->addWidget(slider, 1);
    opacity->addWidget(percent);
    connect(slider, &QSlider::valueChanged, this, [this, &p, percent](int n) {
        p.opacity = n;
        percent->setText(QString::number(n) + "%");
        emit edited();
    });
    auto interval = [&](const QString &text, int &val) {
        auto *line = row();
        line->addWidget(new QLabel(text), 1);
        auto *spin = new QSpinBox;
        spin->setButtonSymbols(QSpinBox::NoButtons);
        spin->setRange(1, 120);
        spin->setValue(val);
        spin->setSuffix(" min");
        spin->setFixedWidth(102);
        line->addWidget(spin);
        connect(spin, &QSpinBox::valueChanged, this, [this, &val](int n) {
            val = n;
            emit edited();
        });
    };
    interval("Refresh every", p.active);
    interval("At 0%, check every", p.exhausted);
    auto toggle = [&](const QString &title, bool checked) {
        auto *cb = new QCheckBox(title);
        cb->setChecked(checked);
        box->addWidget(cb);
        return cb;
    };
    auto *alerts = toggle("Notify at these levels remaining", p.notify);
    auto *thresholds = row();
    for (int i = 0; i < 4; i++) {
        auto *spin = new QSpinBox;
        spin->setButtonSymbols(QSpinBox::NoButtons);
        spin->setRange(1, 99);
        spin->setSuffix("%");
        spin->setValue(p.alerts[i]);
        spin->setAccessibleName(QString("Alert %1").arg(i + 1));
        spin->setAlignment(Qt::AlignCenter);
        spin->setEnabled(p.notify);
        thresholds->addWidget(spin, 1);
        connect(alerts, &QCheckBox::toggled, spin, &QWidget::setEnabled);
        connect(spin, &QSpinBox::valueChanged, this, [this, &p, i](int n) {
            p.alerts[i] = n;
            emit edited();
        });
    }
    thresholds->addWidget(new QLabel("+ 0%"));
    connect(alerts, &QCheckBox::toggled, this, [this, &p](bool on) {
        p.notify = on;
        emit edited();
    });
    connect(toggle("Animate warnings", p.motion), &QCheckBox::toggled, this, [this, &p](bool on) {
        p.motion = on;
        emit edited();
    });
    auto *autostart = toggle("Start at login", startsAtLogin());
    connect(autostart, &QCheckBox::toggled, this, [this, autostart](bool on) {
        if (!installLaunchers(on)) {
            QSignalBlocker guard(autostart);
            autostart->setChecked(!on);
            QMessageBox::warning(this, "Rationgeist", "Could not update the desktop launchers.");
        }
    });
    auto *daily = toggle("Check GitHub daily for updates", updates.daily());
    connect(daily, &QCheckBox::toggled, &updates, &Updates::setDaily);
    auto *release = row();
    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    auto *version = new QLabel;
    version->setObjectName("version");
    version->setTextFormat(Qt::PlainText);
    version->setWordWrap(true);
    details->addWidget(version);
    auto *notes = new QPushButton("Release notes ↗");
    notes->setObjectName("release");
    notes->setCursor(Qt::PointingHandCursor);
    notes->setAutoDefault(false);
    details->addWidget(notes, 0, Qt::AlignLeft);
    release->addLayout(details, 1);
    auto *action = new QPushButton;
    action->setAutoDefault(false);
    release->addWidget(action);
    auto showUpdates = [this, &updates, version, action] {
        const bool available = !updates.available().isEmpty();
        const QString current = "v" + QCoreApplication::applicationVersion();
        QString label = available ? current + " → " + updates.available() : current;
        if (!updates.status().isEmpty())
            label = updates.status() == "Up to date" ? current + " · Up to date" : updates.status();
        version->setText(label);
        action->setEnabled(!updates.busy());
        action->setText(updates.busy()         ? "Please wait"
                        : !available           ? "Check now"
                        : updates.canInstall() ? "Update and restart"
                                               : "View release");
        adjustSize();
    };
    connect(&updates, &Updates::changed, this, showUpdates);
    auto openRelease = [&updates] { QDesktopServices::openUrl(QUrl(updates.releaseUrl())); };
    connect(notes, &QPushButton::clicked, this, openRelease);
    connect(action, &QPushButton::clicked, this, [&updates, openRelease] {
        if (updates.available().isEmpty())
            updates.check();
        else if (updates.canInstall())
            updates.install();
        else
            openRelease();
    });
    showUpdates();
    auto *footer = row();
    auto *cli = new QPushButton("Choose Codex…");
    auto *reset = new QPushButton("Auto");
    auto *quit = new QPushButton("Quit");
    quit->setObjectName("quit");
    for (auto *b : {cli, reset, quit})
        b->setAutoDefault(false);
    footer->addWidget(cli);
    footer->addWidget(reset);
    footer->addStretch();
    footer->addWidget(quit);
    cli->setToolTip(locateCodex(p.codexPath));
    reset->setToolTip("Detect Codex automatically");
    connect(cli, &QPushButton::clicked, this, [this, &p] {
        auto path =
            QFileDialog::getOpenFileName(this, "Choose the Codex executable", locateCodex(p.codexPath));
        if (path.isEmpty())
            return;
        if (locateCodex(path).isEmpty()) {
            QMessageBox::warning(this, "Rationgeist", "Select an executable file.");
            return;
        }
        p.codexPath = path;
        emit edited();
        accept();
    });
    connect(reset, &QPushButton::clicked, this, [this, &p] {
        p.codexPath.clear();
        emit edited();
        accept();
    });
    connect(quit, &QPushButton::clicked, this, [this] {
        accept();
        qApp->quit();
    });
    adjustSize();
}
