#pragma once
#include <cstddef>
#include <vector>
using namespace std;

namespace detail {

template <typename T, typename Less>
void mergeSortRange(vector<T>& a, vector<T>& temp, size_t start, size_t end, Less& before) {
    if (end - start < 2) return;

    size_t middle = start + (end - start) / 2;
    mergeSortRange(a, temp, start, middle, before);
    mergeSortRange(a, temp, middle, end, before);

    size_t left = start;
    size_t right = middle;
    size_t out = start;

    while (left < middle && right < end) {
        if (before(a[right], a[left])) {
            temp[out] = a[right];
            ++right;
        } else {
            temp[out] = a[left];
            ++left;
        }
        ++out;
    }

    while (left < middle) {
        temp[out] = a[left];
        ++left;
        ++out;
    }
    while (right < end) {
        temp[out] = a[right];
        ++right;
        ++out;
    }

    for (size_t i = start; i < end; ++i) a[i] = temp[i];
}

}

template <typename T, typename Less>
void mergeSort(vector<T>& a, Less before) {
    vector<T> temp(a.size());
    detail::mergeSortRange(a, temp, 0, a.size(), before);
}