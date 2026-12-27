// SPDX-License-Identifier: MIT
#pragma once

#include "../core/GameData.h"
#include <QAudioOutput>
#include <QDir>
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QPropertyAnimation>

namespace RM {

// One music clock per client, one foreground channel for all match speech.
// The view can be destroyed, hidden or switched without restarting either.
class MatchAudio final : public QObject {
public:
  explicit MatchAudio(GameData &data, QObject *parent);
  bool hasOpeningMusic() const;
  void start();
  void setEffectsVolume(float volume);
  void setMusicVolume(float volume);
  void previewSeat(const QString &seat);
  void setPreviewEnabled(bool enabled);
  void secondary(const QString &path, int loops);
  bool speaking() const { return current.priority != 0; }
  bool hasLine(const QString &name) const;

private:
  enum Priority { Preview = 1, Notice, Tactical, Warning, Critical, Result };
  struct Clip {
    QString path;
    int priority = 0;
    qint64 expires = 0;
    int loops = 1;
    bool local = false;
  };
  void enqueue(Clip clip);
  void advance();
  void clearSpeech();
  void mix();
  bool say(const QString &name, int priority = Notice, int cooldown = 1800);
  void stageChanged();
  void updateMusic();
  void setPerspective();
  bool inBattle() const;
  void baseAttack();
  void health(int id, int hp);
  void death(int id);
  void bindEvents();
  void bindFieldReports();
  void resetReports();

  GameData &game;
  QMediaPlayer music, speech;
  QAudioOutput bed, front;
  QPropertyAnimation gain;
  QElapsedTimer clock;
  QHash<QString, QString> files;
  QList<Clip> pending;
  Clip current;
  QHash<QString, qint64> deadlines;
  QHash<int, bool> alive;
  int lastBase = -1;
  int outpost = -1;
  int lastEconomy = -1;
  int previousTime = -1;
  int round = -1;
  int verdict = -1;
  int seat = -1;
  GameStage stage = GameStage::NOT_STARTED;
  float musicLevel = .5f;
  float effectsLevel = .5f;
  bool finalMinute = false;
  bool paused = false;
  bool enabled = false;
  bool previewEnabled = true;
  bool red() const { return game.currentRobotId() < 100; }
  QString side() const { return red() ? "red/" : "blue/"; }
};
} // namespace RM
