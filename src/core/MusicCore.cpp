#include "MusicCore.h"
#include <algorithm>
#include <cctype>
#include <fstream>

namespace {

std::string stripCR(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

}  // namespace

MusicCore::MusicCore() : rng_(std::random_device{}()) {}

// ===================== Library =====================

void MusicCore::indexText(const std::string& text, int id) {
    // Word-start indexing (see algorithms/TextSearch.h): "endless love" is
    // stored as "endless love" and "love", so typing "love" finds the song.
    textsearch::forEachWordSuffix(textsearch::toLowerAscii(text), [&](const std::string& suffix) { trie_.insert(suffix, id); });
}

int MusicCore::addSong(const std::string& title, const std::string& artist, const std::string& album,
                       const std::string& path, int durationSec) {
    if (pathIndex_.contains(path)) return -1;  // duplicate check, O(1)
    Song s;
    s.id = nextId_++;
    s.title = title.empty() ? "Unknown Title" : title;
    s.artist = artist.empty() ? "Unknown Artist" : artist;
    s.album = album.empty() ? "Unknown Album" : album;
    s.path = path;
    s.durationSec = durationSec < 0 ? 0 : durationSec;
    songs_.put(s.id, s);
    pathIndex_.put(path, s.id);
    indexText(s.title, s.id);
    indexText(s.artist, s.id);
    titleTree_.insert({textsearch::toLowerAscii(s.title), s.id});
    GeneralTree::Node* artistNode = tree_.findOrAddChild(tree_.root(), s.artist);
    GeneralTree::Node* albumNode = tree_.findOrAddChild(artistNode, s.album);
    tree_.addLeaf(albumNode, s.title, s.id);
    treeDirty_ = true;
    return s.id;
}

void MusicCore::clearLibrary() {
    songs_.clear();
    pathIndex_.clear();
    trie_.clear();
    titleTree_.clear();
    tree_.clear();
    treeDirty_ = false;
    heap_.clear();
    playlists_.clear();
    queue_.clear();
    history_.clear();
    undo_.clear();
    redo_.clear();
    current_ = -1;
    baseOrder_.clear();
    order_.clear();
    pos_ = -1;
    nextId_ = 1;
}

const Song* MusicCore::song(int id) const { return songs_.find(id); }

bool MusicCore::lessBy(SortKey key, int a, int b) const {
    const Song* x = song(a);
    const Song* y = song(b);
    switch (key) {
        case SortKey::Artist: {
            std::string ka = textsearch::toLowerAscii(x->artist), kb = textsearch::toLowerAscii(y->artist);
            if (ka != kb) return ka < kb;
            break;
        }
        case SortKey::Album: {
            std::string ka = textsearch::toLowerAscii(x->album), kb = textsearch::toLowerAscii(y->album);
            if (ka != kb) return ka < kb;
            break;
        }
        case SortKey::Duration:
            if (x->durationSec != y->durationSec) return x->durationSec < y->durationSec;
            break;
        case SortKey::Title:
            break;
    }
    std::string ta = textsearch::toLowerAscii(x->title), tb = textsearch::toLowerAscii(y->title);
    if (ta != tb) return ta < tb;
    return a < b;
}

void MusicCore::sortIds(std::vector<int>& ids, SortKey key, bool ascending) const {
    mergeSort(ids, [&](int a, int b) { return ascending ? lessBy(key, a, b) : lessBy(key, b, a); });
}

std::vector<int> MusicCore::sortedIds(SortKey key, bool ascending) const {
    std::vector<int> ids;
    if (key == SortKey::Title) {
        // The balanced BST already holds the titles in order.
        for (const TitleKey& k : titleTree_.toVector()) ids.push_back(k.id);
        if (!ascending) std::reverse(ids.begin(), ids.end());
        return ids;
    }
    ids.reserve(songs_.size());
    songs_.forEach([&](const int& id, const Song&) { ids.push_back(id); });
    sortIds(ids, key, ascending);
    return ids;
}

std::vector<int> MusicCore::search(const std::string& prefix, SortKey key, bool ascending) const {
    std::vector<int> ids = trie_.withPrefix(textsearch::trimLeadingSpaces(prefix));
    sortIds(ids, key, ascending);
    return ids;
}

std::vector<std::string> MusicCore::suggestions(const std::string& prefix, std::size_t maxCount) const {
    std::string p = textsearch::toLowerAscii(textsearch::trimLeadingSpaces(prefix));
    std::vector<std::string> out;
    if (p.empty()) return out;
    HashTable<std::string, bool> seen;
    auto add = [&](const std::string& text) {
        std::string k = textsearch::toLowerAscii(text);
        if (out.size() < maxCount && textsearch::anyWordStartsWith(text, p) && seen.put(k, true)) out.push_back(text);
    };
    for (int id : search(p, SortKey::Title, true)) {
        const Song* s = song(id);
        add(s->title);
        add(s->artist);
        if (out.size() >= maxCount) break;
    }
    return out;
}

GeneralTree& MusicCore::libraryTree() {
    if (treeDirty_) {
        tree_.sortChildren();
        treeDirty_ = false;
    }
    return tree_;
}

// ===================== Playlists =====================

MusicCore::Playlist* MusicCore::findPlaylist(const std::string& name) const {
    for (const auto& p : playlists_)
        if (p->name == name) return p.get();
    return nullptr;
}

std::size_t MusicCore::playlistIndex(const std::string& name) const {
    for (std::size_t i = 0; i < playlists_.size(); ++i)
        if (playlists_[i]->name == name) return i;
    return playlists_.size();
}

std::string MusicCore::uniquePlaylistName(const std::string& base) const {
    if (!findPlaylist(base)) return base;
    for (int i = 2;; ++i) {
        std::string candidate = base + " (" + std::to_string(i) + ")";
        if (!findPlaylist(candidate)) return candidate;
    }
}

void MusicCore::setContents(Playlist& p, const std::vector<int>& ids) {
    p.songs.clear();
    for (int id : ids) p.songs.pushBack(id);
}

void MusicCore::setQueue(const std::vector<int>& ids) {
    queue_.clear();
    for (int id : ids) queue_.enqueue(id);
}

void MusicCore::insertPlaylistAt(std::size_t index, const std::string& name, const std::vector<int>& ids) {
    auto p = std::make_unique<Playlist>();
    p->name = name;
    setContents(*p, ids);
    if (index > playlists_.size()) index = playlists_.size();
    playlists_.insert(playlists_.begin() + static_cast<std::ptrdiff_t>(index), std::move(p));
}

void MusicCore::erasePlaylist(const std::string& name) {
    std::size_t i = playlistIndex(name);
    if (i < playlists_.size()) playlists_.erase(playlists_.begin() + static_cast<std::ptrdiff_t>(i));
}

void MusicCore::record(const Action& a) {
    undo_.push(a);
    redo_.clear();  // a new change invalidates everything that could be redone
}

void MusicCore::apply(const Action& a, bool undoing) {
    switch (a.kind) {
        case Action::PlaylistContent:
            if (Playlist* p = findPlaylist(a.name)) setContents(*p, undoing ? a.before : a.after);
            break;
        case Action::QueueContent:
            setQueue(undoing ? a.before : a.after);
            break;
        case Action::PlaylistCreate:
            if (undoing) erasePlaylist(a.name);
            else insertPlaylistAt(a.index, a.name, {});
            break;
        case Action::PlaylistDelete:
            if (undoing) insertPlaylistAt(a.index, a.name, a.before);
            else erasePlaylist(a.name);
            break;
        case Action::PlaylistRename:
            if (Playlist* p = findPlaylist(undoing ? a.newName : a.name)) p->name = undoing ? a.name : a.newName;
            break;
    }
}

bool MusicCore::undo() {
    if (undo_.empty()) return false;
    Action a = undo_.pop();
    apply(a, true);
    redo_.push(a);
    return true;
}

bool MusicCore::redo() {
    if (redo_.empty()) return false;
    Action a = redo_.pop();
    apply(a, false);
    undo_.push(a);
    return true;
}

bool MusicCore::createPlaylist(const std::string& name) {
    if (name.empty() || findPlaylist(name)) return false;
    insertPlaylistAt(playlists_.size(), name, {});
    Action a;
    a.kind = Action::PlaylistCreate;
    a.label = "Create playlist";
    a.name = name;
    a.index = playlists_.size() - 1;
    record(a);
    return true;
}

bool MusicCore::deletePlaylist(const std::string& name) {
    Playlist* p = findPlaylist(name);
    if (!p) return false;
    Action a;
    a.kind = Action::PlaylistDelete;
    a.label = "Delete playlist";
    a.name = name;
    a.index = playlistIndex(name);
    a.before = contentsOf(*p);
    erasePlaylist(name);
    record(a);
    return true;
}

bool MusicCore::renamePlaylist(const std::string& oldName, const std::string& newName) {
    Playlist* p = findPlaylist(oldName);
    if (!p || newName.empty() || newName == oldName || findPlaylist(newName)) return false;
    p->name = newName;
    Action a;
    a.kind = Action::PlaylistRename;
    a.label = "Rename playlist";
    a.name = oldName;
    a.newName = newName;
    record(a);
    return true;
}

std::vector<std::string> MusicCore::playlistNames() const {
    std::vector<std::string> out;
    for (const auto& p : playlists_) out.push_back(p->name);
    return out;
}

std::vector<int> MusicCore::playlistSongs(const std::string& name) const {
    Playlist* p = findPlaylist(name);
    return p ? contentsOf(*p) : std::vector<int>{};
}

bool MusicCore::addToPlaylist(const std::string& name, int songId) {
    Playlist* p = findPlaylist(name);
    if (!p || !song(songId) || p->songs.find(songId)) return false;
    Action a;
    a.kind = Action::PlaylistContent;
    a.label = "Add to playlist";
    a.name = name;
    a.before = contentsOf(*p);
    p->songs.pushBack(songId);
    a.after = contentsOf(*p);
    record(a);
    return true;
}

bool MusicCore::removeFromPlaylist(const std::string& name, std::size_t index) {
    Playlist* p = findPlaylist(name);
    if (!p) return false;
    DoublyLinkedList<int>::Node* n = p->songs.nodeAt(index);
    if (!n) return false;
    Action a;
    a.kind = Action::PlaylistContent;
    a.label = "Remove from playlist";
    a.name = name;
    a.before = contentsOf(*p);
    p->songs.remove(n);  // O(1) once the node is known
    a.after = contentsOf(*p);
    record(a);
    return true;
}

bool MusicCore::moveInPlaylist(const std::string& name, std::size_t from, std::size_t to) {
    Playlist* p = findPlaylist(name);
    if (!p || from == to || from >= p->songs.size() || to >= p->songs.size()) return false;
    Action a;
    a.kind = Action::PlaylistContent;
    a.label = "Move in playlist";
    a.name = name;
    a.before = contentsOf(*p);
    DoublyLinkedList<int>::Node* node = p->songs.nodeAt(from);
    DoublyLinkedList<int>::Node* target = p->songs.nodeAt(to);
    if (to > from) p->songs.moveAfter(node, target);
    else p->songs.moveBefore(node, target);
    a.after = contentsOf(*p);
    record(a);
    return true;
}

// ===================== Queue =====================

void MusicCore::enqueue(int songId) {
    if (!song(songId)) return;
    Action a;
    a.kind = Action::QueueContent;
    a.label = "Add to queue";
    a.before = queue_.toVector();
    queue_.enqueue(songId);
    a.after = queue_.toVector();
    record(a);
}

bool MusicCore::removeFromQueue(std::size_t index) {
    if (index >= queue_.size()) return false;
    Action a;
    a.kind = Action::QueueContent;
    a.label = "Remove from queue";
    a.before = queue_.toVector();
    queue_.removeAt(index);
    a.after = queue_.toVector();
    record(a);
    return true;
}

void MusicCore::clearQueue() {
    if (queue_.empty()) return;
    Action a;
    a.kind = Action::QueueContent;
    a.label = "Clear queue";
    a.before = queue_.toVector();
    queue_.clear();
    record(a);
}

// ===================== Playback order =====================

void MusicCore::startPlaying(int id, bool pushHistory) {
    if (pushHistory && current_ >= 0) history_.push(current_);
    current_ = id;
    if (Song* s = songs_.find(id)) {
        ++s->playCount;
        heap_.setCount(id, s->playCount);
    }
}

void MusicCore::rebuildOrder(int anchorId) { pos_ = playback::buildOrder(baseOrder_, order_, anchorId, shuffle_, rng_); }

int MusicCore::playSong(int songId, const std::vector<int>& context) {
    if (!song(songId)) return -1;
    if (std::find(context.begin(), context.end(), songId) != context.end()) baseOrder_ = context;
    else baseOrder_ = {songId};
    rebuildOrder(songId);
    startPlaying(songId, true);
    return songId;
}

int MusicCore::next() {
    if (!queue_.empty()) {
        int id = queue_.dequeue();
        startPlaying(id, true);
        return id;
    }
    if (current_ < 0) return -1;
    if (repeat_ == RepeatMode::One) {
        startPlaying(current_, false);
        return current_;
    }
    std::ptrdiff_t np = playback::nextPosition(order_, pos_, current_, shuffle_, repeat_, rng_);
    if (np < 0) return -1;  // end of the list
    pos_ = np;
    int id = order_[static_cast<std::size_t>(pos_)];
    startPlaying(id, true);
    return id;
}

int MusicCore::previous() {
    if (history_.empty()) return -1;
    int id = history_.pop();
    startPlaying(id, false);  // do not push the song we are leaving
    auto it = std::find(order_.begin(), order_.end(), id);
    if (it != order_.end()) pos_ = it - order_.begin();
    return id;
}

void MusicCore::setShuffle(bool on) {
    if (shuffle_ == on) return;
    shuffle_ = on;
    if (!baseOrder_.empty()) rebuildOrder(current_);
}

std::vector<std::pair<int, int>> MusicCore::mostPlayed(std::size_t n) const { return heap_.top(n); }

// ===================== Files =====================

bool MusicCore::savePlaylists(const std::string& file) const {
    std::ofstream out(file, std::ios::trunc);
    if (!out) return false;
    for (const auto& p : playlists_) {
        out << "#PLAYLIST\t" << p->name << '\n';
        for (int id : p->songs.toVector())
            if (const Song* s = song(id)) out << s->path << '\n';
    }
    return static_cast<bool>(out);
}

bool MusicCore::loadPlaylists(const std::string& file) {
    std::ifstream in(file);
    if (!in) return false;
    const std::string header = "#PLAYLIST\t";
    std::string line;
    std::string name;
    std::vector<int> ids;
    bool open = false;
    auto flush = [&]() {
        if (open) insertPlaylistAt(playlists_.size(), uniquePlaylistName(name), ids);
        ids.clear();
        open = false;
    };
    while (std::getline(in, line)) {
        line = stripCR(line);
        if (line.compare(0, header.size(), header) == 0) {
            flush();
            name = line.substr(header.size());
            if (name.empty()) name = "Playlist";
            open = true;
        } else if (open && !line.empty()) {
            const int* id = pathIndex_.find(line);
            if (id && std::find(ids.begin(), ids.end(), *id) == ids.end()) ids.push_back(*id);
        }
    }
    flush();
    undo_.clear();  // loaded data is not part of the undo history
    redo_.clear();
    return true;
}

bool MusicCore::savePlayCounts(const std::string& file) const {
    std::ofstream out(file, std::ios::trunc);
    if (!out) return false;
    songs_.forEach([&](const int&, const Song& s) {
        if (s.playCount > 0) out << s.playCount << '\t' << s.path << '\n';
    });
    return static_cast<bool>(out);
}

bool MusicCore::loadPlayCounts(const std::string& file) {
    std::ifstream in(file);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        line = stripCR(line);
        std::size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        int count = 0;
        try {
            count = std::stoi(line.substr(0, tab));
        } catch (...) {
            continue;
        }
        const int* id = pathIndex_.find(line.substr(tab + 1));
        if (!id || count <= 0) continue;
        if (Song* s = songs_.find(*id)) {
            s->playCount = count;
            heap_.setCount(*id, count);
        }
    }
    return true;
}
