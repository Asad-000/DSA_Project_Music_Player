#include "MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QAudioOutput>
#include <QCloseEvent>
#include <QCompleter>
#include <QCryptographicHash>
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStringListModel>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <set>

namespace {
constexpr int kSongRole = Qt::UserRole;

QString toQ(const std::string& s) { return QString::fromStdString(s); }

QString songLine(const Song* s) { return toQ(s->title) + "  -  " + toQ(s->artist); }
}  // namespace

// ======================================================================
// Construction
// ======================================================================

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Spotify-Like Player");
    resize(1250, 740);

    player_ = new QMediaPlayer(this);
    audio_ = new QAudioOutput(this);
    player_->setAudioOutput(audio_);
    audio_->setVolume(0.7f);

    scanner_ = new MetadataScanner(this);

    buildUi();
    buildMenus();

    connect(player_, &QMediaPlayer::mediaStatusChanged, this, &MainWindow::onMediaStatusChanged);
    connect(player_, &QMediaPlayer::playbackStateChanged, this, &MainWindow::onPlaybackStateChanged);
    connect(player_, &QMediaPlayer::positionChanged, this, &MainWindow::onPositionChanged);
    connect(player_, &QMediaPlayer::durationChanged, this, &MainWindow::onDurationChanged);
    connect(player_, &QMediaPlayer::errorOccurred, this, &MainWindow::onPlayerError);
    connect(scanner_, &MetadataScanner::progress, this, &MainWindow::onScanProgress);
    connect(scanner_, &MetadataScanner::finished, this, &MainWindow::onScanFinished);

    musicFolder_ = QSettings().value("musicFolder").toString();
    refreshAll();
    if (!musicFolder_.isEmpty() && QDir(musicFolder_).exists()) {
        startScan(musicFolder_);
    } else {
        statusBar()->showMessage("Choose File > Open Music Folder to load your songs.");
    }
}

MainWindow::~MainWindow() = default;

void MainWindow::buildMenus() {
    QMenu* file = menuBar()->addMenu("&File");
    openAction_ = file->addAction("&Open Music Folder...");
    openAction_->setShortcut(QKeySequence::Open);
    connect(openAction_, &QAction::triggered, this, &MainWindow::chooseFolder);
    rescanAction_ = file->addAction("&Rescan Folder");
    rescanAction_->setShortcut(QKeySequence("F5"));
    connect(rescanAction_, &QAction::triggered, this, &MainWindow::rescan);
    file->addSeparator();
    connect(file->addAction("&Import Playlists..."), &QAction::triggered, this, &MainWindow::importPlaylists);
    connect(file->addAction("&Export Playlists..."), &QAction::triggered, this, &MainWindow::exportPlaylists);
    file->addSeparator();
    QAction* quit = file->addAction("&Quit");
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);

    QMenu* edit = menuBar()->addMenu("&Edit");
    undoAction_ = edit->addAction("Undo");
    undoAction_->setShortcut(QKeySequence::Undo);
    connect(undoAction_, &QAction::triggered, this, &MainWindow::doUndo);
    redoAction_ = edit->addAction("Redo");
    redoAction_->setShortcut(QKeySequence::Redo);
    connect(redoAction_, &QAction::triggered, this, &MainWindow::doRedo);
    updateUndoRedo();
}

