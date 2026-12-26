// SPDX-License-Identifier: MIT
#include "StartupVideo.h"
#include "MainWindow.h"
#include "LocalAudio.h"

#include <QApplication>
#include <QAudioOutput>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMediaPlayer>
#include <QPainter>
#include <QTimer>
#include <QVariantAnimation>
#include <QVideoSink>

namespace RM {

StartupVideo::StartupVideo(MainWindow &window)
    : QWidget(&window), m_window(window) {
  setObjectName(QStringLiteral("startupVideo"));
  hide();
}

void StartupVideo::play() {
  if (qEnvironmentVariableIntValue("RM_SKIP_BOOT") != 0) {
    m_window.showAfterStartup();
    return;
  }
  const QString folder = QCoreApplication::applicationDirPath() + QStringLiteral("/resources/videos/");
  const QString enhanced = folder + QStringLiteral("boot-hq.mp4");
  const QString videoPath = qEnvironmentVariable("RM_BOOT_VIDEO",
      QFileInfo(enhanced).isReadable() ? enhanced : folder + QStringLiteral("boot.mp4"));
  const QFileInfo videoFile(videoPath);
  if (!videoFile.isFile() || !videoFile.isReadable()) {
    m_window.showAfterStartup();
    return;
  }

  // Keep the dashboard rendered underneath, in the same native window.
  m_player = new QMediaPlayer(this);
  auto *sink = new QVideoSink(m_player);
  m_player->setVideoSink(sink);
  connect(sink, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &frame) {
    if (m_playingIntro && frame.isValid()) {
      const bool firstFrame = !m_frame.isValid();
      m_frame = frame;
      if (firstFrame)
        syncIntroAudio();
      update();
    }
  });

  connect(m_player, &QMediaPlayer::mediaStatusChanged, this,
          [this](QMediaPlayer::MediaStatus status) {
    if (status == QMediaPlayer::EndOfMedia)
      finish("completed");
    else if (status == QMediaPlayer::InvalidMedia)
      finish("invalid media");
  });
  connect(m_player, &QMediaPlayer::errorOccurred, this,
          [this](QMediaPlayer::Error, const QString &) { finish("playback error"); });

  if (!qEnvironmentVariableIntValue("RM_DISABLE_AUDIO") &&
      !qEnvironmentVariableIntValue("RM_MUTE_BOOT") &&
      !m_window.startOpeningMusic()) {
    const auto track = LocalAudio::intro(LocalAudio::directory());
    if (!track.isEmpty()) {
      setIntroTrack(track);
    } else {
      auto *output = new QAudioOutput(m_player);
      output->setVolume(m_window.effectVolume());
      m_player->setAudioOutput(output);

      // Older HQ exports discarded audio. Reuse the sibling original only
      // for those files, keeping a single playback clock for normal videos.
      const QFileInfo original(videoFile.dir(), QStringLiteral("boot.mp4"));
      if (videoFile.fileName() == "boot-hq.mp4" && original.isFile() && original.isReadable()) {
        connect(m_player, &QMediaPlayer::mediaStatusChanged, this,
                [this, original](QMediaPlayer::MediaStatus status) {
          if (status == QMediaPlayer::LoadedMedia && m_playingIntro &&
              !m_player->hasAudio() && !m_introAudio) {
            m_player->setAudioOutput(nullptr);
            setIntroTrack(QUrl::fromLocalFile(original.absoluteFilePath()));
          }
        });
      }
    }
  }

