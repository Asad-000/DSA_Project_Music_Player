#include "MetadataScanner.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMediaMetaData>
#include <QTimer>
#include <QUrl>
#include <algorithm>

MetadataScanner::MetadataScanner(QObject* parent) : QObject(parent) {
    player_ = new QMediaPlayer(this);
    timeout_ = new QTimer(this);
    timeout_->setSingleShot(true);
    connect(player_, &QMediaPlayer::mediaStatusChanged, this, &MetadataScanner::onStatusChanged);
    connect(timeout_, &QTimer::timeout, this, &MetadataScanner::onTimeout);
}

void MetadataScanner::start(const QString& folder) {
    if (running_) return;
    files_.clear();
    results_.clear();
    index_ = 0;

    const QStringList filters{"*.mp3", "*.wav", "*.flac", "*.ogg", "*.oga", "*.opus", "*.m4a", "*.aac", "*.wma"};
    QDirIterator it(folder, filters, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) files_.append(QDir::fromNativeSeparators(it.next()));
    files_.sort(Qt::CaseInsensitive);

    running_ = true;
    if (files_.isEmpty()) {
        finish();
        return;
    }
    QTimer::singleShot(0, this, &MetadataScanner::loadNext);
}

void MetadataScanner::loadNext() {
    if (index_ >= files_.size()) {
        finish();
        return;
    }
    emit progress(index_, static_cast<int>(files_.size()));
    waiting_ = true;
    timeout_->start(4000);  // a damaged file must not block the scan
    player_->setSource(QUrl::fromLocalFile(files_.at(index_)));
}

void MetadataScanner::onStatusChanged(QMediaPlayer::MediaStatus status) {
    if (!running_ || !waiting_) return;
    if (status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) collectCurrent(true);
    else if (status == QMediaPlayer::InvalidMedia) collectCurrent(false);
}

void MetadataScanner::onTimeout() {
    if (running_ && waiting_) collectCurrent(false);
}

void MetadataScanner::collectCurrent(bool tagsAvailable) {
    waiting_ = false;
    timeout_->stop();

    const QString path = files_.at(index_);
    const QFileInfo info(path);
    Result r;
    r.path = path;

    QString title, artist, album;
    qint64 durationMs = 0;
    if (tagsAvailable) {
        const QMediaMetaData md = player_->metaData();
        title = md.stringValue(QMediaMetaData::Title).trimmed();
        artist = md.stringValue(QMediaMetaData::AlbumArtist).trimmed();
        if (artist.isEmpty()) artist = md.stringValue(QMediaMetaData::ContributingArtist).trimmed();
        album = md.stringValue(QMediaMetaData::AlbumTitle).trimmed();
        durationMs = md.value(QMediaMetaData::Duration).toLongLong();
        if (durationMs <= 0) durationMs = player_->duration();
    }

    // Fallbacks from the file name: "Artist - Title"
    QString base = info.completeBaseName();
    const int dash = base.indexOf(" - ");
    if (title.isEmpty()) title = (dash > 0) ? base.mid(dash + 3).trimmed() : base;
    if (artist.isEmpty() && dash > 0) artist = base.left(dash).trimmed();
    if (album.isEmpty()) album = info.dir().dirName();

    r.title = title;
    r.artist = artist;
    r.album = album;
    r.durationSec = static_cast<int>(std::max<qint64>(0, durationMs) / 1000);
    results_.append(r);

    ++index_;
    QTimer::singleShot(0, this, &MetadataScanner::loadNext);  // never re-enter from the signal
}

void MetadataScanner::finish() {
    running_ = false;
    waiting_ = false;
    timeout_->stop();
    player_->setSource(QUrl());
    emit progress(static_cast<int>(files_.size()), static_cast<int>(files_.size()));
    emit finished(results_);
}
