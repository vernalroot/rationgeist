#include "widget.h"
#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QIcon>
#include <QTextStream>

int main(int argc, char **argv) {
    QCoreApplication::setApplicationName("rationgeist");
    QCoreApplication::setOrganizationName("rationgeist");
    QCoreApplication::setApplicationVersion(RG_VERSION);
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    if (args.contains("--version")) {
        QTextStream(stdout) << "Rationgeist " RG_VERSION "\n";
        return 0;
    }
    if (args.contains("--help")) {
        QTextStream(stdout)
            << "Rationgeist " RG_VERSION "\n"
               "  --check            Check Codex once without opening the widget\n"
               "  --integrate        Add application launcher and enable login startup\n"
               "  --screen NAME      Open the widget on this display\n";
        return 0;
    }
    if (args.contains("--check") || args.contains("--integrate")) {
        QCoreApplication app(argc, argv);
        if (args.contains("--integrate"))
            return installLaunchers(true) ? 0 : 1;
        QSettings settings;
        Codex cli;
        QObject::connect(&cli, &Codex::ready, &app, [&](Reading r, QString failure) {
            if (!r.valid())
                QTextStream(stderr) << failure << "\n";
            else
                QTextStream(stdout) << "Weekly window: " << r.percent() << "% left. Reset in "
                                    << countdown(r.reset - QDateTime::currentSecsSinceEpoch()) << "\n";
            app.exit(r.valid() ? 0 : 1);
        });
        QTimer::singleShot(0, &cli, [&] { cli.fetch(loadPreferences(settings).codexPath); });
        return app.exec();
    }
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setWindowIcon(QIcon(":/rationgeist.png"));
    app.setDesktopFileName("rationgeist");
    const QString service = "io.github.vernalroot.Rationgeist";
    auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && !bus.registerService(service)) {
        bus.call(QDBusMessage::createMethodCall(service, "/Widget", service, "reveal"), QDBus::NoBlock);
        return 0;
    }
    const int idx = args.indexOf("--screen");
    Widget widget(idx < 0 ? QString() : args.value(idx + 1));
    bus.registerObject("/Widget", service, &widget, QDBusConnection::ExportScriptableSlots);
    widget.show();
    return app.exec();
}
