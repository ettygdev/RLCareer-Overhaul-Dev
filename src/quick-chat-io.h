#pragma once

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace quickChat {
using Tick = long long;
inline Tick timeMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

// Three calls may follow each other immediately. Limit sustained bursts, not
// the interval between the two button presses that select a message.
class Rate {
    std::array<Tick, 3> calls{};
    unsigned next = 0, used = 0;
public:
    bool accept(Tick now) {
        if (used == calls.size() && now - calls[next] < 2000) return false;
        if (used < calls.size()) ++used;
        calls[next] = now;
        next = (next + 1) % calls.size();
        return true;
    }
};

struct Choice { std::string id, label; };
struct Settings {
    std::array<Choice,16> choices;
    std::string session;
    Tick expires = 0;
    bool enabled = false, calls = false;
};
struct BotCall { std::string match, speaker, message; Tick created = 0; };
struct Command { std::string match, id; Tick deadline = 0; int group = 0; };
struct Snapshot { Settings settings; BotCall bot; };

class IO {
    std::mutex mutex;
    std::optional<Snapshot> snapshot;
    std::optional<Command> command;
    std::jthread worker;

    static Settings readSettings(const std::filesystem::path& directory) {
        Settings result;
        std::ifstream input(directory / "inventory-quick-chat.tsv");
        if (!(input >> result.session >> result.enabled >> result.calls >> result.expires)) return {};
        std::string line;
        std::getline(input, line);
        for (auto& choice : result.choices) {
            if (!std::getline(input, line)) break;
            const auto split = line.find('\t');
            if (split != std::string::npos) choice = {line.substr(0,split),line.substr(split + 1,64)};
        }
        return result;
    }

    static BotCall readBot(const std::filesystem::path& directory) {
        BotCall result;
        std::ifstream input(directory / "inventory-quick-bot.txt");
        if (!(input >> result.match >> result.created)) return {};
        std::string line;
        std::getline(input,line);
        if (!std::getline(input,result.speaker) || !std::getline(input,result.message) ||
            result.speaker.empty() || result.message.empty() || result.speaker.size() > 48 || result.message.size() > 48) return {};
        return result;
    }

    static bool write(const std::filesystem::path& directory, const Command& value) {
        const auto temporary = directory / "inventory-quick-command.tmp";
        const auto target = directory / "inventory-quick-command.txt";
        std::ofstream output(temporary,std::ios::trunc);
        output << value.match << ' ' << value.deadline << ' ' << value.group << ' ' << value.id << '\n';
        output.close();
        return bool(output) && MoveFileExW(temporary.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING);
    }

public:
    void start(std::filesystem::path directory) {
        worker = std::jthread([this,directory = std::move(directory)](std::stop_token stop) {
            Settings settings;
            BotCall bot;
            std::optional<Command> next;
            Tick configAt = 0, botAt = 0;
            while (!stop.stop_requested()) {
                {
                    std::lock_guard lock(mutex);
                    if (command) {
                        next = std::move(command);
                        command.reset();
                    }
                }
                const auto now = timeMs();
                if (next && (next->deadline <= now || write(directory,*next))) next.reset();
                bool changed = false;
                if (now >= configAt) {
                    configAt = now + 500;
                    settings = readSettings(directory);
                    changed = true;
                }
                if (settings.enabled && settings.calls && settings.expires > now && now >= botAt) {
                    botAt = now + 75;
                    auto current = readBot(directory);
                    if (current.created != bot.created || current.match != bot.match) {
                        bot = std::move(current);
                        changed = true;
                    }
                }
                if (changed) {
                    auto value = Snapshot{settings,bot};
                    std::lock_guard lock(mutex);
                    snapshot = std::move(value);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
            }
        });
    }

    void stop() { if (worker.joinable()) { worker.request_stop(); worker.join(); } }

    bool publish(Command& value) {
        std::unique_lock lock(mutex,std::try_to_lock);
        if (!lock) return false;
        command = std::move(value);
        return true;
    }

    void receive(Settings& settings, BotCall& bot) {
        std::unique_lock lock(mutex,std::try_to_lock);
        if (!lock || !snapshot) return;
        settings = std::move(snapshot->settings);
        bot = std::move(snapshot->bot);
        snapshot.reset();
    }
};
}
