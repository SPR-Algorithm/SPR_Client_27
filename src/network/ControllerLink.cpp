// SPDX-License-Identifier: MIT
#include "ControllerLink.h"

#include "NetworkManager.h"

#include <QRandomGenerator>
#include <QSerialPortInfo>
#include <QSignalBlocker>
#include <QTcpSocket>

namespace RM {
namespace {

constexpr int updateIntervalMs = 20;
constexpr int statusIntervalMs = 100;
constexpr int handshakeTimeoutMs = 2000;
constexpr qint64 ioBufferBytes = 1024;
constexpr quint16 maxCommandLag = ControllerProtocol::feedbackTimeoutMs / updateIntervalMs;

QVariantList jointValues(const ControllerProtocol::Pose &pose) {
  QVariantList axes;
  for (const auto joint : pose.joints)
    axes.append(joint);
  return axes;
}

} // namespace

ControllerLink::ControllerLink(GameData &game, NetworkManager &network, QObject *parent)
    : QObject(parent), m_game(game), m_network(network) {
  setObjectName(QStringLiteral("customControllerLink"));
  m_clock.start();
  m_updateTimer.setTimerType(Qt::PreciseTimer);
  m_updateTimer.setInterval(updateIntervalMs / 2);
  m_serial.setReadBufferSize(ioBufferBytes);
  m_previewServer.setMaxPendingConnections(1);
  connect(&m_updateTimer, &QTimer::timeout, this, &ControllerLink::updateLink);
  connect(&m_serial, &QSerialPort::readyRead, this, [this] {
    if (m_device == &m_serial)
      readController();
  });
  connect(&m_serial, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
    if (m_device != &m_serial)
      return;
    if (error == QSerialPort::ResourceError || error == QSerialPort::ReadError ||
        error == QSerialPort::WriteError || error == QSerialPort::DeviceNotFoundError)
      closeDevice(tr("串口已断开。%1").arg(m_serial.errorString()));
  });
  connect(&m_previewServer, &QTcpServer::newConnection, this, &ControllerLink::acceptPreviewPeer);
  connect(&m_network, &NetworkManager::armFeedbackReceived, this, &ControllerLink::receiveArmFeedback);
  connect(&m_network, &NetworkManager::mqttConnectionChanged, this, [this](bool connected) {
    if (!connected && m_session)
      stopForwarding(tr("裁判连接已断开"));
    emit statusChanged();
  });
  connect(&m_game, &GameData::matchProfileChanged, this, [this] {
    if (m_session)
      stopForwarding(tr("赛项已切换"));
    emit statusChanged();
  });
  connect(&m_game, &GameData::myRobotUpdated, this, [this] {
    if (m_session && m_game.currentRobotId() != m_boundSeat)
      stopForwarding(tr("车位已切换"));
  });
  connect(&m_game, &GameData::gameStateUpdated, this, [this] {
    if (m_session && (m_game.is_paused() || m_game.getCurrentStage() == GameStage::SETTLEMENT))
      stopForwarding(tr("比赛已暂停或进入结算"));
  });
}

ControllerLink::~ControllerLink() {
  const QSignalBlocker blockUpdates(this);
  closeDevice({});
}

void ControllerLink::refreshPorts() {
  QVariantList ports;
  for (const auto &info : QSerialPortInfo::availablePorts()) {
    const QString description = info.description().trimmed();
    const QString label = description.isEmpty() ? info.portName()
        : tr("%1 · %2").arg(info.portName(), description);
    ports.append(QVariantMap{{"name", info.portName()}, {"label", label}});
  }
  if (m_ports != ports) {
    m_ports = ports;
    emit portsChanged();
  }
}

void ControllerLink::openSerial(const QString &portName, int baudRate) {
  if (portName.isEmpty() || (baudRate != 115200 && baudRate != 230400 && baudRate != 460800))
    return;
  closeDevice({});
  m_serial.setPortName(portName);
  m_serial.setBaudRate(baudRate);
  m_serial.setDataBits(QSerialPort::Data8);
  m_serial.setParity(QSerialPort::NoParity);
  m_serial.setStopBits(QSerialPort::OneStop);
  m_serial.setFlowControl(QSerialPort::NoFlowControl);
  if (!m_serial.open(QIODevice::ReadWrite)) {
    m_note = tr("无法打开 %1。%2").arg(portName, m_serial.errorString());
    emit statusChanged();
    return;
  }
  m_device = &m_serial;
  m_note = tr("串口已打开，等待控制器数据");
  m_updateTimer.start();
  emit statusChanged();
}

void ControllerLink::startLocalPreview() {
  closeDevice({});
  if (!m_previewServer.listen(QHostAddress::LocalHost, 0)) {
    m_note = tr("无法启动本机联调。%1").arg(m_previewServer.errorString());
  } else {
    m_note = tr("等待本机模拟控制器");
    m_updateTimer.start();
  }
  emit statusChanged();
}