void MainWindow::buildUi() {
    auto* central = new QWidget;
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(6, 6, 6, 6);

    auto* splitter = new QSplitter(Qt::Horizontal);

    // ---- left: playlists ----
    auto* left = new QWidget;
    auto* lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 0, 0);
    auto* lt = new QLabel("<b>Playlists</b>");
    playlistList_ = new QListWidget;
    auto* lb = new QHBoxLayout;
    auto* bNew = new QPushButton("New");
    auto* bRen = new QPushButton("Rename");
    auto* bDel = new QPushButton("Delete");
    lb->addWidget(bNew);
    lb->addWidget(bRen);
    lb->addWidget(bDel);
    lv->addWidget(lt);
    lv->addWidget(playlistList_, 1);
    lv->addLayout(lb);
    connect(bNew, &QPushButton::clicked, this, &MainWindow::newPlaylist);
    connect(bRen, &QPushButton::clicked, this, &MainWindow::renamePlaylist);
    connect(bDel, &QPushButton::clicked, this, &MainWindow::deletePlaylist);
    connect(playlistList_, &QListWidget::currentRowChanged, this, [this](int) { onPlaylistSelected(); });

    // ---- middle: tabs ----
    tabs_ = new QTabWidget;

    // Library tab: search box + table
    auto* libPage = new QWidget;
    auto* libLayout = new QVBoxLayout(libPage);
    libLayout->setContentsMargins(0, 4, 0, 0);
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("Search songs and artists (autocomplete)...");
    searchEdit_->setClearButtonEnabled(true);
    completerModel_ = new QStringListModel(this);
    completer_ = new QCompleter(completerModel_, this);
    completer_->setCaseSensitivity(Qt::CaseInsensitive);
    completer_->setCompletionMode(QCompleter::UnfilteredPopupCompletion);  // the trie already filtered
    searchEdit_->setCompleter(completer_);
    libraryTable_ = new QTableWidget;
    configureSongTable(libraryTable_);
    libraryTable_->horizontalHeader()->setSortIndicatorShown(true);
    libLayout->addWidget(searchEdit_);
    libLayout->addWidget(libraryTable_);
    connect(searchEdit_, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    connect(libraryTable_->horizontalHeader(), &QHeaderView::sectionClicked, this, &MainWindow::onHeaderClicked);
    tabs_->addTab(libPage, "Library");

    // Playlist tab
    auto* plPage = new QWidget;
    auto* plLayout = new QVBoxLayout(plPage);
    plLayout->setContentsMargins(0, 4, 0, 0);
    playlistTable_ = new QTableWidget;
    configureSongTable(playlistTable_);
    auto* plButtons = new QHBoxLayout;
    auto* bUp = new QPushButton("Move up");
    auto* bDown = new QPushButton("Move down");
    auto* bRemove = new QPushButton("Remove from playlist");
    plButtons->addWidget(bUp);
    plButtons->addWidget(bDown);
    plButtons->addWidget(bRemove);
    plButtons->addStretch(1);
    plLayout->addWidget(playlistTable_);
    plLayout->addLayout(plButtons);
    connect(bUp, &QPushButton::clicked, this, &MainWindow::playlistMoveUp);
    connect(bDown, &QPushButton::clicked, this, &MainWindow::playlistMoveDown);
    connect(bRemove, &QPushButton::clicked, this, &MainWindow::playlistRemoveSelected);
    tabs_->addTab(plPage, "Playlist");

    // Artists tab (general tree)
    treeWidget_ = new QTreeWidget;
    treeWidget_->setHeaderLabel("Artist / Album / Song");
    connect(treeWidget_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int) {
        int id = item->data(0, kSongRole).toInt();
        if (id <= 0 || !item->parent()) return;
        std::vector<int> ctx;
        collectLeafIds(item->parent(), ctx);  // play the rest of the album
        playFromContext(id, ctx);
    });
    tabs_->addTab(treeWidget_, "Artists");

    // Most played tab (max-heap)
    mostPlayedTable_ = new QTableWidget;
    configureSongTable(mostPlayedTable_);
    tabs_->addTab(mostPlayedTable_, "Most Played");

    // History tab (stack)
    historyList_ = new QListWidget;
    connect(historyList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        playFromContext(item->data(kSongRole).toInt(), libraryIds_);
    });
    tabs_->addTab(historyList_, "History");

    // ---- right: queue ----
    auto* right = new QWidget;
    auto* rv = new QVBoxLayout(right);
    rv->setContentsMargins(0, 0, 0, 0);
    auto* rt = new QLabel("<b>Up next</b>");
    queueList_ = new QListWidget;
    queueList_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    auto* rb = new QHBoxLayout;
    auto* bQRemove = new QPushButton("Remove");
    auto* bQClear = new QPushButton("Clear");
    rb->addWidget(bQRemove);
    rb->addWidget(bQClear);
    rv->addWidget(rt);
    rv->addWidget(queueList_, 1);
    rv->addLayout(rb);
    connect(bQRemove, &QPushButton::clicked, this, &MainWindow::queueRemoveSelected);
    connect(bQClear, &QPushButton::clicked, this, &MainWindow::queueClear);

    splitter->addWidget(left);
    splitter->addWidget(tabs_);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 4);
    splitter->setStretchFactor(2, 1);
    splitter->setSizes({200, 760, 240});

    root->addWidget(splitter, 1);
    root->addWidget(buildPlayerBar());
    setCentralWidget(central);

    progressBar_ = new QProgressBar;
    progressBar_->setMaximumWidth(220);
    progressBar_->hide();
    statusBar()->addPermanentWidget(progressBar_);
}

