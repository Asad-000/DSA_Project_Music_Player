#pragma once
#include <string>

// One song of the user's library. Every song is stored exactly once (in the
// MusicCore hash table); playlists, the queue, history and the search index
// only keep the integer id.
struct Song {
    int id = -1;
    std::string title;
    std::string artist;
    std::string album;
    std::string path;
    int durationSec = 0;
    int playCount = 0;
};
