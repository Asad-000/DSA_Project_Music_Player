#pragma once
// MusicCore: the whole player logic with no GUI and no Qt, so it can be
// tested on its own. The Qt interface only calls this class.
//
// Which data structure is used for what:
//   songs_ / pathIndex_  HashTable          song storage, O(1) lookup, duplicate check
//   Playlist::songs      DoublyLinkedList   playlists
//   queue_               Queue (FIFO)       up-next queue
//   history_             Stack (LIFO)       back button / play history
//   undo_ / redo_        two Stacks         undo and redo
//   trie_                Trie               search with autocomplete
//   titleTree_           BalancedBST (AVL)  library sorted by title
//   mergeSort            algorithms/MergeSort.h      sort by artist / album / duration
//   tree_                GeneralTree        artist -> album -> song browsing
//   heap_                PlayCountHeap      most played list (max-heap)
//   fisherYates          algorithms/FisherYates.h    shuffle
//   buildOrder / nextPosition   algorithms/PlaybackOrder.h   shuffle + repeat order
//   word-start index     algorithms/TextSearch.h     search / autocomplete text handling
#include <cstddef>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "BalancedBST.h"
#include "DoublyLinkedList.h"
#include "FisherYates.h"
#include "MergeSort.h"
#include "PlaybackOrder.h"
#include "TextSearch.h"
#include "GeneralTree.h"
#include "HashTable.h"
#include "PlayCountHeap.h"
#include "Queue.h"
#include "Song.h"
#include "Stack.h"
#include "Trie.h"

enum class SortKey { Title, Artist, Album, Duration };

class MusicCore {
public:
    MusicCore();

    // ---- Library -------------------------------------------------------
    // Returns the new song id, or -1 if a song with this path already exists.
    int addSong(const std::string& title, const std::string& artist, const std::string& album,
                const std::string& path, int durationSec);
    // Removes everything: songs, playlists, queue, history, undo/redo, playback.
    void clearLibrary();
    const Song* song(int id) const;
    std::size_t librarySize() const { return songs_.size(); }

    std::vector<int> sortedIds(SortKey key, bool ascending) const;
    // All songs whose title or artist (or any word of them) starts with prefix.
    std::vector<int> search(const std::string& prefix, SortKey key = SortKey::Title, bool ascending = true) const;
    // Distinct title / artist strings for autocomplete.
    std::vector<std::string> suggestions(const std::string& prefix, std::size_t maxCount) const;
    GeneralTree& libraryTree();  // sorted lazily

    // ---- Playlists (each change can be undone) ---------------------------
    bool createPlaylist(const std::string& name);
    bool deletePlaylist(const std::string& name);
    bool renamePlaylist(const std::string& oldName, const std::string& newName);
    std::vector<std::string> playlistNames() const;
    std::vector<int> playlistSongs(const std::string& name) const;
    bool addToPlaylist(const std::string& name, int songId);  // false if already inside
    bool removeFromPlaylist(const std::string& name, std::size_t index);
    bool moveInPlaylist(const std::string& name, std::size_t from, std::size_t to);

    // ---- Up-next queue ---------------------------------------------------
    void enqueue(int songId);
    bool removeFromQueue(std::size_t index);
    void clearQueue();
    std::vector<int> queueSongs() const { return queue_.toVector(); }

    // ---- Undo / redo -----------------------------------------------------
    bool undo();
    bool redo();
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::string undoLabel() const { return undo_.empty() ? "" : undo_.top().label; }
    std::string redoLabel() const { return redo_.empty() ? "" : redo_.top().label; }

    // ---- Playback order (the GUI plays the returned id) -------------------
    // Start playing `songId`; `context` is the list it was chosen from (a
    // playlist, the library view...). Returns songId, or -1 if unknown.
    int playSong(int songId, const std::vector<int>& context);
    // Queue first, then the context (shuffled / repeated as configured).
    // Returns the song to play, or -1 when playback reaches the end.
    int next();
    // Pops the history stack. Returns -1 if there is no history.
    int previous();
    int currentId() const { return current_; }
    void setShuffle(bool on);
    bool shuffle() const { return shuffle_; }
    void setRepeat(RepeatMode m) { repeat_ = m; }
    RepeatMode repeat() const { return repeat_; }
    std::vector<int> historySongs() const { return history_.toVector(); }  // newest first

    // ---- Most played -------------------------------------------------------
    std::vector<std::pair<int, int>> mostPlayed(std::size_t n) const;  // (id, plays)

    // ---- Files -------------------------------------------------------------
    bool savePlaylists(const std::string& file) const;
    bool loadPlaylists(const std::string& file);  // adds to existing playlists
    bool savePlayCounts(const std::string& file) const;
    bool loadPlayCounts(const std::string& file);

private:
    struct Playlist {
        std::string name;
        DoublyLinkedList<int> songs;
    };

    struct TitleKey {
        std::string key;  // lower-case title
        int id;
    };
    struct TitleKeyLess {
        bool operator()(const TitleKey& a, const TitleKey& b) const {
            if (a.key != b.key) return a.key < b.key;
            return a.id < b.id;
        }
    };

    struct Action {
        enum Kind { PlaylistContent, QueueContent, PlaylistCreate, PlaylistDelete, PlaylistRename };
        Kind kind = PlaylistContent;
        std::string label;
        std::string name;     // playlist name (old name for rename)
        std::string newName;  // rename only
        std::size_t index = 0;  // position of the playlist (create / delete)
        std::vector<int> before, after;
    };

    // helpers
    Playlist* findPlaylist(const std::string& name) const;
    std::size_t playlistIndex(const std::string& name) const;
    std::string uniquePlaylistName(const std::string& base) const;
    static std::vector<int> contentsOf(const Playlist& p) { return p.songs.toVector(); }
    static void setContents(Playlist& p, const std::vector<int>& ids);
    void setQueue(const std::vector<int>& ids);
    void insertPlaylistAt(std::size_t index, const std::string& name, const std::vector<int>& ids);
    void erasePlaylist(const std::string& name);
    void record(const Action& a);
    void apply(const Action& a, bool undoing);

    bool lessBy(SortKey key, int a, int b) const;
    void sortIds(std::vector<int>& ids, SortKey key, bool ascending) const;
    void indexText(const std::string& text, int id);

    void startPlaying(int id, bool pushHistory);
    void rebuildOrder(int anchorId);

    // library
    HashTable<int, Song> songs_;
    HashTable<std::string, int> pathIndex_;
    Trie trie_;
    BalancedBST<TitleKey, TitleKeyLess> titleTree_;
    GeneralTree tree_;
    bool treeDirty_ = false;
    PlayCountHeap heap_;
    int nextId_ = 1;

    std::vector<std::unique_ptr<Playlist>> playlists_;
    Queue<int> queue_;
    Stack<int> history_;
    Stack<Action> undo_;
    Stack<Action> redo_;

    // playback
    int current_ = -1;
    std::vector<int> baseOrder_;  // context in its original order
    std::vector<int> order_;      // baseOrder_, or a Fisher-Yates shuffle of it
    std::ptrdiff_t pos_ = -1;     // index of the current song in order_ (-1: not in it)
    bool shuffle_ = false;
    RepeatMode repeat_ = RepeatMode::Off;
    std::mt19937 rng_;
};
