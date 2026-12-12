// SPDX-License-Identifier: MIT
#include "core/GameData.h"
#include "network/ControllerLink.h"
#include "network/NetworkManager.h"

#include <QProcess>
#include <QTcpSocket>
#include <QtTest>

using namespace RM::ControllerProtocol;

class TestControllerLink : public QObject {
  Q_OBJECT

private slots:
  void testWireAndStream() {
    const Sample sample{65535, true, {{-10000, -2000, 0, 1500, 4000, 10000}, 7890}};
    const QByteArray bytes = encodeSample(sample);
    QCOMPARE(bytes.toHex(), "5350524101010fffff01f0d830f80000dc05a00f1027d21e7bb6");
    SampleDecoder decoder;
    QVERIFY(decoder.append(QByteArray("other-data") + bytes.first(8)).isEmpty());
    QByteArray wrongCrc = bytes;
    wrongCrc[10] = char(wrongCrc[10] ^ 1);
    const auto parsed = decoder.append(bytes.sliced(8) + wrongCrc + bytes);
    QCOMPARE(parsed.size(), 2);
    QCOMPARE(decoder.rejectedFrames(), 1u);
    QCOMPARE(parsed[0].pose.joints[0], -10000);
    QCOMPARE(parsed[0].pose.gripper, 7890);
    QVERIFY(parsed[0].held);
    QVERIFY(isNewer(0, sample.sequence));
    QVERIFY(!isNewer(65535, 0));
    QVERIFY(!isNewer(1, 1));

    const Pose pose{{-1, 10, 40, 125, 555, 1001}, 9999};
    ArmCommand command{0x12345678, 23, 101, true, pose};
    const QByteArray wire = encodeCommand(command);
    QCOMPARE(wire.toHex(), "535052410111141700785634126501ffff0a0028007d002b02e9030f27c3bd");
    QVERIFY(decodeCommand(wire)->enabled);
    command.enabled = false;
    QCOMPARE(decodeCommand(encodeCommand(command))->pose.gripper, 0);
    command.pose.joints[0] = -10001;
    QVERIFY(encodeCommand(command).isEmpty());
    const ArmFeedback report{0x12345678, 24, 101, true, 23, 0, pose};
    const auto feedback = encodeFeedback(report);
    QCOMPARE(feedback.toHex(), "53505241011218180078563412650117000000ffff0a0028007d002b02e9030f271b35");
    QCOMPARE(decodeFeedback(feedback)->acknowledgedCommand, 23);
    QVERIFY(!decodeFeedback(feedback.chopped(1)));
    QVERIFY(!decodeFeedback(wire));
  }

  void testLocalPreviewAndTimeout() {
    GameData game;
    game.setMatchProfile(RM::MatchProfile::Rmuc2027);
    game.setCurrentRobotId(1);
    RM::NetworkManager network(&game);
    RM::ControllerLink link(game, network);
    link.startLocalPreview();
    const auto port = link.status().value("previewPort").toUInt();
    QVERIFY(port > 0);
    QTcpSocket controller;
    controller.connectToHost(QHostAddress::LocalHost, port);
    QTRY_COMPARE(controller.state(), QAbstractSocket::ConnectedState);
    const QByteArray frame = encodeSample(Sample{200, true, {{900, -250}, 7000}});
    controller.write(frame.first(4));
    controller.write(frame.sliced(4));
    controller.write(frame);
    QTRY_COMPARE(link.status().value("inputCount").toUInt(), 1u);
    QCOMPARE(link.status().value("discarded").toUInt(), 1u);
    QCOMPARE(link.status().value("inputJoints").toList().at(1).toInt(), -250);
    QCOMPARE(link.status().value("inputGripper").toInt(), 7000);
    QVERIFY(link.status().value("held").toBool());
    link.setSeatLoggedIn(true);
    link.setForwarding(true);
    QVERIFY(!link.status().value("requested").toBool());

    // The status frame acknowledges input using the sequence from the split frame.
    QByteArray statuses;
    const auto readAck = [&] {
      statuses.append(controller.readAll());
      return statuses.contains(QByteArray::fromHex("0101c8000000"));
    };
    QTRY_VERIFY(readAck());
    QTRY_VERIFY(!link.status().value("inputFresh").toBool());
    QVERIFY(link.status().value("inputJoints").toList().isEmpty());
    controller.write(encodeSample(Sample{0, false, {}}));
    QTRY_VERIFY(link.status().value("inputFresh").toBool());
    QVERIFY(!link.status().value("held").toBool());
    controller.abort();
    QTRY_COMPARE(link.status().value("inputCount").toUInt(), 0u);
    const QString demoPath = qEnvironmentVariable("RM_CONTROLLER_TEST_DEMO");
    if (!demoPath.isEmpty()) {
      QProcess demo;
      demo.start(QStringLiteral("python"), {demoPath, QString::number(port),
                                           QStringLiteral("--seconds"), QStringLiteral("0.8")});
      QVERIFY(demo.waitForStarted(2000));
      QTRY_COMPARE_WITH_TIMEOUT(demo.state(), QProcess::NotRunning, 5000);
      QVERIFY2(demo.exitStatus() == QProcess::NormalExit && demo.exitCode() == 0,
               demo.readAllStandardError().constData());
    }
    link.closeLink();
    QVERIFY(!link.status().value("open").toBool());
  }

#ifdef RM_HAS_MQTT
  void testMqttArmEnvelope() {
    const int port = qEnvironmentVariableIntValue("RM_CONTROLLER_TEST_MQTT_PORT");
    if (port < 1 || port > 65535)
      QSKIP("Set RM_CONTROLLER_TEST_MQTT_PORT to the loopback arm test broker.");
    GameData game;
    game.setMatchProfile(RM::MatchProfile::Rmuc2027);
    game.setCurrentRobotId(101);
    RM::NetworkManager network(&game);
    QSignalSpy feedback(&network, &RM::NetworkManager::armFeedbackReceived);
    QSignalSpy video(&network, &RM::NetworkManager::customVideoPayloadReceived);
    network.startMqtt(QStringLiteral("tcp://127.0.0.1:%1").arg(port), QStringLiteral("101"));
    QTRY_VERIFY_WITH_TIMEOUT(network.armSeatConnected(), 4000);
    QVERIFY(!network.sendArmCommand(ArmCommand{0x12345678, 8, 1, false, {}}));
    QVERIFY(network.sendArmCommand(ArmCommand{0x12345678, 9, 101, false, {}}));
    QTRY_COMPARE(feedback.count(), 1);
    const auto result = qvariant_cast<ArmFeedback>(feedback.first().first());
    QCOMPARE(result.session, 0x12345678u);
    QCOMPARE(result.robotId, 101);
    QCOMPARE(result.acknowledgedCommand, 9);
    QVERIFY(result.ready);
    QTRY_COMPARE(video.count(), 1);
    QCOMPARE(video.first().first().toByteArray(), QByteArray::fromHex("000000016742"));
    game.setCurrentRobotId(1);
    QVERIFY(!network.armSeatConnected());
    QVERIFY(!network.sendArmCommand(ArmCommand{0x12345678, 10, 101, false, {}}));
    network.stopMqtt();
  }
#endif
};

QTEST_GUILESS_MAIN(TestControllerLink)
#include "test_controller_link.moc"