  m_playingIntro = true;
  // Avoid repainting the entire dashboard for every video frame.
  setAttribute(Qt::WA_OpaquePaintEvent);
  qApp->installEventFilter(this);
  setGeometry(m_window.rect());
  show();
  m_window.showFullScreen();
  raise();
  m_window.activateWindow();
  qInfo() << "Startup video: playing" << videoFile.fileName();
  QTimer::singleShot(30'000, this, [this] { finish("playback timeout"); });
  m_player->setSource(QUrl::fromLocalFile(videoFile.absoluteFilePath()));
  if (m_playingIntro)
    m_player->play();
}

void StartupVideo::setIntroTrack(const QUrl &track) {
  m_introAudio = new QMediaPlayer(m_player);
  m_introAudio->setObjectName(QStringLiteral("introAudio"));
  auto *output = new QAudioOutput(m_introAudio);
  output->setVolume(m_window.effectVolume());
  m_introAudio->setAudioOutput(output);
  connect(m_introAudio, &QMediaPlayer::errorOccurred, this,
          [](QMediaPlayer::Error, const QString &error) {
            qWarning() << "Startup soundtrack unavailable:" << error;
          });
  connect(m_introAudio, &QMediaPlayer::mediaStatusChanged, this,
          [this](QMediaPlayer::MediaStatus status) {
            if (status == QMediaPlayer::LoadedMedia)
              syncIntroAudio();
          });
  connect(m_player, &QMediaPlayer::playbackStateChanged, this, &StartupVideo::syncIntroAudio);
  connect(m_player, &QMediaPlayer::positionChanged, this, &StartupVideo::syncIntroAudio);
  m_introAudio->setSource(track);
}

void StartupVideo::syncIntroAudio() {
  if (!m_introAudio || !m_playingIntro || !m_frame.isValid())
    return;
  const auto status = m_introAudio->mediaStatus();
  if (status == QMediaPlayer::LoadingMedia || status == QMediaPlayer::InvalidMedia ||
      status == QMediaPlayer::EndOfMedia || !m_introAudio->hasAudio())
    return;
  if (!m_player->isPlaying()) {
    if (m_introAudio->isPlaying())
      m_introAudio->pause();
    return;
  }
  const qint64 position = m_player->position();
  if (m_introAudio->duration() > 0 && position >= m_introAudio->duration()) {
    if (m_introAudio->isPlaying())
      m_introAudio->stop();
    return;
  }
  // Follow a delayed first frame or a seek, without restarting a short track.
  if (m_introAudio->isSeekable() && qAbs(position - m_introAudio->position()) > 180)
    m_introAudio->setPosition(position);
  if (!m_introAudio->isPlaying())
    m_introAudio->play();
}

void StartupVideo::paintEvent(QPaintEvent *) {
  QPainter painter(this);
  painter.setOpacity(m_opacity);
  if (!m_frame.isValid()) {
    painter.fillRect(rect(), QColor("#101820"));
    return;
  }
  painter.setRenderHint(QPainter::SmoothPixmapTransform);
  QVideoFrame::PaintOptions options;
  options.aspectRatioMode = Qt::KeepAspectRatio;
  options.backgroundColor = Qt::black;
  m_frame.paint(&painter, rect(), options);
  if (m_playingIntro) {
    painter.setPen(QColor("#f2dfc9"));
    const QRect hint = rect().adjusted(0, 0, 0, -20);
    painter.drawText(hint, Qt::AlignHCenter | Qt::AlignBottom, tr("按任意键跳过"));
  }
}

bool StartupVideo::eventFilter(QObject *watched, QEvent *event) {
  if (watched == &m_window && event->type() == QEvent::Resize && !isHidden()) {
    setGeometry(m_window.rect());
    raise();
  }
  if (m_playingIntro && event->type() == QEvent::ShortcutOverride) {
    event->accept();
    return true;
  }
  if (m_playingIntro && (event->type() == QEvent::MouseButtonPress ||
                         event->type() == QEvent::MouseButtonDblClick ||
                         event->type() == QEvent::MouseButtonRelease ||
                         event->type() == QEvent::Wheel))
    return true;
  if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
    const auto *key = static_cast<QKeyEvent *>(event);
    if (m_playingIntro) {
      if (event->type() == QEvent::KeyPress && !key->isAutoRepeat()) {
        m_skippedKey = key->key();
        finish("skipped");
      }
      return true;
    }
    if (m_skippedKey >= 0 && key->key() == m_skippedKey) {
      if (key->isAutoRepeat())
        return true;
      m_skippedKey = -1;
      if (isHidden())
        qApp->removeEventFilter(this);
      return event->type() == QEvent::KeyRelease;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void StartupVideo::finish(const char *reason) {
  if (!m_playingIntro)
    return;
  m_playingIntro = false;
  if (auto *output = m_player->audioOutput())
    output->setMuted(true);
  if (m_introAudio) {
    m_introAudio->stop();
    m_introAudio = nullptr;
  }
  qInfo() << "Startup video:" << reason;
  // The sink can deliver an empty frame at EOF. Hold the last real picture
  // until the two halves of the dashboard have started to meet.
  if (m_player->isPlaying())
    m_player->pause();
  setAttribute(Qt::WA_OpaquePaintEvent, false);
  m_window.showAfterStartup();
  auto *fade = new QVariantAnimation(this);
  fade->setDuration(m_frame.isValid() ? (m_skippedKey < 0 ? 340 : 165) : 0);
  fade->setStartValue(1.0);
  fade->setEndValue(0.0);
  fade->setEasingCurve(QEasingCurve::InOutSine);
  connect(fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
    m_opacity = value.toReal();
    update();
  });
  connect(fade, &QVariantAnimation::finished, this, [this] {
    hide();
    if (m_skippedKey < 0)
      qApp->removeEventFilter(this);
    m_frame = QVideoFrame();
    m_player->deleteLater();
    m_player = nullptr;
  });
  fade->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace RM
