#pragma once
#include "updates.h"
#include "weekly.h"
#include <QDialog>
#include <QSettings>

Preferences loadPreferences(QSettings &store);
void savePreferences(QSettings &store, const Preferences &p);
class Settings : public QDialog {
    Q_OBJECT
  public:
    Settings(Preferences &prefs, const QString &status, Updates &updates, QWidget *parent);
  signals:
    void edited();
};
