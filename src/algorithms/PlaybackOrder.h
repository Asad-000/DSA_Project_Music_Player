#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>

#include "FisherYates.h"
using namespace std;

enum class RepeatMode { Off, One, All };

namespace playback {

template <typename RNG>
ptrdiff_t buildOrder(const vector<int>& base, vector<int>& order, int anchorId, bool shuffle, RNG& rng) {
    order = base;

    if (shuffle) {
        fisherYates(order, rng);
    }

    auto found = find(order.begin(), order.end(), anchorId);
    if (found == order.end()) {
        return -1;
    }

    if (shuffle) {
        iter_swap(found, order.begin());
        return 0;
    }

    return found - order.begin();
}

template <typename RNG>
ptrdiff_t nextPosition(vector<int>& order, ptrdiff_t pos, int currentId, bool shuffle, RepeatMode repeat, RNG& rng) {
    if (order.empty()) {
        return -1;
    }

    ptrdiff_t next = pos + 1;
    ptrdiff_t total = static_cast<ptrdiff_t>(order.size());

    if (next >= total) {
        if (repeat != RepeatMode::All) {
            return -1;
        }

        if (shuffle) {
            fisherYates(order, rng);

            if (order.size() > 1 && order[0] == currentId) {
                swap(order[0], order[1]);
            }
        }
        next = 0;
    }

    return next;
}

}