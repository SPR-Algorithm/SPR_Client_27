// SPDX-License-Identifier: MIT
#pragma once

#include "ControllerProtocol.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSerialPort>
#include <QTcpServer>
#include <QTimer>
#include <QVariantMap>

class GameData;

namespace RM {

class NetworkManager;

class ControllerLink final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList ports READ ports NOTIFY portsChanged)
  Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged)

public:
  ControllerLink(GameData &game, NetworkManager &network, QObject *parent = nullptr);
  ~ControllerLink() override;

  QVariantList ports() const { return m_ports; }
  QVariantMap status() const;
  void setSeatLoggedIn(bool loggedIn);

  Q_INVOKABLE void refreshPorts();
  Q_INVOKABLE void openSerial(const QString &portName, int baudRate);
  Q_INVOKABLE void startLocalPreview();
  Q_INVOKABLE void closeLink();
  Q_INVOKABLE void setForwarding(bool requested);

signals:
  void portsChanged();
  void statusChanged();

private:
  void acceptPreviewPeer();
  void readController();
  void receiveArmFeedback(const ControllerProtocol::ArmFeedback &feedback);
  void updateLink();
  void stopForwarding(const QString &reason);
  void closeDevice(const QString &reason);
  void resetSamples();
  void writeToController(const QByteArray &frame);
  bool inputFresh(qint64 now) const;
  bool feedbackFresh(qint64 now) const;
  bool canForward() const;

  GameData &m_game;
  NetworkManager &m_network;
  QSerialPort m_serial;
  QTcpServer m_previewServer;
  QIODevice *m_device = nullptr;
  QTimer m_updateTimer;
  QElapsedTimer m_clock;
  QVariantList m_ports;
  QString m_note;

  ControllerProtocol::SampleDecoder m_decoder;
  std::optional<ControllerProtocol::Sample> m_input;
  std::optional<ControllerProtocol::ArmFeedback> m_feedback;
  qint64 m_inputAt = 0;
  qint64 m_feedbackAt = 0;
  qint64 m_sessionAt = 0;
  qint64 m_lastStatusAt = -100;
  qint64 m_lastSendAt = -20;
  quint64 m_inputCount = 0;
  quint64 m_outOfOrder = 0;
  quint64 m_sentCount = 0;
  quint32 m_session = 0;
  quint16 m_statusSequence = 0;
  quint16 m_lastCommand = 0;
  quint16 m_lastFault = 0;
  quint8 m_boundSeat = 0;
  bool m_seatLoggedIn = false;
  bool m_released = false;
  bool m_forwarding = false;
};

} // namespace RM
