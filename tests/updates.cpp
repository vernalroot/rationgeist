#include "updates.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QJsonArray>
#include <QTemporaryDir>

#define CHECK(expr)                                                                                    \
    do {                                                                                               \
        if (!(expr)) {                                                                                 \
            qCritical() << "Failed at" << __LINE__ << #expr;                                           \
            return 1;                                                                                  \
        }                                                                                              \
    } while (false)
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationVersion("0.9.0");
    using namespace Releases;
    CHECK(newer("v0.10.0", "0.9.9"));
    CHECK(newer("v1.0.0", "0.99.99"));
    CHECK(!newer("v0.9.1", "0.10.0"));
    CHECK(!newer("v1.0.0", "1.0.0"));
    for (const auto &s : {"", "v1", "v2.1", "v1.0.1-rc.1", "v9.9.9/../foo", "v1.2.3\n", "v01.0.0"})
        CHECK(!newer(s, "0.1.0"));
    const qint64 t = 1850000000;
    CHECK(due(t, 0));
    CHECK(due(t, t + 1));
    CHECK(!due(t, t - 86399));
    CHECK(due(t, t - 86400));

    QByteArray contents("sample package");
    const auto hash = QCryptographicHash::hash(contents, QCryptographicHash::Sha256).toHex();
    QJsonObject asset{{"name", filename(true)},
                      {"size", contents.size()},
                      {"state", "uploaded"},
                      {"digest", "sha256:" + QString::fromLatin1(hash)}};
    QJsonObject release{{"tag_name", "v0.10.0"},
                        {"draft", false},
                        {"prerelease", false},
                        {"assets", QJsonArray{asset}}};
    CHECK(parse(release, false).tag.isEmpty());
    auto valid = parse(release, true);
    CHECK(valid.tag == "v0.10.0");
    QBuffer file(&contents);
    CHECK(file.open(QIODevice::ReadOnly));
    CHECK(verify(file, valid));
    contents[0] = 'S';
    CHECK(!verify(file, valid));
    contents.chop(1);
    CHECK(!verify(file, valid));
    for (auto flag : {"prerelease", "draft"}) {
        auto bad = release;
        bad[flag] = true;
        CHECK(parse(bad, true).tag.isEmpty());
    }
    release["tag_name"] = "v2.0.0/other";
    CHECK(parse(release, true).tag.isEmpty());
    release["tag_name"] = "v0.10.0";
    asset["name"] = filename(false);
    release["assets"] = QJsonArray{asset};
    CHECK(parse(release, false).tag == valid.tag);
    for (auto bad : {"sha256:aa", "", "sha256:xyz"}) {
        asset["digest"] = bad;
        release["assets"] = QJsonArray{asset};
        CHECK(parse(release, false).tag.isEmpty());
    }
    QTemporaryDir dir;
    CHECK(dir.isValid());
    QSettings settings(dir.filePath("test.ini"), QSettings::IniFormat);
    settings.setValue("updates/last", QDateTime::currentSecsSinceEpoch() - 3600);
    settings.setValue("updates/latest", "v0.10.0");
    {
        Updates updates(settings);
        CHECK(updates.daily());
        CHECK(updates.available() == "v0.10.0");
        CHECK(updates.releaseUrl() == "https://github.com/vernalroot/rationgeist/releases/tag/v0.10.0");
        updates.checkIfDue();
        CHECK(!updates.busy());
        updates.setDaily(false);
    }
    settings.remove("updates/last");
    app.setApplicationVersion("0.10.0");
    Updates current(settings);
    CHECK(!current.daily() && current.available().isEmpty());
    current.checkIfDue();
    CHECK(!settings.contains("updates/last") && !current.busy());
    return 0;
}
