// SPDX-License-Identifier: MIT
#include "MatchAudio.h"
#include "LocalAudio.h"
#include <QTimer>
#include <algorithm>

namespace RM {

MatchAudio::MatchAudio(GameData &data, QObject *parent)
    : QObject(parent), game(data), music(this), speech(this), bed(this), front(this),
      gain(&bed, "volume") {
  music.setObjectName("matchMusic");
  speech.setObjectName("matchVoice");
  bed.setVolume(0);
  front.setVolume(effectsLevel);
  music.setAudioOutput(&bed);
  speech.setAudioOutput(&front);
  clock.start();
  const auto dir = LocalAudio::directory();
  // Index once. Never search the disk from a telemetry callback.
  for (const QString &folder : {QString(), QString("red/"), QString("blue/")}) {
    for (const auto &f : QDir(dir.filePath(folder)).entryInfoList(QDir::Files | QDir::Readable)) {
      if (f.size() > 0 && QStringList{"wav","mp3","ogg","flac","m4a"}.contains(f.suffix().toLower()))
        files.insert(folder + f.completeBaseName().toLower(), f.absoluteFilePath());
    }
  }
  const QFileInfo overrideTrack(qEnvironmentVariable("RM_BGM_FILE"));
  if (overrideTrack.isFile() && overrideTrack.isReadable() && overrideTrack.size() > 0)
    files["bgm"] = overrideTrack.absoluteFilePath();
  for (const auto *key : {"grinder", "frank klepacki - grinder"})
    if (!files.contains("bgm") && files.contains(key))
      files["bgm"] = files.value(key);
  // Keep legacy filenames explicit for case-sensitive volumes and the resource audit.
  const QDir appDir(QCoreApplication::applicationDirPath());
  for (const auto *relative : {"resources/sounds/min3bgm.mp3", "resources/sounds/gameBg.mp3",
                               "resources/sounds/20game_finish.mp3"}) {
    const QFileInfo track(appDir, QString::fromLatin1(relative));
    const auto key = track.completeBaseName().toLower();
    if (track.isFile() && track.isReadable() && track.size() > 0 && !files.contains(key))
      files[key] = track.absoluteFilePath();
  }
  connect(&speech, &QMediaPlayer::mediaStatusChanged, this, [this](auto status) {
    if (status != QMediaPlayer::EndOfMedia && status != QMediaPlayer::InvalidMedia)
      return;
    QTimer::singleShot(0, this, [this] {
      if (speech.mediaStatus() == QMediaPlayer::EndOfMedia ||
          speech.mediaStatus() == QMediaPlayer::InvalidMedia) {
        current = {};
        advance();
      }
    });
  });
  connect(&music, &QMediaPlayer::mediaStatusChanged, this, [this](auto status) {
    if (status != QMediaPlayer::InvalidMedia)
      return;
    const auto failed = music.source().toLocalFile();
    QTimer::singleShot(0, this, [this, failed] {
      for (auto it = files.begin(); it != files.end(); )
        if (it.value() == failed) it = files.erase(it);
        else ++it;
      updateMusic();
    });
  });
  setPerspective();
  bindEvents();
}

bool MatchAudio::hasOpeningMusic() const {
  return files.contains("bgm") || files.contains("menu");
}

void MatchAudio::start() {
  if (enabled)
    return;
  enabled = true;
  stageChanged();
}

void MatchAudio::setEffectsVolume(float volume) {
  effectsLevel = volume;
  front.setVolume(volume);
  if (!volume)
    clearSpeech();
  mix();
}

void MatchAudio::setMusicVolume(float volume) {
  musicLevel = volume;
  mix();
}

void MatchAudio::mix() {
  const float target = effectsLevel * musicLevel * (speaking() ? .22f : 1.f);
  gain.stop();
  if (target == 0) {
    bed.setVolume(0);
    return;
  }
  gain.setDuration(speaking() ? 80 : 420);
  gain.setStartValue(bed.volume());
  gain.setEndValue(target);
  gain.start();
}

void MatchAudio::updateMusic() {
  if (!enabled)
    return;
  if (paused) {
    if (music.isPlaying())
      music.pause();
    return;
  }
  QStringList order;
  if (stage == GameStage::SETTLEMENT) {
    if (verdict >= 0)
      order << (verdict == 0 ? "draw" : (verdict == (red() ? 1 : 2) ? "win" : "loss"));
    order << "settlement" << "20game_finish";
  } else if (stage == GameStage::BATTLE) {
    if (finalMinute)
      order << "final-minute";
    order << "battle" << "gamebg";
  } else if (stage != GameStage::NOT_STARTED) {
    if (stage == GameStage::SELF_CHECK)
      order << "selfcheck";
    else if (stage == GameStage::COUNTDOWN)
      order << "countdown";
    order << "prepare" << "min3bgm";
  }
  order << "bgm" << "menu";
  if (stage == GameStage::BATTLE)
    order << "fallback-battle";
  else if (stage != GameStage::NOT_STARTED && stage != GameStage::SETTLEMENT)
    order << "fallback-prepare";
  order << "fallback-menu";
  for (const QString &key : order) {
    if (!files.contains(key))
      continue;
    const auto url = QUrl::fromLocalFile(files.value(key));
    const bool changed = music.source() != url;
    if (changed) {
      gain.stop();
      bed.setVolume(0);
      music.setSource(url);
      music.setLoops(key == "20game_finish" ? 1 : QMediaPlayer::Infinite);
      mix();
    }
    if (!music.isPlaying() && music.mediaStatus() != QMediaPlayer::EndOfMedia) {
      music.play();
    }
    return;
  }
  music.stop();
}

bool MatchAudio::hasLine(const QString &name) const {
  return game.uses2027Protocol() && (files.contains(side() + name) || files.contains(name));
}

bool MatchAudio::say(const QString &name, int priority, int cooldown) {
  if (!hasLine(name))
    return false;
  const auto now = clock.elapsed();
  if (effectsLevel == 0 || deadlines.value(name) > now)
    return true;
  deadlines[name] = now + cooldown;
  enqueue({files.value(side() + name, files.value(name)), priority,
           now + (priority >= Warning ? 5000 : priority == Tactical ? 3400 : 2200), 1, true});
  return true;
}

void MatchAudio::legacy(const QString &path, int loops) {
  if (!effectsLevel)
    return;
  const QFileInfo f(QDir(QCoreApplication::applicationDirPath()), path);
  if (f.isFile() && f.isReadable())
    enqueue({f.absoluteFilePath(), Tactical, clock.elapsed() + 6000, qMax(1, loops)});
}

void MatchAudio::previewSeat(const QString &label) {
  if (!previewEnabled || !effectsLevel || !game.uses2027Protocol() || label.size() != 2 ||
      !QString("RB").contains(label[0]) || !QString("123467").contains(label[1]))
    return;
  const bool previewRed = label[0] == 'R';
  const auto folder = previewRed ? QString("red/") : QString("blue/");
  auto path = files.value(folder + "seat-" + label[1]);
  if (label[1] == '1' && previewRed == red() && files.contains(folder + "hero")) {
    const auto units = game.dashboardData().value(previewRed ? "redRobots" : "blueRobots").toList();
    for (const auto &unit : units) {
      if (unit.toMap().value("heavy").toMap().contains("installedAt")) {
        path = files.value(folder + "hero");
        break;
      }
    }
  }
  if (path.isEmpty() || current.priority > Preview || deadlines.value(label) > clock.elapsed())
    return;
  deadlines[label] = clock.elapsed() + 1200;
  enqueue({path, Preview, clock.elapsed() + 600, 1, true});
}

void MatchAudio::setPreviewEnabled(bool value) {
  previewEnabled = value;
  if (!value && current.priority == Preview)
    clearSpeech();
}

void MatchAudio::clearSpeech() {
  pending.clear();
  current = {};
  speech.stop();
  mix();
}

void MatchAudio::enqueue(Clip clip) {
  // A newer seat replaces its preview. Only urgent alarms interrupt a report.
  if ((clip.priority == Result && current.priority != Result) ||
      (current.priority == Preview) ||
      (clip.priority >= Warning && current.priority < clip.priority && speaking())) {
    current = {};
    speech.stop();
  }
  if (current.path == clip.path)
    return;
  for (const auto &waiting : std::as_const(pending))
    if (waiting.path == clip.path)
      return;
  int pos = 0;
  while (pos < pending.size() && pending.at(pos).priority >= clip.priority)
    ++pos;
  pending.insert(pos, clip);
  if (pending.size() > 4)
    pending.removeLast();
  advance();
}

void MatchAudio::advance() {
  if (speaking())
    return;
  while (!pending.isEmpty()) {
    const auto next = pending.takeFirst();
    if (next.expires < clock.elapsed())
      continue;
    current = next;
    mix();
    speech.setSource(QUrl::fromLocalFile(next.path));
    speech.setLoops(next.loops);
    speech.setPosition(0);
    speech.play();
    return;
  }
  mix();
}

void MatchAudio::setPerspective() {
  if (seat == game.currentRobotId())
    return;
  seat = game.currentRobotId();
  if (current.priority != Preview)
    clearSpeech();
  const auto previewKey = QString(red() ? "R" : "B") + QString::number(seat % 100);
  const auto previewUntil = deadlines.value(previewKey);
  deadlines.clear();
  if (current.priority == Preview)
    deadlines.insert(previewKey, previewUntil);
  alive.clear();
  lastBase = outpost = -1;
}

bool MatchAudio::inBattle() const {
  return enabled && game.uses2027Protocol() && game.getCurrentStage() == GameStage::BATTLE &&
         !game.is_paused();
}

void MatchAudio::stageChanged() {
  if (!enabled)
    return;
  setPerspective();
  const auto next = game.getCurrentStage();
  const bool newRound = round != game.currentRound();
  const bool entered = stage != next || newRound;
  if (next != GameStage::BATTLE)
    finalMinute = false;
  else if (round < 0)
    finalMinute = game.getGameTime() > 0 && game.getGameTime() <= 60;
  const bool nextPaused = next == GameStage::BATTLE && game.is_paused();
  const bool pauseChanged = nextPaused != paused;
  if (entered) {
    round = game.currentRound();
    stage = next;
    if (newRound || next == GameStage::BATTLE || next == GameStage::SETTLEMENT ||
        next == GameStage::NOT_STARTED || next == GameStage::PREPARATION) {
      clearSpeech();
      deadlines.clear();
      alive.clear();
      lastBase = outpost = verdict = -1;
    }
  }
  paused = nextPaused;
  const int winner = next == GameStage::SETTLEMENT ? game.determineWinner() : 255;
  const bool result = winner <= 2 && verdict != winner;
  if (result)
    verdict = winner;
  // A split settlement packet can deliver the verdict a frame later. Hold
  // the current bed until then instead of briefly restarting the menu music.
  const bool awaitingResult = next == GameStage::SETTLEMENT && verdict < 0 &&
      !files.contains("settlement") && !files.contains("20game_finish") && music.isPlaying();
  if ((entered || pauseChanged || result) && !awaitingResult)
    updateMusic();
  if (!game.uses2027Protocol())
    return;
  if (result) {
    clearSpeech();
    const bool won = winner == (red() ? 1 : 2);
    say(winner == 0 ? "end" : (won ? "victory" : "defeat"), Result, 0);
    if (won)
      say("cheer", Result, 0);
  } else if (pauseChanged && next == GameStage::BATTLE) {
    clearSpeech();
    say(paused ? "hold" : "online", Warning, 0);
  } else if (entered && next == GameStage::PREPARATION) {
    say("standby");
  } else if (entered && next == GameStage::SELF_CHECK) {
    say("signal");
  } else if (entered && next == GameStage::COUNTDOWN) {
    say("ready", Tactical);
  } else if (entered && next == GameStage::BATTLE) {
    say("online", Tactical);
  }
}

void MatchAudio::baseAttack() {
  if (inBattle())
    say("base-attack", Critical, 5000);
}

void MatchAudio::death(int id) {
  if (id <= 0 || id % 100 < 1 || id % 100 > 7 || (id < 100) != red())
    return;
  if (alive.value(id, true))
    say("lost", Warning, 1100);
  alive.insert(id, false);
}

void MatchAudio::health(int id, int hp) {
  if (!inBattle() || (id < 100) != red())
    return;
  if (hp == 0 && alive.value(id, false))
    death(id);
  else if (hp > 0 && !alive.value(id, true))
    say(id % 100 == 7 && hasLine("seat-7") ? "seat-7" :
        (id == seat ? "ready" : "reinforce"), Notice, 3200);
  alive.insert(id, hp > 0);
}

void MatchAudio::bindEvents() {
  connect(&game, &GameData::myRobotUpdated, this, &MatchAudio::setPerspective);
  connect(&game, &GameData::robotDataUpdated, this, [this, previous = -1, last = -1](int id) mutable {
    if (id != game.currentRobotId())
      return;
    const auto *robot = game.getRobotById(id);
    if (!robot || robot->level == 0)
      return;
    if (inBattle() && previous == id && last > 0 && robot->level > last)
      say("promoted", Notice, 4000);
    previous = id;
    last = robot->level;
  });
  // A time-only packet need not emit gameStateUpdated. Do not carry a five-second
  // pre-match countdown into battle when the stage arrives ahead of its clock.
  connect(&game, &GameData::gameTimeUpdated, this, [this](quint16 seconds) {
    if (game.getCurrentStage() != GameStage::BATTLE || seconds == 0)
      return;
    // Ignore minor corrections near the boundary and keep the cue through 00:00.
    const bool late = seconds <= (finalMinute ? 63 : 60);
    if (late == finalMinute)
      return;
    finalMinute = late;
    if (inBattle() && stage == GameStage::BATTLE && !paused && round == game.currentRound())
      updateMusic();
  });
  connect(&game, &GameData::gameStateUpdated, this, &MatchAudio::stageChanged);
  connect(&game, &GameData::gameResultReceived, this, &MatchAudio::stageChanged);
  connect(&game, &GameData::matchProfileChanged, this, [this] {
    seat = round = -1;
    setPerspective();
    stageChanged();
  });
  connect(&game, &GameData::globalHealthSample, this, &MatchAudio::health);
  connect(&game, &GameData::killEventOccurred, this, [this](const KillRecord &r) {
    if (!inBattle())
      return;
    if ((r.victimId < 100) == red())
      death(r.victimId);
    else if (r.killerId == seat)
      say("objective", Tactical, 2000);
  });
  connect(&game, &GameData::baseUnderAttackEvent, this, [this](bool isRed) {
    if (isRed == red()) baseAttack();
  });
  connect(&game, &GameData::allyBaseHealthDropAlertTriggered, this, &MatchAudio::baseAttack);
  connect(&game, &GameData::baseHealthUpdated, this, [this](TeamColor team) {
    if (!inBattle() || (team == TeamColor::RED) != red())
      return;
    const int hp = red() ? game.redBaseHealth() : game.blueBaseHealth();
    if (lastBase > hp)
      baseAttack();
    lastBase = hp;
  });
  connect(&game, &GameData::outpostDestroyed, this, [this](bool isRed) {
    if (!inBattle())
      return;
    if (isRed == red()) {
      outpost = 0;
      say("outpost-lost", Warning, 5000);
    } else {
      say("objective", Tactical);
    }
  });
  connect(&game, &GameData::outpostHealthUpdated, this, [this](TeamColor team) {
    if (!inBattle() || (team == TeamColor::RED) != red())
      return;
    const int hp = red() ? game.redOutpostHealth() : game.blueOutpostHealth();
    if (outpost > 0 && hp == 0)
      say("outpost-lost", Warning, 5000);
    else if (outpost == 0 && hp > 0)
      say("rebuild", Tactical, 5000);
    outpost = hp;
  });
  connect(&game, &GameData::territoryControlChanged, this, [this](bool friendly) {
    if (inBattle()) say(friendly ? "station-taken" : "station-lost", Tactical, 3000);
  });
  connect(&game, &GameData::dartImpact, this, [this](bool redAttacker) {
    if (inBattle()) say(redAttacker == red() ? "objective" : "warning", Warning);
  });
  connect(&game, &GameData::assemblyOutcome, this, [this](int code) {
    if (inBattle()) say(code == 0 ? "assembly" : "cancel", Tactical);
  });
  connect(&game, &GameData::heavyUpgradeConfirmed, this, [this] {
    if (inBattle()) {
      say("upgrade", Tactical, 5000);
      say("hero", Tactical, 5000);
    }
  });
  connect(&game, &GameData::buffGained, this, [this](int type, int level) {
    if (!inBattle() || deadlines.value("buff") > clock.elapsed())
      return;
    deadlines["buff"] = clock.elapsed() + 4000;
    if (level < 0)
      say("warning", Warning);
    else if (type == 1 || type == 2)
      say(type == 1 ? "buff-attack" : "buff-armor");
    else
      say(type == 5 ? "repaired" : "upgraded");
  });
  connect(&game, &GameData::runeActived, this, [this] {
    if (inBattle()) say("tech", Tactical, 6000);
  });
  connect(&game, &GameData::airSupportStarted, this, [this](bool isRed) {
    if (inBattle()) say(isRed == red() ? "air-own" : "air-enemy", Warning, 5000);
  });
  connect(&game, &GameData::refereeWarningUpdated, this, [this] {
    if (inBattle()) say("warning", Warning, 3500);
  });
  connect(&game, &GameData::officialEventPopupRequested, this, [this](int id) {
    if (!inBattle())
      return;
    switch (id) {
    case 3: say("objective", Notice, 3500); break;
    case 11: baseAttack(); break;
    case 12: case 13: say("objective", Tactical, 2500); break;
    case 14: say("warning", Warning); break;
    default: break;
    }
  });
}

} // namespace RM
