#include "thumbnail.h"

#include "config.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace Thumbnail {

    bool IsFfmpegAvailable()
    {
        return !QStandardPaths::findExecutable(QStringLiteral("ffmpeg")).isEmpty();
    }

    QString Generate(const QString& mediaPath)
    {
        const QFileInfo info(mediaPath);
        if (!info.exists()) return {};
        if (Config::IsShaderPath(mediaPath.toStdString())) return {};
        if (!IsFfmpegAvailable()) return {};

        const QByteArray key = QCryptographicHash::hash(mediaPath.toUtf8(), QCryptographicHash::Sha1);
        const QString target = QString::fromStdString(Config::ThumbsDir()) + QLatin1Char('/')
                               + QString::fromLatin1(key.toHex()) + QStringLiteral(".jpg");

        if (QFileInfo::exists(target)) return target;

        const auto grabFrame = [&](bool seek) {
            QStringList args;
            args << QStringLiteral("-y") << QStringLiteral("-loglevel") << QStringLiteral("error");
            if (seek) args << QStringLiteral("-ss") << QStringLiteral("1");
            args << QStringLiteral("-i") << mediaPath
                 << QStringLiteral("-frames:v") << QStringLiteral("1")
                 << QStringLiteral("-vf") << QStringLiteral("scale=480:-2")
                 << QStringLiteral("-q:v") << QStringLiteral("4")
                 << target;

            QProcess ffmpeg;
            ffmpeg.start(QStringLiteral("ffmpeg"), args);
            if (!ffmpeg.waitForFinished(20000)) {
                ffmpeg.kill();
                ffmpeg.waitForFinished(2000);
                QFile::remove(target); // possibly half-written, and it would be reused for ever
                return false;
            }
            // Seeking past the end is not an error to ffmpeg: it exits 0 having written
            // nothing, so the file itself is the only reliable sign of success.
            return ffmpeg.exitStatus() == QProcess::NormalExit && ffmpeg.exitCode() == 0
                   && QFileInfo::exists(target);
        };

        // One second in skips fade-ins; GIFs and clips shorter than that have no frame
        // there, so they fall back to the very first one.
        const bool isGif = mediaPath.endsWith(QStringLiteral(".gif"), Qt::CaseInsensitive);
        if (!isGif && grabFrame(true)) return target;
        return grabFrame(false) ? target : QString();
    }

}