void ControllerLink::acceptPreviewPeer() {
  while (auto *peer = m_previewServer.nextPendingConnection()) {
    if (m_device) {
      peer->abort();
      peer->deleteLater();
      continue;
    }
    resetSamples();
    m_device = peer;
    peer->setReadBufferSize(ioBufferBytes);
    connect(peer, &QTcpSocket::readyRead, this, [this, peer] {
      if (m_device == peer)
        readController();
    });
    connect(peer, &QTcpSocket::disconnected, this, [this, peer] {
      if (m_device == peer) {
        m_device = nullptr;
        resetSamples();
        m_note = tr("模拟控制器已断开，等待重新连接");
        emit statusChanged();
      }
      peer->deleteLater();
    });
    m_note.clear();
    readController();
    emit statusChanged();
  }
}

void ControllerLink::closeLink() {
  closeDevice(tr("控制器已断开"));
}

void ControllerLink::closeDevice(const QString &reason) {
  stopForwarding({});
  auto *device = m_device;
  m_device = nullptr;
  m_previewServer.close();
  while (auto *pending = m_previewServer.nextPendingConnection()) {
    pending->abort();
    pending->deleteLater();
  }
  if (device == &m_serial)
    m_serial.close();
  else if (auto *peer = qobject_cast<QTcpSocket *>(device)) {
    peer->abort();
    peer->deleteLater();
  }
  m_updateTimer.stop();
  resetSamples();
  m_note = reason;
  emit statusChanged();
}

void ControllerLink::resetSamples() {
  m_decoder = {};
  m_input.reset();
  m_inputCount = 0;
  m_outOfOrder = 0;
  m_sentCount = 0;
  m_lastFault = 0;
  m_statusSequence = 0;
}

bool ControllerLink::inputFresh(qint64 now) const {
  return m_input && now - m_inputAt < ControllerProtocol::sampleTimeoutMs;
}

bool ControllerLink::feedbackFresh(qint64 now) const {
  return m_feedback && now - m_feedbackAt < ControllerProtocol::feedbackTimeoutMs;
}

bool ControllerLink::canForward() const {
  return m_device == &m_serial && m_seatLoggedIn && m_network.armSeatConnected() &&
         !m_game.is_paused() && m_game.getCurrentStage() != GameStage::SETTLEMENT;
}

void ControllerLink::readController() {
  if (!m_device)
    return;
  const qint64 now = m_clock.elapsed();
  // Disable the old session before accepting new data from a restarted controller.
  if (m_session && !inputFresh(now))
    stopForwarding(tr("控制器数据超时"));

  const auto samples = m_decoder.append(m_device->readAll());
  for (const auto &sample : samples) {
    if (inputFresh(now) && !ControllerProtocol::isNewer(sample.sequence, m_input->sequence)) {
      ++m_outOfOrder;
      continue;
    }
    m_inputAt = now;
    m_input = sample;
    ++m_inputCount;
  }
}

void ControllerLink::setSeatLoggedIn(bool loggedIn) {
  m_seatLoggedIn = loggedIn;
  if (!loggedIn && m_session)
    stopForwarding(tr("车位已退出"));
  emit statusChanged();
}

void ControllerLink::setForwarding(bool requested) {
  if (!requested) {
    stopForwarding(tr("已停止机械臂转发"));
    return;
  }
  if (m_session)
    return;
  if (!canForward() || !inputFresh(m_clock.elapsed())) {
    m_note = tr("请连接串口控制器，并登录已连裁判的重装车位");
    emit statusChanged();
    return;
  }
  m_session = qMax(1u, QRandomGenerator::global()->generate());
  m_sessionAt = m_clock.elapsed();
  m_boundSeat = m_game.currentRobotId();
  m_feedback.reset();
  m_lastCommand = 0;
  m_lastFault = 0;
  m_released = false;
  m_note = tr("正在等待车端回传");
  emit statusChanged();
}

void ControllerLink::stopForwarding(const QString &reason) {
  if (m_forwarding) {
    const ControllerProtocol::ArmCommand stop{
        m_session, quint16(m_lastCommand + 1), m_boundSeat, false, {}};
    m_network.sendArmCommand(stop);
    m_lastSendAt = m_clock.elapsed();
  }
  m_session = 0;
  m_boundSeat = 0;
  m_released = false;
  m_forwarding = false;
  m_feedback.reset();
  if (!reason.isEmpty()) {
    m_note = reason;
    emit statusChanged();
  }
}

