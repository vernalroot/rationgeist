#include "updates.h"
#include "codex.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTimer>
#include <QVersionNumber>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
const QString releases = "https://github.com/vernalroot/rationgeist/releases";
const QString latest = "https://api.github.com/repos/vernalroot/rationgeist/releases/latest";
const QRegularExpression
    version(R"(^v(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\z)");
const QStringList curlOptions{
    "-q",           "--fail",     "--silent",      "--location", "--max-redirs",      "5",
    "--proto",      "=https",     "--proto-redir", "=https",     "--connect-timeout", "10",
    "--user-agent", "Rationgeist"};
QString installedVersion() { return QCoreApplication::applicationVersion(); }
} // namespace

namespace Releases {
bool newer(const QString &tag, const QString &current) {
    return version.match(tag).hasMatch() && version.match("v" + current).hasMatch() &&
           QVersionNumber::fromString(tag.mid(1)) > QVersionNumber::fromString(current);
}
bool due(qint64 now, qint64 last) { return last <= 0 || last > now || now - last >= 86400; }
QString filename(bool compat) {
    return compat ? "Rationgeist-x86_64-compat.AppImage" : "Rationgeist-x86_64.AppImage";
}
Asset parse(const QJsonObject &release, bool compat) {
    const QString tag = release["tag_name"].toString();
    if (!version.match(tag).hasMatch() || release["draft"].toBool(true) ||
        release["prerelease"].toBool(true))
        return {};
    for (const auto &entry : release["assets"].toArray()) {
        const auto asset = entry.toObject();
        if (asset["name"].toString() != filename(compat) || asset["state"].toString() != "uploaded")
            continue;
        const auto size = asset["size"].toInteger();
        const auto digest = asset["digest"].toString();
        if (size > 0 && size <= 128 * 1024 * 1024 &&
            QRegularExpression(R"(^sha256:[0-9a-f]{64}\z)").match(digest).hasMatch())
            return {tag, digest.mid(7).toLatin1(), size};
    }
    return {};
}
bool verify(QIODevice &file, const Asset &asset) {
    QCryptographicHash hash(QCryptographicHash::Sha256);
    return asset.size > 0 && file.size() == asset.size && file.seek(0) && hash.addData(&file) &&
           hash.result().toHex() == asset.digest;
}
} // namespace Releases

Updates::Updates(QSettings &settings)
    : store(settings), path(qEnvironmentVariable("APPIMAGE")),
      compat(QFile::exists(QCoreApplication::applicationDirPath() + "/.compat")) {
    struct stat info {};
    if (!path.isEmpty() && ::lstat(QFile::encodeName(path).constData(), &info) == 0) {
        device = info.st_dev;
        inode = info.st_ino;
    }
    auto cached = store.value("updates/latest").toString();
    if (Releases::newer(cached, installedVersion()))
        tag = cached;
    else if (cached == "v" + installedVersion())
        message = "Up to date";
}
Updates::~Updates() {
    for (auto *child : findChildren<QProcess *>()) {
        child->disconnect(this);
        if (child->state() != QProcess::NotRunning) {
            child->kill();
            child->waitForFinished(1000);
        }
    }
    if (!probePath.isEmpty())
        QFile::remove(probePath);
}
bool Updates::daily() const { return store.value("updates/daily", true).toBool(); }
void Updates::setDaily(bool on) {
    store.setValue("updates/daily", on);
    store.sync();
}
void Updates::checkIfDue() {
    if (daily() &&
        Releases::due(QDateTime::currentSecsSinceEpoch(), store.value("updates/last").toLongLong()))
        check();
}
QString Updates::releaseUrl() const { return releases + (tag.isEmpty() ? "/latest" : "/tag/" + tag); }
bool Updates::canInstall() const {
    const QFileInfo image(path);
    if (path.isEmpty() || !image.isAbsolute() || !image.isFile() || image.isSymLink() ||
        image.ownerId() != getuid() || !image.isExecutable() ||
        !QFileInfo(image.absolutePath()).isWritable())
        return false;
    // The user might have manually replaced the AppImage since startup.
    struct stat info {};
    if (::lstat(QFile::encodeName(path).constData(), &info) != 0 || info.st_dev != device ||
        info.st_ino != inode)
        return false;
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && file.read(11).mid(8) == QByteArray("AI\x02", 3);
}
void Updates::finish(const QString &status) {
    active = false;
    staged.reset();
    message = status;
    emit changed();
}

