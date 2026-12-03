#include "text.hpp"
#include <algorithm>
#include <cstdlib>
#include <cwchar>
#include <cwctype>

std::string fit(const std::string& text, int width) {
    std::string result;
    int used = 0;
    std::mbstate_t state = {};

    for (std::size_t i = 0; i < text.size();) {
        wchar_t character;
        std::size_t length = std::mbrtowc(&character, &text[i], text.size() - i, &state);
        std::string bytes;
        int columns = 1;

        if (length == 0 || length > text.size() - i) {
            state = {};
            length = 1;
            bytes = "?";
        } else if (!std::iswprint(character) || wcwidth(character) < 0) {
            bytes = "?";
        } else {
            bytes = text.substr(i, length);
            columns = wcwidth(character);
        }

        if (used + columns > width) break;
        result += bytes;
        used += columns;
        i += length;
    }

    result.append(static_cast<std::size_t>(std::max(0, width - used)), ' ');
    return result;
}

int columns(const std::string& text) {
    std::wstring wide(text.size(), L'\0');
    std::size_t length = std::mbstowcs(&wide[0], text.c_str(), wide.size());
    if (length == static_cast<std::size_t>(-1)) return static_cast<int>(text.size());
    int width = wcswidth(wide.c_str(), length);
    return width < 0 ? static_cast<int>(text.size()) : width;
}
