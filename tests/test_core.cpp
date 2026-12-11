// Self-contained tests for the data structures and MusicCore (no Qt needed).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>
#include <string>

#include "FisherYates.h"
#include "MergeSort.h"
#include "PlaybackOrder.h"
#include "TextSearch.h"
#include "BalancedBST.h"
#include "DoublyLinkedList.h"
#include "GeneralTree.h"
#include "HashTable.h"
#include "MusicCore.h"
#include "PlayCountHeap.h"
#include "Queue.h"
#include "Stack.h"
#include "Trie.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                                    \
do {                                                                               \
        ++g_checks;                                                                    \
        if (!(cond)) {                                                                 \
            ++g_fail;                                                                  \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond << "\n"; \
    }                                                                              \
} while (0)

    using IntVec = std::vector<int>;

static void testHashTable() {
    HashTable<std::string, int> h;
    CHECK(h.put("a", 1));
    CHECK(!h.put("a", 2));
    CHECK(*h.find("a") == 2);
    int* p = h.find("a");
    for (int i = 0; i < 5000; ++i) h.put("k" + std::to_string(i), i);  // forces rehashes
    CHECK(h.find("a") == p);  // pointers stay valid across rehash
    CHECK(h.size() == 5001);
    CHECK(*h.find("k4999") == 4999);
    CHECK(h.remove("k10") && !h.contains("k10") && !h.remove("k10"));
    std::size_t visited = 0;
    h.forEach([&](const std::string&, const int&) { ++visited; });
    CHECK(visited == h.size());
    h.clear();
    CHECK(h.empty());
}

static void testList() {
    DoublyLinkedList<int> l;
    for (int i = 1; i <= 5; ++i) l.pushBack(i);
    CHECK((l.toVector() == IntVec{1, 2, 3, 4, 5}));
    l.pushFront(0);
    auto* n3 = l.find(3);
    l.insertAfter(n3, 99);
    l.insertBefore(n3, 77);
    CHECK((l.toVector() == IntVec{0, 1, 2, 77, 3, 99, 4, 5}));
    l.remove(l.find(77));
    l.remove(l.head());
    l.remove(l.tail());
    CHECK((l.toVector() == IntVec{1, 2, 3, 99, 4}));
    l.moveBefore(l.find(4), l.find(1));
    CHECK((l.toVector() == IntVec{4, 1, 2, 3, 99}));
    l.moveAfter(l.find(4), l.tail());
    CHECK((l.toVector() == IntVec{1, 2, 3, 99, 4}));
    CHECK(l.nodeAt(0)->data == 1 && l.nodeAt(4)->data == 4 && l.nodeAt(2)->data == 3 && !l.nodeAt(5));

    // backward links are consistent
    std::vector<int> back;
    auto* bn = l.tail();
    for (std::size_t i = 0; i < l.size(); ++i, bn = bn->prev) back.push_back(bn->data);
    CHECK((back == IntVec{4, 99, 3, 2, 1}));
    CHECK(l.size() == 5);

    // circular links
    CHECK(l.tail()->next == l.head() && l.head()->prev == l.tail());
    DoublyLinkedList<int> one;
    auto* only = one.pushBack(7);
    CHECK(only->next == only && only->prev == only && one.head() == one.tail());
    one.moveBefore(only, nullptr);
    CHECK(one.size() == 1 && only->next == only);
    one.remove(only);
    CHECK(one.empty() && !one.head() && !one.tail());

    DoublyLinkedList<int> c;
    for (int i = 1; i <= 4; ++i) c.pushBack(i);
    c.insertAfter(c.tail(), 5);
    c.insertBefore(c.head(), 0);
    CHECK((c.toVector() == IntVec{0, 1, 2, 3, 4, 5}));
    CHECK(c.head()->data == 0 && c.tail()->data == 5 && c.tail()->next == c.head() && c.head()->prev == c.tail());
    c.moveBefore(c.find(3), c.head());
    CHECK(c.head()->data == 3 && c.head()->prev == c.tail());
    c.moveAfter(c.find(3), c.tail());
    CHECK(c.tail()->data == 3 && c.tail()->next == c.head());
    CHECK((c.toVector() == IntVec{0, 1, 2, 4, 5, 3}));
}

