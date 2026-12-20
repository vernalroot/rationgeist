#include "desktop.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
const QString saver = "org.gnome.ScreenSaver";
const QString screen = "/org/gnome/ScreenSaver";
const QString props = "org.freedesktop.DBus.Properties";
QString autostart() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           "/autostart/rationgeist.desktop";
}
bool writeFile(const QString &name, const QByteArray &data) {
    QDir().mkpath(QFileInfo(name).absolutePath());
    QSaveFile f(name);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}
} // namespace

QString appPath() { return qEnvironmentVariable("APPIMAGE", QCoreApplication::applicationFilePath()); }

bool startsAtLogin() { return QFile::exists(autostart()); }

bool installLaunchers(bool startAtLogin) {
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    auto exe = appPath();
    if (exe.contains('\n') || exe.contains('\r'))
        return false;
    exe.replace("%", "%%");
    for (QChar ch : QString("\\\"`$"))
        exe.replace(ch, QString("\\") + ch);
    exe.replace("\\", "\\\\");
    const auto launcher =
        QString("[Desktop Entry]\nType=Application\nName=Rationgeist\n"
                "Comment=Codex weekly allowance and reset timer\nExec=\"%1\"\n"
                "Icon=rationgeist\nCategories=Utility;\nTerminal=false\nStartupWMClass=rationgeist\n")
            .arg(exe)
            .toUtf8();
    QFile icon(":/rationgeist.png");
    if (!icon.open(QIODevice::ReadOnly) ||
        !writeFile(data + "/icons/hicolor/256x256/apps/rationgeist.png", icon.readAll()) ||
        !writeFile(data + "/applications/rationgeist.desktop", launcher))
        return false;
    if (startAtLogin)
        return writeFile(autostart(), launcher + "X-GNOME-Autostart-enabled=true\n");
    return !startsAtLogin() || QFile::remove(autostart());
}

void notifyLimit(const Reading &r, qint64 now) {
    const QString name = "org.freedesktop.Notifications";
    auto msg = QDBusMessage::createMethodCall(name, "/org/freedesktop/Notifications", name, "Notify");
    const QString title = r.left == 0 ? "Weekly Codex limit reached"
                                      : QString("%1% of Codex left this week").arg(r.percent());
    msg << QString("Rationgeist") << uint(0) << QString("rationgeist") << title
        << QString("Resets in %1.").arg(countdown(r.reset - now)) << QStringList()
        << QVariantMap{{"desktop-entry", "rationgeist"}, {"suppress-sound", true}} << int(8000);
    QDBusConnection::sessionBus().call(msg, QDBus::NoBlock);
}

Desktop::Desktop() {
    QDBusConnection::sessionBus().connect(saver, screen, saver, "ActiveChanged", this,
                                          SLOT(lockChange(bool)));
    QDBusConnection::systemBus().connect("org.freedesktop.login1", "/org/freedesktop/login1",
                                         "org.freedesktop.login1.Manager", "PrepareForSleep", this,
                                         SLOT(sleepChange(bool)));
    poll();
}

void Desktop::poll() {
    auto session = QDBusConnection::sessionBus();
    auto system = QDBusConnection::systemBus();
    auto before = std::make_tuple(locked, idle, saving);
    auto method = QDBusMessage::createMethodCall;
    QDBusReply<bool> active =
        session.call(method(saver, screen, saver, "GetActive"), QDBus::Block, 200);
    if (active.isValid())
        locked = active.value();
    const QString mutter = "org.gnome.Mutter.IdleMonitor";
    QDBusReply<qulonglong> elapsed = session.call(
        method(mutter, "/org/gnome/Mutter/IdleMonitor/Core", mutter, "GetIdletime"), QDBus::Block, 200);
    idle = elapsed.isValid() && elapsed.value() >= 600000;
    saving = false;
    for (const auto &service :
         {QString("net.hadess.PowerProfiles"), QString("org.freedesktop.UPower.PowerProfiles")}) {
        auto path = "/" + QString(service).replace('.', '/');
        auto get = method(service, path, props, "Get");
        get << service << QString("ActiveProfile");
        QDBusReply<QDBusVariant> power = system.call(get, QDBus::Block, 200);
        if (power.isValid()) {
            saving = power.value().variant().toString() == "power-saver";
            break;
        }
    }
    if (before != std::make_tuple(locked, idle, saving))
        emit changed();
}
void Desktop::lockChange(bool active) {
    if (locked != active) {
        locked = active;
        emit changed();
    }
}
void Desktop::sleepChange(bool sleeping) {
    if (sleeping)
        lockChange(true);
    else {
        locked = false;
        poll();
        emit changed();
    }
}
