#include "core/GameData.h"
#include "network/ControllerLink.h"
#include "ui/MainWindow.h"
#include "ui/StartupVideo.h"
#include "ui/LocalAudio.h"
#include "ui/MatchAudio.h"
#include "widgets/GameResultWidget.h"
#include "widgets/HeroVideoWidget.h"
#include "widgets/VideoBackgroundWidget.h"

#include <QApplication>
#include <QAudioOutput>
#include <QSoundEffect>
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAudioBuffer>
#include <QAudioBufferOutput>
#endif
#include <QTemporaryDir>
#include <QDir>
#include <QFontMetricsF>
#include <QImage>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMediaPlayer>
#include <QQuickItem>
#include <QQuickWidget>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QToolTip>
#include <QVideoSink>
#include <QWidget>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <string>

#include "robomaster.pb.h"

namespace {

int childStackIndex(QWidget *parent, QObject *child) {
  if (!parent || !child) {
    return -1;
  }
  return parent->children().indexOf(child);
}

QQuickItem *findVisualItem(QQuickItem *root, const QString &name) {
  if (root->objectName() == name)
    return root;
  for (auto *child : root->childItems()) {
    if (auto *found = findVisualItem(child, name))
      return found;
  }
  return nullptr;
}

} // namespace

class TestMainWindowTacticalHotkeyIntegration : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    qputenv("RM_DISABLE_AUDIO", "1");
    qputenv("RM_MATCH_PROFILE", "legacy2026");
    qunsetenv("RM_DEVTOOLS");
    qunsetenv("RM_S1_ENGINE_HOST");
    Q_INIT_RESOURCE(qml);
    Q_INIT_RESOURCE(resources);
  }

  void cleanupTestCase() {
    qunsetenv("RM_MATCH_PROFILE");
    Q_CLEANUP_RESOURCE(resources);
    Q_CLEANUP_RESOURCE(qml);
  }

  void testTacticalMapStartsLargeAndMIsScoped() {
    // MainWindow 使用零延时 single-shot 延后启动服务。保持本测试同步执行，
    // 这样只覆盖 UI 路由，不启动网络、模拟器和视频服务。
    RM::MainWindow window;
    QWidget *clientTarget = window.centralWidget();
    QVERIFY(clientTarget);
    auto *tacticalPage =
        window.findChild<QQuickWidget *>(QStringLiteral("tacticalPageWidget"));
    QVERIFY(tacticalPage);
    QVERIFY(tacticalPage->rootObject());
    auto *gameData = window.findChild<GameData *>();
    auto *heroVideo = window.findChild<RM::HeroVideoWidget *>();
    QVERIFY(gameData);
    QVERIFY(heroVideo);
    QVERIFY(tacticalPage->rootObject()
                ->property("cameraRefreshEnabled")
                .toBool());
    QVERIFY(window.tacticalLargeMapMode());
    QVERIFY(window.tacticalLargeMapRendered());

    QSignalSpy modeChangedSpy(&window,
                              &RM::MainWindow::tacticalLargeMapModeChanged);
    QVERIFY(modeChangedSpy.isValid());

    QKeyEvent shortcutOverride(QEvent::ShortcutOverride, Qt::Key_M,
                               Qt::NoModifier);
    QApplication::sendEvent(clientTarget, &shortcutOverride);
    QVERIFY(shortcutOverride.isAccepted());
    QVERIFY(window.tacticalLargeMapMode());
    QCOMPARE(modeChangedSpy.count(), 0);

    QWidget unrelatedTopLevel;
    QKeyEvent unrelatedWindowM(QEvent::KeyPress, Qt::Key_M, Qt::NoModifier);
    QApplication::sendEvent(&unrelatedTopLevel, &unrelatedWindowM);
    QVERIFY(window.tacticalLargeMapMode());
    QCOMPARE(modeChangedSpy.count(), 0);

    // 现有飞镖模拟会依次经过 GameData 的飞镖信号和真实敌方命中共用的
    // 处理路径；触发后应退出启动时的大地图，切到操作/视频页。
    QKeyEvent dartHit(QEvent::KeyPress, Qt::Key_D,
                      Qt::ControlModifier | Qt::ShiftModifier);
    QApplication::sendEvent(&window, &dartHit);
    QVERIFY(dartHit.isAccepted());
    QVERIFY(!window.tacticalLargeMapMode());
    QVERIFY(!tacticalPage->rootObject()
                 ->property("cameraRefreshEnabled")
                 .toBool());
    QVERIFY(!window.tacticalLargeMapRendered());
    QCOMPARE(modeChangedSpy.count(), 1);

    // 操作页沿用原有 M 键行为，但不能改动战术页新增状态。
    QKeyEvent operationScreenM(QEvent::KeyPress, Qt::Key_M, Qt::NoModifier);
    QApplication::sendEvent(clientTarget, &operationScreenM);
    QVERIFY(operationScreenM.isAccepted());
    auto *pilotMap = window.findChild<QQuickWidget *>("pilotLargeMiniMap");
    QVERIFY(pilotMap && !pilotMap->isHidden());
    QVERIFY(!window.tacticalLargeMapMode());
    QCOMPARE(modeChangedSpy.count(), 1);

    QKeyEvent enterTacticalMode(QEvent::KeyPress, Qt::Key_T,
                                Qt::ControlModifier);
    QApplication::sendEvent(clientTarget, &enterTacticalMode);
    QVERIFY(enterTacticalMode.isAccepted());
    QVERIFY(pilotMap->isHidden());
    QVERIFY(tacticalPage->rootObject()
                ->property("cameraRefreshEnabled")
                .toBool());
    QVERIFY(!window.tacticalLargeMapMode());
    QCOMPARE(modeChangedSpy.count(), 1);

    QKeyEvent tacticalMAgain(QEvent::KeyPress, Qt::Key_M, Qt::NoModifier);
    QApplication::sendEvent(clientTarget, &tacticalMAgain);
    QVERIFY(tacticalMAgain.isAccepted());
    QVERIFY(window.tacticalLargeMapMode());
    QCOMPARE(modeChangedSpy.count(), 2);

    // QML 战术页显示期间，从工业相机机器人切换到 R3 后，不能重新显示
    // 先前非战术页面遗留的原生视频帧。
    heroVideo->setCurrentRobotId(6);
    heroVideo->setFrame(QImage(16, 16, QImage::Format_RGB32));
    heroVideo->hide();
    gameData->setCurrentRobotId(3);
    gameData->robotDataUpdated(3);
    QVERIFY(heroVideo->isHidden());

    QKeyEvent leaveTacticalMode(QEvent::KeyPress, Qt::Key_T,
                                Qt::ControlModifier);
    QApplication::sendEvent(clientTarget, &leaveTacticalMode);
    QVERIFY(leaveTacticalMode.isAccepted());
    QVERIFY(!tacticalPage->rootObject()
                 ->property("cameraRefreshEnabled")
                 .toBool());
    QVERIFY(heroVideo->isHidden());
    QVERIFY(!window.tacticalLargeMapMode());
    QCOMPARE(modeChangedSpy.count(), 3);
  }

  void testDartOcclusionReturnsToMapOnlyTacticalScreen() {
    RM::MainWindow window;
    QWidget *clientTarget = window.centralWidget();
    QVERIFY(clientTarget);

    auto *tacticalPage =
        window.findChild<QQuickWidget *>(QStringLiteral("tacticalPageWidget"));
    auto *gameData = window.findChild<GameData *>();
    QVERIFY(tacticalPage);
    QVERIFY(gameData);

    QKeyEvent dartHit(QEvent::KeyPress, Qt::Key_D,
                      Qt::ControlModifier | Qt::ShiftModifier);
    QApplication::sendEvent(&window, &dartHit);
    QVERIFY(dartHit.isAccepted());
    QVERIFY(!window.tacticalLargeMapMode());
    QVERIFY(tacticalPage->isHidden());

    // 生产策略把命中当秒计入遮挡，因此固定 10 秒的遮挡需经过
    // 11 次协议倒计时更新才归零。
    gameData->simulateGameTimeElapse(11);

    QVERIFY(!tacticalPage->isHidden());
    QVERIFY(window.tacticalLargeMapMode());
    QVERIFY(window.tacticalLargeMapRendered());

    // 自动恢复后，M 键仍可打开原有战术指令页。
    QKeyEvent showCommandScreen(QEvent::KeyPress, Qt::Key_M, Qt::NoModifier);
    QApplication::sendEvent(clientTarget, &showCommandScreen);
    QVERIFY(showCommandScreen.isAccepted());
    QVERIFY(!window.tacticalLargeMapMode());
  }

  void testTacticalLargeMapSitsBetweenPhasePopupAndTimedEventPopup() {
    RM::MainWindow window;
    window.resize(1920, 1080);
    window.show();
    QTest::qWait(50);

    QWidget *clientTarget = window.centralWidget();
    QVERIFY(clientTarget);

    auto *gameData = window.findChild<GameData *>();
    QVERIFY(gameData);

    auto *tacticalPage =
        window.findChild<QQuickWidget *>(QStringLiteral("tacticalPageWidget"));
    auto *officialPopup = window.findChild<QQuickWidget *>(
        QStringLiteral("officialEventPopupWidget"));
    auto *timedPopup = window.findChild<QQuickWidget *>(
        QStringLiteral("tacticalTimedEventPopup0"));
    auto *popupOverlay =
        window.findChild<QQuickWidget *>(QStringLiteral("popupOverlayWidget"));
    QVERIFY(tacticalPage);
    QVERIFY(officialPopup);
    QVERIFY(timedPopup);
    QVERIFY(popupOverlay);

    auto sendKeyPress = [&](int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
      QKeyEvent event(QEvent::KeyPress, key, modifiers);
      QApplication::sendEvent(clientTarget, &event);
      QVERIFY(event.isAccepted());
    };

    sendKeyPress(Qt::Key_M);
    QTRY_VERIFY(!tacticalPage->isHidden());

    const int officialDisplayToken =
        officialPopup->property("displayToken").toInt();
    sendKeyPress(Qt::Key_F9, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(officialPopup->property("displayToken").toInt() >
                officialDisplayToken);
    // 官方事件面板当前按产品策略保持隐藏，调试键只刷新事件内容。
    QVERIFY(officialPopup->isHidden());

    sendKeyPress(Qt::Key_F8, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(!timedPopup->isHidden());

    QTRY_VERIFY(childStackIndex(clientTarget, timedPopup) >
                childStackIndex(clientTarget, tacticalPage));

    sendKeyPress(Qt::Key_M);
    QTRY_VERIFY(window.tacticalLargeMapMode());
    QTRY_VERIFY(window.tacticalLargeMapRendered());
    QTRY_VERIFY(childStackIndex(clientTarget, tacticalPage) >
                childStackIndex(clientTarget, timedPopup));

    robomaster::GameStatus status;
    status.set_current_stage(1);
    status.set_stage_countdown_sec(30);
    status.set_stage_elapsed_sec(0);
    status.set_red_score(0);
    status.set_blue_score(0);
    status.set_current_round(1);
    status.set_total_rounds(1);
    status.set_is_paused(false);
    gameData->updateGameStatus(status);

    QTRY_VERIFY(!popupOverlay->isHidden());
    QTRY_VERIFY(childStackIndex(clientTarget, popupOverlay) >
                childStackIndex(clientTarget, tacticalPage));
    QTRY_VERIFY(childStackIndex(clientTarget, tacticalPage) >
                childStackIndex(clientTarget, timedPopup));
  }

  void testLocalAudioPack() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QDir dir(temp.path());
    QVERIFY(RM::LocalAudio::cues(dir).isEmpty());
    QVERIFY(RM::LocalAudio::intro(dir).isEmpty());
    // Exercise lookup using packaged fixtures, without playing anything.
    for (const auto *file : {"intro.wav", "uslide1.wav", "MenuSlideOut.wav", "umenucl1.wav",
                             "MenuTab.wav", "base.wav", "unused.wav"})
      QVERIFY(QFile::copy(":/console/select.wav", dir.filePath(file)));
    const auto bank = RM::LocalAudio::cues(dir);
    QCOMPARE(RM::LocalAudio::intro(dir).fileName(), QStringLiteral("intro.wav"));
    QCOMPARE(bank.value("dock").fileName(), QStringLiteral("uslide1.wav"));
    QCOMPARE(bank.value("rack3"), bank.value("dock"));
    QCOMPARE(bank.value("shutter").fileName(), QStringLiteral("MenuSlideOut.wav"));
    QCOMPARE(bank.value("base").fileName(), QStringLiteral("base.wav"));
    QCOMPARE(bank.value("switch").fileName(), QStringLiteral("MenuTab.wav"));
    QCOMPARE(bank.value("select").fileName(), QStringLiteral("umenucl1.wav"));
    QCOMPARE(bank.value("confirm"), bank.value("select"));
    QVERIFY(!bank.contains("online") && !bank.contains("warn") && !bank.contains("unused"));
    QVERIFY(!bank.contains("intro"));
    const auto resolved = RM::LocalAudio::resolvedCues(dir);
    QCOMPARE(resolved.size(), 16);
    QCOMPARE(resolved.value("base"), bank.value("base"));
    QCOMPARE(resolved.value("warn"), QUrl("qrc:/console/warn.wav"));
    QCOMPARE(RM::LocalAudio::resolvedCues(dir, true).value("base"), QUrl("qrc:/console/base.wav"));
  }

  void testMatchMusicAndVoices() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto previousDir = qgetenv("RM_LOCAL_AUDIO_DIR");
    const auto previousTrack = qgetenv("RM_BGM_FILE");
    const auto reset = qScopeGuard([&] {
      if (previousDir.isNull()) qunsetenv("RM_LOCAL_AUDIO_DIR");
      else qputenv("RM_LOCAL_AUDIO_DIR", previousDir);
      if (previousTrack.isNull()) qunsetenv("RM_BGM_FILE");
      else qputenv("RM_BGM_FILE", previousTrack);
    });
    const QDir dir(temp.path());
    for (const auto *side : {"red", "blue"}) {
      QVERIFY(dir.mkdir(side));
      for (const auto *line : {"lost", "seat-6", "base-attack", "victory", "defeat", "end",
                               "standby", "seat-7", "buff-armor", "assembly", "upgrade"}) {
        QVERIFY(QFile::copy(":/console/confirm.wav", dir.filePath(QString(side) + "/" + line + ".wav")));
      }
    }
    for (const auto *file : {"bgm.wav", "prepare.wav", "battle.wav", "cheer.wav"})
      QVERIFY(QFile::copy(":/console/confirm.wav", dir.filePath(file)));
    qunsetenv("RM_BGM_FILE");
    qputenv("RM_LOCAL_AUDIO_DIR", temp.path().toLocal8Bit());

    GameData data;
    data.setMatchProfile(RM::MatchProfile::Rmuc2027);
    data.setCurrentRobotId(103);
    RM::MatchAudio player(data, nullptr);
    auto *music = player.findChild<QMediaPlayer *>("matchMusic");
    auto *voice = player.findChild<QMediaPlayer *>("matchVoice");
    QVERIFY(music && voice);
    music->audioOutput()->setMuted(true);
    voice->audioOutput()->setMuted(true);
    QSignalSpy musicChanges(music, &QMediaPlayer::sourceChanged);
    QSignalSpy voiceChanges(voice, &QMediaPlayer::sourceChanged);
    player.start();
    player.start();
    QCOMPARE(music->source().fileName(), QString("bgm.wav"));
    QCOMPARE(music->loops(), QMediaPlayer::Infinite);
    player.previewSeat("R6");
    QVERIFY(voice->source().path().endsWith("/red/seat-6.wav"));
    player.previewSeat("B6");
    QVERIFY(voice->source().path().endsWith("/blue/seat-6.wav"));
    QCOMPARE(data.currentRobotId(), 103);
    player.previewSeat("B6");
    QCOMPARE(voiceChanges.count(), 2);
    QCOMPARE(musicChanges.count(), 1);

    robomaster::GameStatus s;
    const auto stage = [&](GameStage value) {
      s.set_current_round(1);
      s.set_current_stage(static_cast<int>(value));
      data.updateGameStatus(s);
    };
    stage(GameStage::PREPARATION);
    QCOMPARE(music->source().fileName(), QString("prepare.wav"));
    stage(GameStage::SELF_CHECK);
    stage(GameStage::COUNTDOWN);
    QCOMPARE(musicChanges.count(), 2);
    stage(GameStage::BATTLE);
    QCOMPARE(music->source().fileName(), QString("battle.wav"));
    stage(GameStage::BATTLE);
    QCOMPARE(musicChanges.count(), 3);
    robomaster::GlobalUnitStatus units;
    for (int hp : {500, 250, 250, 400, 500, 250, 250, 400})
      units.add_robot_health(hp);
    units.set_base_health(8000);
    data.updateGlobalUnitStatus(units);
    voiceChanges.clear();
    units.set_enemy_base_health(4000);
    units.set_robot_health(5, 0);
    data.updateGlobalUnitStatus(units);
    QCOMPARE(voiceChanges.count(), 0);
    units.set_robot_health(1, 0);
    data.updateGlobalUnitStatus(units);
    QVERIFY(voice->source().path().endsWith("/blue/lost.wav"));
    data.recordKill(3, 103);
    data.updateGlobalUnitStatus(units);
    QCOMPARE(voiceChanges.count(), 1);
    units.set_base_health(7995);
    data.updateGlobalUnitStatus(units);
    QVERIFY(voice->source().path().endsWith("/blue/base-attack.wav"));
    robomaster::RoboMasterMessage event;
    event.mutable_event()->set_event_id(11);
    data.processProtocolData(event);
    QCOMPARE(voiceChanges.count(), 2);
    player.previewSeat("R6");
    QCOMPARE(voiceChanges.count(), 2);

    stage(GameStage::SETTLEMENT);
    QCOMPARE(voiceChanges.count(), 2);
    s.set_game_result(2);
    data.updateGameStatus(s);
    QVERIFY(voice->source().path().endsWith("/blue/victory.wav"));
    data.updateGameStatus(s);
    QCOMPARE(voiceChanges.count(), 3);
    if (!qEnvironmentVariableIsEmpty("RM_VERIFY_BOOT_AUDIO")) {
      QTRY_COMPARE_WITH_TIMEOUT(voice->source().fileName(), QString("cheer.wav"), 4000);
    }
    data.setCurrentRobotId(3);
    s.clear_game_result();
    stage(GameStage::BATTLE);
    data.recordKill(103, 3);
    QVERIFY(voice->source().path().endsWith("/red/lost.wav"));
    s.set_game_result(2);
    stage(GameStage::SETTLEMENT);
    QVERIFY(voice->source().path().endsWith("/red/defeat.wav"));
    s.clear_game_result();
    stage(GameStage::BATTLE);
    s.set_game_result(0);
    stage(GameStage::SETTLEMENT);
    QVERIFY(voice->source().path().endsWith("/red/end.wav"));
  }

  void testTrainingSpeechRouting() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto oldDir = qgetenv("RM_LOCAL_AUDIO_DIR");
    const auto restore = qScopeGuard([&] {
      if (oldDir.isNull()) qunsetenv("RM_LOCAL_AUDIO_DIR");
      else qputenv("RM_LOCAL_AUDIO_DIR", oldDir);
    });
    qputenv("RM_LOCAL_AUDIO_DIR", temp.path().toLocal8Bit());
    const QDir dir(temp.path());
    for (const auto &side : {QString("red"), QString("blue")}) {
      QVERIFY(dir.mkdir(side));
      for (const auto *key : {"outpost-attack", "incoming-dart", "dart-ready",
                              "enemy-heavy", "strike", "danger", "defenses-offline",
                              "minute", "rune-active", "beacon", "upgrade-complete",
                              "repairing", "assembly", "mission-fail", "available",
                              "building-off", "power-down", "alert", "tech", "cash-low"})
        QVERIFY(QFile::copy(":/console/confirm.wav", dir.filePath(side + "/" + key + ".wav")));
    }
    for (int seat : {1, 101}) {
      GameData data;
      data.setMatchProfile(RM::MatchProfile::Rmuc2027);
      data.setCurrentRobotId(seat);
      RM::MatchAudio player(data, nullptr);
      auto *voice = player.findChild<QMediaPlayer *>("matchVoice");
      QVERIFY(voice);
      voice->audioOutput()->setMuted(true);
      player.start();
      robomaster::GameStatus stage;
      stage.set_current_round(1);
      stage.set_current_stage(int(GameStage::BATTLE));
      stage.set_stage_countdown_sec(300);
      data.updateGameStatus(stage);
      const auto check = [&](const QString &key) {
        const auto expected = dir.filePath((seat == 1 ? "red/" : "blue/") + key + ".wav");
        QCOMPARE(voice->source().toLocalFile(), expected);
        player.setEffectsVolume(0);
        player.setEffectsVolume(.5);
      };
      const auto event = [&](int id, const char *param = "") {
        robomaster::RoboMasterMessage msg;
        msg.mutable_event()->set_event_id(id);
        msg.mutable_event()->set_param(param);
        data.processProtocolData(msg);
      };
      player.secondary(dir.filePath("red/tech.wav"), 3);
      QVERIFY(voice->source().isEmpty());
      robomaster::GlobalUnitStatus status;
      status.set_outpost_health(1000);
      status.set_enemy_outpost_health(1000);
      data.updateGlobalUnitStatus(status);
      if (seat == 1) status.set_enemy_outpost_health(850);
      else status.set_outpost_health(850);
      data.updateGlobalUnitStatus(status);
      QVERIFY(voice->source().isEmpty());
      status.set_outpost_health(800);
      status.set_enemy_outpost_health(800);
      data.updateGlobalUnitStatus(status);
      check("outpost-attack");
      event(10);
      check("incoming-dart");
      player.secondary("resources/sounds/dart_can_open.mov", 1);
      check("dart-ready");
      player.secondary("resources/sounds/enemy_buyback_hero_revived.mp3", 1);
      check("enemy-heavy");
      event(9, seat == 1 ? "1,4" : "2,4");
      check("strike");
      event(9, seat == 1 ? "2,4" : "1,4");
      check("alert");
      event(12);
      check("building-off");
      event(13);
      check("power-down");
      event(15, "0");
      check("assembly");
      event(15, "5");
      check("mission-fail");
      event(3, "5,9.4");
      check("rune-active");
      robomaster::MapClickInfo marker;
      marker.set_type(1);
      marker.set_mode(1);
      marker.set_map_x(6);
      marker.set_map_y(7);
      data.receiveMapClick(marker);
      check("beacon");
      robomaster::GlobalLogisticsStatus logistics;
      logistics.set_remaining_economy(500);
      logistics.set_tech_level(1);
      data.updateGlobalLogisticsStatus(logistics);
      logistics.set_tech_level(2);
      data.updateGlobalLogisticsStatus(logistics);
      check("tech");
      if (seat == 1) {
        logistics.set_tech_level(3);
        data.updateGlobalLogisticsStatus(logistics);
      } else {
        robomaster::RobotModuleStatus permission;
        permission.set_laser_detection_module(1);
        data.updateRobotModuleStatus(permission);
      }
      check("available");
      logistics.set_remaining_economy(0);
      data.updateGlobalLogisticsStatus(logistics);
      check("cash-low");
      event(16, seat == 1 ? "1" : "101");
      check("upgrade-complete");
      stage.set_stage_countdown_sec(61);
      data.updateGameStatus(stage);
      stage.set_stage_countdown_sec(60);
      data.updateGameStatus(stage);
      check("minute");
      stage.set_is_paused(true);
      data.updateGameStatus(stage);
      event(14);
      QVERIFY(!player.speaking());
    }
  }

  void testPreMatchTrackOverrides() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto oldDir = qgetenv("RM_LOCAL_AUDIO_DIR");
    const auto restore = qScopeGuard([&] {
      if (oldDir.isNull()) qunsetenv("RM_LOCAL_AUDIO_DIR");
      else qputenv("RM_LOCAL_AUDIO_DIR", oldDir);
    });
    qputenv("RM_LOCAL_AUDIO_DIR", temp.path().toLocal8Bit());
    const QDir dir(temp.path());
    for (const auto *name : {"prepare.wav", "selfcheck.wav", "countdown.wav", "battle.wav",
                             "final-minute.wav", "win.wav", "loss.wav", "draw.wav"})
      QVERIFY(QFile::copy(":/console/confirm.wav", dir.filePath(name)));
    QVERIFY(dir.mkdir("blue"));
    QVERIFY(QFile::copy(":/console/confirm.wav", dir.filePath("blue/battle.wav")));
    GameData game;
    game.setMatchProfile(RM::MatchProfile::Rmuc2027);
    RM::MatchAudio player(game, nullptr);
    auto *music = player.findChild<QMediaPlayer *>("matchMusic");
    QVERIFY(music);
    music->audioOutput()->setMuted(true);
    player.start();
    robomaster::GameStatus packet;
    packet.set_current_round(1);
    auto check = [&](GameStage stage, const QString &name) {
      packet.set_current_stage(static_cast<int>(stage));
      game.updateGameStatus(packet);
      QCOMPARE(music->source().fileName(), name);
    };
    check(GameStage::PREPARATION, "prepare.wav");
    check(GameStage::SELF_CHECK, "selfcheck.wav");
    packet.set_stage_countdown_sec(5);
    check(GameStage::COUNTDOWN, "countdown.wav");
    packet.clear_stage_countdown_sec();
    check(GameStage::BATTLE, "battle.wav");
    game.setCurrentRobotId(103);
    QCOMPARE(music->source().toLocalFile(), dir.filePath("blue/battle.wav"));
    game.setCurrentRobotId(3);
    QCOMPARE(music->source().toLocalFile(), dir.filePath("battle.wav"));
    QSignalSpy switches(music, &QMediaPlayer::sourceChanged);
    packet.clear_current_stage();
    bool reachedMinute = false;
    for (int left : {420, 61, 60, 60, 61, 59, 0}) {
      reachedMinute |= left == 60;
      packet.set_stage_countdown_sec(left);
      game.updateGameStatus(packet);
      QCOMPARE(music->source().fileName(), !reachedMinute
                   ? QString("battle.wav") : QString("final-minute.wav"));
    }
    QCOMPARE(switches.count(), 1);
    packet.set_stage_countdown_sec(150);
    game.updateGameStatus(packet);
    QCOMPARE(music->source().fileName(), QString("battle.wav"));
    packet.set_is_paused(true);
    packet.set_stage_countdown_sec(58);
    game.updateGameStatus(packet);
    QCOMPARE(music->source().fileName(), QString("battle.wav"));
    packet.set_is_paused(false);
    game.updateGameStatus(packet);
    QCOMPARE(music->source().fileName(), QString("final-minute.wav"));
    game.setCurrentRobotId(103);
    packet.set_game_result(2);
    check(GameStage::SETTLEMENT, "win.wav");
    packet.set_game_result(1);
    check(GameStage::SETTLEMENT, "loss.wav");
    packet.set_game_result(0);
    check(GameStage::SETTLEMENT, "draw.wav");
  }

  void testConsoleSoundAssets() {
    const QStringList cues{"dock", "shutter", "rail", "rack1", "rack3", "rack5", "base",
                           "outpost", "online", "open", "close", "switch", "select",
                           "confirm", "warn", "upgrade"};
    QCOMPARE(QDir(":/console").entryList({"*.wav"}, QDir::Files).size(), cues.size());
    for (const QString &cue : cues) {
      QFile wav(":/console/" + cue + ".wav");
      QVERIFY(wav.open(QIODevice::ReadOnly));
      const auto header = wav.read(44);
      QCOMPARE(header.left(4), QByteArray("RIFF"));
      QCOMPARE(header.mid(8, 4), QByteArray("WAVE"));
      QCOMPARE(header.mid(20, 8), QByteArray::fromHex("0100020080bb0000")); // PCM, stereo, 48 kHz
      QCOMPARE(header.mid(34, 2), QByteArray::fromHex("1000"));
      QCOMPARE(header.mid(36, 4), QByteArray("data"));
      QVERIFY(wav.size() > 44 && wav.size() <= 230444);
      QVERIFY((wav.size() - 44) % 4 == 0);
      QVERIFY(wav.readAll().count(char(0)) < wav.size() - 44);
    }
  }

  void test2027DashboardOnTheMainWindow() {
    qunsetenv("RM_START_VIEW");
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_CLIENT_ROBOT_ID", "3");
    const auto resetEnvironment = qScopeGuard([] {
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      qunsetenv("RM_CLIENT_ROBOT_ID");
    });
    RM::MainWindow window;
    window.resize(1536, 960);
    window.show();
    auto *game = window.findChild<GameData *>();
    auto *screen = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(game && screen && screen->rootObject());
    auto *page = screen->rootObject();
    game->setMatchProfile(RM::MatchProfile::Rmuc2027);
    QTRY_COMPARE(game->currentRobotId(), 3);
    QTRY_VERIFY(page->property("commandDashboardActive").toBool());
    QTRY_VERIFY(page->findChild<QQuickItem *>("commandDashboardMap"));

    // Step the animation clock independently of the rendering speed.
    QSignalSpy cues(page, SIGNAL(interfaceCue(QString)));
    QVERIFY(cues.isValid());
    auto checkEntrance = [&](const QStringList &expected) {
      cues.clear();
      page->setProperty("nextBeat", 0);
      for (int ms : {405, 420, 810, 1147, 1330, 1610, 1890, 1930})
        QVERIFY(QMetaObject::invokeMethod(page, "advanceEntranceAudio", Q_ARG(int, ms)));
      QStringList actual;
      for (const auto &cue : cues)
        actual << cue.first().toString();
      QCOMPARE(actual, expected);
    };
    checkEntrance({"shutter", "rail", "rack5", "base", "outpost", "online"});
    cues.clear();
    page->setProperty("nextBeat", 0);
    QVERIFY(QMetaObject::invokeMethod(page, "advanceEntranceAudio", Q_ARG(int, 1610)));
    QCOMPARE(cues.size(), 1);
    QCOMPARE(cues.last().first().toString(), QStringLiteral("outpost"));
    cues.clear();
    for (int i = 0; i < 2; ++i)
      QVERIFY(QMetaObject::invokeMethod(page, "selectRobot", Q_ARG(QVariant, QVariant(3)),
                                       Q_ARG(QVariant, QVariant(false))));
    for (int i = 0; i < 2; ++i)
      QVERIFY(QMetaObject::invokeMethod(page, "clearSelection"));
    QCOMPARE(cues.size(), 2);
    QCOMPARE(cues.first().first().toString(), QStringLiteral("select"));
    QCOMPARE(cues.last().first().toString(), QStringLiteral("close"));

    const QString screenshotDir = qEnvironmentVariable("RM_DASHBOARD_SCREENSHOTS");
    if (!screenshotDir.isEmpty())
      QVERIFY(QDir().mkpath(screenshotDir));
    auto capture = [&](const QString &name, bool includeWidgets = false, int settleMs = 360) {
      if (screenshotDir.isEmpty())
        return;
      QTest::qWait(settleMs);
      const QImage image = includeWidgets ? window.grab().toImage() : screen->grabFramebuffer();
      QVERIFY2(!image.isNull(), qPrintable(name));
      QVERIFY(image.save(QDir(screenshotDir).filePath(name)));
    };
    auto stage = [&](int phase, int remaining, int winner = -1) {
      robomaster::GameStatus data;
      data.set_current_stage(phase);
      data.set_stage_countdown_sec(remaining);
      data.set_current_round(1);
      data.set_total_rounds(3);
      data.set_red_score(0);
      data.set_blue_score(winner == 2 ? 1 : 0);
      if (winner >= 0) {
        data.set_game_result(winner);
        data.set_end_reason(2);
      }
      game->updateGameStatus(data);
    };
    auto units = [&](int redPoints, int bluePoints, int infantryHp) {
      robomaster::GlobalUnitStatus data;
      data.set_base_health(7260);
      data.set_enemy_base_health(8390);
      data.set_base_status(2);
      data.set_enemy_base_status(0);
      data.set_outpost_health(500);
      data.set_enemy_outpost_health(620);
      data.set_outpost_status(4);
      data.set_enemy_outpost_status(4);
      data.set_total_cp_ally(redPoints);
      data.set_total_cp_enemy(bluePoints);
      data.set_total_damage_ally(2840);
      data.set_total_damage_enemy(2840);
      const int opposingHp = game->matchProfile() == RM::MatchProfile::Rmul1v1
          ? 200 - 11 * ((109 - game->getGameTime()) / 10) : 215;
      for (const int hp : {290, infantryHp, 126, 310, 261, opposingHp, 105, 360})
        data.add_robot_health(hp);
      for (const int ammo : {18, 134, 152, 260})
        data.add_robot_bullets(ammo);
      game->updateGlobalUnitStatus(data);
    };
    auto sendKey = [&](QEvent::Type type, int key, Qt::KeyboardModifiers mods = Qt::NoModifier) {
      QKeyEvent event(type, key, mods);
      QApplication::sendEvent(window.centralWidget(), &event);
      QVERIFY(event.isAccepted());
    };
    auto label = [&]() {
      const auto *text = page->findChild<QObject *>("commandAdvantageLabel");
      return text ? text->property("text").toString() : QString{};
    };
    auto *pilotVideo = window.findChild<RM::VideoBackgroundWidget *>();
    QVERIFY(pilotVideo);
    auto presentPilotFrame = [&](const QImage &frame) {
      const quint64 previousCount = pilotVideo->presentedFrameCount();
      QVERIFY(QMetaObject::invokeMethod(pilotVideo, "onImageReceived", Qt::DirectConnection,
                                        Q_ARG(QImage, frame)));
      QTRY_VERIFY(pilotVideo->presentedFrameCount() > previousCount);
    };
    auto capturePilotFrame = [&](const QString &name) {
      if (screenshotDir.isEmpty())
        return;
      const QImage testFrame(":/images/tactical_camera_preview_default.png");
      QVERIFY(!testFrame.isNull());
      presentPilotFrame(testFrame);
      capture(name, true);
    };

    stage(4, 98);
    for (const int id : {1,3,4,7,101,103,104,107}) {
      robomaster::RobotStaticStatus data;
      data.set_robot_id(id);
      data.set_connection_state(1);
      data.set_max_health(id % 100 == 1 ? 350 : id % 100 == 7 ? 400 : 250);
      data.set_max_heat(200);
      data.set_max_power(80);
      data.set_heat_cooldown_rate(24);
      data.set_level(1);
      game->updateRobotStaticStatus(data);
    }
    robomaster::GlobalLogisticsStatus economy;
    economy.set_remaining_economy(1340);
    economy.set_total_economy_obtained(4520);
    economy.set_tech_level(3);
    economy.set_encryption_level(1);
    game->updateGlobalLogisticsStatus(economy);
    economy.set_remaining_economy(1260);
    game->updateGlobalLogisticsStatus(economy);
    robomaster::RobotDynamicStatus dynamic;
    dynamic.set_current_health(174);
    dynamic.set_current_heat(178);
    dynamic.set_current_buffer_energy(43);
    game->updateRobotDynamicStatus(dynamic);
    robomaster::Buff buff;
    buff.set_robot_id(4);
    buff.set_buff_type(2);
    buff.set_buff_level(50);
    buff.set_buff_max_time(18);
    buff.set_buff_left_time(12);
    game->updateBuff(buff);
    robomaster::SentryStatusSync sentry;
    sentry.set_posture_id(3);
    game->updateDashboardSentry(sentry);
    sentry.set_posture_id(2);
    sentry.set_is_powered(true);
    game->updateDashboardSentry(sentry);
    robomaster::RobotInjuryStat injury;
    injury.set_small_projectile_damage(34);
    game->updateRobotInjury(injury);
    injury.set_small_projectile_damage(61);
    injury.set_large_projectile_damage(100);
    injury.set_module_offline_damage(11);
    game->updateRobotInjury(injury);
    game->simulateDartHit(1, 2);
    game->simulateDartHit(1, 5);
    game->addSystemMessage(QStringLiteral("重装完成三级装配"), "#dcac79");
    game->addSystemMessage(QStringLiteral("蓝方重建 R 前哨"), "#8dc4ff");
    game->addSystemMessage(QStringLiteral("红方步兵进入堡垒"), "#ff9b8d");
    game->addSystemMessage(QStringLiteral("蓝方步兵完成补给"), "#8dc4ff");
    robomaster::GlobalSpecialMechanism special;
    special.add_mechanism_id(1);
    special.add_mechanism_time_sec(4);
    game->updateGlobalSpecialMechanism(special);

    robomaster::RadarInfoToClient radar;
    for (const auto &pos : {QPointF(8.7, 9.1), QPointF(10.9, 6.2), QPointF(5.5, 11.1), QPointF(4.7, 3.9),
                            QPointF(18.8, 8.0), QPointF(20.1, 11.4), QPointF(21.1, 4.1), QPointF(15.3, 10.8)}) {
      auto *entry = radar.add_robot_info();
      entry->set_target_pos_x(qRound(pos.x() * 100));
      entry->set_target_pos_y(qRound(pos.y() * 100));
    }
    game->updateRadarInfo(radar);
    const auto currentMap = [&] { return page->findChild<QQuickItem *>("commandDashboardMap"); };
    const auto camera = [&] { return page->findChild<QQuickItem *>("commandDashboardCamera"); };
    const auto visibleRosterHeight = [&] {
      const auto *roster = page->findChild<QQuickItem *>("commandSummaryRedRoster");
      return roster && roster->isVisible() ? roster->height() : qreal{0};
    };
    const auto findPilotHud = [&]() -> QQuickItem * {
      for (const auto *widget : window.findChildren<QQuickWidget *>()) {
        if (const auto *root = widget->rootObject()) {
          if (auto *hud = root->findChild<QQuickItem *>("pilotMatchHud"))
            return hud;
        }
      }
      return nullptr;
    };
    const auto *map = currentMap();
    QVERIFY(map && map->width() > screen->width() * 0.57 && map->height() > 400);
    units(126, 126, 215);
    QTRY_COMPARE(game->dashboardData().value("leadingSide").toInt(), 0);
    QTRY_VERIFY(label().contains(QStringLiteral("均势")));

    const auto *health = findVisualItem(page, QStringLiteral("redDashboardHealth"));
    const auto *heavy = findVisualItem(page, QStringLiteral("redHeavyCard"));
    QVERIFY(health && heavy);
    const double entranceDuration = page->property("startupEntranceDuration").toDouble();
    auto seekEntrance = [&](int milliseconds) {
      page->setProperty("startupEntranceProgress", milliseconds / entranceDuration);
    };
    seekEntrance(200);
    QCOMPARE(map->property("shutterOpening").toDouble(), 0.0);
    capture("startup-01-background.png", false, 60);
    seekEntrance(430);
    capture("startup-02-shutters.png", false, 60);
    seekEntrance(675);
    QVERIFY(map->property("shutterOpening").toDouble() > 0.0 &&
            map->property("shutterOpening").toDouble() < 1.0);
    capture("startup-03-map-reveal.png", false, 60);
    seekEntrance(1200);
    QCOMPARE(map->property("shutterOpening").toDouble(), 1.0);
    QCOMPARE(heavy->property("textOpacity").toDouble(), 0.0);
    capture("startup-04-rosters.png", false, 60);
    seekEntrance(1550);
    QVERIFY(health->property("baseEntrance").toDouble() > 0.0);
    QCOMPARE(health->property("outpostEntrance").toDouble(), 0.0);
    capture("startup-05-base.png", false, 60);
    seekEntrance(1740);
    QCOMPARE(health->property("baseEntrance").toDouble(), 1.0);
    QVERIFY(health->property("outpostEntrance").toDouble() > 0.0);
    QVERIFY(heavy->property("textOpacity").toDouble() > 0.0);
    capture("startup-06-outpost.png", false, 60);
    page->setProperty("startupEntranceProgress", 1.0);
    QCOMPARE(health->property("outpostEntrance").toDouble(), 1.0);
    QCOMPARE(heavy->property("textOpacity").toDouble(), 1.0);
    capture("02-neutral.png");

    stage(4, 98);
    units(148, 126, 174);
    QTRY_VERIFY(label().contains(QStringLiteral("红方领先")));
    capture("03-red-leading.png");
    stage(4, 98);
    units(126, 148, 174);
    QTRY_VERIFY(label().contains(QStringLiteral("蓝方领先")));
    const auto data = game->dashboardData();
    QVERIFY(data.value("redRobots").toList().size() == 5);
    QVERIFY(data.value("blueRobots").toList().size() == 5);
    QVERIFY(data.value("redDarts").toList().size() >= 1);
    QVERIFY(!data.value("injury").toList().isEmpty());
    const auto *report = page->findChild<QQuickItem *>("commandBattlefieldReport");
    const auto *timeline = page->findChild<QQuickItem *>("commandBattlefieldTimeline");
    QVERIFY(report && report->parentItem() && timeline);
    QTRY_VERIFY(std::abs(report->parentItem()->height() - (report->y() + report->height()) - 5) < 1);
    QTRY_VERIFY(timeline->property("capacity").toInt() > 4);
    capture("04-blue-leading.png");

    // Export after checking time-limited events. PNG encoding can take longer
    // than their lifetime, so refresh live inputs on each simulated frame.
    const QString frames = qEnvironmentVariable("RM_ENTRANCE_FRAME_DIR");
    if (!frames.isEmpty()) {
      QVERIFY(QDir().mkpath(frames));
      for (int i = 0; i < 156; ++i) {
        stage(4, 98);
        units(126, 126, 215);
        game->updateRadarInfo(radar);
        seekEntrance(qMin(int(entranceDuration), qRound(i * 1000.0 / 60)));
        QCoreApplication::processEvents();
        const auto file = QString("entrance-%1.png").arg(i, 3, 10, QChar('0'));
        QVERIFY(screen->grabFramebuffer().save(QDir(frames).filePath(file)));
      }
      units(126, 148, 174);
    }

    auto clickItem = [&](const QString &key) {
      auto *item = findVisualItem(page, key);
      QVERIFY(item && item->isVisible());
      QTest::mouseClick(screen, Qt::LeftButton, Qt::NoModifier,
                        item->mapToScene(item->boundingRect().center()).toPoint());
    };
    QVERIFY(!window.activateDashboardAction("invalid"));
    clickItem("dashboardAction_summary");
    QTRY_VERIFY(page->property("commandSummaryMode").toBool());
    clickItem("dashboardAction_close");
    QTRY_VERIFY(!page->property("commandSummaryMode").toBool());
    clickItem("dashboardAction_layout");
    QTRY_VERIFY(page->property("videoPrimary").toBool());
    clickItem("dashboardAction_layout");
    QTRY_VERIFY(!page->property("videoPrimary").toBool());
    robomaster::GameStatus pause;
    pause.set_is_paused(true);
    game->updateGameStatus(pause);
    auto *phaseLabel = findVisualItem(page, "dashboardPhase");
    QVERIFY(phaseLabel);
    QTRY_VERIFY(phaseLabel->property("text").toString().contains(QStringLiteral("比赛暂停")));
    capture("28-pause.png");
    pause.set_is_paused(false);
    game->updateGameStatus(pause);
    stage(4, 98);
    units(126, 148, 174);

    sendKey(QEvent::KeyPress, Qt::Key_Tab);
    QTRY_VERIFY(page->property("commandSummaryMode").toBool());
    QTRY_VERIFY(visibleRosterHeight() > 350);
    capture("05-tab-summary.png");
    sendKey(QEvent::KeyRelease, Qt::Key_Tab);
    QTRY_VERIFY(!page->property("commandSummaryMode").toBool());
    sendKey(QEvent::KeyPress, Qt::Key_M);
    QTRY_VERIFY(window.tacticalLargeMapRendered());
    capture("06-large-map.png");
    sendKey(QEvent::KeyPress, Qt::Key_Tab);
    QTRY_VERIFY(page->property("commandSummaryMode").toBool());
    QVERIFY(!window.tacticalLargeMapRendered());
    sendKey(QEvent::KeyRelease, Qt::Key_Tab);
    QTRY_VERIFY(window.tacticalLargeMapRendered());
    sendKey(QEvent::KeyPress, Qt::Key_M);
    QTRY_VERIFY(page->property("commandDashboardActive").toBool());
    sendKey(QEvent::KeyPress, Qt::Key_P);
    auto settingsVisible = [&]() {
      const auto panels = window.findChildren<QQuickWidget *>();
      return std::any_of(panels.cbegin(), panels.cend(), [](QQuickWidget *panel) {
        return panel->isVisible() && panel->source().path().endsWith("/SettingsPanel.qml");
      });
    };
    QTRY_VERIFY(settingsVisible());
    sendKey(QEvent::KeyPress, Qt::Key_P);
    QTRY_VERIFY(!settingsVisible());
    auto *help = window.findChild<QWidget *>("helpOverlayPanel");
    QVERIFY(help && !help->isVisible());
    sendKey(QEvent::KeyPress, Qt::Key_F12);
    QTRY_VERIFY(help->isVisible());
    capture("18-shortcuts.png", true);
    sendKey(QEvent::KeyRelease, Qt::Key_F12);
    QTRY_VERIFY(!help->isVisible());
    sendKey(QEvent::KeyPress, Qt::Key_Y, Qt::ControlModifier);
    QTRY_VERIFY(page->property("videoPrimary").toBool());
    QTRY_VERIFY(camera() && currentMap() && camera()->isVisible());
    QVERIFY(camera()->property("centralMode").toBool());
    QVERIFY(camera()->width() > currentMap()->width());
    sendKey(QEvent::KeyPress, Qt::Key_Tab);
    QTRY_VERIFY(page->property("commandSummaryMode").toBool());
    sendKey(QEvent::KeyRelease, Qt::Key_Tab);
    QVERIFY(page->property("videoPrimary").toBool());
    QTRY_VERIFY(camera()->isVisible());
    sendKey(QEvent::KeyPress, Qt::Key_Y, Qt::ControlModifier);
    QTRY_VERIFY(page->property("commandDashboardActive").toBool());
    sendKey(QEvent::KeyPress, Qt::Key_T, Qt::ControlModifier);
    QTRY_VERIFY(!screen->isVisible());
    QTRY_VERIFY(findPilotHud() && findPilotHud()->isVisible());
    const auto *pilotHint = window.findChild<QWidget *>("pilotViewShortcuts");
    const auto *pilotMap = window.findChild<QQuickWidget *>("pilotMiniMap");
    QVERIFY(pilotHint && pilotHint->isVisible());
    QVERIFY(pilotMap && pilotMap->rootObject());
    auto *aimingHud = window.findChild<QQuickWidget *>("pilotAimingHud");
    auto *vehiclePanel = window.findChild<QQuickWidget *>("pilotVehiclePanel");
    QVERIFY(aimingHud && aimingHud->rootObject() && vehiclePanel && vehiclePanel->rootObject());
    auto *aimingCenter = findVisualItem(aimingHud->rootObject(), QStringLiteral("pilotAimingCenter"));
    auto *vehicleCard = findVisualItem(vehiclePanel->rootObject(), QStringLiteral("pilotVehicleCard"));
    QVERIFY(aimingCenter && vehicleCard);
    auto *portrait = findVisualItem(vehicleCard, QStringLiteral("pilotVehiclePortrait"));
    QVERIFY(portrait && portrait->isVisible());
    auto verifyPilotGeometry = [&]() {
      const QPoint marker = aimingHud->mapTo(window.centralWidget(),
          aimingCenter->mapToScene(aimingCenter->boundingRect().center()).toPoint());
      const QPoint expected(window.centralWidget()->width() / 2,
                            window.centralWidget()->height() / 2);
      QVERIFY((marker - expected).manhattanLength() <= 2);
      QVERIFY(vehicleCard->boundingRect().contains(
          portrait->mapRectToItem(vehicleCard, portrait->boundingRect())));
    };
    verifyPilotGeometry();
    const auto *pilotMapFrame = pilotMap->rootObject()->findChild<QQuickItem *>("pilotMapFrame");
    QVERIFY(pilotMapFrame && pilotMapFrame->isVisible());
    const auto *pilotAdvantage = findPilotHud()->findChild<QQuickItem *>("commandAdvantageLabel");
    const auto *pilotClock = findPilotHud()->findChild<QQuickItem *>("dashboardMatchClock");
    const auto *pilotRedBase = findPilotHud()->findChild<QQuickItem *>("redDashboardHealth");
    const auto *pilotBlueBase = findPilotHud()->findChild<QQuickItem *>("blueDashboardHealth");
    QVERIFY(pilotAdvantage && pilotClock && pilotRedBase && pilotBlueBase);
    QVERIFY(pilotRedBase->property("structures").toBool() && pilotBlueBase->property("structures").toBool());
    stage(4, 98);
    units(126, 148, 174);
    QTRY_VERIFY(pilotAdvantage->property("text").toString().contains(QStringLiteral("蓝方领先")));
    QTRY_COMPARE(pilotAdvantage->property("text").toString(), label());
    QCOMPARE(pilotClock->property("text").toString(), QStringLiteral("01:38"));
    QCOMPARE(pilotVideo->geometry(), window.centralWidget()->rect());
    pilotVideo->playUrl(QStringLiteral("udp://127.0.0.1:0"));
    const QColor topVideoColor("#559b79");
    QImage edgeTestFrame(64, 36, QImage::Format_RGB32);
    edgeTestFrame.fill(QColor("#304852"));
    for (int x = 0; x < edgeTestFrame.width(); ++x)
      edgeTestFrame.setPixelColor(x, 0, topVideoColor);
    presentPilotFrame(edgeTestFrame);
    const QImage composite = window.grab().toImage();
    QVERIFY(!composite.isNull());
    const qreal pixelRatio = composite.devicePixelRatio();
    const QPoint origin = pilotVideo->mapTo(&window, QPoint(0, 0));
    const int top = qRound((origin.y() + 1) * pixelRatio);
    for (int quarter : {1, 3}) {
      const int x = qRound((origin.x() + pilotVideo->width() * quarter / 4) * pixelRatio);
      QCOMPARE(composite.pixelColor(x, top), topVideoColor);
    }
    capturePilotFrame("21-rmuc-pilot.png");
    window.resize(1280, 720);
    QTRY_COMPARE(window.centralWidget()->size(), QSize(1280, 720));
    verifyPilotGeometry();
    capturePilotFrame("26-720p-pilot.png");
    window.resize(1536, 960);
    const auto *debugButton = window.findChild<QWidget *>("pilotDebugButton");
    QVERIFY(debugButton && debugButton->isVisible());
    QVERIFY(debugButton->mapTo(&window, QPoint()).x() >= window.width() - 40);
    sendKey(QEvent::KeyPress, Qt::Key_Tab);
    QTRY_VERIFY(screen->isVisible() && page->property("commandSummaryMode").toBool());
    sendKey(QEvent::KeyPress, Qt::Key_Escape);
    QTRY_VERIFY(!screen->isVisible() && !page->property("commandSummaryMode").toBool());
    sendKey(QEvent::KeyRelease, Qt::Key_Tab);
    sendKey(QEvent::KeyPress, Qt::Key_Tab);
    QTRY_VERIFY(screen->isVisible());
    sendKey(QEvent::KeyRelease, Qt::Key_Tab);
    QTRY_VERIFY(!screen->isVisible());
    sendKey(QEvent::KeyPress, Qt::Key_T, Qt::ControlModifier);
    QTRY_VERIFY(screen->isVisible());

    const auto frameVisible = [&] { return camera() && camera()->property("hasVisibleVideo").toBool(); };
    QTRY_VERIFY(camera() && !frameVisible());
    QImage frame(320, 180, QImage::Format_RGB32);
    frame.fill(QColor("#4a928e"));
    game->onVideoFrameReceived(frame);
    QTRY_VERIFY(frameVisible());
    game->clearHeroFrame();
    QTRY_VERIFY(camera() && !frameVisible());

    units(126, 148, 0);
    stage(4, 97);
    game->processRobotRespawnStatusMap({{"is_pending_respawn", true}, {"total_respawn_progress", 10},
                                      {"current_respawn_progress", 4}, {"can_free_respawn", false}});
    const auto localSeat = game->dashboardData().value("redRobots").toList().at(1).toMap();
    QCOMPARE(localSeat.value("respawnLeft").toInt(), 6);
    capture("07-respawn.png");

    for (const auto size : {QSize(1280, 720), QSize(1920, 1080)}) {
      window.resize(size);
      QTRY_COMPARE(screen->size(), size);
      QTRY_VERIFY(currentMap() && currentMap()->width() > size.width() * 0.56);
      QTRY_VERIFY(currentMap()->height() >= size.height() * 0.47);
      if (size.width() == 1280) {
        // Opening the large map destroys the earlier dashboard loader.
        const auto *compactTimeline = findVisualItem(page, "commandBattlefieldTimeline");
        QVERIFY(compactTimeline);
        QTRY_VERIFY(compactTimeline->property("capacity").toInt() >= 4);
        capture("12-720p.png");
        sendKey(QEvent::KeyPress, Qt::Key_Tab);
        QTRY_VERIFY(visibleRosterHeight() >= 300);
        capture("19-720p-tab.png");
        sendKey(QEvent::KeyRelease, Qt::Key_Tab);
      }
    }
    window.resize(1536, 960);
    QTRY_COMPARE(screen->size(), QSize(1536, 960));

    game->setCurrentRobotId(103);
    stage(4, 90);
    units(148, 126, 174);
    game->updateRadarInfo(radar);
    QTRY_VERIFY(currentMap()->property("viewMirrored").toBool());
    QCOMPARE(game->dashboardData().value("redOutpostHp").toInt(), 500);
    QCOMPARE(game->dashboardData().value("blueBaseHp").toInt(), 7260);
    robomaster::GlobalLogisticsStatus blueSupplies;
    blueSupplies.set_remaining_economy(380);
    blueSupplies.set_tech_level(2);
    game->updateGlobalLogisticsStatus(blueSupplies);
    robomaster::GlobalUnitStatus control;
    control.set_outpost_status(2);
    control.set_outpost_health(0);
    game->updateGlobalUnitStatus(control);
    auto *wing = findVisualItem(page, "redDashboardHealth");
    QVERIFY(wing);
    QTRY_VERIFY(wing->property("outpostState").toString().contains(QStringLiteral("蓝方临时控制")));
    capture("11-blue-view.png");
    if (!screenshotDir.isEmpty()) {
      QTRY_VERIFY_WITH_TIMEOUT(!game->dashboardData().value("statusFresh").toBool(), 4000);
      QTRY_VERIFY(label().contains(QStringLiteral("上次数据")));
      capture("29-link-stale.png");
    }
    if (!screenshotDir.isEmpty()) {
      seekEntrance(675);
      capture("startup-07-blue-view.png", false, 60);
      page->setProperty("startupEntranceProgress", 1.0);
    }
    game->setCurrentRobotId(3);

    for (const auto profile : {RM::MatchProfile::Rmul3v3, RM::MatchProfile::Rmul1v1}) {
      game->setMatchProfile(profile);
      stage(4, 64);
      robomaster::RobotStaticStatus data;
      data.set_robot_id(3);
      data.set_connection_state(1);
      data.set_max_health(profile == RM::MatchProfile::Rmul1v1 ? 200 : 250);
      game->updateRobotStaticStatus(data);
      data.set_robot_id(103);
      game->updateRobotStaticStatus(data);
      const bool duel = profile == RM::MatchProfile::Rmul1v1;
      for (int i = 0; i <= 45; ++i) {
        stage(4, 109 - i);
        units(248 - 2 * i - (i / 15) * 10, 545 - i, 200 - 12 * (i / 9) + 6 * (i / 11));
      }
      auto *plot = findVisualItem(page, "redLeagueHistory");
      QVERIFY(plot);
      QTRY_VERIFY(plot->isVisible() && plot->height() >= 104);
      auto *changes = findVisualItem(page, "redLeagueChanges");
      QVERIFY(changes);
      QTRY_VERIFY(changes->property("changeCount").toInt() > 0);
      if (!duel) {
        const auto *hint = findVisualItem(page, "redLeagueHint");
        QVERIFY(hint);
        units(128, 500, 164);
        QTRY_VERIFY(hint->property("text").toString().contains("33%"));
        units(100, 500, 174);
        QTRY_VERIFY(hint->property("text").toString().contains("50%"));
      } else {
        units(162, 148, 174);
      }
      QTRY_VERIFY(page->property("commandDashboardActive").toBool());
      const int cards = profile == RM::MatchProfile::Rmul3v3 ? 3 : 1;
      QCOMPARE(game->dashboardData().value("redRobots").toList().size(), cards);
      checkEntrance({"shutter", "rail", duel ? "rack1" : "rack3", "online"});
      const auto messages = game->getSystemMessages();
      QVERIFY(std::none_of(messages.cbegin(), messages.cend(), [](const QVariant &message) {
        return message.toMap().value("text").toString().contains(QStringLiteral("空中支援"));
      }));
      if (!screenshotDir.isEmpty()) {
        game->addSystemMessage(QStringLiteral("红方步兵进入赛场"), "#ff9b8d");
        game->addSystemMessage(QStringLiteral("蓝方步兵进入赛场"), "#8dc4ff");
      }
      capture(profile == RM::MatchProfile::Rmul3v3 ? "08-3v3.png" : "09-1v1.png");
      if (!screenshotDir.isEmpty()) {
        seekEntrance(675);
        capture(profile == RM::MatchProfile::Rmul3v3 ? "startup-08-3v3.png" : "startup-09-1v1.png",
                false, 60);
        page->setProperty("startupEntranceProgress", 1.0);
      }

      sendKey(QEvent::KeyPress, Qt::Key_T, Qt::ControlModifier);
      QTRY_VERIFY(!screen->isVisible() && findPilotHud() && findPilotHud()->isVisible());
      const auto *hud = findPilotHud();
      const auto *redRoster = hud->findChild<QObject *>("redPilotRoster");
      const auto *blueRoster = hud->findChild<QObject *>("bluePilotRoster");
      QVERIFY(redRoster && blueRoster);
      QTRY_COMPARE(redRoster->property("count").toInt(), cards);
      QTRY_COMPARE(blueRoster->property("count").toInt(), cards);
      const auto *redStructures = hud->findChild<QQuickItem *>("redDashboardHealth");
      const auto *blueStructures = hud->findChild<QQuickItem *>("blueDashboardHealth");
      QVERIFY(redStructures && !redStructures->property("structures").toBool());
      QVERIFY(blueStructures && !blueStructures->property("structures").toBool());

      if (profile == RM::MatchProfile::Rmul1v1) {
        QCOMPARE(pilotMap->width(), pilotMap->height());
        capturePilotFrame("14-1v1-pilot.png");
      }
      sendKey(QEvent::KeyPress, Qt::Key_Tab);
      QTRY_VERIFY(screen->isVisible() && page->property("commandSummaryMode").toBool());
      QTRY_VERIFY(visibleRosterHeight() >= 72 + cards * 67);
      const auto *summaryMap = page->findChild<QQuickItem *>("commandSummaryMap");
      QTRY_VERIFY(summaryMap && currentMap() && currentMap()->parentItem() == summaryMap &&
                  currentMap()->isVisible());
      capture(profile == RM::MatchProfile::Rmul3v3 ? "20-3v3-tab.png" : "13-1v1-tab.png", true);
      sendKey(QEvent::KeyRelease, Qt::Key_Tab);
      QTRY_VERIFY(!screen->isVisible());

      sendKey(QEvent::KeyPress, Qt::Key_T, Qt::ControlModifier);
      sendKey(QEvent::KeyPress, Qt::Key_Y, Qt::ControlModifier);
      QTRY_VERIFY(camera() && camera()->property("centralMode").toBool());
      if (!screenshotDir.isEmpty()) {
        game->onVideoFrameReceived(QImage(":/images/tactical_camera_preview_default.png"));
        QTRY_VERIFY(frameVisible());
        capture(profile == RM::MatchProfile::Rmul3v3 ? "15-3v3-camera.png" : "16-1v1-camera.png");
        if (profile == RM::MatchProfile::Rmul1v1) {
          window.resize(1280, 720);
          QTRY_COMPARE(screen->size(), QSize(1280, 720));
          capture("17-720p-camera.png");
          window.resize(1536, 960);
          QTRY_COMPARE(screen->size(), QSize(1536, 960));
        }
        game->clearHeroFrame();
      }
      sendKey(QEvent::KeyPress, Qt::Key_Y, Qt::ControlModifier);
      QTRY_VERIFY(page->property("commandDashboardActive").toBool() &&
                  !page->property("videoPrimary").toBool());
    }
    game->setMatchProfile(RM::MatchProfile::Rmuc2027);
    stage(4, 45);
    units(148, 180, 100);
    game->processRobotRespawnStatusMap({{"is_pending_respawn", true}, {"total_respawn_progress", 10},
                                      {"current_respawn_progress", 4}});
    stage(5, 0);
    auto *result = window.findChild<GameResultWidget *>();
    QVERIFY(result && !result->isVisible());
    QCOMPARE(game->determineWinner(), quint8(255));
    QTRY_VERIFY(label().contains(QStringLiteral("等待裁判结算")));
    robomaster::GameStatus verdict;
    verdict.set_game_result(2);
    game->updateGameStatus(verdict);
    QTRY_VERIFY(result->isVisible());
    QCOMPARE(result->displayedResult(), GameResultWidget::BlueWin);
    verdict.Clear();
    verdict.set_end_reason(2);
    game->updateGameStatus(verdict);
    QTRY_VERIFY(label().contains(QStringLiteral("控制度")));
    QVERIFY(game->robotRespawnStatus().isEmpty());
    QTRY_VERIFY(label().contains(QStringLiteral("蓝方获胜")));
    QTRY_VERIFY(result->isVisible());
    if (!screenshotDir.isEmpty())
      QTest::qWait(2400);
    capture("10-settlement.png", true);
    QTest::keyClick(result, Qt::Key_Escape);
    QTRY_VERIFY(!result->isVisible());
  }

  void testCustomControllerSettingsOpensTheRealLink() {
    RM::MainWindow window;
    window.resize(1536, 960);
    window.show();
    window.toggleSettingsPanel();
    auto *link = window.findChild<RM::ControllerLink *>();
    QVERIFY(link);
    QQuickWidget *settings = nullptr;
    for (auto *panel : window.findChildren<QQuickWidget *>()) {
      if (panel->source().path().endsWith(QStringLiteral("/SettingsPanel.qml")))
        settings = panel;
    }
    QVERIFY(settings && settings->isVisible() && settings->rootObject());
    auto *root = settings->rootObject();
    auto *button = root->findChild<QQuickItem *>("controllerSettingsButton");
    auto *player = root->findChild<QQuickItem *>("playerSettingsButton");
    auto *setup = root->findChild<QQuickItem *>("controllerSetup");
    QVERIFY(button && player && button->isVisible());
    QSignalSpy selections(root, SIGNAL(interfaceCue(QString)));
    QVERIFY(selections.isValid());
    auto *speaker = root->findChild<QQuickItem *>("interfaceAudioToggle");
    QVERIFY(speaker);
    QVERIFY(!speaker->isEnabled()); // test runs with RM_DISABLE_AUDIO=1
    QCOMPARE(selections.count(), 0);
    QVERIFY(setup && !setup->isVisible());
    const QString output = qEnvironmentVariable("RM_CONTROLLER_SCREENSHOT");
    if (!output.isEmpty()) {
      QTest::qWait(190);
      QVERIFY(settings->grabFramebuffer().save(output + ".player.png"));
    }
    QVERIFY(QMetaObject::invokeMethod(root, "selectRobotByShortcut",
                                     Q_ARG(QVariant, QVariant(QStringLiteral("R3 - Standard")))));
    QVERIFY(root->property("robotShortcutPending").toBool());
    QCOMPARE(selections.count(), 1);
    QCOMPARE(selections.takeFirst().first().toString(), QStringLiteral("select"));
    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    QCOMPARE(selections.count(), 1);
    QCOMPARE(selections.takeFirst().first().toString(), QStringLiteral("switch"));
    QVERIFY(!root->property("robotShortcutPending").toBool());
    QVERIFY(setup->isVisible());
    auto *monitor = setup->findChild<QQuickItem *>("jointMonitor");
    QVERIFY(monitor);
    QTRY_VERIFY(monitor->width() > setup->width() / 2 && monitor->x() + monitor->width() <= setup->width() + 1);
    auto *local = setup->findChild<QQuickItem *>("localPreviewButton");
    QVERIFY(local && local->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(local, "clicked"));
    QVERIFY(link->status().value("previewPort").toUInt() > 0);
    auto *forward = setup->findChild<QQuickItem *>("forwardArmButton");
    QVERIFY(forward && !forward->isEnabled());
    auto *command = setup->findChild<QQuickItem *>("controllerPreviewCommand");
    QVERIFY(command && command->isVisible());
    QVERIFY(command->property("text").toString().endsWith(link->status().value("previewPort").toString()));
    if (!output.isEmpty()) {
      QTcpSocket controller;
      controller.connectToHost(QHostAddress::LocalHost, link->status().value("previewPort").toUInt());
      QTRY_COMPARE(controller.state(), QAbstractSocket::ConnectedState);
      using namespace RM::ControllerProtocol;
      controller.write(encodeSample(Sample{1, false, {{-3540, 2900, 820, 4730, -1280, 6700}, 3500}}));
      QTRY_VERIFY(link->status().value("inputFresh").toBool());
      auto *firstValue = findVisualItem(setup, QStringLiteral("inputValue0"));
      QVERIFY(firstValue);
      QTRY_COMPARE(firstValue->property("text").toString(), QStringLiteral("-35.4%"));
      QVERIFY(settings->grabFramebuffer().save(output));
    }
    QVERIFY(QMetaObject::invokeMethod(player, "clicked"));
    QVERIFY(!setup->isVisible());
    QVERIFY(link->status().value("open").toBool());
    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    QVERIFY(QMetaObject::invokeMethod(local, "clicked"));
    QVERIFY(!link->status().value("open").toBool());
    auto *close = root->findChild<QQuickItem *>("settingsClose");
    QVERIFY(close && QMetaObject::invokeMethod(close, "clicked"));
    QVERIFY(!settings->isVisible());
  }

  void testSeatArrivalOnDashboard() {
    QTest::failOnWarning(QRegularExpression(QStringLiteral(".*(HeavyPilotEntry|AimBadge|CommandDashboard)\\.qml:.*")));
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_START_VIEW", "video");
    const auto reset = qScopeGuard([] {
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      qunsetenv("RM_START_VIEW");
    });
    RM::MainWindow window;
    window.resize(1280, 720);
    window.show();
    auto *game = window.findChild<GameData *>();
    auto *dashboard = window.findChild<QQuickWidget *>("tacticalPageWidget");
    auto *deck = window.findChild<QQuickWidget *>("heavyPilotDeck");
    auto *heavyEntry = window.findChild<QQuickWidget *>("heavyPilotEntry");
    QVERIFY(game && deck && heavyEntry && dashboard && dashboard->rootObject());
    auto *arrival = findVisualItem(dashboard->rootObject(), "dashboardSeatArrival");
    QVERIFY(arrival);
    const auto output = qEnvironmentVariable("RM_SEAT_DIR");
    for (const int seat : {3, 104, 6, 106, 103}) {
      if (seat == 103)
        QVERIFY(QMetaObject::invokeMethod(&window, "onMatchProfileRequested", Q_ARG(int, 3)));
      window.toggleSettingsPanel();
      QQuickItem *settings = nullptr;
      // The panel's scene belongs to a separate QQuickWindow.
      for (auto *panel : window.findChildren<QQuickWidget *>()) {
        if (panel->source().path().endsWith("/SettingsPanel.qml")) {
          settings = panel->rootObject();
          QVERIFY(panel->isVisible() && settings);
          break;
        }
      }
      QVERIFY(settings);
      const QString key = QString(seat >= 100 ? "B" : "R") + QString::number(seat % 100);
      auto *tile = findVisualItem(settings, "seat" + key);
      QVERIFY(tile && QMetaObject::invokeMethod(tile, "clicked"));
      auto *login = findVisualItem(settings, "loginButton");
      QVERIFY(login && QMetaObject::invokeMethod(login, "clicked"));
      QCOMPARE(game->currentRobotId(), seat);
      QVERIFY(dashboard->isVisible() && !deck->isVisible() && !heavyEntry->isVisible());
      QVERIFY(!window.tacticalLargeMapMode());
      QCOMPARE(arrival->property("seatId").toInt(), seat);
      const QString title = arrival->property("title").toString();
      QVERIFY(title.contains(key));
      QVERIFY(title.endsWith(seat % 100 == 6 ? QStringLiteral("空中系统") : QStringLiteral("步兵")));
      QVERIFY(arrival->isVisible());
      auto *badge = findVisualItem(dashboard->rootObject(), "rosterAim" + QString::number(seat));
      QVERIFY(badge && badge->isVisible());
      QCOMPARE(badge->property("reading").toInt(), -1);
      game->recordAutoAim(seat, 10, 3);
      QCOMPARE(badge->property("reading").toInt(), 3);
      const auto slot = arrival->property("destination").value<QQuickItem *>();
      QVERIFY(slot && slot->isAncestorOf(badge));
      if (!output.isEmpty()) {
        quint16 sequence = 10;
        QTimer reports;
        connect(&reports, &QTimer::timeout, &window, [&] {
          game->recordAutoAim(seat, ++sequence, seat % 100 == 6 ? 2 : 3);
        });
        reports.start(75);
        QTRY_VERIFY(arrival->property("phase").toReal() >= .34);
        QVERIFY(window.grab().save(QDir(output).filePath(key + "-entry.png")));
        QTRY_VERIFY(arrival->property("phase").toReal() >= .73);
        QVERIFY(window.grab().save(QDir(output).filePath(key + "-dock.png")));
      }
    }
    QTRY_VERIFY_WITH_TIMEOUT(!arrival->isVisible(), 2300);
    QVERIFY(dashboard->isVisible());
    auto *lastBadge = findVisualItem(dashboard->rootObject(), "rosterAim103");
    QVERIFY(lastBadge);
    QTRY_COMPARE(lastBadge->property("reading").toInt(), -1);
  }

  void testHeavyPilotFollowsConfirmedSeat() {
    QTest::failOnWarning(QRegularExpression(QStringLiteral("qrc:/qml/Tactical/DashboardHeavyEffects.qml:.*")));
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_CLIENT_ROBOT_ID", "3");
    qunsetenv("RM_START_VIEW");
    const auto reset = qScopeGuard([] {
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      qunsetenv("RM_CLIENT_ROBOT_ID");
    });
    RM::MainWindow window;
    window.resize(1536, 960);
    window.show();
    auto *game = window.findChild<GameData *>();
    auto *link = window.findChild<RM::ControllerLink *>();
    auto *tactical = window.findChild<QQuickWidget *>("tacticalPageWidget");
    auto *deck = window.findChild<QQuickWidget *>("heavyPilotDeck");
    auto *entry = window.findChild<QQuickWidget *>("heavyPilotEntry");
    auto *vehicle = window.findChild<QQuickWidget *>("pilotVehiclePanel");
    auto *map = window.findChild<QQuickWidget *>("pilotMiniMap");
    QVERIFY(game && link && tactical && vehicle && map);
    QVERIFY(deck && deck->rootObject() && entry && entry->rootObject());
    QVERIFY(tactical->isVisible() && !deck->isVisible() && !entry->isVisible());
    QQuickWidget *settings = nullptr;
    for (auto *panel : window.findChildren<QQuickWidget *>()) {
      if (panel->source().path().endsWith("/SettingsPanel.qml"))
        settings = panel;
    }
    QVERIFY(settings && settings->rootObject());
    auto *root = settings->rootObject();
    auto *login = root->findChild<QQuickItem *>("loginButton");
    QVERIFY(login);
    const auto output = qEnvironmentVariable("RM_HEAVY_DIR");
    auto capture = [&](const QString &name) {
      if (!output.isEmpty())
        QVERIFY(window.grab().save(QDir(output).filePath(name + ".png")));
    };
    auto *video = window.findChild<RM::VideoBackgroundWidget *>();
    QVERIFY(video);
    if (!output.isEmpty())
      video->playUrl(QStringLiteral("udp://127.0.0.1:0"));
    auto showFrame = [&] {
      if (output.isEmpty())
        return;
      const QImage frame(":/images/tactical_camera_preview_default.png");
      QVERIFY(!frame.isNull());
      const auto count = video->presentedFrameCount();
      QVERIFY(QMetaObject::invokeMethod(video, "onImageReceived", Qt::DirectConnection, Q_ARG(QImage, frame)));
      QTRY_VERIFY(video->presentedFrameCount() > count);
    };
    for (int seat : {1, 101}) {
      const bool blue = seat == 101;
      const QString name = blue ? "blue" : "red";
      window.resize(blue ? 1280 : 1536, blue ? 720 : 960);
      window.toggleSettingsPanel();
      QTRY_VERIFY(settings->isVisible());
      auto *tile = findVisualItem(root, blue ? "seatB1" : "seatR1");
      QVERIFY(tile && tile->isVisible() && tile->isEnabled());
      QVERIFY(QMetaObject::invokeMethod(tile, "clicked"));
      QVERIFY(!deck->isVisible() && game->getCurrentRobotId() != seat);
      QVERIFY(login->isEnabled());
      if (!output.isEmpty()) {
        QTest::qWait(205);
        QVERIFY(settings->grabFramebuffer().save(QDir(output).filePath(name + "-seats.png")));
      }
      if (blue) {
        QVariant picked;
        QVERIFY(QMetaObject::invokeMethod(root, "selectRobotByShortcut", Q_RETURN_ARG(QVariant, picked),
                                          Q_ARG(QVariant, QVariant(QStringLiteral("B1 - 重装")))));
        QVERIFY(picked.toBool());
        QVERIFY(QMetaObject::invokeMethod(root, "confirmRobotShortcutLogin"));
      } else {
        QVERIFY(QMetaObject::invokeMethod(login, "clicked"));
      }
      QCOMPARE(game->getCurrentRobotId(), seat);
      QVERIFY(!settings->isVisible() && !tactical->isVisible());
      QVERIFY(deck->isVisible() && entry->isVisible());
      QCOMPARE(deck->rootObject()->property("blue").toBool(), blue);
      QCOMPARE(entry->rootObject()->property("blue").toBool(), blue);
      QCOMPARE(entry->rootObject()->property("form").toString(), QStringLiteral("形态待同步"));
      auto *pilotAim = findVisualItem(vehicle->rootObject(), "pilotAim");
      QVERIFY(pilotAim && pilotAim->isVisible());
      game->recordAutoAim(seat, 1, 1);
      QCOMPARE(pilotAim->property("reading").toInt(), 1);
      QCOMPARE(pilotAim->property("label").toString(), QStringLiteral("搜索"));
      QCOMPARE(link->status().value("seat").toInt(), seat);
      QVERIFY(!link->status().value("requested").toBool());
      robomaster::RobotStaticStatus status;
      status.set_robot_id(seat);
      status.set_connection_state(1);
      status.set_max_health(600);
      game->updateRobotStaticStatus(status);
      robomaster::RobotDynamicStatus dynamic;
      dynamic.set_current_health(blue ? 370 : 465);
      game->updateRobotDynamicStatus(dynamic);
      showFrame();
      if (!output.isEmpty()) {
        QTest::qWait(365);
        capture(name + "-entry");
      }
      QTRY_VERIFY_WITH_TIMEOUT(!entry->isVisible(), 2500);
      QVERIFY(deck->isVisible());
      const auto bounds = [&](QWidget *widget) {
        return QRect(widget->mapTo(&window, QPoint()), widget->size());
      };
      QVERIFY(window.rect().contains(bounds(deck)));
      QVERIFY(!bounds(deck).intersects(bounds(vehicle)));
      QVERIFY(!bounds(deck).intersects(bounds(map)));
      auto *hint = window.findChild<QWidget *>("exchangeHint");
      QVERIFY(hint && !hint->isVisible());
      for (auto *widget : window.findChildren<QQuickWidget *>()) {
        if (widget->source().path().endsWith("/DeployModePanel.qml") && widget->isVisible())
          QVERIFY(!bounds(deck).intersects(bounds(widget)));
      }
      link->startLocalPreview();
      QTcpSocket mock;
      mock.connectToHost(QHostAddress::LocalHost, link->status().value("previewPort").toUInt());
      QTRY_COMPARE(mock.state(), QAbstractSocket::ConnectedState);
      using namespace RM::ControllerProtocol;
      mock.write(encodeSample(Sample{1, false, {{-3100, 4100, 2700, 900, -1300, 7600}, 3200}}));
      QTRY_VERIFY(deck->rootObject()->property("link").toMap().value("inputFresh").toBool());
      QVERIFY(!link->status().value("requested").toBool());
      showFrame();
      capture(name + "-pilot");
      link->closeLink();

      auto *card = findVisualItem(vehicle->rootObject(), "pilotVehicleCard");
      QVERIFY(card);
      auto *effect = findVisualItem(card, "pilotHeavyEffects");
      auto *title = findVisualItem(card, "pilotVehicleTitle");
      auto *engineer = findVisualItem(card, "pilotEngineerPortrait");
      auto *hero = findVisualItem(card, "pilotHeroPortrait");
      auto *formStatus = findVisualItem(deck->rootObject(), "pilotHeavyFormStatus");
      QVERIFY(effect && title && engineer && hero && formStatus);
      const auto portraitArea = engineer->mapRectToItem(card, engineer->boundingRect());
      QCOMPARE(effect->property("portraitBounds").toRectF(), portraitArea);

      robomaster::GameStatus battle;
      battle.set_current_stage(static_cast<int>(GameStage::BATTLE));
      battle.set_current_round(1);
      battle.set_stage_elapsed_sec(130);
      battle.set_stage_countdown_sec(290);
      game->updateGameStatus(battle);
      robomaster::GlobalLogisticsStatus logistics;
      logistics.set_tech_level(3);
      game->updateGlobalLogisticsStatus(logistics);
      QTRY_VERIFY(effect->property("allowed").toBool());
      QCOMPARE(formStatus->property("text").toString(), QStringLiteral("可安装 · 待确认"));
      QCOMPARE(engineer->opacity(), 1.0);
      QCOMPARE(hero->opacity(), 0.0);
      const QString accent = blue ? QStringLiteral("#8bcdff") : QStringLiteral("#fa9284");
      QCOMPARE(effect->property("ionColor").value<QColor>(), QColor(accent));
      QVERIFY(title->property("text").toString().contains(accent + QStringLiteral("'>工")));
      if (!output.isEmpty()) {
        QTRY_VERIFY(effect->property("charge").toDouble() > 0.95);
        capture(name + "-heavy-unlocked");
      }

      robomaster::RoboMasterMessage confirmation;
      confirmation.mutable_event()->set_event_id(16);
      confirmation.mutable_event()->set_param(blue ? "1" : "101");
      game->processProtocolData(confirmation);
      QVERIFY(!effect->property("transforming").toBool());
      confirmation.mutable_event()->set_param(std::to_string(seat));
      game->processProtocolData(confirmation);
      QTRY_VERIFY(effect->property("transforming").toBool());
      QCOMPARE(formStatus->property("text").toString(), QStringLiteral("变形中"));
      QCOMPARE(engineer->opacity(), 1.0);
      QVERIFY(!effect->property("hero").toBool());
      // Switching pages must not rewind an animation when the scene clock
      // is one frame ahead of wall time.
      effect->setProperty("phase", 0.30);
      QVERIFY(QMetaObject::invokeMethod(effect, "synchronize"));
      QVERIFY(effect->property("phase").toDouble() >= 0.30);
      QTRY_VERIFY(hero->opacity() > 0);
      QVERIFY(hero->opacity() < 1.0 && engineer->opacity() > 0);
      capture(name + "-heavy-wave");
      QTRY_VERIFY(!effect->property("transforming").toBool() && effect->property("hero").toBool());
      QCOMPARE(engineer->opacity(), 0.0);
      QCOMPARE(hero->opacity(), 1.0);
      QCOMPARE(effect->property("ionColor").value<QColor>(), QColor("#ffcb77"));
      QVERIFY(title->property("text").toString().contains(QStringLiteral("#ffcb77'>雄")));
      QCOMPARE(formStatus->property("text").toString(), QStringLiteral("安装成功"));
      capture(name + "-heavy-installed");

      QTest::keyClick(window.centralWidget(), Qt::Key_T, Qt::ControlModifier);
      QTRY_VERIFY(tactical->isVisible() && !deck->isVisible());
      QTest::keyClick(window.centralWidget(), Qt::Key_T, Qt::ControlModifier);
      QTRY_VERIFY(!tactical->isVisible() && deck->isVisible());
      effect = findVisualItem(card, "pilotHeavyEffects");
      QVERIFY(effect && effect->property("hero").toBool());
      QVERIFY(!effect->property("transforming").toBool());
      battle.set_current_round(2);
      game->updateGameStatus(battle);
      QTRY_COMPARE(engineer->opacity(), 1.0);
      QCOMPARE(hero->opacity(), 0.0);
      QVERIFY(!effect->property("allowed").toBool());
      if (!blue) {
        QTest::keyClick(window.centralWidget(), Qt::Key_T, Qt::ControlModifier);
        QTRY_VERIFY(!deck->isVisible() && !entry->isVisible());
      }
    }
    QVERIFY(QMetaObject::invokeMethod(&window, "onSettingsLoginRequested",
                                     Q_ARG(QString, QStringLiteral("B3 - 步兵"))));
    QVERIFY(!entry->isVisible() && !deck->isVisible());
    QVERIFY(tactical->isVisible());
    QVERIFY(QMetaObject::invokeMethod(&window, "onSettingsLoginRequested",
                                     Q_ARG(QString, QStringLiteral("B1 - 重装"))));
    QVERIFY(deck->isVisible());
    QVERIFY(QMetaObject::invokeMethod(&window, "onSettingsLogoutRequested"));
    QVERIFY(!entry->isVisible() && !deck->isVisible());
    QVERIFY(QMetaObject::invokeMethod(&window, "onMatchProfileRequested", Q_ARG(int, 2)));
    QVERIFY(QMetaObject::invokeMethod(&window, "onSettingsLoginRequested",
                                     Q_ARG(QString, QStringLiteral("B1 - 重装"))));
    QVERIFY(deck->isVisible());
    QVERIFY(QMetaObject::invokeMethod(&window, "onMatchProfileRequested", Q_ARG(int, 3)));
    QVERIFY(!entry->isVisible() && !deck->isVisible());
    QVERIFY(root->property("activeRobotLabel").toString().isEmpty());
  }

  void testMissingStartupClipFallsBackToDashboard() {
    const QByteArray original = qgetenv("RM_BOOT_VIDEO");
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_BOOT_VIDEO", ":/test/no-such-video.mp4");
    const auto restore = qScopeGuard([&] {
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      if (original.isNull())
        qunsetenv("RM_BOOT_VIDEO");
      else
        qputenv("RM_BOOT_VIDEO", original);
    });
    RM::MainWindow window;
    auto *page = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(page && page->rootObject());
    QSignalSpy beats(page->rootObject(), SIGNAL(interfaceCue(QString)));
    QVERIFY(beats.isValid());
    RM::StartupVideo startup(window);
    startup.play();
    QVERIFY(window.isVisible() && window.isFullScreen());
    QVERIFY(!startup.isVisible());
    QVERIFY(!startup.findChild<QMediaPlayer *>());
    auto *screen = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(screen && screen->rootObject() && screen->isVisible());
    QTRY_COMPARE(screen->rootObject()->property("startupEntranceProgress").toReal(), 1.0);
    // Real-time playback deliberately skips missed beats on slow runners.
    QVERIFY(beats.size() >= 2);
    QCOMPARE(beats.first().first().toString(), QStringLiteral("dock"));
    QCOMPARE(beats.last().first().toString(), QStringLiteral("online"));
  }

  void testEmbeddedStartupSoundAndDashboardPlayback() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (qEnvironmentVariableIsEmpty("RM_VERIFY_BOOT_AUDIO") || qEnvironmentVariableIsEmpty("RM_BOOT_VIDEO"))
      QSKIP("Set RM_VERIFY_BOOT_AUDIO=1 and RM_BOOT_VIDEO to test an audible local clip.");
    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    const auto oldDir = qgetenv("RM_LOCAL_AUDIO_DIR");
    const auto restore = qScopeGuard([&] {
      qputenv("RM_DISABLE_AUDIO", "1");
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      if (oldDir.isNull())
        qunsetenv("RM_LOCAL_AUDIO_DIR");
      else
        qputenv("RM_LOCAL_AUDIO_DIR", oldDir);
    });
    qputenv("RM_LOCAL_AUDIO_DIR", empty.path().toLocal8Bit());
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_DISABLE_AUDIO", "0");
    QStringList played;
    RM::MainWindow window;
    for (auto *output : window.findChildren<QAudioOutput *>())
      output->setMuted(true);
    QList<QSoundEffect *> effects;
    for (auto *effect : window.findChildren<QSoundEffect *>()) {
      effect->setMuted(true);
      if (!effect->source().path().startsWith("/console/"))
        continue; // Exclude the independent match announcement and result players.
      effects.append(effect);
      connect(effect, &QSoundEffect::playingChanged, &window, [&, effect] {
        if (effect->isPlaying())
          played << effect->source().fileName().chopped(4);
      });
    }
    QCOMPARE(effects.size(), 16);
    QTRY_VERIFY_WITH_TIMEOUT(std::all_of(effects.begin(), effects.end(), [](QSoundEffect *fx) {
      return fx->status() == QSoundEffect::Ready && fx->volume() > 0;
    }), 5000);

    // Inspect decoded PCM before the muted output, without changing system volume.
    RM::StartupVideo startup(window);
    QVERIFY(QMetaObject::invokeMethod(&window, "onSystemVolumeChanged", Q_ARG(int, 0)));
    startup.play();
    auto *video = startup.findChild<QMediaPlayer *>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(video && video->audioOutput());
    video->audioOutput()->setMuted(true);
    QVERIFY(QMetaObject::invokeMethod(&window, "onSystemVolumeChanged", Q_ARG(int, 50)));
    auto *tap = new QAudioBufferOutput(video);
    qint64 audibleUs = 0;
    connect(tap, &QAudioBufferOutput::audioBufferReceived, &startup, [&](const QAudioBuffer &pcm) {
      if (!pcm.isValid())
        return;
      const auto *bytes = pcm.constData<unsigned char>();
      if (std::any_of(bytes, bytes + pcm.byteCount(), [](unsigned char b) { return b != 0; }))
        audibleUs += pcm.duration();
    });
    video->setAudioBufferOutput(tap);
    QTRY_VERIFY_WITH_TIMEOUT(video->hasAudio() && audibleUs > 250000, 6000);
    QVERIFY(!startup.findChild<QMediaPlayer *>("introAudio"));
    QVERIFY(played.isEmpty());
    video->setPosition(video->duration() - 650);
    QTRY_VERIFY_WITH_TIMEOUT(!startup.isVisible(), 5000);
    QTRY_VERIFY(played.contains("online"));
    qInfo() << "Non-silent PCM microseconds:" << audibleUs << "played cues:" << played;
    QVERIFY(played.contains("dock") && played.contains("shutter"));
    window.toggleSettingsPanel();
    QTRY_VERIFY(played.contains("open"));
    QTest::qWait(180);
    window.toggleSettingsPanel();
    QTRY_VERIFY(played.contains("close"));
