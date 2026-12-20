#pragma once
#include <QJsonObject>
#include <QProcess>
#include <QSettings>
#include <QTemporaryFile>
#include <functional>
#include <memory>

namespace Releases {
struct Asset {
    QString tag;
    QByteArray digest;
    qint64 size = 0;
};
bool newer(const QString &tag, const QString &current);
bool due(qint64 now, qint64 last);
QString filename(bool compat);
Asset parse(const QJsonObject &release, bool compat);
bool verify(QIODevice &file, const Asset &asset);
} // namespace Releases

class Updates : public QObject {
    Q_OBJECT
  public:
    explicit Updates(QSettings &store);
    ~Updates() override;
    bool daily() const;
    void setDaily(bool on);
    void checkIfDue();
    void check();
    void install();
    bool canInstall() const;
    bool busy() const { return active; }
    QString available() const { return tag; }
    QString status() const { return message; }
    QString releaseUrl() const;

  signals:
    void changed();
    void preparingRestart();

  private:
    void lookup(bool installing);
    void download(const Releases::Asset &asset);
    void probe();
    void restart(const QString &name);
    void finish(const QString &status);
    void run(const QString &program, const QStringList &args, int timeout,
             std::function<void(bool, QByteArray)> done, qint64 limit = 0);
    QSettings &store;
    const QString path;
    const bool compat;
    QString tag, message, probePath;
    quint64 device = 0, inode = 0;
    bool active = false;
    std::unique_ptr<QTemporaryFile> staged;
};
