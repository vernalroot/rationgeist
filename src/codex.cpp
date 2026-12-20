#include "codex.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QTimer>
#include <QVersionNumber>

QString locateCodex(const QString &overridePath) {
    const QString home = QDir::homePath();
    if (!overridePath.isEmpty()) {
        QString path = overridePath;
        if (path.startsWith("~/"))
            path.replace(0, 1, home);
        const QFileInfo info(path);
        return info.isAbsolute() && info.isFile() && info.isExecutable() ? path : QString();
    }
    // A desktop login often has a different PATH from an interactive shell.
    auto fromPath = QStandardPaths::findExecutable("codex");
    if (!fromPath.isEmpty())
        return fromPath;
    QStringList dirs;
    for (auto dir : {"/.local/bin", "/.codex/bin", "/.npm-global/bin", "/.volta/bin", "/.bun/bin"})
        dirs << home + dir;
    QDir nvm(qEnvironmentVariable("NVM_DIR", home + "/.nvm") + "/versions/node");
    auto versions = nvm.entryList({"v*"}, QDir::Dirs);
    std::sort(versions.begin(), versions.end(), [](const QString &a, const QString &b) {
        return QVersionNumber::fromString(a.mid(1)) > QVersionNumber::fromString(b.mid(1));
    });
    for (auto &v : versions)
        dirs << nvm.filePath(v + "/bin");
    return QStandardPaths::findExecutable("codex", dirs);
}

QProcessEnvironment hostEnvironment() {
    auto env = QProcessEnvironment::systemEnvironment();
    if (env.contains("RG_ORIGINAL_LD")) {
        auto ld = env.value("RG_ORIGINAL_LD");
        if (ld.isEmpty())
            env.remove("LD_LIBRARY_PATH");
        else
            env.insert("LD_LIBRARY_PATH", ld);
        for (auto key : {"RG_ORIGINAL_LD", "APPDIR", "APPIMAGE", "ARGV0", "OWD", "QT_PLUGIN_PATH"})
            env.remove(key);
    }
    return env;
}

void Codex::fetch(const QString &overridePath) {
    if (busy())
        return;
    auto path = locateCodex(overridePath);
    if (path.isEmpty()) {
        emit ready({}, "Codex CLI not found. Choose the executable in Settings or install Codex.");
        return;
    }
    auto *child = new QProcess(this);
    process = child;
    initialized = false;
    auto env = hostEnvironment();
    env.insert("PATH", QFileInfo(path).absolutePath() + ":" + env.value("PATH"));
    child->setProcessEnvironment(env);
    child->setWorkingDirectory(QDir::homePath());
    child->setStandardErrorFile(QProcess::nullDevice());
    connect(child, &QProcess::started, this, [this] {
        QJsonObject client{{"name", "rationgeist"},
                           {"version", QCoreApplication::applicationVersion()}};
        send({{"id", 1}, {"method", "initialize"}, {"params", QJsonObject{{"clientInfo", client}}}});
    });
    connect(child, &QProcess::readyReadStandardOutput, this, &Codex::consume);
    connect(child, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            complete({}, "Could not start Codex. Check the executable in Settings.");
    });
    connect(child, &QProcess::finished, this, [this, child] {
        if (child == process) {
            consume();
            if (child == process)
                complete({}, "Codex closed before replying. Check the CLI and its login.");
        }
        child->deleteLater();
    });
    QTimer::singleShot(20000, child, [this, child] {
        if (child == process)
            complete({}, "Codex did not reply in 20 seconds. Check your connection.");
    });
    child->start(path, {"app-server", "--stdio"});
}

void Codex::send(const QJsonObject &message) {
    process->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
}

void Codex::consume() {
    while (process && process->canReadLine()) {
        auto response = QJsonDocument::fromJson(process->readLine()).object();
        if (response.contains("method"))
            continue;
        if (response["id"].toInt() != (initialized ? 2 : 1))
            continue;
        if (response.contains("error")) {
            int code = response["error"].toObject()["code"].toInt();
            complete(
                {},
                code == -32600 || code == 401
                    ? "Sign in with ChatGPT using codex login. API keys do not provide a weekly limit."
                    : "Could not read limits. Check your connection and Codex login.");
            return;
        }
        if (!initialized) {
            initialized = true;
            send({{"method", "initialized"}, {"params", QJsonObject{}}});
            send({{"id", 2}, {"method", "account/rateLimits/read"}, {"params", QJsonValue::Null}});
            continue;
        }
        const auto reading = parseWeekly(response["result"].toObject());
        complete(reading,
                 reading.valid() ? QString() : "Codex reported no weekly window with a reset time.");
    }
    if (process && process->bytesAvailable() > 4 * 1024 * 1024)
        complete({}, "Unexpected response from Codex.");
}

void Codex::complete(Reading reading, const QString &error) {
    auto *child = process.data();
    process = nullptr;
    child->disconnect(this);
    if (child->state() == QProcess::NotRunning)
        child->deleteLater();
    else {
        connect(child, &QProcess::finished, child, &QObject::deleteLater);
        child->closeWriteChannel();
        QTimer::singleShot(1200, child, &QProcess::terminate);
        QTimer::singleShot(2400, child, &QProcess::kill);
    }
    emit ready(reading, error);
}

Codex::~Codex() {
    for (auto *child : findChildren<QProcess *>()) {
        child->disconnect(this);
        child->closeWriteChannel();
        if (child->state() != QProcess::NotRunning && !child->waitForFinished(700)) {
            child->kill();
            child->waitForFinished(600);
        }
    }
}
