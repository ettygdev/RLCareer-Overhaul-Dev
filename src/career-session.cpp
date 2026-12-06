#include <Windows.h>
#include <Xinput.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <map>
#include <optional>
#include <string_view>
#include <vector>
#include "bakkesmod/plugin/bakkesmodplugin.h"
#include "bakkesmod/wrappers/MenuStackWrapper.h"
#include "root-menu-patch.hpp"

namespace {
constexpr auto menuChange = "Function TAGame.GFxData_MainMenu_TA.HandleTopMenuChange";
constexpr auto titleSelected = "Function TAGame.GFxData_PlayerTitles_TA.UpdateSelectedTitle";
constexpr auto buttonTriggered = "Function TAGame.GFxData_MenuStack_TA.ButtonTriggered";
constexpr auto gameMapLoaded = "Function ProjectX.EngineShare_X.EventPostLoadMap";
constexpr auto shellMovieStart = "Function ProjectX.GFxShell_X.StartMovie";
constexpr auto movieStart = "Function ProjectX.GFxMoviePlayer_X.Start";
constexpr auto movieClose = "Function ProjectX.GFxMoviePlayer_X.OnClose";
constexpr auto dataStoreValue = "Function ProjectX.GFxDataStore_X.SetASValue";
constexpr std::array menuEvents{
    "Function ProjectX.GFxMoviePlayer_X.OnClose",
    "Function ProjectX.GFxDataRow_X.FlashEventVoid",
    "Function ProjectX.GFxDataRow_X.FlashEventString",
    "Function TAGame.GFxData_MainMenu_TA.OnEnteredMainMenu",
    "Function TAGame.GFxData_PlayerTitles_TA.SetPlayerTitle",
    "Function TAGame.GFxData_PlayerTitles_TA.UpdatePlayerTitles",
    "Function TAGame.GFxData_PartyMemberProfile_TA.SetPlayerTitle",
    "Function TAGame.PRI_TA.OnTitleChanged",
    "Function TAGame.PRI_TA.SyncPlayerTitle",
    "Function TAGame.PRI_TA.UpdateTitleFromLoadout",
};

struct GarageRow {
    std::string category, label, itemId, hash;
    bool selected{};
    bool hasLoot{};
};
struct UnrealArray {
    const unsigned char* data;
    int length, capacity;
};
template<typename T> std::optional<T> readMemory(std::uintptr_t address) {
    T value{};
    if (address < 0x10000 || !ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(address), &value, sizeof(value), nullptr)) return {};
    return value;
}

std::vector<std::string> splitRow(const std::string& line) {
    std::vector<std::string> cells;
    std::size_t start = 0;
    for (auto tab = line.find('\t'); tab != std::string::npos; tab = line.find('\t', start)) {
        cells.push_back(line.substr(start, tab-start));
        start = tab+1;
    }
    cells.push_back(line.substr(start));
    return cells;
}
}

