// SPDX-License-Identifier: MIT
#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QList>
#include <QMetaType>
#include <QtGlobal>
#include <array>
#include <optional>

namespace RM::ControllerProtocol {

inline constexpr quint8 version = 1;
inline constexpr qsizetype jointCount = 6;
inline constexpr qint16 fullScale = 10000;
inline constexpr qsizetype maxCustomControlBytes = 60;
inline constexpr int sampleTimeoutMs = 200;
inline constexpr int feedbackTimeoutMs = 300;

struct Pose {
  std::array<qint16, jointCount> joints{};
  quint16 gripper = 0;
};

struct Sample {
  quint16 sequence = 0;
  bool held = false;
  Pose pose;
};

struct ArmCommand {
  quint32 session = 0;
  quint16 sequence = 0;
  quint8 robotId = 0;
  bool enabled = false;
  Pose pose;
};

struct ArmFeedback {
  quint32 session = 0;
  quint16 sequence = 0;
  quint8 robotId = 0;
  bool ready = false;
  quint16 acknowledgedCommand = 0;
  quint16 fault = 0;
  Pose pose;
};

// SPR's optional, read-only vision report. No targeting or control fields.
struct AimReport {
  quint16 sequence;
  quint8 robotId;
  quint8 state; // 0 off, 1 searching, 2 detected, 3 locked, 4 fault
};

struct TerminalStatus {
  quint16 sequence = 0;
  quint16 acceptedSample = 0;
  quint8 robotId = 0;
  quint16 fault = 0;
  bool inputFresh = false;
  bool refereeConnected = false;
  bool feedbackFresh = false;
  bool forwarding = false;
};

bool hasPrefix(QByteArrayView frame);
bool isNewer(quint16 sequence, quint16 previous);
QByteArray encodeSample(const Sample &sample);
QByteArray encodeCommand(const ArmCommand &command);
QByteArray encodeFeedback(const ArmFeedback &feedback);
QByteArray encodeStatus(const TerminalStatus &status);
std::optional<ArmCommand> decodeCommand(QByteArrayView frame);
std::optional<ArmFeedback> decodeFeedback(QByteArrayView frame);
std::optional<AimReport> decodeAimReport(QByteArrayView frame);

// The serial stream may split or concatenate frames at any byte.
class SampleDecoder {
public:
  QList<Sample> append(QByteArrayView bytes);
  quint64 rejectedFrames() const { return m_rejected; }

private:
  QByteArray m_buffer;
  quint64 m_rejected = 0;
};

} // namespace RM::ControllerProtocol

Q_DECLARE_METATYPE(RM::ControllerProtocol::ArmFeedback)
