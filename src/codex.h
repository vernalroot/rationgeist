#pragma once
#include "weekly.h"
#include <QObject>
#include <QPointer>
#include <QProcess>

QProcessEnvironment hostEnvironment();
QString locateCodex(const QString &overridePath);

class Codex : public QObject {
    Q_OBJECT
  public:
    using QObject::QObject;
    ~Codex() override;
    bool busy() const { return process != nullptr; }
    void fetch(const QString &overridePath);
  signals:
    void ready(Reading reading, QString error);

  private:
    void complete(Reading reading, const QString &error);
    void send(const QJsonObject &message);
    void consume();
    QPointer<QProcess> process;
    bool initialized = false;
};
