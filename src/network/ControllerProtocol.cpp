// SPDX-License-Identifier: MIT
#include "ControllerProtocol.h"

#include <QtEndian>
#include <algorithm>

namespace RM::ControllerProtocol {
namespace {

constexpr QByteArrayView prefix("SPRA", 4);
constexpr qsizetype headerSize = 9;
constexpr qsizetype crcSize = 2;
constexpr qsizetype poseSize = 2 * (jointCount + 1);
constexpr qsizetype maxBufferedBytes = 4096;

enum class Type : quint8 {
  Sample = 1,
  TerminalStatus = 2,
  ArmCommand = 17,
  ArmFeedback = 18,
  AimReport = 19,
};

template <typename T> void appendLe(QByteArray &bytes, T value) {
  const auto offset = bytes.size();
  bytes.resize(offset + sizeof(T));
  qToLittleEndian(value, bytes.data() + offset);
}

template <typename T> T readLe(QByteArrayView bytes, qsizetype offset) {
  return qFromLittleEndian<T>(bytes.data() + offset);
}

quint16 crc16(QByteArrayView bytes) {
  quint16 crc = 0xffff;
  for (unsigned char byte : bytes) {
    crc ^= quint16(byte) << 8;
    for (int i = 0; i < 8; ++i)
      crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}

bool validPose(const Pose &pose) {
  return pose.gripper <= fullScale &&
         std::all_of(pose.joints.begin(), pose.joints.end(), [](qint16 joint) {
           return joint >= -fullScale && joint <= fullScale;
         });
}

void appendPose(QByteArray &bytes, const Pose &pose) {
  for (qint16 joint : pose.joints)
    appendLe(bytes, joint);
  appendLe(bytes, pose.gripper);
}

Pose readPose(QByteArrayView bytes) {
  Pose pose;
  for (qsizetype joint = 0; joint < jointCount; ++joint)
    pose.joints[joint] = readLe<qint16>(bytes, joint * 2);
  pose.gripper = readLe<quint16>(bytes, jointCount * 2);
  return pose;
}

QByteArray wrap(Type type, quint16 sequence, const QByteArray &payload) {
  QByteArray frame = prefix.toByteArray();
  frame.reserve(headerSize + payload.size() + crcSize);
  frame.append(char(version));
  frame.append(char(type));
  frame.append(char(payload.size()));
  appendLe(frame, sequence);
  frame.append(payload);
  appendLe(frame, crc16(frame));
  return frame;
}

bool validFrame(QByteArrayView frame, Type type, qsizetype payloadSize) {
  return frame.size() == headerSize + payloadSize + crcSize &&
         hasPrefix(frame) && quint8(frame[4]) == version &&
         quint8(frame[5]) == quint8(type) && quint8(frame[6]) == payloadSize &&
         readLe<quint16>(frame, frame.size() - crcSize) ==
             crc16(frame.first(frame.size() - crcSize));
}

std::optional<Sample> decodeSample(QByteArrayView frame) {
  if (!validFrame(frame, Type::Sample, 1 + poseSize) || quint8(frame[9]) > 1)
    return std::nullopt;
  Sample sample{readLe<quint16>(frame, 7), frame[9] == 1, readPose(frame.sliced(10))};
  return validPose(sample.pose) ? std::optional<Sample>(sample) : std::nullopt;
}

} // namespace

bool hasPrefix(QByteArrayView frame) {
  return frame.startsWith(prefix);
}

bool isNewer(quint16 sequence, quint16 previous) {
  const quint16 distance = sequence - previous;
  return distance != 0 && distance < 0x8000;
}

QByteArray encodeSample(const Sample &sample) {
  if (!validPose(sample.pose))
    return {};
  QByteArray payload(1, char(sample.held));
  appendPose(payload, sample.pose);
  return wrap(Type::Sample, sample.sequence, payload);
}

QByteArray encodeCommand(const ArmCommand &command) {
  static_assert(headerSize + 6 + poseSize + crcSize <= maxCustomControlBytes);
  if (!command.session || !command.robotId || !validPose(command.pose))
    return {};
  QByteArray payload;
  appendLe(payload, command.session);
  payload.append(char(command.robotId));
  payload.append(char(command.enabled));
  appendPose(payload, command.enabled ? command.pose : Pose{});
  return wrap(Type::ArmCommand, command.sequence, payload);
}

std::optional<ArmCommand> decodeCommand(QByteArrayView frame) {
  if (!validFrame(frame, Type::ArmCommand, 6 + poseSize) || quint8(frame[14]) > 1)
    return std::nullopt;
  ArmCommand command{readLe<quint32>(frame, 9), readLe<quint16>(frame, 7),
                     quint8(frame[13]), frame[14] == 1, readPose(frame.sliced(15))};
  if (!command.session || !command.robotId || !validPose(command.pose))
    return std::nullopt;
  return command;
}

QByteArray encodeFeedback(const ArmFeedback &feedback) {
  if (!feedback.session || !feedback.robotId || !validPose(feedback.pose))
    return {};
  QByteArray payload;
  appendLe(payload, feedback.session);
  payload.append(char(feedback.robotId));
  payload.append(char(feedback.ready));
  appendLe(payload, feedback.acknowledgedCommand);
  appendLe(payload, feedback.fault);
  appendPose(payload, feedback.pose);
  return wrap(Type::ArmFeedback, feedback.sequence, payload);
}

std::optional<ArmFeedback> decodeFeedback(QByteArrayView frame) {
  if (!validFrame(frame, Type::ArmFeedback, 10 + poseSize) || quint8(frame[14]) > 1)
    return std::nullopt;
  ArmFeedback feedback{readLe<quint32>(frame, 9), readLe<quint16>(frame, 7),
                       quint8(frame[13]), frame[14] == 1,
                       readLe<quint16>(frame, 15), readLe<quint16>(frame, 17),
                       readPose(frame.sliced(19))};
  if (!feedback.session || !feedback.robotId || !validPose(feedback.pose))
    return std::nullopt;
  return feedback;
}

std::optional<AimReport> decodeAimReport(QByteArrayView frame) {
  if (!validFrame(frame, Type::AimReport, 2) || quint8(frame[10]) > 4)
    return std::nullopt;
  return AimReport{readLe<quint16>(frame, 7), quint8(frame[9]), quint8(frame[10])};
}

QByteArray encodeStatus(const TerminalStatus &status) {
  const quint8 flags = (status.inputFresh ? 1 : 0) |
                       (status.refereeConnected ? 2 : 0) |
                       (status.feedbackFresh ? 4 : 0) |
                       (status.forwarding ? 8 : 0);
  QByteArray payload(1, char(flags));
  payload.append(char(status.robotId));
  appendLe(payload, status.acceptedSample);
  appendLe(payload, status.fault);
  return wrap(Type::TerminalStatus, status.sequence, payload);
}

QList<Sample> SampleDecoder::append(QByteArrayView bytes) {
  if (bytes.size() > maxBufferedBytes - m_buffer.size()) {
    m_buffer.clear();
    bytes = bytes.last(qMin(bytes.size(), maxBufferedBytes));
    ++m_rejected;
  }
  m_buffer.append(bytes.data(), bytes.size());
  QList<Sample> samples;
  constexpr auto size = headerSize + 1 + poseSize + crcSize;
  while (!m_buffer.isEmpty()) {
    const qsizetype start = m_buffer.indexOf(prefix);
    if (start < 0) {
      m_buffer = m_buffer.right(prefix.size() - 1);
      break;
    }
    m_buffer.remove(0, start);
    if (m_buffer.size() < headerSize)
      break;
    if (quint8(m_buffer[4]) == version && quint8(m_buffer[5]) == quint8(Type::Sample) &&
        quint8(m_buffer[6]) == 1 + poseSize) {
      if (m_buffer.size() < size)
        break;
      if (const auto sample = decodeSample(QByteArrayView(m_buffer).first(size))) {
        samples.append(*sample);
        m_buffer.remove(0, size);
        continue;
      }
    }
    ++m_rejected;
    m_buffer.remove(0, 1);
  }
  return samples;
}

} // namespace RM::ControllerProtocol
