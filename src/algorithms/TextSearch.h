#pragma once
#include <cstddef>
#include <string>
using namespace std;

namespace textsearch {

inline string toLowerAscii(const string& text) {
    string result = text;

    for (char& ch : result) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch + 32);
        }
    }
    return result;
}

inline string trimLeadingSpaces(const string& text) {
    size_t start = 0;

    while (start < text.size() && text[start] == ' ') {
        ++start;
    }
    return text.substr(start);
}

template <typename F>
void forEachWordSuffix(const string& lowerText, F f) {
    bool atWordStart = true;

    for (size_t i = 0; i < lowerText.size(); ++i) {
        if (lowerText[i] == ' ') {
            atWordStart = true;
            continue;
        }

        if (atWordStart) {
            f(lowerText.substr(i));
            atWordStart = false;
        }
    }
}

inline bool anyWordStartsWith(const string& text, const string& lowPrefix) {
    const string lower = toLowerAscii(text);

    for (size_t i = 0; i < lower.size(); ++i) {
        if (lower[i] == ' ') {
            continue;
        }

        bool startsWord = (i == 0) || (lower[i - 1] == ' ');

        if (startsWord && lower.compare(i, lowPrefix.size(), lowPrefix) == 0) {
            return true;
        }
    }
    return false;
}

}