static void testStackQueue() {
    Stack<int> s;
    s.push(1); s.push(2); s.push(3);
    CHECK(s.top() == 3 && s.pop() == 3 && s.pop() == 2 && s.size() == 1);
    s.pop();
    bool threw = false;
    try { s.pop(); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);

    Queue<int> q;
    q.enqueue(1); q.enqueue(2); q.enqueue(3); q.enqueue(4);
    CHECK(q.dequeue() == 1);
    CHECK(q.removeAt(1));  // removes 3
    CHECK((q.toVector() == IntVec{2, 4}));
    CHECK(q.removeAt(1));  // removes the tail (4)
    q.enqueue(9);          // tail pointer must still be valid
    CHECK((q.toVector() == IntVec{2, 9}));
    CHECK(!q.removeAt(5));
    q.clear();
    CHECK(q.empty());
}

static void testTrie() {
    Trie t;
    t.insert("Hello", 1);
    t.insert("help", 2);
    t.insert("world", 3);
    t.insert("hello", 1);  // same id twice -> still unique
    CHECK((t.withPrefix("hel") == IntVec{1, 2}));
    CHECK((t.withPrefix("HELLO") == IntVec{1}));
    CHECK(t.withPrefix("x").empty());
    CHECK(t.withPrefix("").size() == 3);
}

struct IntLess { bool operator()(int a, int b) const { return a < b; } };

