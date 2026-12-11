/*
 * Copyright (C) 2020 Damir Porobic <damir.porobic@gmx.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "WaylandImageGrabber.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>
#include <QThread>
#include <QWidget>

#include "src/backend/saver/SavePathProvider.h"

WaylandImageGrabber::WaylandImageGrabber(const QSharedPointer<IConfig> &config) :
	AbstractImageGrabber(config),
	mRequestTokenCounter(1)
{
	addSupportedCaptureMode(CaptureModes::RectArea);
	addSupportedCaptureMode(CaptureModes::LastRectArea);
	addSupportedCaptureMode(CaptureModes::ActiveWindow);
	addSupportedCaptureMode(CaptureModes::CurrentScreen);
	addSupportedCaptureMode(CaptureModes::WindowUnderCursor);
	addSupportedCaptureMode(CaptureModes::FullScreen);
}

void WaylandImageGrabber::grab()
{
    auto message = getDBusMessage();
    auto pendingCall = QDBusConnection::sessionBus().asyncCall(message);
	auto watcher = new QDBusPendingCallWatcher(pendingCall);
	connect(watcher, &QDBusPendingCallWatcher::finished, this, &WaylandImageGrabber::portalResponse);
}

QDBusMessage WaylandImageGrabber::getDBusMessage()
{
    auto message = QDBusMessage::createMethodCall(
            QLatin1String("org.freedesktop.portal.Desktop"),
            QLatin1String("/org/freedesktop/portal/desktop"),
            QLatin1String("org.freedesktop.portal.Screenshot"),
            QLatin1String("Screenshot"));

    message << QLatin1String("wayland:") << QVariantMap{
        {QLatin1String("interactive"), isInteractiveCapture()},
        {QLatin1String("handle_token"), getRequestToken()}
    };
    return message;
}

void WaylandImageGrabber::syncPointerPosition()
{
    // Under XWayland the X11 pointer position only updates while the pointer
    // is over an X11 surface. After the portal UI (a Wayland surface) closed,
    // the X11 position is stale. Map an invisible X11 window on every screen
    // for a short moment so the compositor sends a pointer enter event and
    // XWayland picks up the real position again.
    QList<QWidget *> overlays;
    for (auto screen : QGuiApplication::screens()) {
        auto overlay = new QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::X11BypassWindowManagerHint);
        overlay->setAttribute(Qt::WA_TranslucentBackground);
        overlay->setAttribute(Qt::WA_ShowWithoutActivating);
        overlay->setAttribute(Qt::WA_DeleteOnClose, false);
        overlay->setGeometry(screen->geometry());
        overlay->show();
        overlays << overlay;
    }

    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 120) {
        QApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(5);
    }

    for (auto overlay : qAsConst(overlays)) {
        overlay->hide();
        overlay->deleteLater();
    }
    QApplication::processEvents(QEventLoop::AllEvents, 10);
}

void WaylandImageGrabber::gotScreenshotResponse(uint response, const QVariantMap& results)
{
	if (isResponseValid(response, results)) {
        syncPointerPosition();

        auto path = getPathToScreenshot(results);
        auto screenshot = createPixmapFromPath(path);

        if (screenshot.isNull()) {
            qCritical("Failed to load screenshot from '%s'", qPrintable(path));
            emit canceled();
            return;
        }
        
        if (isTemporaryImage(path) && isInteractiveCapture()) {
            // The portal returns a temporary file for interactive screenshots.
            // GNOME usually saves the same image to ~/Pictures/Screenshots as
            // well; prefer that file so saving in the editor overwrites the
            // original instead of creating another file.
            auto savedPath = findRecentlySavedScreenshot(path);
            if (!savedPath.isEmpty()) {
                QFile::remove(path);
                emit finished(CaptureFromFileDto(screenshot, savedPath));
                return;
            }

            // No GNOME copy found (e.g. the screenshot was only copied to the
            // clipboard): move the temporary file to the save directory and
            // keep that path so saving later overwrites the same file.
            auto persistentPath = makePersistentPath();
            if (moveToPersistentLocation(path, persistentPath)) {
                emit finished(CaptureFromFileDto(screenshot, persistentPath));
                return;
            }
        }

        if(isTemporaryImage(path)) {
            emit finished(CaptureDto(screenshot));
        } else {
            emit finished(CaptureFromFileDto(screenshot, path));
        }
	} else {
        qCritical("Failed to take screenshot");
        emit canceled();
    }
}

QPixmap WaylandImageGrabber::createPixmapFromPath(const QString &path) const
{
    auto capture = QPixmap::fromImage(QImage(path));
    if(mConfig->scaleGenericWaylandScreenshotsEnabled()) {
        capture.setDevicePixelRatio(mHdpiScaler.scaleFactor());
    }

    return capture;
}

bool WaylandImageGrabber::isResponseValid(uint response, const QVariantMap &results)
{
    return !response && results.contains(QLatin1String("uri"));
}

bool WaylandImageGrabber::isTemporaryImage(const QString &path)
{
    return path.contains(QLatin1String("/tmp/"));
}

QString WaylandImageGrabber::makePersistentPath() const
{
    SavePathProvider savePathProvider(mConfig);
    return savePathProvider.savePathWithFormat(mConfig->saveFormat());
}

QString WaylandImageGrabber::findRecentlySavedScreenshot(const QString &tempPath) const
{
    const QFileInfo tempInfo(tempPath);
    const auto referenceTime = tempInfo.lastModified().isValid() ? tempInfo.lastModified() : QDateTime::currentDateTime();
    const auto fileSize = tempInfo.size();

    if (fileSize <= 0) {
        return {};
    }

    QStringList directories;
    const auto picturesDirectory = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (!picturesDirectory.isEmpty()) {
        directories << picturesDirectory + QLatin1String("/Screenshots");
    }
    const auto saveDirectory = mConfig->saveDirectory();
    if (!saveDirectory.isEmpty()) {
        directories << saveDirectory;
    }
    directories.removeDuplicates();

    QByteArray tempData;
    QString bestMatch;
    QDateTime bestMatchTime;

    for (const auto &directoryPath : qAsConst(directories)) {
        const QDir directory(directoryPath);
        const auto entries = directory.entryInfoList({ QStringLiteral("*.png") }, QDir::Files);
        for (const auto &entry : entries) {
            if (entry.size() != fileSize || entry.canonicalFilePath() == tempInfo.canonicalFilePath()) {
                continue;
            }
            if (qAbs(entry.lastModified().secsTo(referenceTime)) > 15) {
                continue;
            }

            if (tempData.isEmpty()) {
                QFile tempFile(tempPath);
                if (!tempFile.open(QIODevice::ReadOnly)) {
                    return {};
                }
                tempData = tempFile.readAll();
            }

            QFile candidate(entry.absoluteFilePath());
            if (!candidate.open(QIODevice::ReadOnly)) {
                continue;
            }
            if (candidate.readAll() == tempData && entry.lastModified() > bestMatchTime) {
                bestMatch = entry.absoluteFilePath();
                bestMatchTime = entry.lastModified();
            }
        }
    }

    return bestMatch;
}

bool WaylandImageGrabber::moveToPersistentLocation(const QString &sourcePath, const QString &targetPath) const
{
    QDir().mkpath(QFileInfo(targetPath).absolutePath());

    if (QFile::rename(sourcePath, targetPath)) {
        return true;
    }

    if (QFile::copy(sourcePath, targetPath)) {
        QFile::remove(sourcePath);
        return true;
    }

    qCritical("Failed to move screenshot from '%s' to '%s'", qPrintable(sourcePath), qPrintable(targetPath));
    return false;
}

QString WaylandImageGrabber::getPathToScreenshot(const QVariantMap &results)
{
    auto uri = results.value(QLatin1String("uri")).toString();
    if (uri.isEmpty()) {
        return results.value(QLatin1String("path")).toString();
    }
    return QUrl(uri).toLocalFile();
}

QString WaylandImageGrabber::getRequestToken()
{
	mRequestTokenCounter += 1;
	return QString("u%1").arg(mRequestTokenCounter);
}

bool WaylandImageGrabber::isInteractiveCapture() const
{
	return captureMode() != CaptureModes::FullScreen;
}

void WaylandImageGrabber::portalResponse(QDBusPendingCallWatcher *watcher)
{
    QDBusPendingReply<QDBusObjectPath> reply = *watcher;

    if (reply.isError()) {
        qCritical("Error: %s", qPrintable(reply.error().message()));
    } else {
        QDBusConnection::sessionBus().connect(QString(),
                                              reply.value().path(),
                                              QLatin1String("org.freedesktop.portal.Request"),
                                              QLatin1String("Response"),
                                              this,
                                              SLOT(gotScreenshotResponse(uint,QVariantMap)));
    }
}