#else
    QSKIP("Qt 6.8+ needed for decoded audio tap.");
#endif
  }

  void testLocalIntroFollowsVideo() {
    if (qEnvironmentVariableIsEmpty("RM_BOOT_VIDEO"))
      QSKIP("Set RM_BOOT_VIDEO to a local video for the playback smoke test.");
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    // Silent six-second WAV for the playback clock. Never output to the speakers.
    const auto path = temp.filePath("intro.wav");
    QFile wav(path);
    QVERIFY(wav.open(QIODevice::WriteOnly));
    QDataStream pcm(&wav);
    pcm.setByteOrder(QDataStream::LittleEndian);
    constexpr quint32 bytes = 48000 * 2 * 6;
    pcm.writeRawData("RIFF", 4);
    pcm << quint32(36 + bytes);
    pcm.writeRawData("WAVEfmt ", 8);
    pcm << quint32(16) << quint16(1) << quint16(1) << quint32(48000) << quint32(96000)
        << quint16(2) << quint16(16);
    pcm.writeRawData("data", 4);
    pcm << bytes;
    QCOMPARE(wav.write(QByteArray(bytes, 0)), qint64(bytes));
    wav.close();
    const auto oldDir = qgetenv("RM_LOCAL_AUDIO_DIR");
    const auto restore = qScopeGuard([&] {
      qputenv("RM_DISABLE_AUDIO", "1");
      if (oldDir.isNull())
        qunsetenv("RM_LOCAL_AUDIO_DIR");
      else
        qputenv("RM_LOCAL_AUDIO_DIR", oldDir);
    });
    qputenv("RM_LOCAL_AUDIO_DIR", temp.path().toLocal8Bit());
    RM::MainWindow window;
    QVERIFY(QMetaObject::invokeMethod(&window, "onSystemVolumeChanged", Q_ARG(int, 0)));
    RM::StartupVideo startup(window);
    qputenv("RM_DISABLE_AUDIO", "0");
    startup.play();
    qputenv("RM_DISABLE_AUDIO", "1");
    auto *video = startup.findChild<QMediaPlayer *>(QString(), Qt::FindDirectChildrenOnly);
    QPointer<QMediaPlayer> track = startup.findChild<QMediaPlayer *>("introAudio");
    QVERIFY(video && !video->audioOutput());
    QVERIFY(track && track->audioOutput());
    QCOMPARE(track->audioOutput()->volume(), 0.f);
    QCOMPARE(track->source().fileName(), QStringLiteral("intro.wav"));
    QTRY_VERIFY_WITH_TIMEOUT(track && track->isPlaying() && track->position() > 0, 5000);
    video->pause();
    QTRY_VERIFY(track && !track->isPlaying());
    video->setPosition(2500);
    video->play();
    QTRY_VERIFY(track && track->isPlaying() && qAbs(track->position() - video->position()) < 250);
    QTest::keyClick(&startup, Qt::Key_Space);
    QVERIFY(!track || !track->isPlaying());
    QTRY_VERIFY(!startup.isVisible() && !track);
  }

  void testStartupHandoffKeepsOneVisibleWindow() {
    if (qEnvironmentVariableIsEmpty("RM_BOOT_VIDEO"))
      QSKIP("Set RM_BOOT_VIDEO to a local video for the playback smoke test.");
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    const auto restore = qScopeGuard([] { qputenv("RM_MATCH_PROFILE", "legacy2026"); });
    RM::MainWindow window;
    auto *screen = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(screen && screen->rootObject());
    RM::StartupVideo startup(window);
    startup.play();
    QPointer<QMediaPlayer> player = startup.findChild<QMediaPlayer *>();
    QVERIFY(player && player->videoSink());
    bool ended = false;
    bool hiddenDuringHandoff = false;
    connect(player, &QMediaPlayer::mediaStatusChanged, &window, [&](QMediaPlayer::MediaStatus status) {
      if (status == QMediaPlayer::EndOfMedia) {
        ended = true;
        hiddenDuringHandoff = !window.isVisible() || !startup.isVisible();
      }
    });
    QTRY_VERIFY_WITH_TIMEOUT(player && player->duration() > 0 && player->videoSink()->videoFrame().isValid(), 6000);
    QVERIFY(window.isFullScreen());
    QCOMPARE(window.childAt(window.rect().center()), &startup);
    const QString dir = qEnvironmentVariable("RM_DASHBOARD_SCREENSHOTS");
    QList<QImage> samples;
    auto capture = [&] {
      if (!dir.isEmpty())
        samples.append(window.grab().toImage());
    };
    player->setPosition(qMax<qint64>(0, player->duration() - 700));
    QTest::qWait(200);
    capture();
    QTRY_VERIFY_WITH_TIMEOUT(ended, 5000);
    QVERIFY(!hiddenDuringHandoff);
    for (int frame = 1; frame <= 12; ++frame) {
      QVERIFY(window.isVisible());
      capture();
      QTest::qWait(45);
    }
    QTRY_VERIFY(!startup.isVisible());
    QTRY_COMPARE(screen->rootObject()->property("startupEntranceProgress").toReal(), 1.0);
    QVERIFY(window.isFullScreen());
    if (!dir.isEmpty()) {
      capture();
      QVERIFY(QDir().mkpath(dir));
      for (int i = 0; i < samples.size(); ++i)
        QVERIFY(samples.at(i).save(dir + QStringLiteral("/handoff-%1.png").arg(i, 2, 10, QChar('0'))));
    }
  }

  void testStartupSkipDoesNotTriggerTheMapShortcut() {
    const QString clip = qEnvironmentVariable("RM_BOOT_VIDEO");
    if (clip.isEmpty())
      QSKIP("Set RM_BOOT_VIDEO to a local video for the playback smoke test.");
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    const auto restoreProfile = qScopeGuard([] {
      qputenv("RM_MATCH_PROFILE", "legacy2026");
    });
    RM::MainWindow window;
    auto *screen = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(screen && screen->rootObject());
    RM::StartupVideo startup(window);
    startup.play();
    QVERIFY(startup.isVisible());
    QVERIFY(window.isVisible());
    QCOMPARE(startup.window(), &window);
    QCOMPARE(startup.geometry(), window.rect());
    auto *player = startup.findChild<QMediaPlayer *>();
    QVERIFY(player);
    QVERIFY(player->audioOutput() == nullptr);

    QTest::keyClick(&startup, Qt::Key_M);
    QTRY_VERIFY(!startup.isVisible());
    QVERIFY(window.isVisible());
    QVERIFY(!window.tacticalLargeMapMode());
    QVERIFY(screen->rootObject()->property("startupEntranceProgress").toReal() < 1.0);
    QTRY_COMPARE(screen->rootObject()->property("startupEntranceProgress").toReal(), 1.0);

    QTest::keyClick(window.centralWidget(), Qt::Key_M);
    QVERIFY(window.tacticalLargeMapMode());
  }
  void test2027PilotPanelShortcuts() {
    qputenv("RM_START_VIEW", "video");
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_CLIENT_ROBOT_ID", "3");
    const auto resetEnvironment = qScopeGuard([] {
      qunsetenv("RM_START_VIEW");
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      qunsetenv("RM_CLIENT_ROBOT_ID");
    });
    RM::MainWindow window;
    window.resize(1536, 960);
    window.show();
    auto *game = window.findChild<GameData *>();
    auto *miniMap = window.findChild<QQuickWidget *>("pilotMiniMap");
    auto *screen = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(game && miniMap && screen);
    QTRY_VERIFY(miniMap->isVisible() && !screen->isVisible());
    QVERIFY(!game->canRemoteAmmo());

    const auto findPanel = [&](const QString &file, int command = 0) -> QQuickWidget * {
      for (auto *panel : window.findChildren<QQuickWidget *>()) {
        if (panel->source().fileName() == file && panel->rootObject() &&
            (!command || panel->rootObject()->property("commandType").toInt() == command))
          return panel;
      }
      return nullptr;
    };

    // An editor that accepts key events exercises the window's shortcut filter.
    QLineEdit focusedChild(window.centralWidget());
    focusedChild.show();
    focusedChild.setFocus();
    QTest::keyClick(&focusedChild, Qt::Key_O);
    auto *supply17 = findPanel(QStringLiteral("AmmoSupplyPanel.qml"), 1);
    QVERIFY(supply17 && supply17->isVisible());
    QVERIFY(!supply17->rootObject()->property("canRemoteAmmo").toBool());
    QTest::keyClick(supply17, Qt::Key_I);
    auto *supply42 = findPanel(QStringLiteral("AmmoSupplyPanel.qml"), 2);
    QVERIFY(supply42 && supply42->isVisible());
    QVERIFY(!supply17->isVisible());
    QTest::keyClick(supply42, Qt::Key_I);
    QVERIFY(!supply42->isVisible());

    QTest::keyClick(miniMap, Qt::Key_H);
    QVERIFY(!findPanel(QStringLiteral("ExchangePanel.qml")));
    QVERIFY(QToolTip::text().contains(QStringLiteral("选择车位并登录")));
    QVERIFY(QMetaObject::invokeMethod(&window, "onSettingsLoginRequested",
                                      Q_ARG(QString, QStringLiteral("R3 - 步兵"))));
    QTRY_VERIFY(screen->isVisible());
    QTest::keyClick(window.centralWidget(), Qt::Key_T, Qt::ControlModifier);
    QTRY_VERIFY(miniMap->isVisible() && !screen->isVisible());
    QTest::keyClick(miniMap, Qt::Key_H);
    QVERIFY(!findPanel(QStringLiteral("ExchangePanel.qml")));
    QVERIFY(QToolTip::text().contains(QStringLiteral("未开放远程兑换")));
    robomaster::RobotDynamicStatus dynamicStatus;
    dynamicStatus.set_current_health(174);
    dynamicStatus.set_can_remote_ammo(true);
    game->updateRobotDynamicStatus(dynamicStatus);
    QTest::keyClick(miniMap, Qt::Key_H);
    auto *exchange = findPanel(QStringLiteral("ExchangePanel.qml"));
    QVERIFY(exchange && exchange->isVisible());
    QTest::keyClick(exchange, Qt::Key_H);
    QVERIFY(!exchange->isVisible());

    QTest::keyClick(miniMap, Qt::Key_M);
    auto *largeMap = window.findChild<QQuickWidget *>("pilotLargeMiniMap");
    QTRY_VERIFY(largeMap && largeMap->isVisible());
    QTest::keyClick(largeMap, Qt::Key_I);
    QVERIFY(largeMap->isVisible());
    QVERIFY(!supply42->isVisible());
    QTest::keyClick(largeMap, Qt::Key_M);

    QTest::keyClick(miniMap, Qt::Key_O);
    QVERIFY(supply17->isVisible());
    QTest::keyClick(supply17, Qt::Key_T, Qt::ControlModifier);
    QTRY_VERIFY(screen->isVisible() && !supply17->isVisible());
    QTest::keyClick(screen, Qt::Key_O);
    QTest::keyClick(screen, Qt::Key_H);
    QVERIFY(!supply17->isVisible() && !exchange->isVisible());
    QVERIFY(QToolTip::text().contains(QStringLiteral("切换到图传操作界面")));
    QToolTip::hideText();
  }

  void test2027HeavyCardAnimation_data() {
    QTest::addColumn<bool>("blueSide");
    QTest::newRow("red-infantry") << false;
    QTest::newRow("blue-infantry") << true;
  }

  void test2027HeavyCardAnimation() {
    QFETCH(bool, blueSide);
    const int ownHeavyId = blueSide ? 101 : 1;
    const int otherHeavyId = blueSide ? 1 : 101;
    const QString ownSide = blueSide ? QStringLiteral("blue") : QStringLiteral("red");
    const QString otherSide = blueSide ? QStringLiteral("red") : QStringLiteral("blue");
    const QString teamAccent = blueSide ? QStringLiteral("#8bcdff") : QStringLiteral("#fa9284");
    qputenv("RM_MATCH_PROFILE", "rmuc2027");
    qputenv("RM_CLIENT_ROBOT_ID", QByteArray::number(ownHeavyId + 2));
    const auto resetEnvironment = qScopeGuard([] {
      qputenv("RM_MATCH_PROFILE", "legacy2026");
      qunsetenv("RM_CLIENT_ROBOT_ID");
    });
    RM::MainWindow window;
    window.resize(1536, 960);
    window.show();
    auto *game = window.findChild<GameData *>();
    auto *screen = window.findChild<QQuickWidget *>("tacticalPageWidget");
    QVERIFY(game && screen && screen->rootObject());
    QCOMPARE(game->getCurrentRobotId(), ownHeavyId + 2);
    auto *page = screen->rootObject();
    QTRY_VERIFY(findVisualItem(page, ownSide + QStringLiteral("HeavyCard")));
    auto *ownCard = findVisualItem(page, ownSide + QStringLiteral("HeavyCard"));
    auto *otherCard = findVisualItem(page, otherSide + QStringLiteral("HeavyCard"));
    QVERIFY(otherCard);
    auto *effect = ownCard->findChild<QQuickItem *>("heavyCardEffects");
    auto *title = ownCard->findChild<QQuickItem *>("heavyCardTitle");
    auto *otherTitle = otherCard->findChild<QQuickItem *>("heavyCardTitle");
    QVERIFY(effect && title && otherTitle);
    QVERIFY(title->property("text").toString().contains(teamAccent + QStringLiteral("'>工")));
    QVERIFY(!otherTitle->isVisible());
    QVERIFY(!otherCard->findChild<QQuickItem *>("heavyCardEffects"));

    robomaster::GameStatus status;
    status.set_current_stage(static_cast<int>(GameStage::BATTLE));
    status.set_stage_countdown_sec(290);
    status.set_stage_elapsed_sec(130);
    status.set_current_round(1);
    game->updateGameStatus(status);
    for (const int id : {1, 101}) {
      robomaster::RobotStaticStatus robot;
      robot.set_robot_id(id);
      robot.set_max_health(500);
      robot.set_connection_state(1);
      game->updateRobotStaticStatus(robot);
    }
    robomaster::GlobalUnitStatus units;
    units.set_base_health(9125);
    units.set_enemy_base_health(9740);
    units.set_total_cp_ally(450);
    units.set_total_cp_enemy(512);
    for (const int hp : {474, 250, 240, 310, 481, 174, 188, 320})
      units.add_robot_health(hp);
    game->updateGlobalUnitStatus(units);
    robomaster::GlobalLogisticsStatus logistics;
    logistics.set_tech_level(3);
    game->updateGlobalLogisticsStatus(logistics);
    QTRY_VERIFY(effect->property("allowed").toBool());
    robomaster::RobotStaticStatus heavyStats;
    heavyStats.set_robot_id(ownHeavyId);
    heavyStats.set_connection_state(1);
    heavyStats.set_max_health(600);
    game->updateRobotStaticStatus(heavyStats);
    QCOMPARE(effect->property("ionColor").value<QColor>(), QColor(teamAccent));
    QCOMPARE(effect->z() + effect->parentItem()->z(), 10.0);

    const QString dir = qEnvironmentVariable("RM_DASHBOARD_SCREENSHOTS");
    auto capture = [&](const QString &name) {
      if (dir.isEmpty())
        return;
      const QImage frame = screen->grabFramebuffer();
      QVERIFY(!frame.isNull());
      QVERIFY(frame.save(QDir(dir).filePath(blueSide ? QStringLiteral("蓝方-") + name : name)));
    };
    if (!dir.isEmpty()) {
      QTRY_VERIFY(effect->property("charge").toDouble() > 0.95);
      capture("22-重装待安装.png");
    }
    robomaster::RoboMasterMessage wrapper;
    wrapper.mutable_event()->set_event_id(16);
    wrapper.mutable_event()->set_param(std::to_string(otherHeavyId));
    game->processProtocolData(wrapper);
    QVERIFY(!effect->property("transforming").toBool());
    wrapper.mutable_event()->set_param(std::to_string(ownHeavyId));
    game->processProtocolData(wrapper);
    QTRY_VERIFY(effect->property("transforming").toBool());
    QTRY_VERIFY(effect->property("phase").toDouble() >= 0.48);
    QVERIFY(effect->property("transforming").toBool());
    QVERIFY(effect->property("heroMix").toDouble() > 0);
    capture("23-重装变形浪潮.png");
    QTRY_VERIFY(effect->property("hero").toBool() &&
                !effect->property("transforming").toBool());
    QVERIFY(!otherCard->findChild<QQuickItem *>("heavyCardEffects"));
    QCOMPARE(effect->property("ionColor").value<QColor>(), QColor("#ffcb77"));
    QVERIFY(title->property("text").toString().contains("#ffcb77'>雄"));
    capture("24-重装英雄形态.png");
    QTest::keyPress(window.centralWidget(), Qt::Key_Tab);
    QTRY_VERIFY(page->property("commandSummaryMode").toBool());
    auto *summaryEffects = findVisualItem(page, ownSide + QStringLiteral("SummaryHeavyEffects"));
    QVERIFY(summaryEffects);
    QVERIFY(!findVisualItem(page, otherSide + QStringLiteral("SummaryHeavyEffects")));
    auto *summaryItem = summaryEffects->property("item").value<QObject *>();
    QVERIFY(summaryItem && summaryItem->property("hero").toBool());
    capture("27-步兵端重装全屏战况.png");
    QTest::keyRelease(window.centralWidget(), Qt::Key_Tab);
    QTRY_VERIFY(!page->property("commandSummaryMode").toBool());
    window.resize(1280, 720);
    QTRY_COMPARE(screen->size(), QSize(1280, 720));
    capture("25-重装720p.png");
    // The rich-text spans only color the glyphs. Measure the rendered label without markup.
    const QFontMetricsF titleMetrics(title->property("font").value<QFont>());
    const qreal titleWidth = titleMetrics.horizontalAdvance(QStringLiteral("重装（工/雄）"));
    QTRY_VERIFY(title->isVisible() && title->width() >= titleWidth);
    status.set_current_round(2);
    game->updateGameStatus(status);
    QTRY_VERIFY(!effect->property("hero").toBool() && !effect->property("allowed").toBool());

    const auto seat = blueSide ? QStringLiteral("R3 - 步兵") : QStringLiteral("B3 - 步兵");
    QVERIFY(QMetaObject::invokeMethod(&window, "onSettingsLoginRequested", Q_ARG(QString, seat)));
    QCOMPARE(game->getCurrentRobotId(), otherHeavyId + 2);
    QVERIFY(otherCard->property("showsHeavyForm").toBool());
    QVERIFY(!ownCard->property("showsHeavyForm").toBool());
    QTRY_VERIFY(otherCard->findChild<QQuickItem *>("heavyCardEffects"));
    QTRY_VERIFY(!ownCard->findChild<QQuickItem *>("heavyCardEffects"));
  }
};

QTEST_MAIN(TestMainWindowTacticalHotkeyIntegration)
#include "test_mainwindow_tactical_hotkey_integration.moc"
