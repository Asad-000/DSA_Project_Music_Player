#pragma once
#include <QMainWindow>
#include <QMediaPlayer>
#include <QString>
#include <QVector>
#include <vector>

#include "MetadataScanner.h"
#include "MusicCore.h"

class QAction;
class QAudioOutput;
class QCompleter;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QSlider;
class QStringListModel;
class QTabWidget;
class QTableWidget;
class QTreeWidget;
class QTreeWidgetItem;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    // library / scanning
    void chooseFolder();
    void rescan();
    void onScanProgress(int done, int total);
    void onScanFinished(const QVector<MetadataScanner::Result>& results);

    // playback
    void onPlayPause();
    void onStop();
    void onNext();
    void onPrevious();
    void onMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onPlaybackStateChanged(QMediaPlayer::PlaybackState state);
    void onPositionChanged(qint64 pos);
    void onDurationChanged(qint64 dur);
    void onPlayerError(QMediaPlayer::Error error, const QString& message);
    void onShuffleToggled(bool on);
    void onRepeatClicked();

    // library view
    void onSearchTextChanged(const QString& text);
    void onHeaderClicked(int column);

    // playlists / queue
    void newPlaylist();
    void renamePlaylist();
    void deletePlaylist();
    void onPlaylistSelected();
    void playlistMoveUp();
    void playlistMoveDown();
    void playlistRemoveSelected();
    void queueRemoveSelected();
    void queueClear();
    void exportPlaylists();
    void importPlaylists();

    // undo / redo
    void doUndo();
    void doRedo();

private:
    void buildUi();
    void buildMenus();
    QWidget* buildPlayerBar();

    // scanning
    void startScan(const QString& folder);
    void saveState();
    void loadState();
    QString dataFile(const QString& name) const;

    // playback helpers
    void playFromContext(int songId, const std::vector<int>& context);
    void startPlayback(int songId);
    void updateNowPlaying();

    // views
    void refreshAll();
    void refreshLibrary();
    void refreshPlaylistList(const QString& selectName = QString());
    void refreshPlaylistView();
    void refreshQueue();
    void refreshHistory();
    void refreshMostPlayed();
    void refreshTree();
    void refreshPlayCounts();
    void updateUndoRedo();
    void fillSongTable(QTableWidget* table, const std::vector<int>& ids);
    void configureSongTable(QTableWidget* table);
    std::vector<int> idsInTable(QTableWidget* table) const;
    QVector<int> selectedIds(QTableWidget* table) const;
    void showSongMenu(QTableWidget* table, const QPoint& pos);
    QString currentPlaylistName() const;
    void addIdsToPlaylist(const QString& playlist, const QVector<int>& ids);
    void collectLeafIds(QTreeWidgetItem* parent, std::vector<int>& out) const;
    static QString formatTime(qint64 ms);

    MusicCore core_;
    MetadataScanner* scanner_ = nullptr;
    QMediaPlayer* player_ = nullptr;
    QAudioOutput* audio_ = nullptr;

    // sort state of the library table
    SortKey sortKey_ = SortKey::Title;
    bool sortAscending_ = true;
    std::vector<int> libraryIds_;  // ids currently shown in the library table

    int errorStreak_ = 0;
    QString musicFolder_;

    // widgets
    QTabWidget* tabs_ = nullptr;
    QLineEdit* searchEdit_ = nullptr;
    QCompleter* completer_ = nullptr;
    QStringListModel* completerModel_ = nullptr;
    QTableWidget* libraryTable_ = nullptr;
    QTableWidget* playlistTable_ = nullptr;
    QTableWidget* mostPlayedTable_ = nullptr;
    QTreeWidget* treeWidget_ = nullptr;
    QListWidget* historyList_ = nullptr;
    QListWidget* playlistList_ = nullptr;
    QListWidget* queueList_ = nullptr;
    QLabel* nowPlaying_ = nullptr;
    QLabel* timeLabel_ = nullptr;
    QLabel* durationLabel_ = nullptr;
    QSlider* seekSlider_ = nullptr;
    QSlider* volumeSlider_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* shuffleButton_ = nullptr;
    QPushButton* repeatButton_ = nullptr;
    QProgressBar* progressBar_ = nullptr;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QAction* openAction_ = nullptr;
    QAction* rescanAction_ = nullptr;
};
