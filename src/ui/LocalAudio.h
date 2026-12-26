// SPDX-License-Identifier: MIT
#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QUrl>

namespace RM::LocalAudio {

inline QDir directory() {
  const auto path = qEnvironmentVariable("RM_LOCAL_AUDIO_DIR");
  return QDir(path.isEmpty() ? QCoreApplication::applicationDirPath() + "/resources/local-audio"
                             : path);
}

// Audio is optional and private to the installation. Never search the network
// or mix in the soundtrack of the background video as a fallback.
inline QUrl intro(const QDir &dir) {
  for (const auto *file : {"intro.wav", "intro.flac", "intro.mp3", "intro.m4a", "intro.ogg", "intro.mp4"}) {
    const QFileInfo source(dir, QString::fromLatin1(file));
    if (source.isFile() && source.isReadable() && source.size() > 0)
      return QUrl::fromLocalFile(source.absoluteFilePath());
  }
  return {};
}

inline QHash<QString, QUrl> cues(const QDir &dir) {
  QHash<QString, QUrl> files;
  for (const auto &file : dir.entryInfoList({"*.wav"}, QDir::Files | QDir::Readable)) {
    if (file.size() > 0)
      files.insert(file.completeBaseName().toLower(), QUrl::fromLocalFile(file.absoluteFilePath()));
  }
  QHash<QString, QUrl> result;
  // A dedicated clip wins over shared menu events. Accept either the event
  // name or its short file name, so existing loose WAVs need no renaming.
  const auto bindCue = [&](const QString &name, const QStringList &aliases = {}) {
    auto url = files.value(name);
    for (const auto &alias : aliases) {
      if (!url.isEmpty())
        break;
      url = files.value(alias);
    }
    if (!url.isEmpty())
      result.insert(name, url);
  };
  for (const auto *cue : {"dock", "rail", "rack1", "rack3", "rack5", "base", "outpost"})
    bindCue(cue, {"menuslidein", "uslide1"});
  bindCue("shutter", {"menuslideout", "uslide2"});
  bindCue("open", {"menuacbopen", "uacbopen", "menuslidein", "uslide1"});
  bindCue("close", {"menuacbclose", "uacbopen", "menuslideout", "uslide2"});
  bindCue("switch", {"menutab", "utab"});
  bindCue("select", {"menuclick", "umenucl1"});
  bindCue("confirm", {"menuclick", "umenucl1"});
  bindCue("online");
  bindCue("warn");
  bindCue("upgrade");
  return result;
}

} // namespace RM::LocalAudio
