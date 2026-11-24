#pragma once

#include "ScriptFixture.h"

#include <gs/script/Services.h>

#include <mutex>
#include <stdexcept>
#include <string_view>

namespace gs::script::test {

class ThrowingServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point, double) override {}
    void swipe(std::uint64_t, Point, Point, double) override {}
    void lift(std::uint64_t) override
    {
        if (throwOnLift) {
            throw std::runtime_error("boom");
        }
        const std::scoped_lock lock(m_mutex);
        ++m_lifts;
    }
    void key(std::string_view, bool) override {}
    std::vector<ControlInfo> controls() override { return {}; }
    bool pressControl(std::string_view, bool) override { return false; }
    bool enableControl(std::string_view, bool) override { return false; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}

    [[nodiscard]] int lifts() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_lifts;
    }

    bool throwOnLift = false;

private:
    mutable std::mutex m_mutex;
    int m_lifts = 0;
};

}