QWidget* MainWindow::buildPlayerBar() {
    auto* bar = new QWidget;
    auto* v = new QVBoxLayout(bar);
    v->setContentsMargins(4, 4, 4, 2);

    nowPlaying_ = new QLabel("Nothing playing");
    QFont f = nowPlaying_->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 2);
    nowPlaying_->setFont(f);
    v->addWidget(nowPlaying_);

    auto* h = new QHBoxLayout;
    auto makeButton = [this](QStyle::StandardPixmap icon, const QString& tip) {
        auto* b = new QPushButton;
        b->setIcon(style()->standardIcon(icon));
        b->setToolTip(tip);
        return b;
    };
    auto* prev = makeButton(QStyle::SP_MediaSkipBackward, "Previous (back)");
    playButton_ = makeButton(QStyle::SP_MediaPlay, "Play / Pause");
    auto* stop = makeButton(QStyle::SP_MediaStop, "Stop");
    auto* next = makeButton(QStyle::SP_MediaSkipForward, "Next");
    shuffleButton_ = new QPushButton("Shuffle");
    shuffleButton_->setCheckable(true);
    repeatButton_ = new QPushButton("Repeat: Off");
    timeLabel_ = new QLabel("0:00");
    durationLabel_ = new QLabel("0:00");
    seekSlider_ = new QSlider(Qt::Horizontal);
    seekSlider_->setRange(0, 0);
    volumeSlider_ = new QSlider(Qt::Horizontal);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setValue(70);
    volumeSlider_->setMaximumWidth(120);
    auto* volIcon = new QLabel;
    volIcon->setPixmap(style()->standardIcon(QStyle::SP_MediaVolume).pixmap(16, 16));

    h->addWidget(prev);
    h->addWidget(playButton_);
    h->addWidget(stop);
    h->addWidget(next);
    h->addSpacing(8);
    h->addWidget(shuffleButton_);
    h->addWidget(repeatButton_);
    h->addSpacing(8);
    h->addWidget(timeLabel_);
    h->addWidget(seekSlider_, 1);
    h->addWidget(durationLabel_);
    h->addSpacing(8);
    h->addWidget(volIcon);
    h->addWidget(volumeSlider_);
    v->addLayout(h);

    connect(prev, &QPushButton::clicked, this, &MainWindow::onPrevious);
    connect(playButton_, &QPushButton::clicked, this, &MainWindow::onPlayPause);
    connect(stop, &QPushButton::clicked, this, &MainWindow::onStop);
    connect(next, &QPushButton::clicked, this, &MainWindow::onNext);
    connect(shuffleButton_, &QPushButton::toggled, this, &MainWindow::onShuffleToggled);
    connect(repeatButton_, &QPushButton::clicked, this, &MainWindow::onRepeatClicked);
    connect(seekSlider_, &QSlider::sliderMoved, this, [this](int value) { player_->setPosition(value); });
    connect(volumeSlider_, &QSlider::valueChanged, this, [this](int value) { audio_->setVolume(value / 100.0f); });
    return bar;
}

// ======================================================================
// Song tables
// ======================================================================

