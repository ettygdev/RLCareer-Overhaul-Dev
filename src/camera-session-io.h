#pragma once

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <sstream>
#include <stop_token>
#include <string>
#include <thread>

class CameraSessionIO {
public:
    enum File : std::size_t {
        Cameras, Officials, Timeout, Overtime, Transition, ResultView, ResultFrame, Music, ResultMusic, Count
    };

    void start(std::filesystem::path directory) {
        worker_ = std::jthread([this, directory = std::move(directory)](std::stop_token stop) {
            std::array<std::optional<std::filesystem::file_time_type>, Count> timestamps{};
            while (!stop.stop_requested()) {
                Transfers updates;
                bool changed = false;
                for (std::size_t i = 0; i < Count; ++i) {
                    const auto path = directory / names_[i];
                    std::error_code error;
                    const auto stamp = std::filesystem::last_write_time(path, error);
                    if (error) {
                        if (!timestamps[i]) continue;
                        timestamps[i].reset();
                        updates[i] = "";
                    } else {
                        if (timestamps[i] == stamp) continue;
                        std::ifstream input(path, std::ios::binary | std::ios::ate);
                        if (!input) continue;
                        const auto size = input.tellg();
                        std::string text;
                        if (size > 0 && size <= 16384) {
                            text.resize(static_cast<std::size_t>(size));
                            if (!input.seekg(0).read(text.data(), size)) continue;
                        }
                        timestamps[i] = stamp;
                        updates[i] = std::move(text);
                    }
                    changed = true;
                }
                if (changed) {
                    std::lock_guard lock(mutex_);
                    for (std::size_t i = 0; i < Count; ++i)
                        if (updates[i]) pending_[i] = std::move(updates[i]);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(80));
            }
        });
    }

    void stop() {
        if (worker_.joinable()) { worker_.request_stop(); worker_.join(); }
    }

    void receive() {
        std::unique_lock lock(mutex_, std::try_to_lock);
        if (!lock) return;
        for (std::size_t i = 0; i < Count; ++i) {
            if (!pending_[i]) continue;
            files_[i] = std::move(*pending_[i]);
            pending_[i].reset();
        }
    }

    std::istringstream read(File file) const { return std::istringstream(files_[file]); }

private:
    static constexpr std::array<const char*, Count> names_{
        "inventory-cameras.tsv", "inventory-officials.txt", "inventory-officials-break.txt",
        "inventory-overtime-request.txt", "inventory-intermission.txt", "inventory-result-view.txt",
        "inventory-result-frame.txt", "inventory-music.txt", "inventory-intermission-music.txt"
    };
    using Transfers = std::array<std::optional<std::string>, Count>;
    std::array<std::string, Count> files_;
    Transfers pending_;
    std::mutex mutex_;
    std::jthread worker_;
};
