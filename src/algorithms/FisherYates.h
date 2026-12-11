#pragma once
#include <cstddef>
#include <random>
#include <utility>
#include <vector>
using namespace std;

template <typename T, typename RNG>
void fisherYates(vector<T>& a, RNG& rng) {
    for (size_t last = a.size() - 1; last > 0 && a.size() > 1; --last) {
        uniform_int_distribution<size_t> pick(0, last);
        size_t randomPos = pick(rng);
        swap(a[last], a[randomPos]);
    }
}