static void testBSTAndSort() {
    BalancedBST<int, IntLess> bst;
    for (int i = 0; i < 100000; ++i) bst.insert(i);  // worst case for an unbalanced BST
    CHECK(bst.size() == 100000);
    CHECK(bst.height() <= 20);  // ~1.44*log2(n) at worst
    auto v = bst.toVector();
    CHECK(std::is_sorted(v.begin(), v.end()));

    std::mt19937 rng(1);
    BalancedBST<int, IntLess> b2;
    IntVec data;
    for (int i = 0; i < 1000; ++i) { data.push_back(static_cast<int>(rng() % 100)); b2.insert(data.back()); }
    auto sorted = data;
    std::sort(sorted.begin(), sorted.end());
    CHECK(b2.toVector() == sorted);

    IntVec m = data;
    mergeSort(m, [](int a, int b) { return a < b; });
    CHECK(m == sorted);

    // stability
    std::vector<std::pair<int, int>> pairs{{2, 0}, {1, 1}, {2, 2}, {1, 3}};
    mergeSort(pairs, [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
    CHECK((pairs == std::vector<std::pair<int, int>>{{1, 1}, {1, 3}, {2, 0}, {2, 2}}));
}

static void testShuffle() {
    std::mt19937 rng(7);
    IntVec a;
    for (int i = 0; i < 50; ++i) a.push_back(i);
    IntVec b = a;
    fisherYates(b, rng);
    IntVec sorted = b;
    std::sort(sorted.begin(), sorted.end());
    CHECK(sorted == a);  // permutation: nothing lost, nothing repeated
    CHECK(b != a);
    // rough uniformity: each of 3 elements lands first about 1/3 of the time
    int first[3] = {0, 0, 0};
    for (int i = 0; i < 30000; ++i) {
        IntVec x{0, 1, 2};
        fisherYates(x, rng);
        ++first[x[0]];
    }
    for (int c : first) CHECK(c > 9000 && c < 11000);
}

static void testHeap() {
    PlayCountHeap h;
    h.increment(1); h.increment(2); h.increment(2); h.increment(3); h.increment(3); h.increment(3);
    auto top = h.top(10);
    CHECK(top.size() == 3);
    CHECK((top[0] == std::make_pair(3, 3) && top[1] == std::make_pair(2, 2) && top[2] == std::make_pair(1, 1)));
    for (int i = 0; i < 5; ++i) h.increment(1);  // song 1 overtakes everyone
    CHECK(h.top(1)[0] == std::make_pair(1, 6));
    CHECK(h.count(2) == 2 && h.count(42) == 0);
    // random stress against a simple map
    std::mt19937 rng(3);
    PlayCountHeap g;
    int counts[50] = {0};
    for (int i = 0; i < 5000; ++i) { int id = static_cast<int>(rng() % 50); g.increment(id); ++counts[id]; }
    auto all = g.top(100);
    bool ok = true;
    for (std::size_t i = 0; i < all.size(); ++i) {
        ok = ok && counts[all[i].first] == all[i].second;
        if (i) ok = ok && all[i - 1].second >= all[i].second;
    }
    CHECK(ok);
}

static void testTextSearchAndOrder() {
    using namespace textsearch;
    CHECK(toLowerAscii("AbC Z") == "abc z");
    CHECK(trimLeadingSpaces("  x y") == "x y");
    std::vector<std::string> suf;
    forEachWordSuffix("love in vain", [&](const std::string& s) { suf.push_back(s); });
    CHECK((suf == std::vector<std::string>{"love in vain", "in vain", "vain"}));
    CHECK(anyWordStartsWith("Endless Love", "lo") && anyWordStartsWith("Endless Love", "end"));
    CHECK(!anyWordStartsWith("Endless Love", "ess") && !anyWordStartsWith("Endless Love", "x"));

    std::mt19937 rng(5);
    IntVec base{10, 20, 30, 40}, order;
    CHECK(playback::buildOrder(base, order, 30, false, rng) == 2 && order == base);
    CHECK(playback::buildOrder(base, order, 30, true, rng) == 0 && order[0] == 30 && order.size() == 4);
    CHECK(playback::buildOrder(base, order, 99, false, rng) == -1);
    order = base;
    CHECK(playback::nextPosition(order, 1, 20, false, RepeatMode::Off, rng) == 2);
    CHECK(playback::nextPosition(order, 3, 40, false, RepeatMode::Off, rng) == -1);
    CHECK(playback::nextPosition(order, 3, 40, false, RepeatMode::All, rng) == 0);
    CHECK(playback::nextPosition(order, 3, 40, true, RepeatMode::All, rng) == 0 && order[0] != 40);
    IntVec empty;
    CHECK(playback::nextPosition(empty, -1, -1, false, RepeatMode::All, rng) == -1);
}

static void testTree() {
    GeneralTree t;
    auto* a = t.findOrAddChild(t.root(), "Zed");
    auto* b = t.findOrAddChild(t.root(), "abba");
    CHECK(t.findOrAddChild(t.root(), "Zed") == a);
    auto* al = t.findOrAddChild(a, "Album");
    t.addLeaf(al, "song2", 2);
    t.addLeaf(al, "Song1", 1);
    (void)b;
    t.sortChildren();
    CHECK(t.root()->children[0]->label == "abba");
    CHECK(al->children[0]->songId == 1);
}

static void fill(MusicCore& c) {
    c.addSong("Endless Love", "Diana Ross", "Endless Love", "/m/a.mp3", 240);
    c.addSong("Love in Vain", "The Rolling Stones", "Let It Bleed", "/m/b.mp3", 260);
    c.addSong("Bohemian Rhapsody", "Queen", "A Night at the Opera", "/m/c.mp3", 355);
    c.addSong("Another One Bites the Dust", "Queen", "The Game", "/m/d.mp3", 215);
    c.addSong("Yesterday", "The Beatles", "Help!", "/m/e.mp3", 125);
    c.addSong("alpha", "Queen", "The Game", "/m/f.mp3", 100);
}

static void testLibrary() {
    MusicCore c;
    fill(c);
    CHECK(c.librarySize() == 6);
    CHECK(c.addSong("Dup", "x", "y", "/m/a.mp3", 1) == -1);  // duplicate path
    CHECK(c.librarySize() == 6);

    // sorted by title (BST) is case-insensitive
    auto byTitle = c.sortedIds(SortKey::Title, true);
    std::vector<std::string> titles;
    for (int id : byTitle) titles.push_back(c.song(id)->title);
    CHECK((titles == std::vector<std::string>{"alpha", "Another One Bites the Dust", "Bohemian Rhapsody", "Endless Love",
                                              "Love in Vain", "Yesterday"}));
    auto desc = c.sortedIds(SortKey::Title, false);
    CHECK(desc.front() == byTitle.back());

    auto byDur = c.sortedIds(SortKey::Duration, true);
    CHECK(c.song(byDur.front())->durationSec == 100 && c.song(byDur.back())->durationSec == 355);
    auto byArtist = c.sortedIds(SortKey::Artist, true);
    CHECK(c.song(byArtist.front())->artist == "Diana Ross");

    // search: title prefix, artist prefix, word inside the title
    CHECK(c.search("bohem").size() == 1);
    CHECK(c.search("QUEEN").size() == 3);
    auto love = c.search("love");  // "Endless Love" (2nd word) and "Love in Vain"
    CHECK(love.size() == 2);
    CHECK(c.search("love in").size() == 1);
    CHECK(c.search("  the ").size() >= 2);
    CHECK(c.search("zzz").empty());
    auto sug = c.suggestions("que", 10);
    CHECK(sug.size() == 1 && sug[0] == "Queen");  // deduplicated
    auto sug2 = c.suggestions("lo", 10);
    CHECK(sug2.size() == 2);

    // artist -> album -> song tree
    auto& tree = c.libraryTree();
    CHECK(tree.root()->children.size() == 4);
    CHECK(tree.root()->children[0]->label == "Diana Ross");
}

static void testPlaylistsAndUndo() {
    MusicCore c;
    fill(c);
    CHECK(c.createPlaylist("Rock"));
    CHECK(!c.createPlaylist("Rock") && !c.createPlaylist(""));
    for (int id = 1; id <= 4; ++id) CHECK(c.addToPlaylist("Rock", id));
    CHECK(!c.addToPlaylist("Rock", 1));  // already inside
    CHECK((c.playlistSongs("Rock") == IntVec{1, 2, 3, 4}));
    CHECK(c.moveInPlaylist("Rock", 0, 2));
    CHECK((c.playlistSongs("Rock") == IntVec{2, 3, 1, 4}));
    CHECK(c.moveInPlaylist("Rock", 3, 1));
    CHECK((c.playlistSongs("Rock") == IntVec{2, 4, 3, 1}));
    CHECK(c.removeFromPlaylist("Rock", 1));
    CHECK((c.playlistSongs("Rock") == IntVec{2, 3, 1}));

    // undo the wrong removal, redo it again
    CHECK(c.canUndo() && c.undoLabel() == "Remove from playlist");
    CHECK(c.undo());
    CHECK((c.playlistSongs("Rock") == IntVec{2, 4, 3, 1}));
    CHECK(c.canRedo());
    CHECK(c.redo());
    CHECK((c.playlistSongs("Rock") == IntVec{2, 3, 1}));
    CHECK(c.undo());
    // a new change clears redo
    CHECK(c.addToPlaylist("Rock", 5));
    CHECK(!c.canRedo());

    // rename + delete + undo of both
    CHECK(c.renamePlaylist("Rock", "Classics"));
    CHECK(c.playlistNames() == std::vector<std::string>{"Classics"});
    CHECK(c.createPlaylist("Second"));
    CHECK(c.deletePlaylist("Classics"));
    CHECK((c.playlistNames() == std::vector<std::string>{"Second"}));
    CHECK(c.undo());  // restores Classics at index 0 with its songs
    CHECK((c.playlistNames() == std::vector<std::string>{"Classics", "Second"}));
    CHECK((c.playlistSongs("Classics") == IntVec{2, 4, 3, 1, 5}));
    CHECK(c.undo());  // create Second
    CHECK(c.undo());  // rename
    CHECK(c.playlistNames() == std::vector<std::string>{"Rock"});
    CHECK(c.redo());
    CHECK(c.playlistNames() == std::vector<std::string>{"Classics"});

    // queue edits can be undone too
    c.enqueue(1); c.enqueue(2);
    CHECK((c.queueSongs() == IntVec{1, 2}));
    c.removeFromQueue(0);
    CHECK((c.queueSongs() == IntVec{2}));
    CHECK(c.undo());
    CHECK((c.queueSongs() == IntVec{1, 2}));
    c.clearQueue();
    CHECK(c.queueSongs().empty());
    CHECK(c.undo());
    CHECK((c.queueSongs() == IntVec{1, 2}));
}

static void testPlayback() {
    MusicCore c;
    fill(c);
    IntVec ctx{1, 2, 3, 4};

    // sequential, repeat off
    CHECK(c.playSong(2, ctx) == 2);
    CHECK(c.next() == 3);
    CHECK(c.next() == 4);
    CHECK(c.next() == -1);  // end of list
    // back button: most recent first
    CHECK(c.previous() == 3);
    CHECK(c.previous() == 2);
    CHECK(c.previous() == -1);
    CHECK(c.currentId() == 2);

    // queue is FIFO and has priority over the context
    c.playSong(1, ctx);
    c.enqueue(6);
    c.enqueue(5);
    CHECK(c.next() == 6);
    CHECK(c.next() == 5);
    CHECK(c.next() == 2);  // continues the context where it was
    CHECK(c.queueSongs().empty());

    // repeat one / all
    c.setRepeat(RepeatMode::One);
    CHECK(c.next() == 2 && c.next() == 2);
    c.setRepeat(RepeatMode::All);
    c.playSong(4, ctx);
    CHECK(c.next() == 1);  // wraps
    c.setRepeat(RepeatMode::Off);

    // shuffle: each song of the context plays exactly once
    c.setShuffle(true);
    c.playSong(3, ctx);
    std::set<int> seen{3};
    for (int i = 0; i < 3; ++i) {
        int id = c.next();
        CHECK(id > 0 && seen.insert(id).second);
    }
    CHECK(seen.size() == 4);
    CHECK(c.next() == -1);
    // shuffle + repeat all: every round contains every song once
    c.setRepeat(RepeatMode::All);
    std::set<int> round;
    for (int i = 0; i < 4; ++i) round.insert(c.next());
    CHECK(round.size() == 4);
    c.setShuffle(false);
    int cur = c.currentId();
    int nxt = c.next();
    int expected = ctx[(std::find(ctx.begin(), ctx.end(), cur) - ctx.begin() + 1) % 4];
    CHECK(nxt == expected);  // turning shuffle off restores the original order

    // a song that is not in the context is played alone
    c.setRepeat(RepeatMode::Off);
    CHECK(c.playSong(6, ctx) == 6);
    CHECK(c.next() == -1);
    CHECK(c.playSong(999, ctx) == -1);
}

static void testMostPlayedAndFiles() {
    MusicCore c;
    fill(c);
    IntVec ctx{1, 2, 3};
    c.playSong(3, ctx);
    c.next();  // wraps? no: end -> -1, so play explicitly
    c.playSong(3, ctx);
    c.playSong(2, ctx);
    c.playSong(3, ctx);
    auto top = c.mostPlayed(5);
    CHECK(top[0].first == 3 && top[0].second == 3);
    CHECK(top[1].first == 2 && top[1].second == 1);
    CHECK(c.song(3)->playCount == 3);

    c.createPlaylist("Mix");
    c.addToPlaylist("Mix", 4);
    c.addToPlaylist("Mix", 1);
    c.createPlaylist("Empty");
    const std::string pl = "test_playlists_tmp.txt", pc = "test_counts_tmp.txt";
    CHECK(c.savePlaylists(pl));
    CHECK(c.savePlayCounts(pc));

    MusicCore d;  // fresh session with the same folder
    fill(d);
    CHECK(d.loadPlaylists(pl));
    CHECK((d.playlistNames() == std::vector<std::string>{"Mix", "Empty"}));
    CHECK((d.playlistSongs("Mix") == IntVec{4, 1}));
    CHECK(d.loadPlaylists(pl));  // loading again never overwrites: names get a suffix
    CHECK(d.playlistNames().size() == 4 && d.playlistNames()[2] == "Mix (2)");
    CHECK(d.loadPlayCounts(pc));
    CHECK(d.song(3)->playCount == 3);
    CHECK(d.mostPlayed(1)[0] == std::make_pair(3, 3));
    CHECK(!d.loadPlaylists("does_not_exist.txt"));
    std::remove(pl.c_str());
    std::remove(pc.c_str());

    c.clearLibrary();
    CHECK(c.librarySize() == 0 && c.playlistNames().empty() && c.currentId() == -1 && c.mostPlayed(3).empty());
}

int main() {
    testHashTable();
    testList();
    testStackQueue();
    testTrie();
    testBSTAndSort();
    testShuffle();
    testHeap();
    testTree();
    testTextSearchAndOrder();
    testLibrary();
    testPlaylistsAndUndo();
    testPlayback();
    testMostPlayedAndFiles();
    std::cout << (g_checks - g_fail) << "/" << g_checks << " checks passed\n";
    return g_fail == 0 ? 0 : 1;
}