class CareerSessionPlugin final : public BakkesMod::Plugin::BakkesModPlugin {
public:
    void onLoad() override {
        folder_ = gameWrapper->GetDataFolder() / "rlcareermode";
        cvarManager->registerCvar("rlc_legacy_switch_ready", "0", "Existing native Switch to Hub state",
            false, false, 0, false, 0, false);
        life_ = std::make_shared<int>(0);
        std::weak_ptr<int> life = life_;
        gameWrapper->RegisterDrawable([this, life](CanvasWrapper canvas) {
            if (!life.expired()) draw(canvas);
        });
        for (const char* event : menuEvents) {
            gameWrapper->HookEventPost(event, [this, life](std::string name) {
                if (!life.expired() && tracing()) trace(name, "");
            });
        }
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(menuChange,
            [this, life](ActorWrapper, void* params, std::string name) {
                if (life.expired() || !params) return;
                int top{};
                std::memcpy(&top, static_cast<const unsigned char*>(params) + 8, sizeof(top));
                const auto label = top >= 0 ? gameWrapper->GetFNameByIndex(top) : "";
                const bool inventory = label == "PremiumInventoryMenuMovie" || label == "PremiumInventoryMenu";
                if (inventoryMenu_ && !inventory && expanded_ && tab_ == caseTab) toggleGarage();
                inventoryMenu_ = inventory;
                if (tracing()) trace(name, " prev=" + nameId(params, 0) + " top=" + nameId(params, 8));
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(titleSelected,
            [this, life](ActorWrapper, void* params, std::string name) {
                if (life.expired() || !tracing() || !params) return;
                trace(name, " title=" + nameId(params, 0));
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(buttonTriggered,
            [this, life](ActorWrapper, void* params, std::string name) {
                if (life.expired() || !params) return;
                const auto value = readMemory<int>(reinterpret_cast<std::uintptr_t>(params));
                const auto button = value && *value >= 0 ? gameWrapper->GetFNameByIndex(*value) : "";
                if (button == "OverhaulSwitchToHubReady" && ownsMenuSession()) {
                    nativeControlReady_ = true;
                    reportNativeMenu("Rocket League created the native Switch to Hub control");
                }
                if (button == "OverhaulSwitchToHub" && (nativeControlReady_ || nativeMovie_) && ownsMenuSession()) {
                    refresh();
                    switchToHub();
                }
                if (button == "OverhaulLiveSwitchToHub" && ownsMenuSession()) {
                    auto ready = cvarManager->getCvar("rlc_native_switch_entry");
                    if (ready && ready.getBoolValue()) {
                        refresh();
                        switchToHub();
                    }
                }
                if (tracing()) trace(name, " button=" + nameId(params, 0));
            });
        for (const auto event : {"Function TAGame.GFxData_Training_TA.PlayFreeplayMap",
                                 "Function TAGame.GFxData_TrainingMode_TA.Play",
                                 "Function TAGame.GFxData_TrainingMode_TA.LoadFile"}) {
            gameWrapper->HookEvent(event, [this, life](std::string) {
                if (life.expired() || !ownsMenuSession()) return;
                restorePreview();
                nextTrainingAttempt_ = 0;
                applyTrainingLook(true);
                if (trainingActive_) trainingTravelDeadline_ = GetTickCount64() + 20000;
            });
        }
        gameWrapper->HookEventWithCaller<ActorWrapper>(shellMovieStart,
            [this, life](ActorWrapper, void* params, std::string) {
                if (life.expired()) return;
                const auto movie = readMemory<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(params));
                if (movie && *movie) {
                    traceMovieLoader("GFxShell.StartMovie", *movie);
                }
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(movieStart,
            [this, life](ActorWrapper caller, void*, std::string) {
                if (!life.expired()) {
                    traceMovieLoader("GFxMoviePlayer.Start", caller.memory_address);
                }
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(movieStart,
            [this, life](ActorWrapper caller, void* params, std::string) {
                if (life.expired()) return;
                restoreMovie(caller.memory_address, params);
                if (tracing()) trace(movieStart, "");
            });
        gameWrapper->HookEventPost(gameMapLoaded, [this, life](std::string) {
            if (!life.expired()) {
                menuLoaderInspected_ = false;
            }
        });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(movieClose,
            [this, life](ActorWrapper caller, void*, std::string) {
                if (!life.expired() && caller.memory_address == nativeMovie_) {
                    nativeMovie_ = 0;
                    nativeControlReady_ = false;
                }
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(
            "Function TAGame.GFxData_PlayerTitles_TA.SetPlayerTitle",
            [this, life](ActorWrapper, void*, std::string) {
                if (!life.expired() && tracing()) titleTraceUntil_ = GetTickCount64() + 350;
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(dataStoreValue,
            [this, life](ActorWrapper, void* params, std::string name) {
                if (life.expired() || !params || GetTickCount64() >= titleTraceUntil_ || !tracing()) return;
                std::int32_t row{};
                std::memcpy(&row, static_cast<const unsigned char*>(params) + 8, sizeof(row));
                const auto detail = " table=" + nameId(params, 0) + " row=" +
                    std::to_string(row) + " column=" + nameId(params, 12);
                trace(name + detail, "", 3);
            });
        cvarManager->registerNotifier("rlc_menu_trace", [this](std::vector<std::string>) {
            startTrace();
        }, "Trace offline menu callbacks for 45 seconds", PERMISSION_ALL);
    }

    void onUnload() override {
        finishMovieSwap(false);
        restoreTrainingLook();
        restorePreview();
        life_.reset();
        cvarManager->removeNotifier("rlc_menu_trace");
        cvarManager->removeCvar("rlc_legacy_switch_ready");
    }

private:
    std::string unrealName(std::uintptr_t object) {
        const auto value = readMemory<int>(object + 0x48);
        return value && *value >= 0 ? gameWrapper->GetFNameByIndex(*value) : "";
    }
    std::uintptr_t field(std::uintptr_t cls, std::string_view name) {
        auto member = readMemory<std::uintptr_t>(cls + 0x88).value_or(0);
        for (unsigned count = 0; member && count < 256; ++count) {
            if (unrealName(member) == name) return member;
            member = readMemory<std::uintptr_t>(member + 0x60).value_or(0);
        }
        return 0;
    }
    std::uintptr_t findField(std::uintptr_t object, std::string_view name) {
        auto cls = readMemory<std::uintptr_t>(object + 0x50).value_or(0);
        for (unsigned depth = 0; cls && depth < 16; ++depth, cls = readMemory<std::uintptr_t>(cls + 0x80).value_or(0)) {
            if (const auto member = field(cls, name)) return member;
        }
        return 0;
    }
    std::optional<int> property(std::uintptr_t object, std::string_view name, int size) {
        const auto member = findField(object, name);
        if (member && readMemory<int>(member + 0x74) == size) {
            const auto offset = readMemory<int>(member + 0x98);
            if (offset && *offset > 0 && *offset < 4096) return offset;
        }
        return {};
    }
    using ProcessEvent = void(*)(std::uintptr_t, std::uintptr_t, void*);
    struct NativeCall {
        std::uintptr_t function;
        ProcessEvent invoke;
    };
    std::optional<NativeCall> nativeCall(std::uintptr_t receiver, const char* name, std::uint16_t args) {
        const auto fn = findField(receiver, name);
        if (unrealName(readMemory<std::uintptr_t>(fn + 0x50).value_or(0)) != "Function" ||
            readMemory<std::uint16_t>(fn + 0x146) != args) return {};
        const auto vtable = readMemory<std::uintptr_t>(receiver).value_or(0);
        const auto address = readMemory<std::uintptr_t>(vtable + 67 * sizeof(void*)).value_or(0);
        HMODULE module{};
        if (!address || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(address), &module)
            || module != GetModuleHandleW(nullptr)) return {};
        return NativeCall{fn, reinterpret_cast<ProcessEvent>(address)};
    }
    bool readSessionHeader(std::ifstream& session) {

        std::string line;
        if (!std::getline(session, line)) return false;
        const auto parts = splitRow(line);
        return parts.size() == 4 && !parts[0].empty() &&
            parts[3] == std::to_string(GetCurrentProcessId());
    }
    bool ownsMenuSession() {
        if (!available()) return false;
        std::ifstream session(folder_ / "overhaul-session.tsv");
        return readSessionHeader(session);
    }
    void restoreTrainingLook() {
        trainingActive_ = false;
        trainingTravelDeadline_ = 0;
        if (trainingLook_.empty()) return;
        auto enabled = cvarManager->getCvar("cl_itemmod_enabled");
        auto code = cvarManager->getCvar("cl_itemmod_code");
        if (enabled && code && code.getStringValue() == trainingLook_) {
            code.setValue(trainingPreviousCode_);
            enabled.setValue(trainingPreviousEnabled_ ? 1 : 0);
        }
        trainingLook_.clear();
        trainingPreviousCode_.clear();
    }
    void applyTrainingLook(bool beforeTravel = false) {
        if (trainingActive_) return;
        if (!beforeTravel) {
            auto car = gameWrapper->GetLocalCar();
            if (!car) return;
            const auto loaderField = property(car.memory_address, "Loadout", 8);
            const auto loader = loaderField ? readMemory<std::uintptr_t>(car.memory_address+*loaderField).value_or(0) : 0;
            const auto assetsField = property(loader, "Assets", 16);
            const auto assets = assetsField ? readMemory<UnrealArray>(loader+*assetsField) : std::nullopt;
            if (!assets || assets->length <= 0 || assets->length > assets->capacity) return;
        }
        const auto now = GetTickCount64();
        if (now < nextTrainingAttempt_) return;
        nextTrainingAttempt_ = now + 500;
        std::ifstream session(folder_ / "overhaul-session.tsv");
        if (!readSessionHeader(session)) return;
        std::string line;
        for (unsigned rows = 0; rows < 2048 && std::getline(session, line); ++rows) {
            if (!line.starts_with("training-look\t")) continue;
            auto value = splitRow(line);
            if (value.size() < 2 || value[1].empty() || value[1].size() > 4096 ||
                value[1].find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=") != std::string::npos) return;
            auto enabled = cvarManager->getCvar("cl_itemmod_enabled");
            auto code = cvarManager->getCvar("cl_itemmod_code");
            if (!enabled || !code) return;
            trainingPreviousEnabled_ = enabled.getBoolValue();
            trainingPreviousCode_ = code.getStringValue();
            trainingLook_ = std::move(value[1]);
            trainingActive_ = true;
            // When reached from the menu, the first car is built with this
            // preset already active. The drawable is only a fallback.
            if (trainingPreviousEnabled_) enabled.setValue(0);
            code.setValue(trainingLook_);
            enabled.setValue(1);
            cvarManager->log(beforeTravel ? "Overhaul training: applied the preset before arena travel"
                : "Overhaul training: applied the preset after arena entry");
            return;
        }
    }
    struct MovieImage {
        std::uintptr_t swf;
        std::uintptr_t raw;
        UnrealArray bytes;
        const root_menu::Patch* patch;
    };
    std::optional<MovieImage> movieImage(std::uintptr_t swf,
            std::span<const root_menu::Patch> patches = root_menu::patches) {
        const auto raw = property(swf, "RawData", 16);
        if (!raw) return {};
        const auto source = readMemory<UnrealArray>(swf + *raw);
        if (!source || source->capacity < source->length) return {};
        const auto patch = std::find_if(patches.begin(), patches.end(),
            [&](const auto& patch) { return patch.originalSize == source->length; });
        if (patch == patches.end()) return {};
        std::vector<unsigned char> bytes(source->length);
        if (!ReadProcessMemory(GetCurrentProcess(), source->data, bytes.data(), bytes.size(), nullptr) ||
            root_menu::fingerprint(bytes) != patch->originalHash) return {};
        return MovieImage{swf, swf + *raw, *source, &*patch};
    }
    std::uintptr_t movieAsset(std::uintptr_t movie) {
        const auto info = property(movie, "MovieInfo", 8);
        return info ? readMemory<std::uintptr_t>(movie + *info).value_or(0) : 0;
    }
    void traceMovieLoader(const char* stage, std::uintptr_t movie) {
        if (gameWrapper->IsInOnlineGame()) return;
        const auto asset = movieAsset(movie);
        const auto name = unrealName(asset);
        if (name != "UIShell" && !name.starts_with("MainMenu")) return;
        std::ifstream session(folder_ / "overhaul-session.tsv");
        if (!readSessionHeader(session)) return;
        const auto raw = property(asset, "RawData", 16);
        const auto image = raw ? readMemory<UnrealArray>(asset + *raw) : std::nullopt;
        cvarManager->log(std::string("Overhaul Switch trace: ") + stage + " asset=" + name +
            " bytes=" + std::to_string(image ? image->length : 0));
        if (const auto matched = rootImport(movie, asset)) {
            cvarManager->log("Overhaul Switch trace: resolved import " + unrealName(matched->swf) +
                " fingerprint=" + std::to_string(matched->patch->originalHash));
        } else {
            cvarManager->log("Overhaul Switch trace: no verified MainMenu import at this stage");
        }
    }
    void inspectCurrentMenuLoader() {
        const auto now = GetTickCount64();
        if (menuLoaderInspected_ || now < nextMenuProbe_) return;
        nextMenuProbe_ = now + 600;
        if (!ownsMenuSession()) return;
        auto menu = gameWrapper->GetMenuStack();
        if (!menu || menu.GetTopMenu() != "RootMenuMovie") return;
        const auto fieldOffset = property(menu.memory_address, "Shell", 8);
        const auto shell = fieldOffset ? readMemory<std::uintptr_t>(menu.memory_address+*fieldOffset).value_or(0) : 0;
        const auto moviesField = property(shell, "Movies", 16);
        const auto movies = moviesField ? readMemory<UnrealArray>(shell+*moviesField) : std::nullopt;
        if (!movies || movies->length <= 0 || movies->length > 32 || movies->length > movies->capacity) return;
        menuLoaderInspected_ = true;
        for (int i = 0; i < movies->length; ++i) {
            const auto movie = readMemory<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(movies->data)
                + i*sizeof(std::uintptr_t)).value_or(0);
            if (movie) traceMovieLoader("live menu", movie);
        }
    }
    std::optional<MovieImage> rootImport(std::uintptr_t receiver, std::uintptr_t shellAsset) {
        if (const auto direct = movieImage(shellAsset)) return direct;
        if (unrealName(shellAsset) != "UIShell") return {};
        const auto lookup = nativeCall(receiver, "FindObject", 32);
        if (lookup) {
            struct FindParams { UnrealArray path; std::uintptr_t cls, result; };
            static_assert(sizeof(FindParams) == 32);
            const auto cls = readMemory<std::uintptr_t>(shellAsset + 0x50).value_or(0);
            for (const auto* name : {L"GFX_MainMenu.MainMenu", L"GFX_MainMenu_SF.MainMenu",
                    L"GFX_MainMenu.MainMenu_IAA", L"GFX_MainMenu_SF.MainMenu_IAA"}) {
                const int count = static_cast<int>(std::wcslen(name) + 1);
                FindParams args{{reinterpret_cast<const unsigned char*>(name), count, count}, cls, 0};
                lookup->invoke(receiver, lookup->function, &args);
                if (const auto image = movieImage(args.result)) return image;
            }
        }
        for (const char* key : {"References", "UserReferences"}) {
            const auto fieldOffset = property(shellAsset, key, 16);
            const auto objects = fieldOffset ? readMemory<UnrealArray>(shellAsset + *fieldOffset) : std::nullopt;
            if (!objects || objects->length <= 0 || objects->length > 4096 ||
                objects->capacity < objects->length) continue;
            for (int i = 0; i < objects->length; ++i) {
                const auto ref = readMemory<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(objects->data)
                    + i*sizeof(std::uintptr_t)).value_or(0);
                const auto name = unrealName(ref);
                if (!name.starts_with("MainMenu")) continue;
                if (const auto image = movieImage(ref)) return image;
            }
        }
        return {};
    }
    bool prepareMoviePatch(const MovieImage& image) {
        if (!patchedMovie_ || activePatch_ != image.patch) {
            std::vector<unsigned char> original(image.bytes.length);
            if (!ReadProcessMemory(GetCurrentProcess(), image.bytes.data, original.data(), original.size(), nullptr)) return false;
            const auto patched = root_menu::apply(original, *image.patch);
            if (patched.empty()) return false;
            // Scaleform may retain these bytes after Close or plugin unload.
            auto* storage = VirtualAlloc(nullptr, patched.size(), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (!storage) return false;
            std::memcpy(storage, patched.data(), patched.size());
            patchedMovie_ = static_cast<const unsigned char*>(storage);
            activePatch_ = image.patch;
        }
        return true;
    }
    bool swapMovie(std::uintptr_t movie, const MovieImage& image) {
        if (pendingMovie_ || !prepareMoviePatch(image)) return false;
        rawMovie_ = image.raw;
        originalMovie_ = image.bytes;
        pendingMovie_ = movie;
        *reinterpret_cast<UnrealArray*>(rawMovie_) = {patchedMovie_, activePatch_->patchedSize, activePatch_->patchedSize};
        return true;
    }
    void prepareNativeButton(std::uintptr_t movie) {
        if (pendingMovie_ || !ownsMenuSession()) return;
        const auto asset = movieAsset(movie);
        if (const auto image = rootImport(movie, asset); image && swapMovie(movie, *image)) {
            if (asset != image->swf) importedMovieUntil_ = GetTickCount64() + 3500;
        }
    }
    void restoreMovie(std::uintptr_t movie, void* parameters) {
        if (!pendingMovie_ || pendingMovie_ != movie) return;
        const auto result = readMemory<unsigned char>(reinterpret_cast<std::uintptr_t>(parameters) + 4);
        if (!importedMovieUntil_ || !result || !(*result & 1)) finishMovieSwap(result && (*result & 1));
    }
    void finishMovieSwap(bool started) {
        if (!pendingMovie_) return;
        const auto current = readMemory<UnrealArray>(rawMovie_);
        if (current && current->data == patchedMovie_) *reinterpret_cast<UnrealArray*>(rawMovie_) = originalMovie_;
        if (started) nativeMovie_ = pendingMovie_;
        pendingMovie_ = rawMovie_ = importedMovieUntil_ = 0;
    }
    void reportNativeMenu(const std::string& status) {
        if (status == lastNativeMenuStatus_) return;
        lastNativeMenuStatus_ = status;
        cvarManager->log("Overhaul native menu: " + status);
    }
    bool tracing() const { return GetTickCount64() < traceUntil_ && available(); }

    static std::string nameId(const void* params, std::size_t offset) {
        // UE3 FName arguments are two 32-bit words. Log values only.
        std::array<std::uint32_t, 2> words{};
        std::memcpy(words.data(), static_cast<const unsigned char*>(params) + offset, sizeof(words));
        return std::to_string(words[0]) + ":" + std::to_string(words[1]);
    }

    void trace(const std::string& name, const std::string& detail, unsigned limit = 20) {
        if (++traceCounts_[name] > limit) return;
        const auto elapsed = GetTickCount64() - (traceUntil_ - 45000);
        cvarManager->log("Overhaul menu trace: +" + std::to_string(elapsed) + "ms " + name + detail);
    }

    void startTrace() {
        if (!available()) return;
        traceCounts_.clear();
        titleTraceUntil_ = 0;
        traceUntil_ = GetTickCount64() + 45000;
        cvarManager->log("Overhaul menu trace: started, open native Garage and change a native title.");
    }

    static constexpr std::size_t caseTab = 3;

    void switchToHub() {
        if (!sessionOwned_ || !hubPid_) return;
        AllowSetForegroundWindow(hubPid_);
        send("hub", 0);
    }

    void draw(CanvasWrapper canvas) {
        const bool sessionMenu = available();
        auto legacy = cvarManager->getCvar("rlc_legacy_switch_ready");
        const bool legacyReady = sessionMenu && nativeControlReady_;
        if (legacy && legacy.getBoolValue() != legacyReady) legacy.setValue(legacyReady ? 1 : 0);
        if (importedMovieUntil_ && (nativeControlReady_ || !sessionMenu || GetTickCount64() >= importedMovieUntil_)) {
            const bool ready = nativeControlReady_ && sessionMenu;
            finishMovieSwap(ready);
            if (!ready && sessionMenu) reportNativeMenu("the imported menu did not confirm control creation");
        }
        const bool training = !gameWrapper->IsInOnlineGame() && !gameWrapper->IsInReplay() &&
            (gameWrapper->IsInFreeplay() || gameWrapper->IsInCustomTraining());
        if (training) {
            trainingTravelDeadline_ = 0;
            restorePreview();
            applyTrainingLook();
        } else if (trainingActive_ && (gameWrapper->IsInOnlineGame() ||
                   !trainingTravelDeadline_ || GetTickCount64() >= trainingTravelDeadline_)) {
            restoreTrainingLook();
        }
        if (!sessionMenu || training) {
            nativeControlReady_ = false;
            menuLoaderInspected_ = false;
            nativeMovie_ = 0;
            inventoryMenu_ = sessionOwned_ = false;
            expanded_ = false;
            backWas_ = switchKeyWas_ = false;
            restorePreview();
            return;
        }
        refresh();
        inspectCurrentMenuLoader();
        DWORD foreground = 0;
        const HWND window = GetForegroundWindow();
        GetWindowThreadProcessId(window, &foreground);
        const bool focused = foreground == GetCurrentProcessId();
        const bool key = focused && (GetAsyncKeyState(VK_F7) & 0x8000);
        if (key && !keyWas_) toggleGarage();
        keyWas_ = key;
        const bool pressed = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
        const bool clicked = pressed && !mouseWas_;
        mouseWas_ = pressed;
        const auto screen = canvas.GetSize();
        if (screen.X <= 0 || screen.Y <= 0) return;
        const float scale = std::min(screen.X / 1920.f, screen.Y / 1080.f);
        POINT mouse{};
        RECT client{};
        const bool hasMouse = focused && GetCursorPos(&mouse) && ScreenToClient(window, &mouse) &&
            GetClientRect(window, &client) && client.right > 0 && client.bottom > 0;
        const float mx = hasMouse ? float(mouse.x) * screen.X / client.right / scale : -1.f;
        const float my = hasMouse ? float(mouse.y) * screen.Y / client.bottom / scale : -1.f;
        const auto box = [&](float x, float y, float w, float h, unsigned char r, unsigned char g, unsigned char b) {
            canvas.SetColor(r, g, b, 255);
            canvas.SetPosition(Vector2F{x * scale, y * scale});
            canvas.FillBox(Vector2F{w * scale, h * scale});
        };
        const auto text = [&](float x, float y, const std::string& label) {
            canvas.SetColor(245, 248, 252, 255);
            canvas.SetPosition(Vector2F{x * scale, y * scale});
            canvas.DrawString(label, 1.4f * scale, 1.4f * scale);
        };
        const auto button = [&](float x, float y, float w, const std::string& label, bool selected = false) {
            const bool hover = mx >= x && mx < x + w && my >= y && my < y + 36;
            box(x, y, w, 36, hover ? 41 : 16, hover ? 66 : 23, hover ? 83 : 31);
            box(x, y + 34, w, 2, 32, selected || hover ? 186 : 94, selected || hover ? 232 : 116);
            text(x + 12, y + 9, label);
            return hover && clicked;
        };
        const float right = screen.X / scale - 30;
        if (!sessionOwned_) return;
        auto menu = gameWrapper->GetMenuStack();
        const auto top = menu ? menu.GetTopMenu() : "";
        const bool rootMenu = top == "RootMenuMovie" || top == "MainMenu" || top == "MainMenuMovie" ||
            top == "MainMenuRoot" || top == "Main";
        XINPUT_STATE controller{};
        const bool back = focused && XInputGetState(0, &controller) == ERROR_SUCCESS &&
            (controller.Gamepad.wButtons & XINPUT_GAMEPAD_BACK);
        const bool switchKey = focused && (GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
            (GetAsyncKeyState('H') & 0x8000);
        const bool switchPressed = (back && !backWas_) || (switchKey && !switchKeyWas_);
        backWas_ = back;
        switchKeyWas_ = switchKey;
        if (rootMenu && !expanded_) {
            const auto nativeEntry = [this](const char* name) {
                auto ready = cvarManager->getCvar(name);
                return ready && ready.getBoolValue();
            };
            const bool careerShop = std::any_of(rows_.begin(), rows_.end(),
                [](const GarageRow& row) { return row.category == "shop-credits"; });
            if (careerShop && !nativeEntry("rlc_native_shop_entry") &&
                button(40.f, screen.Y / scale - 551.f, 342.f, "ITEM SHOP")) {
                cvarManager->executeCommand("rlc_probe_career_shop");
                return;
            }
            bool switchClicked = false;
            if (!nativeControlReady_ && !nativeEntry("rlc_native_switch_entry")) {
                constexpr float x = 40.f, width = 342.f, height = 40.f;
                const float y = screen.Y / scale - (careerShop ? 601.f : 551.f);
                const bool hover = mx >= x && mx < x + width && my >= y && my < y + height;
                canvas.SetColor(hover ? 52 : 12, hover ? 56 : 14, hover ? 57 : 15, 220);
                canvas.SetPosition(Vector2F{x * scale, y * scale});
                canvas.FillBox(Vector2F{width * scale, height * scale});
                text(x + 12, y + 11, "SWITCH TO HUB");
                switchClicked = hover && clicked;
            }
            if (switchClicked || switchPressed) {
                switchToHub();
                return;
            }
        }
        if (!expanded_) {
            if (inventoryMenu_ && button(right - 220, 56, 220, "CAREER CRATES")) {
                expanded_ = true;
                tab_ = caseTab;
                page_ = 0;
            }
            return;
        }
        const float left = right - 680;
        box(left, 108, 680, 564, 12, 17, 23);
        text(left + 18, 122, tab_ == caseTab ? "CAREER CRATES" : "CAREER GARAGE");
        if (button(right - 100, 111, 82, "CLOSE")) {
            toggleGarage();
            return;
        }
        static constexpr std::array<const char*, 4> labels{"PRESETS", "ITEMS", "TITLES", "CASES"};
        static constexpr std::array<const char*, 4> categories{"preset", "equip", "title", "case"};
        for (std::size_t i = 0; i < labels.size(); ++i) {
            if (button(left + 18 + i * 163, 153, 153, labels[i], tab_ == i)) {
                tab_ = i;
                page_ = 0;
                pendingContainer_.clear();
            }
        }
        std::vector<std::size_t> visible;
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            if (rows_[i].category == categories[tab_] ||
                (tab_ == caseTab && rows_[i].category == "open-container")) visible.push_back(i);
        }
        constexpr std::size_t perPage = 8;
        const auto last = visible.empty() ? 0 : (visible.size() - 1) / perPage;
        page_ = std::min(page_, last);
        if (visible.empty()) text(left + 18, 208, "No entries in this category.");
        for (std::size_t i = page_ * perPage; i < std::min(visible.size(), (page_ + 1) * perPage); ++i) {
            const auto index = visible[i];
            const auto& row = rows_[index];
            const bool container = row.category == "open-container";
            const auto label = container ? "OPEN  " + row.label :
                row.label + (row.selected ? (tab_ == caseTab ? "  [OPENED]" : "  [EQUIPPED]") : "");
            if (button(left + 18, 200 + (i % perPage) * 40, 644, label, row.selected) && !row.selected) {
                if (container) pendingContainer_ = row.itemId;
                else send(row.category, index);
            }
        }
        if (page_ > 0 && button(left + 18, 532, 92, "PREVIOUS")) --page_;
        if (page_ < last && button(left + 120, 532, 84, "NEXT")) ++page_;
        if (tab_ == caseTab) {
            const auto choice = std::find_if(rows_.begin(), rows_.end(), [&](const GarageRow& row) {
                return !pendingContainer_.empty() && row.category == "open-container" && row.itemId == pendingContainer_;
            });
            if (choice != rows_.end()) {
                text(left + 18, 569, "Open " + choice->label + "?");
                if (button(left + 18, 594, 164, "CONFIRM OPEN")) {
                    send(choice->category, choice - rows_.begin(), choice->itemId);
                    toggleGarage();
                } else if (button(left + 192, 594, 104, "CANCEL")) pendingContainer_.clear();
            }
        } else {
            if (button(left + 18, 581, 205, "PREVIEW EQUIPPED")) previewPreset();
            if (button(left + 233, 581, 230, "TRACE NATIVE MENU")) {
                startTrace();
                toggleGarage();
            }
        }
        if (!message_.empty()) text(left + 18, 634, message_);
    }

    void toggleGarage() {
        expanded_ = !expanded_;
        pendingContainer_.clear();
        if (!expanded_) restorePreview();
    }

    bool available() const {
        if (gameWrapper->IsInOnlineGame() || gameWrapper->IsInFreeplay() ||
            gameWrapper->IsInReplay() || gameWrapper->GetGameEventAsServer()) return false;
        std::error_code error;
        return std::filesystem::exists(folder_ / "overhaul-session.tsv", error);
    }
    void previewPreset() {
        std::ifstream file(folder_ / "overhaul-garage-preview.txt");
        std::string code;
        if (!std::getline(file, code) || code.empty() || code.size() > 4096 ||
            code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=") != std::string::npos) {
            cvarManager->log("Career Garage: equip an item from this career first.");
            return;
        }
        auto enabled = cvarManager->getCvar("cl_itemmod_enabled");
        auto loadout = cvarManager->getCvar("cl_itemmod_code");
        if (!enabled || !loadout) return;
        if (!previewing_) {
            savedEnabled_ = enabled.getBoolValue();
            savedCode_ = loadout.getStringValue();
            previewing_ = true;
        }
        loadout.setValue(code);
        enabled.setValue(1);
    }
    void restorePreview() {
        if (!previewing_) return;
        previewing_ = false;
        auto enabled = cvarManager->getCvar("cl_itemmod_enabled");
        auto loadout = cvarManager->getCvar("cl_itemmod_code");
        if (loadout) loadout.setValue(savedCode_);
        if (enabled) enabled.setValue(savedEnabled_ ? 1 : 0);
    }
    void refresh() {
        const auto now = GetTickCount64();
        if (now < nextRead_) return;
        nextRead_ = now + 500;
        std::ifstream file(folder_ / "overhaul-session.tsv");
        std::string line;
        if (!std::getline(file, line)) {
            sessionOwned_ = false;
            return;
        }
        auto header = splitRow(line);
        sessionOwned_ = header.size() == 4 && header[3] == std::to_string(GetCurrentProcessId());
        if (!sessionOwned_) return;
        hubPid_ = std::strtoul(header[2].c_str(), nullptr, 10);
        token_ = header[0];
        message_ = header[1];
        std::vector<GarageRow> rows;
        while (rows.size() < 2048 && std::getline(file, line)) {
            auto fields = splitRow(line);
            if (fields.size() >= 3) rows.push_back({fields[0], fields[1], fields.size() >= 4 ? fields[3] : "",
                fields.size() >= 5 ? fields[4] : "", fields[2] == "1", fields.size() >= 6 && fields[5] == "1"});
        }
        rows_ = std::move(rows);
    }
    void send(const std::string& action, std::size_t index, const std::string& argument = {}) {
        if (!sessionOwned_ || token_.empty()) return;
        auto temporary = folder_ / "overhaul-session-request.tmp";
        auto target = folder_ / "overhaul-session-request.tsv";
        {
            std::ofstream file(temporary, std::ios::trunc);
            file << token_ << '\t' << GetTickCount64() << '\t' << action << '\t' << index << '\t' << argument << '\n';
            if (!file) return;
        }
        MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING);
    }

    std::filesystem::path folder_;
    std::shared_ptr<int> life_;
    std::string token_, message_, pendingContainer_;
    std::vector<GarageRow> rows_;
    ULONGLONG nextRead_ = 0;
    ULONGLONG traceUntil_ = 0;
    ULONGLONG titleTraceUntil_ = 0, importedMovieUntil_ = 0;
    std::map<std::string, unsigned> traceCounts_;
    DWORD hubPid_ = 0;
    std::size_t tab_ = 0, page_ = 0;
    bool keyWas_ = false, mouseWas_ = false, expanded_ = false;
    bool backWas_ = false, switchKeyWas_ = false, inventoryMenu_ = false, sessionOwned_ = false;
    std::uintptr_t rawMovie_ = 0, pendingMovie_ = 0, nativeMovie_ = 0;
    UnrealArray originalMovie_{};
    const unsigned char* patchedMovie_ = nullptr;
    const root_menu::Patch* activePatch_ = nullptr;
    bool nativeControlReady_ = false, menuLoaderInspected_ = false;
    std::string lastNativeMenuStatus_;
    bool trainingActive_ = false, trainingPreviousEnabled_ = false;
    ULONGLONG nextTrainingAttempt_ = 0, nextMenuProbe_ = 0, trainingTravelDeadline_ = 0;
    std::string trainingLook_, trainingPreviousCode_;
    bool previewing_ = false, savedEnabled_ = false;
    std::string savedCode_;
};

BAKKESMOD_PLUGIN(CareerSessionPlugin, "Overhaul Career Session", "0.2.4", 0)