void MainWindow::configureSongTable(QTableWidget* table) {
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels({"Title", "Artist", "Album", "Time", "Plays"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    QHeaderView* hv = table->horizontalHeader();
    hv->setSectionResizeMode(0, QHeaderView::Stretch);
    hv->setSectionResizeMode(1, QHeaderView::Stretch);
    hv->setSectionResizeMode(2, QHeaderView::Stretch);
    hv->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    hv->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table, &QWidget::customContextMenuRequested, this, [this, table](const QPoint& pos) { showSongMenu(table, pos); });
    connect(table, &QTableWidget::cellDoubleClicked, this, [this, table](int row, int) {
        QTableWidgetItem* it = table->item(row, 0);
        if (it) playFromContext(it->data(kSongRole).toInt(), idsInTable(table));
    });
}

QString MainWindow::formatTime(qint64 ms) {
    qint64 total = ms / 1000;
    return QString("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QChar('0'));
}

void MainWindow::fillSongTable(QTableWidget* table, const std::vector<int>& ids) {
    table->setUpdatesEnabled(false);
    table->clearContents();
    table->setRowCount(static_cast<int>(ids.size()));
    for (int r = 0; r < static_cast<int>(ids.size()); ++r) {
        const Song* s = core_.song(ids[static_cast<std::size_t>(r)]);
        if (!s) continue;
        auto* title = new QTableWidgetItem(toQ(s->title));
        title->setData(kSongRole, s->id);
        table->setItem(r, 0, title);
        table->setItem(r, 1, new QTableWidgetItem(toQ(s->artist)));
        table->setItem(r, 2, new QTableWidgetItem(toQ(s->album)));
        table->setItem(r, 3, new QTableWidgetItem(formatTime(static_cast<qint64>(s->durationSec) * 1000)));
        table->setItem(r, 4, new QTableWidgetItem(QString::number(s->playCount)));
    }
    table->setUpdatesEnabled(true);
}

std::vector<int> MainWindow::idsInTable(QTableWidget* table) const {
    std::vector<int> ids;
    for (int r = 0; r < table->rowCount(); ++r)
        if (QTableWidgetItem* it = table->item(r, 0)) ids.push_back(it->data(kSongRole).toInt());
    return ids;
}

QVector<int> MainWindow::selectedIds(QTableWidget* table) const {
    QModelIndexList rows = table->selectionModel()->selectedRows();
    std::sort(rows.begin(), rows.end(), [](const QModelIndex& a, const QModelIndex& b) { return a.row() < b.row(); });
    QVector<int> ids;
    for (const QModelIndex& idx : rows)
        if (QTableWidgetItem* it = table->item(idx.row(), 0)) ids.append(it->data(kSongRole).toInt());
    return ids;
}

void MainWindow::showSongMenu(QTableWidget* table, const QPoint& pos) {
    const QVector<int> ids = selectedIds(table);
    if (ids.isEmpty()) return;

    QMenu menu(this);
    QAction* play = menu.addAction("Play");
    connect(play, &QAction::triggered, this, [this, table, ids]() { playFromContext(ids.first(), idsInTable(table)); });

    QAction* queue = menu.addAction("Add to queue");
    connect(queue, &QAction::triggered, this, [this, ids]() {
        for (int id : ids) core_.enqueue(id);
        refreshQueue();
        updateUndoRedo();
    });

    QMenu* sub = menu.addMenu("Add to playlist");
    for (const std::string& name : core_.playlistNames()) {
        QAction* a = sub->addAction(toQ(name));
        const QString qname = toQ(name);
        connect(a, &QAction::triggered, this, [this, qname, ids]() { addIdsToPlaylist(qname, ids); });
    }
    if (!sub->isEmpty()) sub->addSeparator();
    QAction* create = sub->addAction("New playlist...");
    connect(create, &QAction::triggered, this, [this, ids]() {
        bool ok = false;
        QString name = QInputDialog::getText(this, "New playlist", "Name:", QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        if (!core_.createPlaylist(name.toStdString())) {
            QMessageBox::warning(this, "New playlist", "A playlist with that name already exists.");
            return;
        }
        refreshPlaylistList(name);
        addIdsToPlaylist(name, ids);
    });

    menu.exec(table->viewport()->mapToGlobal(pos));
}

void MainWindow::addIdsToPlaylist(const QString& playlist, const QVector<int>& ids) {
    int added = 0;
    for (int id : ids)
        if (core_.addToPlaylist(playlist.toStdString(), id)) ++added;
    if (added < ids.size())
        statusBar()->showMessage(QString("%1 song(s) were already in \"%2\".").arg(ids.size() - added).arg(playlist), 4000);
    else
        statusBar()->showMessage(QString("Added %1 song(s) to \"%2\".").arg(added).arg(playlist), 3000);
    if (playlist == currentPlaylistName()) refreshPlaylistView();
    updateUndoRedo();
}

// ======================================================================
// Views
// ======================================================================

void MainWindow::refreshAll() {
    refreshLibrary();
    refreshPlaylistList();
    refreshQueue();
    refreshHistory();
    refreshMostPlayed();
    refreshTree();
    updateNowPlaying();
    updateUndoRedo();
}

void MainWindow::refreshLibrary() {
    const std::string query = searchEdit_->text().toStdString();
    libraryIds_ = query.empty() ? core_.sortedIds(sortKey_, sortAscending_) : core_.search(query, sortKey_, sortAscending_);
    fillSongTable(libraryTable_, libraryIds_);
    int col = 0;
    switch (sortKey_) {
        case SortKey::Title: col = 0; break;
        case SortKey::Artist: col = 1; break;
        case SortKey::Album: col = 2; break;
        case SortKey::Duration: col = 3; break;
    }
    libraryTable_->horizontalHeader()->setSortIndicator(col, sortAscending_ ? Qt::AscendingOrder : Qt::DescendingOrder);
}

void MainWindow::onHeaderClicked(int column) {
    SortKey key;
    switch (column) {
        case 0: key = SortKey::Title; break;
        case 1: key = SortKey::Artist; break;
        case 2: key = SortKey::Album; break;
        case 3: key = SortKey::Duration; break;
        default: return;  // "Plays" is not a sort key
    }
    if (key == sortKey_) sortAscending_ = !sortAscending_;
    else {
        sortKey_ = key;
        sortAscending_ = true;
    }
    refreshLibrary();
}

void MainWindow::onSearchTextChanged(const QString& text) {
    refreshLibrary();
    QStringList list;
    for (const std::string& s : core_.suggestions(text.toStdString(), 10)) list << toQ(s);
    completerModel_->setStringList(list);
    if (!text.trimmed().isEmpty()) tabs_->setCurrentIndex(0);
}

QString MainWindow::currentPlaylistName() const {
    QListWidgetItem* it = playlistList_->currentItem();
    return it ? it->text() : QString();
}

void MainWindow::refreshPlaylistList(const QString& selectName) {
    const QString keep = selectName.isEmpty() ? currentPlaylistName() : selectName;
    {
        QSignalBlocker blocker(playlistList_);
        playlistList_->clear();
        int selectRow = -1;
        int row = 0;
        for (const std::string& name : core_.playlistNames()) {
            playlistList_->addItem(toQ(name));
            if (toQ(name) == keep) selectRow = row;
            ++row;
        }
        if (selectRow >= 0) playlistList_->setCurrentRow(selectRow);
    }
    refreshPlaylistView();
}

void MainWindow::refreshPlaylistView() {
    const QString name = currentPlaylistName();
    std::vector<int> ids;
    if (!name.isEmpty()) ids = core_.playlistSongs(name.toStdString());
    fillSongTable(playlistTable_, ids);
    tabs_->setTabText(1, name.isEmpty() ? "Playlist" : "Playlist: " + name);
}

void MainWindow::onPlaylistSelected() {
    refreshPlaylistView();
    if (!currentPlaylistName().isEmpty()) tabs_->setCurrentIndex(1);
}

void MainWindow::refreshQueue() {
    queueList_->clear();
    for (int id : core_.queueSongs())
        if (const Song* s = core_.song(id)) queueList_->addItem(songLine(s));
}

void MainWindow::refreshHistory() {
    historyList_->clear();
    for (int id : core_.historySongs()) {
        const Song* s = core_.song(id);
        if (!s) continue;
        auto* item = new QListWidgetItem(songLine(s));
        item->setData(kSongRole, id);
        historyList_->addItem(item);
    }
}

void MainWindow::refreshMostPlayed() {
    std::vector<int> ids;
    for (const auto& p : core_.mostPlayed(30)) ids.push_back(p.first);
    fillSongTable(mostPlayedTable_, ids);
}

void MainWindow::refreshTree() {
    treeWidget_->clear();
    std::function<void(const GeneralTree::Node*, QTreeWidgetItem*)> build =
        [&](const GeneralTree::Node* node, QTreeWidgetItem* parentItem) {
            for (const GeneralTree::Node* c : node->children) {
                auto* item = new QTreeWidgetItem(parentItem);
                item->setText(0, toQ(c->label));
                item->setData(0, kSongRole, c->songId);  // -1 for artists / albums
                build(c, item);
            }
        };
    build(core_.libraryTree().root(), treeWidget_->invisibleRootItem());
}

void MainWindow::collectLeafIds(QTreeWidgetItem* parent, std::vector<int>& out) const {
    for (int i = 0; i < parent->childCount(); ++i) {
        int id = parent->child(i)->data(0, kSongRole).toInt();
        if (id > 0) out.push_back(id);
    }
}

void MainWindow::refreshPlayCounts() {
    for (QTableWidget* table : {libraryTable_, playlistTable_}) {
        for (int r = 0; r < table->rowCount(); ++r) {
            QTableWidgetItem* it = table->item(r, 0);
            QTableWidgetItem* plays = table->item(r, 4);
            if (!it || !plays) continue;
            if (const Song* s = core_.song(it->data(kSongRole).toInt())) plays->setText(QString::number(s->playCount));
        }
    }
}

void MainWindow::updateUndoRedo() {
    undoAction_->setEnabled(core_.canUndo());
    undoAction_->setText(core_.canUndo() ? "Undo " + toQ(core_.undoLabel()) : "Undo");
    redoAction_->setEnabled(core_.canRedo());
    redoAction_->setText(core_.canRedo() ? "Redo " + toQ(core_.redoLabel()) : "Redo");
}

void MainWindow::updateNowPlaying() {
    const Song* s = core_.song(core_.currentId());
    if (s) {
        nowPlaying_->setText(songLine(s));
        setWindowTitle(songLine(s) + " - Spotify-Like Player");
    } else {
        nowPlaying_->setText("Nothing playing");
        setWindowTitle("Spotify-Like Player");
    }
}

// ======================================================================
// Playback
// ======================================================================

void MainWindow::playFromContext(int songId, const std::vector<int>& context) {
    int id = core_.playSong(songId, context);
    if (id > 0) startPlayback(id);
}

void MainWindow::startPlayback(int songId) {
    const Song* s = core_.song(songId);
    if (!s) return;
    const QUrl url = QUrl::fromLocalFile(toQ(s->path));
    if (player_->source() == url) player_->setPosition(0);  // same file again (repeat one)
    else player_->setSource(url);
    player_->play();
    updateNowPlaying();
    refreshQueue();
    refreshHistory();
    refreshMostPlayed();
    refreshPlayCounts();
}

void MainWindow::onPlayPause() {
    if (player_->playbackState() == QMediaPlayer::PlayingState) {
        player_->pause();
        return;
    }
    if (core_.currentId() <= 0) {
        if (!libraryIds_.empty()) playFromContext(libraryIds_.front(), libraryIds_);
        return;
    }
    if (player_->source().isEmpty()) startPlayback(core_.currentId());
    else player_->play();
}

void MainWindow::onStop() { player_->stop(); }

void MainWindow::onNext() {
    int id = core_.next();
    if (id > 0) {
        startPlayback(id);
    } else {
        player_->stop();
        statusBar()->showMessage("End of the list.", 3000);
    }
}

void MainWindow::onPrevious() {
    if (player_->position() > 3000) {  // like Spotify: first restart the song
        player_->setPosition(0);
        return;
    }
    int id = core_.previous();
    if (id > 0) startPlayback(id);
    else player_->setPosition(0);
}

void MainWindow::onMediaStatusChanged(QMediaPlayer::MediaStatus status) {
    if (status == QMediaPlayer::EndOfMedia) onNext();
}

void MainWindow::onPlaybackStateChanged(QMediaPlayer::PlaybackState state) {
    playButton_->setIcon(style()->standardIcon(state == QMediaPlayer::PlayingState ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    if (state == QMediaPlayer::PlayingState) errorStreak_ = 0;
}

void MainWindow::onPositionChanged(qint64 pos) {
    if (!seekSlider_->isSliderDown()) seekSlider_->setValue(static_cast<int>(pos));
    timeLabel_->setText(formatTime(pos));
}

void MainWindow::onDurationChanged(qint64 dur) {
    seekSlider_->setRange(0, static_cast<int>(dur));
    durationLabel_->setText(formatTime(dur));
}

void MainWindow::onPlayerError(QMediaPlayer::Error, const QString& message) {
    statusBar()->showMessage("Cannot play this file: " + message, 5000);
    if (++errorStreak_ <= 5) QTimer::singleShot(0, this, &MainWindow::onNext);  // skip it
    else player_->stop();                                                       // everything fails: stop
}

void MainWindow::onShuffleToggled(bool on) { core_.setShuffle(on); }

void MainWindow::onRepeatClicked() {
    switch (core_.repeat()) {
        case RepeatMode::Off:
            core_.setRepeat(RepeatMode::All);
            repeatButton_->setText("Repeat: All");
            break;
        case RepeatMode::All:
            core_.setRepeat(RepeatMode::One);
            repeatButton_->setText("Repeat: One");
            break;
        case RepeatMode::One:
            core_.setRepeat(RepeatMode::Off);
            repeatButton_->setText("Repeat: Off");
            break;
    }
}

// ======================================================================
// Playlists, queue, undo
// ======================================================================

void MainWindow::newPlaylist() {
    bool ok = false;
    QString name = QInputDialog::getText(this, "New playlist", "Name:", QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    if (!core_.createPlaylist(name.toStdString())) {
        QMessageBox::warning(this, "New playlist", "A playlist with that name already exists.");
        return;
    }
    refreshPlaylistList(name);
    updateUndoRedo();
}

void MainWindow::renamePlaylist() {
    const QString old = currentPlaylistName();
    if (old.isEmpty()) return;
    bool ok = false;
    QString name = QInputDialog::getText(this, "Rename playlist", "New name:", QLineEdit::Normal, old, &ok).trimmed();
    if (!ok || name.isEmpty() || name == old) return;
    if (!core_.renamePlaylist(old.toStdString(), name.toStdString())) {
        QMessageBox::warning(this, "Rename playlist", "A playlist with that name already exists.");
        return;
    }
    refreshPlaylistList(name);
    updateUndoRedo();
}

void MainWindow::deletePlaylist() {
    const QString name = currentPlaylistName();
    if (name.isEmpty()) return;
    core_.deletePlaylist(name.toStdString());  // Edit > Undo brings it back
    refreshPlaylistList();
    updateUndoRedo();
    statusBar()->showMessage(QString("Deleted \"%1\". Use Edit > Undo to get it back.").arg(name), 5000);
}

void MainWindow::playlistMoveUp() {
    const QString name = currentPlaylistName();
    int row = playlistTable_->currentRow();
    if (name.isEmpty() || row <= 0) return;
    if (core_.moveInPlaylist(name.toStdString(), static_cast<std::size_t>(row), static_cast<std::size_t>(row - 1))) {
        refreshPlaylistView();
        playlistTable_->selectRow(row - 1);
        updateUndoRedo();
    }
}

void MainWindow::playlistMoveDown() {
    const QString name = currentPlaylistName();
    int row = playlistTable_->currentRow();
    if (name.isEmpty() || row < 0 || row + 1 >= playlistTable_->rowCount()) return;
    if (core_.moveInPlaylist(name.toStdString(), static_cast<std::size_t>(row), static_cast<std::size_t>(row + 1))) {
        refreshPlaylistView();
        playlistTable_->selectRow(row + 1);
        updateUndoRedo();
    }
}

void MainWindow::playlistRemoveSelected() {
    const QString name = currentPlaylistName();
    if (name.isEmpty()) return;
    QModelIndexList rows = playlistTable_->selectionModel()->selectedRows();
    std::sort(rows.begin(), rows.end(), [](const QModelIndex& a, const QModelIndex& b) { return a.row() > b.row(); });
    for (const QModelIndex& idx : rows) core_.removeFromPlaylist(name.toStdString(), static_cast<std::size_t>(idx.row()));
    refreshPlaylistView();
    updateUndoRedo();
}

void MainWindow::queueRemoveSelected() {
    QList<int> rows;
    for (const QModelIndex& idx : queueList_->selectionModel()->selectedRows()) rows.append(idx.row());
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int row : rows) core_.removeFromQueue(static_cast<std::size_t>(row));
    refreshQueue();
    updateUndoRedo();
}

void MainWindow::queueClear() {
    core_.clearQueue();
    refreshQueue();
    updateUndoRedo();
}

void MainWindow::doUndo() {
    if (!core_.undo()) return;
    refreshPlaylistList();
    refreshQueue();
    updateUndoRedo();
}

void MainWindow::doRedo() {
    if (!core_.redo()) return;
    refreshPlaylistList();
    refreshQueue();
    updateUndoRedo();
}

void MainWindow::exportPlaylists() {
    QString file = QFileDialog::getSaveFileName(this, "Export playlists", QDir::homePath() + "/playlists.txt", "Text files (*.txt)");
    if (file.isEmpty()) return;
    if (!core_.savePlaylists(file.toStdString())) QMessageBox::warning(this, "Export playlists", "Could not write the file.");
}

void MainWindow::importPlaylists() {
    QString file = QFileDialog::getOpenFileName(this, "Import playlists", QDir::homePath(), "Text files (*.txt)");
    if (file.isEmpty()) return;
    if (!core_.loadPlaylists(file.toStdString())) {
        QMessageBox::warning(this, "Import playlists", "Could not read the file.");
        return;
    }
    refreshPlaylistList();
    updateUndoRedo();
    statusBar()->showMessage("Playlists imported. Songs that are not in your library were skipped.", 5000);
}

// ======================================================================
// Scanning and saved state
// ======================================================================

QString MainWindow::dataFile(const QString& name) const {
    // One file per music folder, so switching folders never overwrites playlists.
    const QString key = QString::fromLatin1(QCryptographicHash::hash(musicFolder_.toUtf8(), QCryptographicHash::Md5).toHex().left(10));
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/" + name + "_" + key + ".txt";
}

void MainWindow::saveState() {
    if (core_.librarySize() == 0 || musicFolder_.isEmpty()) return;  // never overwrite saved data with nothing
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    core_.savePlaylists(dataFile("playlists").toStdString());
    core_.savePlayCounts(dataFile("playcounts").toStdString());
}

void MainWindow::loadState() {
    core_.loadPlaylists(dataFile("playlists").toStdString());
    core_.loadPlayCounts(dataFile("playcounts").toStdString());
}

void MainWindow::chooseFolder() {
    if (scanner_->isRunning()) return;
    QString dir = QFileDialog::getExistingDirectory(this, "Select your music folder", musicFolder_.isEmpty() ? QDir::homePath() : musicFolder_);
    if (dir.isEmpty()) return;
    saveState();  // for the folder we are leaving
    musicFolder_ = dir;
    QSettings().setValue("musicFolder", dir);
    startScan(dir);
}

void MainWindow::rescan() {
    if (scanner_->isRunning() || musicFolder_.isEmpty()) return;
    saveState();
    startScan(musicFolder_);
}

void MainWindow::startScan(const QString& folder) {
    if (scanner_->isRunning()) return;
    openAction_->setEnabled(false);
    rescanAction_->setEnabled(false);
    progressBar_->setRange(0, 0);
    progressBar_->show();
    statusBar()->showMessage("Scanning " + folder + " ...");
    scanner_->start(folder);
}

void MainWindow::onScanProgress(int done, int total) {
    progressBar_->setRange(0, total);
    progressBar_->setValue(done);
    statusBar()->showMessage(QString("Reading song information: %1 / %2").arg(done).arg(total));
}

void MainWindow::onScanFinished(const QVector<MetadataScanner::Result>& results) {
    player_->stop();
    player_->setSource(QUrl());
    core_.clearLibrary();
    for (const MetadataScanner::Result& r : results)
        core_.addSong(r.title.toStdString(), r.artist.toStdString(), r.album.toStdString(), r.path.toStdString(), r.durationSec);
    loadState();

    openAction_->setEnabled(true);
    rescanAction_->setEnabled(true);
    progressBar_->hide();
    refreshAll();
    statusBar()->showMessage(QString("%1 songs loaded from %2").arg(core_.librarySize()).arg(musicFolder_), 8000);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveState();
    QMainWindow::closeEvent(event);
}
