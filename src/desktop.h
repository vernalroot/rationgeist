#pragma once
#include "weekly.h"
#include <QObject>

QString appPath();
bool installLaunchers(bool startAtLogin);
bool startsAtLogin();
void notifyLimit(const Reading &r, qint64 now);

class Desktop : public QObject {
    Q_OBJECT
  public:
    Desktop();
    void poll();
    bool locked = false;
    bool idle = false;
    bool saving = false;
  signals:
    void changed();
  private slots:
    void lockChange(bool active);
    void sleepChange(bool sleeping);
};