// Never pass GitHub content to a shell. Bound memory, disk usage and elapsed time
// independently of HTTP headers, including on interrupted downloads.
void Updates::run(const QString &program, const QStringList &args, int timeout,
                  std::function<void(bool, QByteArray)> done, qint64 limit) {
    auto *child = new QProcess(this);
    auto env = hostEnvironment();
    env.insert("APPIMAGELAUNCHER_DISABLE", "1");
    child->setProcessEnvironment(env);
    child->setWorkingDirectory(QDir::homePath());
    child->setStandardErrorFile(QProcess::nullDevice());
    struct Output {
        QByteArray data;
        qint64 count = 0;
        bool failed = false;
    };
    auto out = std::make_shared<Output>();
    auto consume = [this, child, out, limit] {
        const auto bytes = child->readAllStandardOutput();
        out->count += bytes.size();
        if (out->failed || out->count > (limit ? limit : 1024 * 1024) ||
            (limit && staged->write(bytes) != bytes.size())) {
            out->failed = true;
            child->kill();
        } else if (!limit) {
            out->data.append(bytes);
        }
    };
    auto complete = [this, child, out, consume, done](bool success) {
        child->disconnect(this);
        consume();
        child->deleteLater();
        done(success && !out->failed, out->data);
    };
    connect(child, &QProcess::readyReadStandardOutput, this, consume);
    connect(child, &QProcess::finished, this, [complete](int code, QProcess::ExitStatus result) {
        complete(code == 0 && result == QProcess::NormalExit);
    });
    connect(child, &QProcess::errorOccurred, this, [complete](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            complete(false);
    });
    QTimer::singleShot(timeout, child, &QProcess::kill);
    child->start(program, args);
}
void Updates::check() { lookup(false); }
void Updates::install() {
    if (!tag.isEmpty() && canInstall())
        lookup(true);
}
void Updates::lookup(bool installing) {
    if (active)
        return;
    active = true;
    message = "Checking…";
    emit changed();
    store.setValue("updates/last", QDateTime::currentSecsSinceEpoch());
    store.sync();
    if (!QFileInfo("/usr/bin/curl").isExecutable())
        return finish("Install curl to check for updates.");
    run("/usr/bin/curl", curlOptions + QStringList{latest}, 25000,
        [this, installing](bool ok, QByteArray data) {
            if (!ok)
                return finish("Can't reach GitHub. Try again later.");
            auto asset = Releases::parse(QJsonDocument::fromJson(data).object(), compat);
            if (asset.tag.isEmpty())
                return finish("No verified release available.");
            const bool confirmed = installing && asset.tag == tag;
            store.setValue("updates/latest", asset.tag);
            store.sync();
            tag = Releases::newer(asset.tag, installedVersion()) ? asset.tag : QString();
            if (tag.isEmpty())
                return finish("Up to date");
            if (!confirmed)
                return finish({});
            download(asset);
        });
}
void Updates::download(const Releases::Asset &asset) {
    staged = std::make_unique<QTemporaryFile>(QFileInfo(path).absolutePath() + "/.rationgeist-XXXXXX");
    if (!staged->open())
        return finish("Can't write to the AppImage folder.");
    message = "Downloading " + tag + "…";
    emit changed();
    // Construct the URL from the validated tag and a fixed filename.
    const QString url = releases + "/download/" + tag + "/" + Releases::filename(compat);
    run(
        "/usr/bin/curl", curlOptions + QStringList{url}, 180000,
        [this, asset](bool ok, QByteArray) {
            if (!ok)
                return finish("Download failed. Try again later.");
            if (!staged->flush() || !Releases::verify(*staged, asset) || fsync(staged->handle()) != 0)
                return finish("Download verification failed.");
            probe();
        },
        asset.size);
}
void Updates::probe() {
    message = "Verifying " + tag + "…";
    emit changed();
    const auto name = staged->fileName();
    const auto shared =
        QFileInfo(path).permissions() & (QFileDevice::ReadGroup | QFileDevice::ExeGroup |
                                         QFileDevice::ReadOther | QFileDevice::ExeOther);
    if (!staged->setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                QFileDevice::ExeOwner | shared))
        return finish("Can't set AppImage permissions.");
    // QTemporaryFile::close can leave the writable file descriptor open on Linux.
    // Releasing it is necessary before the kernel can execute the image.
    probePath = name;
    staged->setAutoRemove(false);
    staged.reset();
    run(name, {"--version"}, 15000, [this, name](bool ok, QByteArray data) {
        probePath.clear();
        if (!ok || data.trimmed() != "Rationgeist " + tag.mid(1).toLatin1() || !canInstall()) {
            QFile::remove(name);
            return finish("New AppImage failed its launch check.");
        }
        restart(name);
    });
}
void Updates::restart(const QString &name) {
    emit preparingRestart();
    const auto next = QFile::encodeName(name);
    const auto target = QFile::encodeName(path);
    const auto backup = QFile::encodeName(QFileInfo(path).absolutePath() + "/." +
                                          QFileInfo(path).fileName() + ".previous");
    // Both files are on the same filesystem. Keep a single previous version,
    // and put it back if the OS refuses the new executable.
    if (::renameat2(AT_FDCWD, next.constData(), AT_FDCWD, target.constData(), RENAME_EXCHANGE) != 0) {
        QFile::remove(name);
        return finish("Can't replace this AppImage.");
    }
    if (::rename(next.constData(), backup.constData()) != 0) {
        if (::renameat2(AT_FDCWD, next.constData(), AT_FDCWD, target.constData(), RENAME_EXCHANGE) != 0)
            return finish("Couldn't restore the previous version.");
        QFile::remove(name);
        return finish("Can't save the previous version.");
    }
    // Reuse this process so the desktop session and systemd still own the widget.
    auto env = hostEnvironment();
    env.insert("APPIMAGELAUNCHER_DISABLE", "1");
    QList<QByteArray> values;
    for (const auto &v : env.toStringList())
        values << v.toLocal8Bit();
    QList<char *> pointers;
    for (auto &v : values)
        pointers << v.data();
    pointers << nullptr;
    ::execle(target.constData(), target.constData(), nullptr, pointers.data());
    if (::rename(backup.constData(), target.constData()) != 0)
        return finish("Restart failed. Restore the backup.");
    finish("Restart failed. Previous version restored.");
}
