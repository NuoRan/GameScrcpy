#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp::jsdoc {

inline std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

inline bool tagAt(std::string_view line, std::size_t at) noexcept
{
    if (at >= line.size() || line[at] != '@') {
        return false;
    }
    if (at > 0 && line[at - 1] != ' ' && line[at - 1] != '\t') {
        return false;
    }
    if (at + 1 >= line.size()) {
        return false;
    }
    const char first = line[at + 1];
    return (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || first == '$';
}

inline std::vector<std::string> splitTags(const std::vector<std::string>& lines)
{
    std::vector<std::string> made;
    for (const std::string& line : lines) {
        std::size_t start = 0;
        for (std::size_t at = 0; at < line.size(); ++at) {
            if (!tagAt(line, at)) {
                continue;
            }
            if (at > start) {
                const std::string_view lead = trimmed(std::string_view(line).substr(start, at - start));
                if (!lead.empty()) {
                    made.emplace_back(lead);
                }
            }
            start = at;
        }
        const std::string_view tail = trimmed(std::string_view(line).substr(start));
        if (!tail.empty()) {
            made.emplace_back(tail);
        }
    }
    return made;
}

inline std::vector<std::string> linesBefore(const std::vector<std::string_view>& lines, std::size_t before)
{
    std::size_t at = before;
    while (at > 0) {
        const std::string_view previous = trimmed(lines[at - 1]);
        if (previous.empty()) {
            --at;
            continue;
        }
        if (!previous.ends_with("*/")) {
            return {};
        }
        std::size_t start = at - 1;
        bool opened = trimmed(lines[start]).starts_with("/**");
        while (!opened) {
            if (start == 0) {
                return {};
            }
            --start;
            opened = trimmed(lines[start]).starts_with("/**");
        }
        std::vector<std::string> made;
        for (std::size_t index = start; index < at; ++index) {
            std::string_view line = trimmed(lines[index]);
            if (index == start) {
                line.remove_prefix(3);
            }
            if (line.ends_with("*/")) {
                line.remove_suffix(2);
            }
            if (!line.empty() && line.front() == '*') {
                line.remove_prefix(1);
            }
            line = trimmed(line);
            if (!line.empty()) {
                made.emplace_back(line);
            }
        }
        return splitTags(made);
    }
    return {};
}

inline std::string firstSentence(const std::vector<std::string>& doc)
{
    std::string text;
    for (const std::string& line : doc) {
        if (!line.empty() && line.front() == '@') {
            break;
        }
        if (!text.empty()) {
            text.push_back(' ');
        }
        text.append(line);
        const std::size_t stop = text.find(". ");
        if (stop != std::string::npos) {
            text.resize(stop + 1);
            break;
        }
        if (text.ends_with('.')) {
            break;
        }
    }
    return text;
}

inline std::string sentence(const std::vector<std::string>& doc)
{
    std::string text = firstSentence(doc);
    if (text.ends_with('.')) {
        text.pop_back();
    }
    return text;
}

inline bool names(std::string_view line, std::string_view tag) noexcept
{
    if (!line.starts_with(tag)) {
        return false;
    }
    if (line.size() == tag.size()) {
        return true;
    }
    const char after = line[tag.size()];
    return after == ' ' || after == '\t' || after == '.' || after == ',' || after == ')';
}

inline std::string tag(const std::vector<std::string>& doc, std::string_view name)
{
    for (const std::string& line : doc) {
        if (!names(line, name)) {
            continue;
        }
        if (line.size() == name.size()) {
            return {};
        }
        return std::string(trimmed(std::string_view(line).substr(name.size())));
    }
    return {};
}

inline bool hasTag(const std::vector<std::string>& doc, std::string_view name)
{
    for (const std::string& line : doc) {
        if (names(line, name)) {
            return true;
        }
    }
    return false;
}

}
