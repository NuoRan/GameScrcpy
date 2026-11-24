#pragma once

#include "gs/base/Log.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace gs::session::detail {

inline constexpr std::size_t kMaxServerLine = 64 * 1024;
inline constexpr std::string_view kTruncatedLineMark = " … (line truncated)";

class ServerLineSplitter
{
public:
    template <typename Sink>
    void feed(std::string_view data, Sink&& sink)
    {
        m_pending.append(data);
        std::size_t start = 0;
        for (std::size_t newline = m_pending.find('\n'); newline != std::string::npos;
             newline = m_pending.find('\n', start)) {
            if (!m_discarding) {
                std::string_view line(m_pending.data() + start, newline - start);
                if (line.ends_with('\r')) {
                    line.remove_suffix(1);
                }
                sink(line);
            }
            m_discarding = false;
            start = newline + 1;
        }
        m_pending.erase(0, start);
        if (m_discarding) {
            if (m_pending.size() > kMaxServerLine) {
                m_pending.clear();
            }
            return;
        }
        if (m_pending.size() > kMaxServerLine) {
            m_pending.resize(kMaxServerLine);
            m_pending += kTruncatedLineMark;
            log::warning("server", "a line from the server is longer than {} bytes, so the rest of it is dropped",
                         kMaxServerLine);
            sink(std::string_view(m_pending));
            m_pending.clear();
            m_discarding = true;
        }
    }

    template <typename Sink>
    void flush(Sink&& sink)
    {
        if (!m_discarding && !m_pending.empty()) {
            std::string_view line = m_pending;
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            sink(line);
        }
        m_pending.clear();
        m_discarding = false;
    }

private:
    std::string m_pending;
    bool m_discarding = false;
};

}