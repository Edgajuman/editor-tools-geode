#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace picker::openvector {

class Engine {
public:
    using InstallCallback = std::function<void(bool, std::string)>;

    static Engine& get();
    std::filesystem::path binary() const;
    bool installing() const;
    void ensureInstalled(InstallCallback callback);
    std::string vectorize(std::vector<std::uint8_t> const& rgba, unsigned width, unsigned height,
        unsigned quality, unsigned colors, std::atomic_bool const& cancelled, std::string& error) const;

private:
    Engine();
    Engine(Engine const&) = delete;
    Engine& operator=(Engine const&) = delete;
    void install(std::vector<std::uint8_t> bytes, InstallCallback callback);
    std::atomic_bool m_installing = false;
    mutable std::mutex m_mutex;
    std::jthread m_worker;
    std::filesystem::path m_saveRoot;
};

}