void ControllerLink::receiveArmFeedback(const ControllerProtocol::ArmFeedback &feedback) {
  const auto behind = quint16(m_lastCommand - feedback.acknowledgedCommand);
  if (!m_session || feedback.session != m_session || feedback.robotId != m_boundSeat ||
      behind > maxCommandLag ||
      (m_feedback && !ControllerProtocol::isNewer(feedback.sequence, m_feedback->sequence)))
    return;
  const qint64 now = m_clock.elapsed();
  if (m_feedback && !feedbackFresh(now)) {
    stopForwarding(tr("车端回传超时"));
    return;
  }
  const bool lostReady = m_feedback && m_feedback->ready && !feedback.ready;
  m_feedback = feedback;
  m_feedbackAt = now;
  m_lastFault = feedback.fault;
  writeToController(ControllerProtocol::encodeFeedback(feedback));
  if (lostReady || feedback.fault)
    stopForwarding(feedback.fault ? tr("车端报告故障 %1").arg(feedback.fault) : tr("车端已退出就绪状态"));
}

void ControllerLink::writeToController(const QByteArray &frame) {
  if (m_device && !frame.isEmpty() &&
      m_device->bytesToWrite() + frame.size() <= 2 * ControllerProtocol::maxCustomControlBytes)
    m_device->write(frame);
}

void ControllerLink::updateLink() {
  const qint64 now = m_clock.elapsed();
  if (m_session) {
    if (!canForward())
      stopForwarding(tr("车位或裁判链路已变化"));
    else if (!inputFresh(now))
      stopForwarding(tr("控制器数据超时"));
    else if ((m_feedback && !feedbackFresh(now)) ||
             (now - m_sessionAt > handshakeTimeoutMs && (!m_feedback || !m_feedback->ready)))
      stopForwarding(tr("车端回传超时"));
  }

  if (m_session && now - m_lastSendAt >= updateIntervalMs - 1) {
    const bool ready = m_feedback && m_feedback->ready;
    if (ready && !m_input->held)
      m_released = true;
    const bool enabled = ready && m_released && m_input->held;
    const ControllerProtocol::ArmCommand command{
        m_session, quint16(m_lastCommand + 1), m_boundSeat, enabled, m_input->pose};
    m_lastSendAt = now;
    if (m_network.sendArmCommand(command)) {
      m_lastCommand = command.sequence;
      m_forwarding = enabled;
      ++m_sentCount;
    } else {
      stopForwarding(tr("裁判链路发送失败"));
    }
  }

  if (now - m_lastStatusAt >= statusIntervalMs) {
    m_lastStatusAt = now;
    const ControllerProtocol::TerminalStatus state{
        ++m_statusSequence, m_input ? m_input->sequence : quint16(0),
        quint8(m_seatLoggedIn ? m_game.currentRobotId() : 0), m_lastFault,
        inputFresh(now), m_seatLoggedIn && m_network.armSeatConnected(),
        feedbackFresh(now), m_forwarding};
    writeToController(ControllerProtocol::encodeStatus(state));
    emit statusChanged();
  }
}

QVariantMap ControllerLink::status() const {
  const qint64 now = m_clock.elapsed();
  const bool fresh = inputFresh(now);
  const bool remoteFresh = feedbackFresh(now);
  const bool preview = m_previewServer.isListening();
  QString note = m_note;
  if (m_session && remoteFresh && m_feedback->ready) {
    note = m_forwarding ? tr("正在转发机械臂输入")
        : m_released ? tr("已就绪，按住控制器使能键")
                     : tr("已就绪，请先松开控制器使能键");
  } else if (!m_session && (note.isEmpty() || note == tr("串口已打开，等待控制器数据"))) {
    if (fresh)
      note = preview ? tr("本机联调，输入在线") : tr("控制器输入在线");
    else if (m_inputCount)
      note = tr("控制器数据超时");
  }
  return {
      {"open", m_device != nullptr || preview}, {"previewPort", m_previewServer.serverPort()},
      {"portName", m_device == &m_serial ? m_serial.portName() : QString{}},
      {"seat", m_seatLoggedIn ? m_game.currentRobotId() : 0},
      {"inputFresh", fresh}, {"inputAge", fresh ? now - m_inputAt : -1},
      {"refereeConnected", m_seatLoggedIn && m_network.armSeatConnected()},
      {"feedbackFresh", remoteFresh}, {"feedbackAge", remoteFresh ? now - m_feedbackAt : -1},
      {"fault", m_lastFault}, {"requested", m_session != 0}, {"forwarding", m_forwarding},
      {"canForward", canForward() && fresh}, {"held", fresh && m_input->held},
      {"inputCount", QVariant::fromValue(m_inputCount)}, {"sent", QVariant::fromValue(m_sentCount)},
      {"discarded", QVariant::fromValue(m_decoder.rejectedFrames() + m_outOfOrder)},
      {"inputJoints", fresh ? jointValues(m_input->pose) : QVariantList{}},
      {"inputGripper", fresh ? int(m_input->pose.gripper) : -1},
      {"robotJoints", remoteFresh ? jointValues(m_feedback->pose) : QVariantList{}},
      {"robotGripper", remoteFresh ? int(m_feedback->pose.gripper) : -1},
      {"note", note}};
}

} // namespace RM
