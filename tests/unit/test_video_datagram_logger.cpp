#include <QtTest>

#include "network/VideoDatagramLogger.h"
#include "network/VideoReceiver.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QUdpSocket>

class TestVideoDatagramLogger : public QObject {
  Q_OBJECT

private slots:
  void testVideoDatagramBoundariesAndOrder() {
    RM::VideoReceiver receiver;
    auto *socket = receiver.findChild<QUdpSocket *>();
    QVERIFY(socket && socket->bind(QHostAddress::LocalHost, quint16(0)));
    QSignalSpy frames(&receiver, &RM::VideoReceiver::hevcDataReady);
    QUdpSocket sender;
    auto send = [&](const QByteArray &packet) {
      QCOMPARE(sender.writeDatagram(packet, QHostAddress::LocalHost, socket->localPort()), packet.size());
    };
    send(QByteArray::fromHex("0001000000000571") + QByteArray(1393, 'A')); // oversized
    send(QByteArray::fromHex("0002000000000000ab"));                     // zero frame length
    send(QByteArray::fromHex("0003000000000002ab"));
    send(QByteArray::fromHex("0003000200000002cd"));                     // missing slice 1
    send(QByteArray::fromHex("0004000100000571ef"));
    send(QByteArray::fromHex("0004000100000571ef"));                     // same slice twice
    send(QByteArray::fromHex("0004000000000571") + QByteArray(1392, 'B'));
    QTRY_VERIFY(!frames.isEmpty());
    QCOMPARE(frames.count(), 1);
    QCOMPARE(frames.at(0).at(0).toUInt(), 4u);
    QCOMPARE(frames.at(0).at(1).toByteArray(), QByteArray(1392, 'B') + QByteArray::fromHex("ef"));
  }

  void testEntryContainsTimestampPortSizeAndEightByteHead() {
    const QByteArray datagram = QByteArray::fromHex(
        "1234000200000400deadbeefcafebabefeedface");
    const QDateTime timestamp =
        QDateTime::fromString(QStringLiteral("2026-08-05T10:20:30.456+08:00"),
                              Qt::ISODateWithMs);

    const QJsonObject entry = QJsonDocument::fromJson(
                                  RM::VideoDatagramLogger::formatEntry(
                                      datagram, 3334, timestamp))
                                  .object();

    QCOMPARE(entry.value(QStringLiteral("timestamp")).toString(),
             timestamp.toString(Qt::ISODateWithMs));
    QCOMPARE(entry.value(QStringLiteral("port")).toInt(), 3334);
    QCOMPARE(entry.value(QStringLiteral("bytes")).toInt(), datagram.size());
    QCOMPARE(entry.value(QStringLiteral("head")).toString(),
             QStringLiteral("1234000200000400"));
    QVERIFY(!RM::VideoDatagramLogger::formatEntry(datagram, 3334, timestamp)
                 .contains("deadbeef"));
  }

  void testShortDatagramLogsOnlyAvailableHeadBytes() {
    const QByteArray datagram = QByteArray::fromHex("010203");
    const QJsonObject entry = QJsonDocument::fromJson(
                                  RM::VideoDatagramLogger::formatEntry(
                                      datagram, 3334, QDateTime::currentDateTime()))
                                  .object();

    QCOMPARE(entry.value(QStringLiteral("head")).toString(),
             QStringLiteral("010203"));
    QCOMPARE(entry.value(QStringLiteral("bytes")).toInt(), 3);
  }
};

QTEST_GUILESS_MAIN(TestVideoDatagramLogger)
#include "test_video_datagram_logger.moc"
