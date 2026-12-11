#pragma once
#include <QObject>
#include <QMediaPlayer>
#include <QStringList>
#include <QVector>

class QTimer;

// Walks a folder, then reads title / artist / album / duration of every audio
// file one after another (using a QMediaPlayer without audio output).
// Missing tags fall back to the file name ("Artist - Title.mp3") and the
// folder name (album).
class MetadataScanner : public QObject {
    Q_OBJECT
public:
    struct Result {
        QString path;
        QString title;
        QString artist;
        QString album;
        int durationSec = 0;
    };

    explicit MetadataScanner(QObject* parent = nullptr);

    void start(const QString& folder);
    bool isRunning() const { return running_; }

signals:
    void progress(int done, int total);
    void finished(const QVector<MetadataScanner::Result>& results);

private slots:
    void loadNext();
    void onStatusChanged(QMediaPlayer::MediaStatus status);
    void onTimeout();

private:
    void collectCurrent(bool tagsAvailable);
    void finish();

    QStringList files_;
    int index_ = 0;
    bool running_ = false;
    bool waiting_ = false;
    QMediaPlayer* player_;
    QTimer* timeout_;
    QVector<Result> results_;
};
