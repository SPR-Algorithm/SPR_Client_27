// SPDX-License-Identifier: MIT
#pragma once

#include <QVideoFrame>
#include <QWidget>

class QMediaPlayer;

namespace RM {

class MainWindow;

class StartupVideo final : public QWidget {
public:
  explicit StartupVideo(MainWindow &window);
  void play();

protected:
  bool eventFilter(QObject *watched, QEvent *event) override;
  void paintEvent(QPaintEvent *) override;

private:
  void finish(const char *reason);
  void setIntroTrack(const QUrl &track);
  void syncIntroAudio();

  MainWindow &m_window;
  QMediaPlayer *m_player = nullptr;
  QMediaPlayer *m_introAudio = nullptr;
  QVideoFrame m_frame;
  qreal m_opacity = 1;
  bool m_playingIntro = false;
  int m_skippedKey = -1;
};

} // namespace RM
