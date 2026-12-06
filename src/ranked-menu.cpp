#include <array>
#include <bit>
#include <chrono>
#include <random>
#include <ctime>
#include <Windows.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <map>
#include <utility>
#include <sstream>
#include <optional>
#include <string>
#include <vector>
#include "bakkesmod/plugin/bakkesmodplugin.h"
#include "bakkesmod/wrappers/MenuStackWrapper.h"

namespace {
struct Name { int index, number; };
struct Array { std::uintptr_t data; int count, capacity; };
struct CountParams { Name table; int value; };
struct IntParams { Name table; int row; Name column; int value; };
struct StringParams { Name table; int row; Name column; int padding; Array value; };
static_assert(sizeof(CountParams) == 12 && sizeof(IntParams) == 24 && sizeof(StringParams) == 40);

template<typename T> std::optional<T> read(std::uintptr_t address) {
    T value{};
    if (address < 0x10000 || !ReadProcessMemory(GetCurrentProcess(),
        reinterpret_cast<const void*>(address), &value, sizeof(value), nullptr)) return {};
    return value;
}
}

class NativeCareerRanked final : public BakkesMod::Plugin::BakkesModPlugin {
    static std::string canonicalId(std::string id) {
        std::transform(id.begin(), id.end(), id.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return id;
    }
    bool offline() {
        return !gameWrapper->IsInOnlineGame() && !gameWrapper->IsInFreeplay() &&
            !gameWrapper->IsInReplay() && !gameWrapper->GetGameEventAsServer();
    }
    Name findName(const char* label) {
        const int index = gameWrapper->GetFNameIndexByString(label);
        return index >= 0 && canonicalId(gameWrapper->GetFNameByIndex(index)) == canonicalId(label) ? Name{index, 0} : Name{-1, 0};
    }
    std::uintptr_t classOf(std::uintptr_t object) {
        return read<std::uintptr_t>(object + 0x50).value_or(0);
    }
    std::uintptr_t superOf(std::uintptr_t cls) {
        return read<std::uintptr_t>(cls + 0x80).value_or(0);
    }
    bool isKind(std::uintptr_t object, const char* type) {
        auto cls = classOf(object);
        for (unsigned depth = 0; cls && depth < 16; ++depth, cls = superOf(cls)) {
            if (objectName(cls) == type) return true;
        }
        return false;
    }
    std::uintptr_t objectProperty(std::uintptr_t object, const char* key) {
        auto cls = classOf(object);
        for (unsigned depth = 0; cls && depth < 16; ++depth, cls = superOf(cls)) {
            if (const auto offset = property(cls, key, 8)) {
                return read<std::uintptr_t>(object + *offset).value_or(0);
            }
        }
        return 0;
    }
    template<typename Params>
    bool callOn(std::uintptr_t receiver, const char* function, Params& args, std::size_t parameterSize) {
        auto cls = classOf(receiver);
        std::uintptr_t fn = 0;
        for (unsigned depth = 0; cls && !fn && depth < 16; ++depth, cls = superOf(cls)) fn = field(cls, function);
        if (!fn || objectName(classOf(fn)) != "Function" ||
            read<std::uint16_t>(fn + 0x146) != parameterSize) return false;
        const auto vtable = read<std::uintptr_t>(receiver).value_or(0);
        const auto address = read<std::uintptr_t>(vtable + 67 * sizeof(void*)).value_or(0);
        HMODULE module{};
        if (!address || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(address), &module)
            || module != GetModuleHandleW(nullptr)) return false;
        reinterpret_cast<void(*)(std::uintptr_t, std::uintptr_t, void*)>(address)(receiver, fn, &args);
        return true;
    }
    template<typename T>
    std::optional<int> inheritedProperty(std::uintptr_t cls, const char* key) {
        for (unsigned depth = 0; cls && depth < 16; ++depth, cls = superOf(cls)) {
            if (const auto offset = property(cls, key, sizeof(T))) return offset;
        }
        return {};
    }
    std::uintptr_t gfxObject(std::uintptr_t receiver, const wchar_t* member, const char* method = "GetObject") {
        if (!receiver) return 0;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; std::uintptr_t type, result; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, 0, 0};
        return callOn(receiver, method, args, sizeof(args)) ? args.result : 0;
    }
    std::uintptr_t gfxActionScriptObject(std::uintptr_t receiver, const wchar_t* method) {
        if (!receiver || objectName(classOf(receiver)) != "GFxObject") return 0;
        const auto length = static_cast<int>(std::wcslen(method) + 1);
        struct Params { Array path; std::uintptr_t result; };
        Params args{{reinterpret_cast<std::uintptr_t>(method), length, length}, 0};
        return callOn(receiver, "ActionScriptObject", args, sizeof(args)) ? args.result : 0;
    }
    std::optional<int> gfxInt(std::uintptr_t receiver, const wchar_t* member) {
        if (!receiver || objectName(classOf(receiver)) != "GFxObject") return {};
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; int result; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, 0};
        if (!callOn(receiver, "GetInt", args, offsetof(Params, result) + sizeof(args.result)) &&
            !callOn(receiver, "GetInt", args, sizeof(args))) return {};
        return args.result;
    }
    std::uintptr_t topScaleformScreen(std::uintptr_t menu, std::uintptr_t* uiMovie = nullptr,
            std::uintptr_t* screenManager = nullptr) {
        const auto shell = objectProperty(menu, "Shell");
        const auto offset = inheritedProperty<Array>(classOf(shell), "Movies");
        if (!offset) return 0;
        const auto list = read<Array>(shell + *offset);
        if (!list || !list->data || list->count < 1 || list->count > 32 || list->count > list->capacity) return 0;
        for (int i = 0; i < list->count; ++i) {
            const auto movie = read<std::uintptr_t>(list->data + i * sizeof(std::uintptr_t)).value_or(0);
            if (objectName(objectProperty(movie, "MovieInfo")) != "UIShell") continue;
            for (const auto* path : {L"_root.screenManager", L"screenManager", L"root.screenManager"}) {
                const auto manager = gfxObject(movie, path, "GetVariableObject");
                const auto screen = gfxActionScriptObject(manager, L"getTopScreen");
                if (screen) {
                    if (uiMovie) *uiMovie = movie;
                    if (screenManager) *screenManager = manager;
                    return screen;
                }
            }
        }
        return 0;
    }
    bool gfxSetBool(std::uintptr_t object, const wchar_t* member, bool enabled) {
        if (!object || objectName(classOf(object)) != "GFxObject") return false;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; std::uint32_t value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, enabled ? 1u : 0u};
        return callOn(object, "SetBool", args, offsetof(Params, value) + 1) ||
            callOn(object, "SetBool", args, offsetof(Params, value) + sizeof(args.value)) ||
            callOn(object, "SetBool", args, sizeof(args));
    }
    bool gfxSetString(std::uintptr_t object, const wchar_t* member, const wchar_t* value) {
        if (objectName(classOf(object)) != "GFxObject") return false;
        const auto memberLength = static_cast<int>(std::wcslen(member)+1);
        const auto valueLength = static_cast<int>(std::wcslen(value)+1);
        struct Setter { Array member, value; std::uint32_t context; };
        Setter args{{reinterpret_cast<std::uintptr_t>(member), memberLength, memberLength},
            {reinterpret_cast<std::uintptr_t>(value), valueLength, valueLength}, 0};
        return callOn(object, "SetString", args, offsetof(Setter, context)+1) ||
            callOn(object, "SetString", args, offsetof(Setter, context)+sizeof(args.context)) ||
            callOn(object, "SetString", args, sizeof(args));
    }
    bool gfxSetInt(std::uintptr_t object, const wchar_t* member, int value) {
        if (!object || objectName(classOf(object)) != "GFxObject") return false;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; int value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, value};
        return callOn(object, "SetInt", args, offsetof(Params, value) + sizeof(args.value)) ||
            callOn(object, "SetInt", args, sizeof(args));
    }
    bool gfxBool(std::uintptr_t object, const wchar_t* member) {
        if (!object || objectName(classOf(object)) != "GFxObject") return false;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; std::uint32_t value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, 0};
        return (callOn(object, "GetBool", args, offsetof(Params, value) + 1) ||
            callOn(object, "GetBool", args, offsetof(Params, value) + sizeof(args.value)) ||
            callOn(object, "GetBool", args, sizeof(args))) && (args.value & 1);
    }
    float gfxFloat(std::uintptr_t object, const wchar_t* member, float fallback) {
        if (objectName(classOf(object)) != "GFxObject") return fallback;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; float value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, fallback};
        return callOn(object, "GetFloat", args, offsetof(Params, value) + sizeof(args.value)) ||
            callOn(object, "GetFloat", args, sizeof(args)) ? args.value : fallback;
    }

    bool gfxSetFloat(std::uintptr_t object, const wchar_t* member, float value) {
        if (objectName(classOf(object)) != "GFxObject") return false;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; float value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, value};
        return callOn(object, "SetFloat", args, offsetof(Params, value) + sizeof(args.value)) ||
            callOn(object, "SetFloat", args, sizeof(args));
    }
    std::uintptr_t gfxElementObject(std::uintptr_t list, int index) {
        struct Params { int index; int padding; std::uintptr_t type, result; };
        Params args{index, 0, 0, 0};
        if (callOn(list, "GetElementObject", args, sizeof(args)) && args.result) return args.result;
        return gfxObject(list, std::to_wstring(index).c_str());
    }
    std::uintptr_t activeNativeMenu(std::uintptr_t stack) {
        std::uintptr_t movie = 0;
        const auto screen = topScaleformScreen(stack, &movie);
        for (const auto* path : {L"projectx.core.UIMenu", L"projectx.core::UIMenu"}) {
            const auto cls = gfxObject(movie, path, "GetVariableObject");
            if (const auto view = gfxActionScriptObject(cls, L"getActiveMenu")) return view;
        }
        return screen;
    }
    std::uintptr_t boundRow(std::uintptr_t ds, const char* tableId, const char* classId, int index = 0) {
        const auto cls = classOf(ds);
        if (objectName(cls) != "GFxDataStore_X") return 0;
        const auto tables = property(cls, "Tables", 16);
        const auto inner = read<std::uintptr_t>(field(cls, "Tables") + 0xC8).value_or(0);
        const auto tableType = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto stride = read<int>(inner + 0x74);
        const auto tableName = property(tableType, "Name", 8);
        const auto tableRows = property(tableType, "Rows", 16);
        const auto rowInner = read<std::uintptr_t>(field(tableType, "Rows") + 0xC8).value_or(0);
        const auto rowType = read<std::uintptr_t>(rowInner + 0xC8).value_or(0);
        const auto rowStride = read<int>(rowInner + 0x74).value_or(0);
        const auto bound = property(rowType, "BoundObject", 8);
        if (!tables || !tableName || !tableRows || !bound || !stride ||
            *stride < 40 || *stride > 512 || objectName(tableType) != "GFxDataStoreTable" ||
            objectName(rowType) != "GFxDataStoreRow") return 0;
        const auto list = read<Array>(ds + *tables);
        if (!list || list->count <= 0 || list->count > 4096 || list->capacity < list->count) return 0;
        for (int i = 0; i < list->count; ++i) {
            const auto table = list->data + i * *stride;
            const auto label = read<Name>(table + *tableName);
            if (!label || name(*label) != tableId) continue;
            const auto rows = read<Array>(table + *tableRows);
            if (!rows || index < 0 || index >= rows->count || rows->capacity < rows->count ||
                (index > 0 && (rowStride < *bound + 8 || rowStride > 512))) return 0;
            const auto object = read<std::uintptr_t>(rows->data + index * rowStride + *bound).value_or(0);
            return objectName(classOf(object)) == classId ? object : 0;
        }
        return 0;
    }
    std::uintptr_t findFromMenu(std::uintptr_t menu, const char* tableId, const char* classId) {
        return boundRow(objectProperty(objectProperty(menu, "Shell"), "DataStore"), tableId, classId);
    }
    std::string name(Name value) {
        if (value.index < 0 || value.index > 1000000) return "?";
        return gameWrapper->GetFNameByIndex(value.index);
    }
    std::string objectName(std::uintptr_t object) {
        const auto value = read<Name>(object + 0x48);
        return value ? name(*value) : "?";
    }
    std::uintptr_t field(std::uintptr_t owner, const std::string& wanted) {
        auto current = read<std::uintptr_t>(owner + 0x88).value_or(0);
        for (unsigned i = 0; current && i < 256; ++i) {
            if (objectName(current) == wanted) return current;
            current = read<std::uintptr_t>(current + 0x60).value_or(0);
        }
        return 0;
    }
    std::optional<int> property(std::uintptr_t owner, const char* key, int bytes) {
        const auto member = field(owner, key);
        if (!member || read<int>(member + 0x74) != bytes) return {};
        const auto offset = read<int>(member + 0x98);
        if (!offset || *offset < 0 || *offset > 4096) return {};
        return offset;
    }
    std::string session() {
        const auto path = folder_ / "overhaul-session.tsv";
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        if (error || size == 0 || size > 128 * 1024) return {};
        std::ifstream file(path, std::ios::binary);
        std::string contents{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
        const auto lineEnd = contents.find('\n');
        if (lineEnd == std::string::npos) return {};
        const auto header = contents.substr(0, lineEnd);
        const auto tab = header.rfind('\t');
        if (std::count(header.begin(), header.end(), '\t') != 3 ||
            header.substr(tab + 1) != std::to_string(GetCurrentProcessId())) return {};
        return contents;
    }
    bool sendRequest(const std::string& owner, const char* action, std::size_t index, const std::string& argument = {}) {
        const auto temp = folder_ / "overhaul-session-ranked-request.tmp";
        const auto target = folder_ / "overhaul-session-request.tsv";
        {
            std::ofstream file(temp, std::ios::trunc);
            file << owner << '\t' << GetTickCount64() << '\t' << action << '\t' << index;
            if (!argument.empty()) file << '\t' << argument;
            file << '\n';
            if (!file) return false;
        }
        return MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING) != FALSE;
    }
    struct ScaleformValue {
        std::uint8_t type;
        std::uint8_t pad[3];
        int boolean;
        float number;
        int integer;
        Array stringValue;
        std::uintptr_t texture;

        static ScaleformValue text(const wchar_t* value) {
            ScaleformValue out{};
            out.type = 4;
            const auto length = static_cast<int>(std::wcslen(value) + 1);
            out.stringValue = {reinterpret_cast<std::uintptr_t>(value), length, length};
            return out;
        }
        static ScaleformValue null() {
            ScaleformValue out{};
            out.type = 1;
            return out;
        }
        static ScaleformValue flag(bool value) {
            ScaleformValue out{};
            out.type = 5;
            out.boolean = value ? 1 : 0;
            return out;
        }
        static ScaleformValue whole(int value) {
            ScaleformValue out{};
            out.type = 3;
            out.integer = value;
            return out;
        }
        static ScaleformValue real(float value) {
            ScaleformValue out{};
            out.type = 2;
            out.number = value;
            return out;
        }
    };
    static_assert(sizeof(ScaleformValue) == 40);
    bool gfxInvoke(std::uintptr_t object, const wchar_t* method, const ScaleformValue* values, int n,
            bool* boolResult = nullptr, int* intResult = nullptr) {
        if (objectName(classOf(object)) != "GFxObject") return false;
        struct Invoke { Array method, args; ScaleformValue result; };
        static_assert(sizeof(Invoke) == 72);
        const auto fn = field(classOf(object), "Invoke");
        auto args = field(fn, "args");
        if (!args) args = field(fn, "Args");
        const auto inner = read<std::uintptr_t>(args + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        if (objectName(type) != "ASValue" || read<int>(inner + 0x74) != sizeof(ScaleformValue) ||
            property(type, "Type", 1) != 0 || property(type, "N", 4) != offsetof(ScaleformValue, number) ||
            property(fn, "ReturnValue", sizeof(ScaleformValue)) != offsetof(Invoke, result)) return false;
        for (int i = 0; i < n; ++i) {
            if (values[i].type == 3 && property(type, "I", 4) != offsetof(ScaleformValue, integer))
                return false;
            if (values[i].type == 4 && property(type, "S", sizeof(Array)) != offsetof(ScaleformValue, stringValue))
                return false;
        }
        const auto len = static_cast<int>(std::wcslen(method) + 1);
        Invoke params{{reinterpret_cast<std::uintptr_t>(method), len, len},
            {reinterpret_cast<std::uintptr_t>(values), n, n}, {}};
        if (!callOn(object, "Invoke", params, sizeof(params))) return false;
        if (boolResult) *boolResult = params.result.type == 5 && params.result.boolean != 0;
        if (intResult) {
            if (params.result.type == 3) *intResult = params.result.integer;
            else if (params.result.type == 2 && params.result.number >= -32768 && params.result.number <= 32767)
                *intResult = static_cast<int>(params.result.number);
        }
        return true;
    }

    struct Rating {
        int tier = 0, division = 0, mmr = 0;
        bool operator==(const Rating&) const = default;
    };
    static constexpr std::array<int, 3> playlists{13, 11, 10};
    static constexpr std::array<int, 3> displayModes{1, 2, 3};
    static constexpr auto clickEvent = "Function TAGame.GFxData_MenuTree_TA.OnChildNodeClicked";
    static constexpr auto pageEvent = "Function TAGame.GFxData_MenuTree_TA.OnPageChanged";
    static constexpr auto xpEvent = "Function TAGame.GFxData_MenuTreeNode_TA.CanShowEngagementEventType";
    static constexpr auto readyEvent = "Function TAGame.GFxData_GameEvent_TA.SetReadyToPlay";
    static constexpr auto pauseOpen = "Function TAGame.GFxData_GameEvent_TA.OnOpenMidgameMenu";
    static constexpr auto pauseClose = "Function TAGame.GFxData_GameEvent_TA.OnCloseMidgameMenu";
    static constexpr auto forfeitEvent = "Function TAGame.GFxShell_TA.VoteToForfeit";
    static constexpr std::array forfeitFlags{"bRankedMatch", "bForfeitVoteAllowed", "bCanVoteToForfeit"};
    std::uintptr_t forfeitStore_ = 0;
    std::array<bool, forfeitFlags.size()> previousForfeitFlags_{};
    std::shared_ptr<int> life_;
    std::filesystem::path folder_;
    std::optional<std::filesystem::file_time_type> ratingsStamp_;
    std::array<Rating, 3> ratings_{};
    std::array<int, 3> nodeRows_{};
    std::map<std::pair<int, int>, int> localNodes_;
    std::string owner_, phase_;
    std::uintptr_t tree_ = 0;
    std::uintptr_t errorStore_ = 0;
    std::wstring previousError_;
    std::uintptr_t tiles_ = 0;
    bool layoutDirty_ = true, nodesDirty_ = true, mouseDown_ = false, acceptDown_ = false;
    int pressedTile_ = -1;
    int confirmKeys_[2]{};
    ULONGLONG nextLayout_ = 0, nextNodeCheck_ = 0;
    std::array<int, 4> people_{};
    int displayedSlot_ = -2;
    int hoveredSlot_ = -1;
    std::uintptr_t countersPage_ = 0;
    std::uintptr_t populationStore_ = 0;
    int savedPopulation_ = -1;
    POINT pointer_{};
    ULONGLONG nextHover_ = 0, pageOpenedAt_ = GetTickCount64();
    ULONGLONG nextPoll_ = 0, requestUntil_ = 0;
    bool cancelHeld_ = false, menuLogged_ = false;
    int cancelKeys_[2]{};
    std::uintptr_t resultServer_ = 0;
    ULONGLONG nextResultRead_ = 0, nextResultLayout_ = 0;
    float resultWidth_ = 0, resultHeight_ = 0;
    int resultLayoutAttempts_ = 0;
    std::uint64_t lastResultExpiry_ = 0;
    std::uintptr_t rankedStore_ = 0;
    std::wstring previousCardTitle_, projectedCardTitle_;
    int titleRow_ = -1;
    ULONGLONG leaveAt_ = 0;
    int resultMode_ = 0;
    std::string resultOwner_;
    struct RematchRequest { std::string owner; int mode; ULONGLONG expires; };
    std::optional<RematchRequest> rematch_;
    struct ResultRating {
        bool local;
        int mmr, previous, tier, oldTier, division;
        std::string title, name;
    };
    std::vector<ResultRating> resultRatings_;
    struct ResultBadge { float x, y, rowPitch; int tier, mmr, delta; };
    std::vector<ResultBadge> resultBadges_;
    bool scoreboardVisible_ = false;
    bool readyRenamed_ = false, resultInitialized_ = false, resultDecorated_ = false;

    bool setNumber(std::uintptr_t store, const char* table, int row, const char* column, int value,
            const char* setter = "SetIntValue") {
        const auto tableId = findName(table);
        const auto columnId = findName(column);
        if (!isKind(store, "GFxDataStore_X") || tableId.index < 0 || columnId.index < 0 || row < 0) return false;
        CountParams count{tableId, 0};
        if (!callOn(store, "GetRowCount", count, sizeof(count)) || row >= count.value) return false;
        IntParams args{tableId, row, columnId, value};
        return callOn(store, setter, args, sizeof(args));
    }

    bool setFlag(std::uintptr_t store, const char* table, int row, const char* column, bool value) {
        return setNumber(store, table, row, column, value ? 1 : 0, "SetBoolValue");
    }

    ScaleformValue cell(std::uintptr_t store, const char* table, int row, const char* column) {
        struct Params { Name table; int row; Name column; int padding; ScaleformValue value; };
        Params args{findName(table), row, findName(column), 0, {}};
        if (row >= 0 && args.table.index >= 0 && args.column.index >= 0)
            callOn(store, "GetValue", args, sizeof(args));
        return args.value;
    }

    struct RankedArm { std::string owner; std::uint64_t fixture; };

    std::optional<RankedArm> rankedArm(ServerWrapper& server) {
        if (!server || server.GetbMatchEnded() || server.GetbNoContest() || gameWrapper->IsInOnlineGame() ||
            gameWrapper->IsInFreeplay() || gameWrapper->IsInReplay()) return {};
        std::ifstream input(folder_ / "overhaul-ranked-arm.tsv");
        std::string owner;
        DWORD pid = 0;
        std::uint64_t fixture = 0, expires = 0;
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        if (!(input >> owner >> pid >> fixture >> expires) || pid != GetCurrentProcessId() ||
            !fixture || now < 0 || expires <= static_cast<std::uint64_t>(now) ||
            !session().starts_with(owner + '\t')) return {};
        return RankedArm{std::move(owner), fixture};
    }

    void restoreForfeitMenu() {
        const auto store = std::exchange(forfeitStore_, 0);
        for (std::size_t i = 0; store && i < forfeitFlags.size(); ++i)
            setFlag(store, "GameEvent", 0, forfeitFlags[i], previousForfeitFlags_[i]);
    }

    void enableForfeitMenu(std::uintptr_t data) {
        auto server = gameWrapper->GetGameEventAsServer();
        if (forfeitStore_ || !rankedArm(server)) return;
        const auto store = objectProperty(objectProperty(data, "Shell"), "DataStore");
        if (!isKind(store, "GFxDataStore_X")) return;
        for (std::size_t i = 0; i < forfeitFlags.size(); ++i)
            previousForfeitFlags_[i] = cell(store, "GameEvent", 0, forfeitFlags[i]).boolean != 0;
        forfeitStore_ = store;
        for (const auto* flag : forfeitFlags) setFlag(store, "GameEvent", 0, flag, true);
    }

    void forfeitRanked() {
        auto server = gameWrapper->GetGameEventAsServer();
        const auto arm = rankedArm(server);
        if (!arm) return;
        auto controller = gameWrapper->GetPlayerController();
        if (!controller) return;
        auto pri = controller.GetPRI();
        if (!pri || pri.IsSpectator() || pri.GetTeamNum() > 1) return;
        auto teams = server.GetTeams();
        if (teams.Count() != 2) return;
        auto team = teams.Get(0);
        if (!team || team.GetTeamNum() != pri.GetTeamNum()) team = teams.Get(1);
        if (!team || team.GetTeamNum() != pri.GetTeamNum() || team.GetbForfeit()) return;

        const auto target = folder_ / "overhaul-ranked-forfeit.tsv";
        const auto temp = folder_ / "overhaul-ranked-forfeit.tmp";
        {
            std::ofstream output(temp, std::ios::trunc);
            output << arm->owner << '\t' << GetCurrentProcessId() << '\t' << arm->fixture << '\n';
            output.close();
            if (!output) return;
        }
        if (!MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) return;
        restoreForfeitMenu();
        int unused = 0;
        if (!callOn(team.memory_address, "Forfeit", unused, 0) || !team.GetbForfeit()) {
            std::error_code error;
            std::filesystem::remove(target, error);
            return;
        }
        // The native replay state can defer ending the game after Team.Forfeit.
        if (!server.GetbMatchEnded()) server.EndGame();
        auto winner = server.GetMatchWinner();
        if (server.GetbMatchEnded() && winner && winner.GetTeamNum() != team.GetTeamNum()) {
            std::ofstream output(temp, std::ios::trunc);
            output << arm->owner << '\t' << GetCurrentProcessId() << '\t' << arm->fixture << '\t'
                << team.GetScore() << '\t' << winner.GetScore() << '\n';
            output.close();
            if (output && MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
                cvarManager->log("Overhaul ranked: confirmed forfeit result for fixture " + std::to_string(arm->fixture));
        }
        cvarManager->log("Overhaul ranked: local forfeit for fixture " + std::to_string(arm->fixture));
    }

    int numberCell(std::uintptr_t store, const char* table, int row, const char* column) {
        const auto value = cell(store, table, row, column);
        if (value.type == 2 && value.number >= -10000000 && value.number <= 10000000)
            return static_cast<int>(value.number);
        return value.type == 3 || value.type == 7 ? value.integer : -1;
    }

    std::wstring stringCell(std::uintptr_t store, const char* table, int row, const char* column) {
        const auto value = cell(store, table, row, column);
        return value.type == 4 ? copyString(value.stringValue) : std::wstring{};
    }

    std::wstring copyString(const Array& str) {
        if (str.count < 2 || str.count > 240 || str.capacity < str.count) return {};
        std::wstring text(str.count, L'\0');
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(str.data),
            text.data(), text.size() * sizeof(wchar_t), nullptr) || text.back() != L'\0') return {};
        text.pop_back();
        return text;
    }

    std::wstring gfxText(std::uintptr_t object, const wchar_t* member) {
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path, result; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, {}};
        return callOn(object, "GetString", args, sizeof(args)) ? copyString(args.result) : std::wstring{};
    }

    bool setString(std::uintptr_t store, const char* table, const char* column, const std::wstring& value,
            int row = 0) {
        const auto binding = findName(table);
        const auto fieldName = findName(column);
        if (!isKind(store, "GFxDataStore_X") || binding.index < 0 || fieldName.index < 0) return false;
        const int length = static_cast<int>(value.size() + 1);
        StringParams args{binding, row, fieldName, 0, {reinterpret_cast<std::uintptr_t>(value.c_str()), length, length}};
        return callOn(store, "SetStringValue", args, sizeof(args));
    }

    bool loadResult() {
        const auto snapshot = session();
        if (snapshot.empty()) return false;
        const auto owner = snapshot.substr(0, snapshot.find('\t'));
        std::ifstream input(folder_ / "overhaul-ranked-result.tsv");
        std::string line, token, pid;
        if (!std::getline(input, line)) return false;
        std::istringstream header(line);
        std::uint64_t expires = 0;
        int mode = 0;
        if (!(header >> token >> pid >> mode >> expires) || token != owner ||
            pid != std::to_string(GetCurrentProcessId()) || mode < 1 || mode > 3) return false;
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        if (now < 0 || expires < static_cast<std::uint64_t>(now) || expires == lastResultExpiry_) return false;
        std::vector<ResultRating> ratings;
        while (ratings.size() < static_cast<std::size_t>(mode * 2) && std::getline(input, line)) {
            std::istringstream row(line);
            ResultRating rating{};
            std::string title, name;
            if (!(row >> rating.local >> rating.mmr >> rating.previous >> rating.tier >> rating.oldTier >> rating.division) ||
                row.get() != '\t' || !std::getline(row, title, '\t') || !std::getline(row, name) ||
                rating.tier < 1 || rating.tier > 22 || rating.oldTier < 1 || rating.oldTier > 22 ||
                rating.mmr < 0 || rating.mmr > 4000 || rating.previous < 0 || rating.previous > 4000 ||
                rating.division < 0 || rating.division > 4 || name.empty() || name.size() > 240) return false;
            rating.title = std::move(title);
            rating.name = std::move(name);
            ratings.push_back(std::move(rating));
        }
        if (ratings.size() != static_cast<std::size_t>(mode * 2) || !ratings.front().local) return false;
        resultRatings_ = std::move(ratings);
        lastResultExpiry_ = expires;
        resultOwner_ = owner;
        resultMode_ = mode;
        return true;
    }

    void clearRankedPresentation() {
        if (rankedStore_ && isKind(rankedStore_, "GFxDataStore_X")) {
            if (titleRow_ >= 0 && stringCell(rankedStore_, "PlayerTitlesPlayerTitles", titleRow_, "Text") == projectedCardTitle_)
                setString(rankedStore_, "PlayerTitlesPlayerTitles", "Text", previousCardTitle_, titleRow_);
        }
        rankedStore_ = 0;
        titleRow_ = -1;
    }

    void layoutResult(ServerWrapper& server, std::uintptr_t scoreboard, float width, float height) {
        struct Player { const ResultRating* rating; int score; bool mvp; };
        std::array<std::vector<Player>, 2> teams;
        auto controller = gameWrapper->GetPlayerController();
        const auto local = controller ? controller.GetPRI().memory_address : 0;
        auto players = server.GetPRIs();
        for (int i = 0; i < players.Count(); ++i) {
            auto player = players.Get(i);
            if (!player || player.IsSpectator() || player.GetTeamNum() > 1) continue;
            const auto name = player.GetPlayerName().ToString();
            const auto match = std::find_if(resultRatings_.begin(), resultRatings_.end(), [&](const auto& rating) {
                return rating.local ? player.memory_address == local : player.memory_address != local && rating.name == name;
            });
            if (match != resultRatings_.end())
                teams[player.GetTeamNum()].push_back({&*match, player.GetMatchScore(), bool(player.GetbMatchMVP())});
        }
        resultBadges_.clear();
        std::array<int, 2> scores{};
        auto nativeTeams = server.GetTeams();
        for (int i = 0; i < nativeTeams.Count(); ++i) {
            auto team = nativeTeams.Get(i);
            if (team && team.GetTeamNum() < scores.size()) scores[team.GetTeamNum()] = team.GetScore();
        }
        auto nativeWinner = server.GetMatchWinner();
        const int winner = nativeWinner ? nativeWinner.GetTeamNum() : scores[1] > scores[0] ? 1 : 0;
        // The native endgame table is centered with a fixed offset in UI units.
        // Its avatar column starts at x=655 in the 1920x1080 layout; scale
        // the center-to-column distance with UI height at other aspect ratios.
        constexpr float centerToAvatar = 305.0f / 1080.0f;
        const auto rowEdge = width > 0 && height > 0 ? 0.5f - height * centerToAvatar / width : 0.341f;
        for (int team = 0; team < 2; ++team) {
            const auto nativeTeam = gfxObject(scoreboard, team == 0 ? L"team0View" : L"team1View");
            const auto index = gfxInt(nativeTeam, L"teamIndex").value_or(team);
            if (index < 0 || index > 1) continue;
            auto& rows = teams[index];
            std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
                if (a.mvp != b.mvp) return a.mvp;
                if (a.score != b.score) return a.score > b.score;
                return canonicalId(a.rating->name) < canonicalId(b.rating->name);
            });
            constexpr float nativeRowPitch = 38.0f;
            const auto [firstRowY, teamScaleY] = toStageAxis(nativeTeam, 51.0f, false);
            for (std::size_t row = 0; row < rows.size(); ++row) {
                const auto& rating = *rows[row].rating;
                const auto y = height > 0 && nativeTeam ?
                    (firstRowY + nativeRowPitch * teamScaleY * static_cast<float>(row)) / height : 0.f;
                const auto fallback = (309 + (index == winner ? 0 : 88 + 57 * resultMode_) + 57 * row) / 1080.f;
                const bool hasTeamGeometry = y > 0.18f && y < 0.8f;
                resultBadges_.push_back({rowEdge, hasTeamGeometry ? y : fallback,
                    hasTeamGeometry ? nativeRowPitch * teamScaleY / height : 57.0f / 1080.0f,
                    rating.tier, rating.mmr, rating.mmr - rating.previous});
            }
        }
    }

    bool renameReady(std::uintptr_t view) {
        const auto stage = gfxObject(view, L"stage");
        for (const auto button : {gfxObject(view, L"currentFocus"), gfxObject(stage, L"focus"),
                 gfxObject(view, L"m_readyButton")}) {
            const auto field = gfxObject(button, L"textField");
            if (!button || (gfxText(button, L"label") != L"READY" && gfxText(field, L"text") != L"READY")) continue;
            if (!gfxSetString(button, L"label", L"PLAY AGAIN")) continue;
            gfxSetString(field, L"text", L"PLAY AGAIN");
            gfxSetString(button, L"desc", L"Search again in the same playlist");
            cvarManager->log("Overhaul ranked: relabelled the native Ready control");
            return true;
        }
        return false;
    }

    static constexpr auto rankChangeName = L"OverhaulPostRankChange";

    void setResultVisibility(std::uintptr_t view, bool visible) {
        for (std::size_t row = 0; row < resultBadges_.size(); ++row) {
            const auto suffix = std::to_wstring(row);
            gfxSetBool(gfxObject(view, (L"OverhaulPostRank" + suffix).c_str()), L"visible", visible);
            gfxSetBool(gfxObject(view, (L"OverhaulPostMmr" + suffix).c_str()), L"visible", visible);
        }
        gfxSetBool(gfxObject(view, rankChangeName), L"visible", visible);
    }

    bool showNativeResult(std::uintptr_t view, float width, float height) {
        const auto [originX, scaleX] = toStageX(view, 0);
        const auto [originY, scaleY] = toStageAxis(view, 0, false);
        if (width <= 0 || height <= 0 || scaleX <= 0 || scaleY <= 0 || resultBadges_.empty()) return false;
        const auto position = [&](auto clip, float x, float y) {
            gfxSetFloat(clip, L"x", (x * width - originX) / scaleX);
            gfxSetFloat(clip, L"y", (y * height - originY) / scaleY);
            gfxSetBool(clip, L"mouseEnabled", false);
            gfxSetBool(clip, L"mouseChildren", false);
        };
        const auto setRank = [&](auto clip, int tier) {
            const auto icon = gfxObject(clip, L"oldRankIcon");
            if (!icon) return std::uintptr_t{0};
            const auto frame = L"SkillRank_" + std::to_wstring(tier);
            const auto arg = ScaleformValue::text(frame.c_str());
            gfxInvoke(icon, L"gotoAndStop", &arg, 1);
            gfxSetBool(icon, L"visible", true);
            for (const auto* field : {L"labelTextfield", L"oldRankNameLabel", L"newRankNameLabel", L"divisionAnim",
                     L"newRankIcon", L"rankIconGlow", L"oldTournamentRankIcon", L"newTournamentRankIcon"})
                gfxSetBool(gfxObject(clip, field), L"visible", false);
            return icon;
        };
        std::size_t shown = 0;
        for (std::size_t row = 0; row < resultBadges_.size(); ++row) {
            const auto suffix = std::to_wstring(row);
            const auto iconName = L"OverhaulPostRank" + suffix;
            const auto mmrName = L"OverhaulPostMmr" + suffix;
            const auto& badge = resultBadges_[row];
            const auto clip = attachRankClip(view, iconName.c_str(), L"RankStatusViewMovie");
            const auto mmr = attachRankClip(view, mmrName.c_str(), L"RankNameLabel");
            const auto icon = setRank(clip, badge.tier);
            if (!icon || !mmr) continue;
            // Scale the outer clip so the rank frame's timeline cannot overwrite the size.
            const auto iconWidth = gfxFloat(icon, L"width", 0);
            const auto badgeScale = iconWidth > 0
                ? std::clamp(width * 0.052f / (scaleX * iconWidth), 0.17f, 0.68f) : 0.48f;
            gfxSetFloat(clip, L"scaleX", badgeScale);
            gfxSetFloat(clip, L"scaleY", badgeScale);
            const auto iconCenter = badge.x - 0.027f;
            const auto iconAnchorY = badge.y - gfxFloat(icon, L"y", 0) * badgeScale * scaleY / height;
            position(clip, iconCenter - gfxFloat(icon, L"x", 0) * badgeScale * scaleX / width, iconAnchorY);
            gfxSetBool(clip, L"visible", true);
            // pixelBounds includes the registration offset and glow in the native rank art.
            const auto bounds = gfxObject(gfxObject(icon, L"transform"), L"pixelBounds");
            const auto boundsWidth = gfxFloat(bounds, L"width", 0);
            const auto boundsHeight = gfxFloat(bounds, L"height", 0);
            constexpr float avatarGap = 0.006f;
            constexpr float numberGap = 0.005f;
            constexpr float defaultEmblemWidth = 0.028f;
            const auto emblemRight = badge.x - avatarGap;
            auto textEdge = emblemRight - defaultEmblemWidth - numberGap;
            float iconY = (iconAnchorY * height - originY) / scaleY;
            if (boundsWidth > 0 && boundsWidth < width * 0.12f && boundsHeight > 0 && boundsHeight < height * 0.12f) {
                const auto right = (gfxFloat(bounds, L"x", 0) + boundsWidth) / width;
                const auto centerY = (gfxFloat(bounds, L"y", 0) + boundsHeight * 0.5f) / height;
                if (std::abs(right - badge.x) < 0.12f && std::abs(centerY - badge.y) < 0.08f) {
                    gfxSetFloat(clip, L"x", gfxFloat(clip, L"x", 0) + (emblemRight - right) * width / scaleX);
                    textEdge = emblemRight - std::max(defaultEmblemWidth, boundsWidth / width) - numberGap;
                    iconY += (badge.y - centerY) * height / scaleY;
                }
            }
            // Scaleform's reported rectangle includes transparent art. At the native
            // 38-unit pitch the visible emblem center is 9.75 units below its anchor.
            constexpr float emblemCenterOffset = 9.75f / 38.0f;
            gfxSetFloat(clip, L"y", iconY - badge.rowPitch * emblemCenterOffset * height / scaleY);
            const auto delta = (badge.delta >= 0 ? L"+" : L"") + std::to_wstring(badge.delta);
            const auto color = badge.delta < 0 ? L"#FE4A4A" : badge.delta > 0 ? L"#FFED83" : L"#FFFFFF";
            // Use the game's embedded bold face at the same size for MMR and delta.
            const auto text = std::wstring(L"<font face='$SmallBoldFont' size='16'><font color='") + color +
                L"'>" + delta + L"</font>&nbsp;&nbsp;<font color='#FFFFFF'>" +
                std::to_wstring(badge.mmr) + L"</font></font>";
            gfxSetString(mmr, L"htmlText", text.c_str());
            const auto field = gfxObject(mmr, L"textField");
            // The edit field's bounds cancel its timeline offset inside RankNameLabel.
            const auto textRight = gfxFloat(field, L"textWidth", 63.0f) + 2.0f;
            const auto textCenter = gfxFloat(field, L"textHeight", 16.0f) * 0.5f + 2.0f;
            // The ink center of SmallBoldFont sits 7 units above the measured
            // line-box center. Keep the existing size and move the baseline.
            constexpr float glyphCenterOffset = 7.0f / 38.0f;
            position(mmr, textEdge - textRight * scaleX / width,
                badge.y + badge.rowPitch * glyphCenterOffset - textCenter * scaleY / height);
            gfxSetBool(mmr, L"visible", true);
            ++shown;
        }
        const auto& player = resultRatings_.front();
        bool changeShown = true;
        if (player.tier != player.oldTier) {
            const bool promoted = player.tier > player.oldTier;
            const auto panel = attachRankClip(view, rankChangeName, L"RankStatusViewMovie");
            changeShown = setRank(panel, player.tier) != 0;
            if (changeShown) {
                position(panel, 0.46f, 0.86f);
                const auto title = gfxObject(panel, L"oldRankNameLabel");
                const auto status = gfxObject(panel, L"labelTextfield");
                const auto rank = std::wstring(player.title.begin(), player.title.end());
                gfxSetString(title, L"text", rank.c_str());
                gfxSetString(status, L"htmlText", promoted ? L"<font color='#9EFBAB'>PROMOTION</font>"
                    : L"<font color='#FF7979'>DEMOTION</font>");
                gfxSetBool(title, L"visible", true);
                gfxSetBool(status, L"visible", true);
                const auto divisionGroup = gfxObject(panel, L"divisionAnim");
                gfxSetBool(divisionGroup, L"visible", player.division > 0);
                if (player.division > 0) {
                    constexpr const wchar_t* roman[] = {L"I", L"II", L"III", L"IV"};
                    const auto text = std::wstring(L"DIVISION ") + roman[player.division - 1];
                    const auto oldDivision = gfxObject(divisionGroup, L"oldDivisionLabel");
                    gfxSetString(oldDivision, L"text", text.c_str());
                    gfxSetBool(oldDivision, L"visible", true);
                    gfxSetBool(gfxObject(divisionGroup, L"newDivisionLabel"), L"visible", false);
                }
                gfxSetBool(panel, L"visible", true);
                gfxSetFloat(panel, L"alpha", 1);
            }
        } else gfxSetBool(gfxObject(view, rankChangeName), L"visible", false);
        return shown == resultRatings_.size() && changeShown;
    }

    void updateResult(ServerWrapper& server, std::uintptr_t stack, ULONGLONG now) {
        if (server.memory_address != resultServer_) {
            if (now < nextResultRead_) return;
            nextResultRead_ = now + 800;
            if (!loadResult()) return;
            resultServer_ = server.memory_address;
            leaveAt_ = nextResultLayout_ = 0;
            resultWidth_ = resultHeight_ = 0;
            resultLayoutAttempts_ = 0;
            resultBadges_.clear();
            readyRenamed_ = resultInitialized_ = resultDecorated_ = scoreboardVisible_ = false;
        }
        if (leaveAt_ && now + 750 >= leaveAt_) {
            leaveAt_ = 0;
            cvarManager->executeCommand("unreal_command \"disconnect\"");
            return;
        }
        const auto view = activeNativeMenu(stack);
        const auto label = gfxObject(view, L"nextMatchLabelTextField");
        const auto time = gfxObject(view, L"nextMatchTimeTextField");
        if (!label || !time) return;
        if (!readyRenamed_) readyRenamed_ = renameReady(view);
        const auto scoreboard = gfxObject(view, L"scoreboardView");
        const auto scoreboardAlpha = scoreboard ? gfxFloat(scoreboard, L"alpha", 1) : 0.f;
        const bool visible = scoreboardAlpha > 0.5f;
        // Take the row positions after the native entrance tween.
        if (scoreboardAlpha >= 0.99f && now >= nextResultLayout_) {
            const auto stage = gfxObject(view, L"stage");
            const auto width = gfxFloat(stage, L"stageWidth", 0);
            const auto height = gfxFloat(stage, L"stageHeight", 0);
            if (width != resultWidth_ || height != resultHeight_ ||
                (resultDecorated_ && !gfxObject(view, L"OverhaulPostMmr0"))) {
                resultWidth_ = width;
                resultHeight_ = height;
                resultDecorated_ = false;
                resultLayoutAttempts_ = 0;
            }
            if (!resultDecorated_ && width > 0 && height > 0 && resultLayoutAttempts_ < 3) {
                ++resultLayoutAttempts_;
                nextResultLayout_ = now + 1800;
                const auto started = std::chrono::steady_clock::now();
                layoutResult(server, scoreboard, width, height);
                resultDecorated_ = showNativeResult(view, width, height);
                if (resultDecorated_ || resultLayoutAttempts_ == 3) {
                    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - started).count();
                    cvarManager->log(std::string("Overhaul ranked: ") +
                        (resultDecorated_ ? "built native result" : "native result partially available") +
                        " for " + std::to_string(resultBadges_.size()) + " players in " + std::to_string(elapsed) + " ms");
                }
            }
        }
        if (visible != scoreboardVisible_ && !resultBadges_.empty()) setResultVisibility(view, visible);
        scoreboardVisible_ = visible;
        if (!resultInitialized_) {
            const auto store = objectProperty(objectProperty(stack, "Shell"), "DataStore");
            if (!store) return;
            resultInitialized_ = true;
            rankedStore_ = store;
            CountParams count{findName("PlayerInfo"), 0};
            if (callOn(store, "GetRowCount", count, sizeof(count))) {
                for (int row = 0; row < std::min(count.value, 16); ++row) {
                    setFlag(store, "PlayerInfo", row, "bReady", false);
                    const bool local = cell(store, "PlayerInfo", row, "bLocalPlayer").boolean != 0;
                    if (local && titleRow_ < 0 && store == rankedStore_) {
                        const auto title = stringCell(store, "PlayerInfo", row, "XPTitle");
                        const int selected = numberCell(store, "PlayerTitles", 0, "SelectedTitle");
                        if (!title.empty() && selected >= 0 && selected < 3000) {
                            previousCardTitle_ = stringCell(store, "PlayerTitlesPlayerTitles", selected, "Text");
                            if (setString(store, "PlayerTitlesPlayerTitles", "Text", title, selected)) {
                                titleRow_ = selected;
                                projectedCardTitle_ = title;
                            }
                        }
                    }
                }
            }
            const int remaining = numberCell(store, "GameEvent", 0, "TimeToNextMatch");
            if (!leaveAt_) leaveAt_ = now + static_cast<ULONGLONG>(remaining > 0 ? std::min(remaining, 120) : 28) * 1000;
        }
        if (leaveAt_ && gfxText(label, L"text") != L"LEAVING IN") {
            gfxSetString(label, L"text", L"LEAVING IN");
            gfxSetFloat(time, L"x", gfxFloat(label, L"x", 0) + gfxFloat(label, L"textWidth", 90) + 6);
        }
    }

    void clearCompetitiveError(std::uintptr_t store) {
        const auto value = cell(store, "Matchmaking", 0, "OnlineStatusError");
        if (value.type != 4 || value.stringValue.count <= 1 || value.stringValue.count > 1024 ||
            value.stringValue.capacity < value.stringValue.count) return;
        std::wstring original(value.stringValue.count, L'\0');
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(value.stringValue.data),
            original.data(), original.size() * sizeof(wchar_t), nullptr) || original.back() != L'\0') return;
        original.pop_back();
        if (setString(store, "Matchmaking", "OnlineStatusError", L"")) {
            previousError_ = std::move(original);
            errorStore_ = store;
        }
    }

    void restoreCompetitiveError() {
        const auto store = std::exchange(errorStore_, 0);
        if (!store) return;
        const auto current = cell(store, "Matchmaking", 0, "OnlineStatusError");
        if (current.type == 4 && current.stringValue.count <= 1)
            setString(store, "Matchmaking", "OnlineStatusError", previousError_);
        previousError_.clear();
    }

    void enableNode(std::uintptr_t store, int row) {
        const auto native = boundRow(store, "MenuTreePlaylistNode", "GFxData_MenuTreeNode_Playlist_TA", row);
        if (native) {
            std::array<unsigned char, 64> empty{};
            const auto fn = field(superOf(classOf(native)), "SetBanner");
            const auto size = read<std::uint16_t>(fn + 0x146).value_or(0);
            if (size >= 32 && size <= empty.size()) callOn(native, "SetBanner", empty, size);
        }
        setFlag(store, "MenuTreePlaylistNode", row, "bEnabled", true);
        setFlag(store, "MenuTreePlaylistNode", row, "bLocked", false);
        setNumber(store, "MenuTreePlaylistNode", row, "BannerType", 0);
        setString(store, "MenuTreePlaylistNode", "BannerTitle", L"", row);
        setString(store, "MenuTreePlaylistNode", "BannerBody", L"", row);
        setString(store, "MenuTreePlaylistNode", "Title", L"", row);
        setString(store, "MenuTreePlaylistNode", "SecondaryTitle", L"", row);
    }

    bool isCompetitive(std::uintptr_t tree) {
        unsigned value = 0;
        return (callOn(tree, "IsRankedView", value, 1) || callOn(tree, "IsRankedView", value, 4)) && (value & 1);
    }

    struct PlaylistNode { Name id; int row; };
    std::optional<std::array<PlaylistNode, 3>> rankedNodes(std::uintptr_t tree) {
        const auto cls = classOf(tree);
        const auto nodesOffset = property(cls, "NodesData", sizeof(Array));
        const auto inner = read<std::uintptr_t>(field(cls, "NodesData") + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto stride = read<int>(inner + 0x74).value_or(0);
        const auto nodeOffset = property(type, "Node", sizeof(std::uintptr_t));
        const auto idOffset = property(type, "NodeID", sizeof(Name));
        if (!nodesOffset || objectName(type) != "MenuTreeNodeData" || !nodeOffset || !idOffset ||
            stride < 32 || stride > 128 || *nodeOffset + 8 > stride || *idOffset + 8 > stride) return {};
        const auto nodes = read<Array>(tree + *nodesOffset);
        if (!nodes || nodes->count < 4 || nodes->count > 64 || nodes->capacity < nodes->count) return {};
        std::array<PlaylistNode, 3> result{};
        for (std::size_t i = 0; i < result.size(); ++i) {
            const auto cell = nodes->data + (i + 1) * stride;
            const auto id = read<Name>(cell + *idOffset);
            const auto node = read<std::uintptr_t>(cell + *nodeOffset).value_or(0);
            if (!id || id->index <= 0 || !isKind(node, "MenuTreeNode_Playlist_TA")) return {};
            const auto playlist = objectProperty(node, "Playlist");
            const auto idField = property(classOf(playlist), "Id", sizeof(int));
            const auto realPlaylist = idField ? read<int>(playlist + *idField).value_or(0) : 0;
            if (realPlaylist > 0 && realPlaylist != playlists[i]) return {};
            struct Params { Name id; int row; };
            Params args{*id, -1};
            if (!callOn(tree, "GetNodeRowIndex", args, sizeof(args)) || args.row < 0) return {};
            result[i] = {*id, args.row};
        }
        return result;
    }

    bool loadRatings() {
        const auto path = folder_ / "overhaul-ranked-ratings.tsv";
        std::error_code error;
        const auto stamp = std::filesystem::last_write_time(path, error);
        if (error || ratingsStamp_ == stamp) return false;
        std::ifstream input(path);
        std::string line;
        if (!std::getline(input, line) || line != owner_ + '\t' + std::to_string(GetCurrentProcessId())) return false;
        std::array<Rating, 3> updated{};
        for (int i = 0; i < 3 && std::getline(input, line); ++i) {
            std::istringstream row(line);
            std::string type;
            int playlist;
            Rating rating;
            if (!(row >> type >> playlist >> rating.tier >> rating.division >> rating.mmr) || type != "ranked-rating" ||
                rating.tier < 1 || rating.tier > 22 || rating.division < 0 || rating.division > 3 ||
                rating.mmr < 0 || rating.mmr > 4000) continue;
            const auto position = std::find(playlists.begin(), playlists.end(), playlist);
            if (position != playlists.end()) updated[position - playlists.begin()] = rating;
        }
        ratingsStamp_ = stamp;
        if (updated == ratings_) return false;
        ratings_ = updated;
        return true;
    }

    void renderRank(std::uintptr_t view, int slot) {
        const auto& rating = ratings_[slot];
        if (!rating.tier) return;
        constexpr const wchar_t* groups[] = {L"BRONZE", L"SILVER", L"GOLD", L"PLATINUM",
            L"DIAMOND", L"CHAMPION", L"GRAND CHAMPION"};
        constexpr const wchar_t* divisions[] = {L"I", L"II", L"III", L"IV"};
        const auto icon = gfxObject(view, L"rankIcon");
        const auto frame = L"SkillRank_" + std::to_wstring(rating.tier);
        const auto frameArg = ScaleformValue::text(frame.c_str());
        gfxInvoke(icon, L"gotoAndStop", &frameArg, 1);
        gfxSetBool(icon, L"visible", true);
        const auto rank = gfxObject(view, L"rankTextField");
        const std::wstring label = rating.tier == 22 ? L"SUPERSONIC LEGEND" :
            std::wstring(groups[(rating.tier - 1) / 3]) + L" " + divisions[(rating.tier - 1) % 3];
        gfxSetString(rank, L"text", label.c_str());
        gfxSetInt(rank, L"alpha", 1);
        gfxSetBool(rank, L"visible", true);
        const auto division = gfxObject(view, L"divisionTextField");
        const auto divisionLabel = std::wstring(L"DIVISION ") + divisions[rating.division] +
            L" (" + std::to_wstring(rating.mmr) + L")";
        gfxSetString(division, L"text", divisionLabel.c_str());
        gfxSetInt(division, L"alpha", 1);
        gfxSetBool(division, L"visible", rating.tier < 22);
        gfxSetBool(gfxObject(view, L"unrankedProgressBar"), L"visible", false);
    }

    std::uintptr_t currentPage(std::uintptr_t stack) {
        const auto active = activeNativeMenu(stack);
        auto page = gfxObject(active, L"currentPageView");
        if (!page) page = gfxObject(active, L"m_currentPageView");
        if (!page) {
            auto focus = gfxObject(active, L"currentFocus");
            for (int depth = 0; focus && !page && depth < 8; ++depth, focus = gfxObject(focus, L"parent"))
                if (gfxObject(focus, L"playTileList")) page = focus;
        }
        return page;
    }

    std::uintptr_t attachRankClip(std::uintptr_t parent, const wchar_t* name, const wchar_t* symbol = L"PlaylistNodeViewMovie") {
        if (const auto existing = gfxObject(parent, name)) return existing;
        if (objectName(classOf(parent)) != "GFxObject") return 0;
        const auto symbolLength = static_cast<int>(std::wcslen(symbol) + 1);
        const int length = static_cast<int>(std::wcslen(name) + 1);
        struct Attach { Array symbol, name; int depth, pad; std::uintptr_t type, result; };
        Attach args{{reinterpret_cast<std::uintptr_t>(symbol), symbolLength, symbolLength},
            {reinterpret_cast<std::uintptr_t>(name), length, length}, -1, 0, 0, 0};
        const auto fn = field(classOf(parent), "AttachMovie");
        if (property(fn, "symbolname", sizeof(Array)) != 0 ||
            property(fn, "instancename", sizeof(Array)) != offsetof(Attach, name) ||
            property(fn, "Depth", sizeof(int)) != offsetof(Attach, depth) ||
            property(fn, "ReturnValue", sizeof(std::uintptr_t)) != offsetof(Attach, result)) return 0;
        return callOn(parent, "AttachMovie", args, sizeof(args)) && gfxObject(args.result, L"stage")
            ? args.result : 0;
    }

    struct Grid { int left, top, width, height, cardWidth, cardHeight; };
    std::optional<Grid> grid(std::uintptr_t tiles) {
        const auto width = gfxInt(tiles, L"rowWidth").value_or(0);
        const auto height = gfxInt(tiles, L"columnHeight").value_or(0);
        if (width <= 0 || height <= 0) return {};
        const auto padding = gfxObject(tiles, L"padding");
        const auto margin = gfxInt(tiles, L"margin").value_or(0);
        const auto horizontal = gfxInt(padding, L"horizontal").value_or(0);
        // EnhancedTileList includes the gaps in width and height. Remove
        // those gaps to recover the bounds of the native artwork.
        const int row = gfxInt(tiles, L"rowCount").value_or(2);
        const int column = gfxInt(tiles, L"columnCount").value_or(2);
        const int cardWidth = gfxInt(tiles, L"width").value_or(width * row)
            - width * (row - 1) - horizontal;
        const int cardHeight = gfxInt(tiles, L"height").value_or(height * column)
            - height * (column - 1);
        return Grid{margin + gfxInt(padding, L"left").value_or(0),
            margin + gfxInt(padding, L"top").value_or(0), width, height,
            std::clamp(cardWidth, width - 95, width), std::clamp(cardHeight, height - 60, height)};
    }

    std::uintptr_t rowContainer(std::uintptr_t tiles, int slot) {
        return gfxObject(tiles, slot == 2 ? L"bottomRowContainer" : L"container");
    }

    int mouseTile(std::uintptr_t tiles) {
        const auto geometry = grid(tiles);
        if (!geometry) return -1;
        for (int slot = 0; slot < 3; ++slot) {
            const auto row = rowContainer(tiles, slot);
            const auto x = gfxInt(row, L"mouseX");
            const auto y = gfxInt(row, L"mouseY");
            if (!x || !y) continue;
            const int left = geometry->left + (slot == 1 ? geometry->width : 0);
            const int top = slot == 2 ? 0 : geometry->top;
            if (*x >= left && *x < left + geometry->cardWidth &&
                *y >= top && *y < top + geometry->cardHeight) return slot;
        }
        return -1;
    }

    bool setElement(std::uintptr_t array, int index, std::uintptr_t object) {
        struct Params { int index, pad; std::uintptr_t object; };
        Params args{index, 0, object};
        return object && callOn(array, "SetElementObject", args, sizeof(args));
    }

    std::pair<float, float> toStageAxis(std::uintptr_t object, float position, bool horizontal) {
        float scale = 1.0f;
        for (int depth = 0; object && depth < 16; ++depth) {
            const auto localScale = gfxFloat(object, horizontal ? L"scaleX" : L"scaleY", 1.0f);
            position = gfxFloat(object, horizontal ? L"x" : L"y", 0.0f) + position * localScale;
            scale *= localScale;
            object = gfxObject(object, L"parent");
        }
        return {position, scale};
    }

    std::pair<float, float> toStageX(std::uintptr_t object, float x) {
        return toStageAxis(object, x, true);
    }
    void centerTiles(std::uintptr_t anchor, std::uintptr_t tiles) {
        const auto art = grid(tiles);
        const auto stage = gfxObject(tiles, L"stage");
        const auto stageWidth = gfxFloat(stage, L"stageWidth", 0);
        if (!art || stageWidth < 320) return;
        const auto upper = rowContainer(tiles, 0);
        const auto lower = rowContainer(tiles, 2);
        const float localCenter = art->left + (art->width + art->cardWidth) * 0.5f;
        const float upperCenter = gfxFloat(upper, L"x", 0) +
            localCenter * gfxFloat(upper, L"scaleX", 1);
        const float lowerInset = (art->left + art->cardWidth * 0.5f) * gfxFloat(lower, L"scaleX", 0.9f);
        gfxSetFloat(lower, L"x", upperCenter - lowerInset);

        const auto center = toStageX(upper, localCenter).first;
        const auto parentScale = toStageX(gfxObject(anchor, L"parent"), 0).second;
        const auto difference = stageWidth * 0.5f - center;
        if (parentScale > 0.1f && std::abs(difference) < stageWidth * 0.35f && std::abs(difference) > 0.5f)
            gfxSetFloat(anchor, L"x", gfxFloat(anchor, L"x", 0) + difference / parentScale);
    }

    bool layoutTiles(std::uintptr_t page, std::uintptr_t tiles, std::uintptr_t source, int length) {
        const auto holder = gfxObject(page, L"playTileListContainer");
        const auto anchor = holder ? holder : tiles;
        if (length == 3 && gfxInt(tiles, L"rowCount") == 2 && gfxInt(tiles, L"columnCount") == 2 &&
            gfxInt(tiles, L"rowWidth") == 365) {
            centerTiles(anchor, tiles);
            return true;
        }
        const float nativeX = gfxFloat(anchor, L"x", 0);
        const int beforeWidth = gfxInt(tiles, L"width").value_or(0);
        const int beforeRows = gfxInt(tiles, L"rowCount").value_or(4);
        const std::array first{gfxElementObject(source, 0), gfxElementObject(source, 1), gfxElementObject(source, 2)};
        if (std::find(first.begin(), first.end(), 0) != first.end()) return false;
        // The native branch emits Standard, Doubles and Duel in this order.
        const bool reversed = gfxInt(first[0], L"RowIndex").value_or(-1) == 3;
        if (!reversed && (!setElement(source, 0, first[2]) || !setElement(source, 2, first[0]))) return false;
        if (length > 3) {
            const ScaleformValue trim[]{ScaleformValue::whole(3), ScaleformValue::whole(length - 3)};
            gfxInvoke(source, L"splice", trim, 2);
            if (gfxInt(source, L"length").value_or(length) != 3 && !gfxSetInt(source, L"length", 3))
                return false;
        }
        gfxSetInt(tiles, L"rowWidth", 365);
        gfxSetInt(tiles, L"columnHeight", 228);
        gfxSetInt(tiles, L"rowCount", 2);
        gfxSetInt(tiles, L"columnCount", 2);
        if (gfxInt(tiles, L"selectedIndex").value_or(-1) >= 3) gfxSetInt(tiles, L"selectedIndex", 0);
        // CoreList.removeRenderers only removes children of its top row.
        // Remove the previous bottom row before rebuilding both rows.
        gfxInvoke(rowContainer(tiles, 2), L"removeChildren", nullptr, 0);
        gfxInvoke(source, L"invalidate", nullptr, 0);
        gfxInvoke(tiles, L"invalidateRenderers", nullptr, 0);
        gfxInvoke(tiles, L"validateNow", nullptr, 0);
        if (gfxInt(source, L"length").value_or(0) != 3) return false;
        if (beforeRows > 2 && beforeWidth > 0) {
            const auto width = gfxInt(tiles, L"width").value_or(0);
            const float scale = gfxFloat(anchor, L"scaleX", 1);
            if (width > 0) gfxSetFloat(anchor, L"x", nativeX + (beforeWidth - width) * scale * 0.5f);
        }
        centerTiles(anchor, tiles);
        return true;
    }

    std::wstring rankClipName(int slot) {
        return L"OverhaulCareerRank" + std::to_wstring(slot);
    }

    void cardText(std::uintptr_t clip, int slot, const Grid& geometry, bool hovered) {
        constexpr const wchar_t* modes[] = {L"1v1", L"2v2", L"3v3"};
        constexpr const wchar_t* names[] = {L"DUEL", L"DOUBLES", L"STANDARD"};
        const auto& rating = ratings_[2 - slot];
        const auto format = gfxObject(clip, L"teamSizeTextField");
        const auto title = gfxObject(clip, L"titleTextField");
        const auto rank = gfxObject(clip, L"rankTextField");
        const auto division = gfxObject(clip, L"divisionTextField");
        const auto badge = gfxObject(clip, L"rankIcon");
        const auto line = std::wstring(names[slot]) + (rating.tier ? L" " + std::to_wstring(rating.mmr) : L"");
        gfxSetString(format, L"text", modes[slot]);
        gfxSetString(title, L"text", line.c_str());
        gfxSetBool(format, L"visible", true);
        gfxSetBool(title, L"visible", true);
        gfxSetInt(format, L"alpha", 1);
        gfxSetInt(title, L"alpha", 1);
        if (rating.tier) renderRank(clip, 2 - slot);
        const bool showRank = hovered && rating.tier > 0;
        const bool showDivision = showRank && rating.tier < 22;
        const int bottom = geometry.cardHeight;
        const int rise = (showDivision ? 42 : showRank ? 22 : 0) - (showRank && slot == 1 ? 3 : 0);
        gfxSetInt(format, L"x", 11);
        // The small italic fields have a wider visible inset than teamSizeTextField.
        for (const auto field : {title, rank, division}) gfxSetInt(field, L"x", 6);
        gfxSetInt(format, L"y", bottom - 78 - rise);
        gfxSetInt(title, L"y", bottom - 30 - rise);
        gfxSetInt(rank, L"y", bottom - (showDivision ? 43 : 23));
        gfxSetInt(division, L"y", bottom - 26);
        // The native emblem is anchored near its centre. Preserve its scale.
        gfxSetInt(badge, L"x", geometry.cardWidth - 91);
        gfxSetInt(badge, L"y", bottom - 73);
        gfxSetBool(badge, L"visible", rating.tier > 0);
        gfxSetBool(rank, L"visible", showRank);
        gfxSetBool(division, L"visible", showDivision);
    }

    void setHover(std::uintptr_t tiles, int slot) {
        if (hoveredSlot_ == slot) return;
        const auto geometry = grid(tiles);
        if (!geometry) return;
        for (const int index : {hoveredSlot_, slot}) {
            if (index < 0 || index >= 3) continue;
            const auto name = rankClipName(index);
            const auto clip = gfxObject(rowContainer(tiles, index), name.c_str());
            if (clip) cardText(clip, index, *geometry, index == slot);
        }
        hoveredSlot_ = slot;
        if (countersPage_) showPopulation(countersPage_, slot);
    }

    void rollPopulation() {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        std::mt19937 random(static_cast<unsigned>(now / 300));
        std::uniform_int_distribution<int> spread(-6500, 6500);
        const int peak = std::max(0, 10 - std::abs(local.tm_hour - 20));
        people_[0] = 78000 + peak * 11500 + spread(random);
        people_[1] = people_[0] * std::uniform_int_distribution<int>(3, 5)(random) / 100;
        people_[2] = people_[0] * std::uniform_int_distribution<int>(21, 28)(random) / 100;
        people_[3] = people_[0] * std::uniform_int_distribution<int>(13, 17)(random) / 100;
        displayedSlot_ = -2;
    }

    void setPopulationTotal(std::uintptr_t store) {
        const auto current = numberCell(store, "Matchmaking", 0, "TotalPopulation");
        if (current == people_[0]) return;
        if (current >= 0 && setNumber(store, "Matchmaking", 0, "TotalPopulation", people_[0])) {
            populationStore_ = store;
            savedPopulation_ = current;
        }
    }

    void restorePopulation() {
        const auto store = std::exchange(populationStore_, 0);
        const auto prior = std::exchange(savedPopulation_, -1);
        if (store && prior >= 0 && numberCell(store, "Matchmaking", 0, "TotalPopulation") == people_[0])
            setNumber(store, "Matchmaking", 0, "TotalPopulation", prior);
    }

    void writeCounter(std::uintptr_t field, const std::wstring& value) {
        const auto length = gfxInt(field, L"length");
        if (length && *length >= 0) {
            const ScaleformValue replace[]{ScaleformValue::whole(0), ScaleformValue::whole(*length),
                ScaleformValue::text(value.c_str())};
            if (gfxInvoke(field, L"replaceText", replace, 3) &&
                gfxInt(field, L"length") == static_cast<int>(value.size())) return;
        }
        const auto text = ScaleformValue::text(value.c_str());
        constexpr wchar_t member[] = L"text";
        struct Params { Array member; ScaleformValue value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), std::size(member), std::size(member)}, text};
        if (objectName(classOf(field)) == "GFxObject" && !callOn(field, "Set", args, sizeof(args)))
            gfxSetString(field, L"text", value.c_str());
    }

    void showPopulation(std::uintptr_t page, int slot) {
        const auto number = std::to_wstring(slot >= 0 && slot < 3 ? people_[slot + 1] :
            people_[1] + people_[2] + people_[3]);
        const auto total = std::to_wstring(people_[0]);
        const auto online = gfxObject(page, L"populationNumberTextField");
        const auto playlist = gfxObject(page, L"playlistPopulationNumberTextField");
        writeCounter(online, total);
        writeCounter(playlist, number);
        displayedSlot_ = slot;
    }

    bool updateCompetitive(std::uintptr_t tree, std::uintptr_t page, std::uintptr_t tiles,
            std::uintptr_t source, int length) {
        const auto store = objectProperty(objectProperty(tree, "Shell"), "DataStore");
        const bool entering = tree_ != tree;
        if (entering || nodesDirty_) {
            const auto nodes = rankedNodes(tree);
            if (!nodes || !isKind(store, "GFxDataStore_X")) return false;
            tree_ = tree;
            localNodes_.clear();
            for (int i = 0; i < 3; ++i) {
                const auto id = (*nodes)[i].id;
                localNodes_.emplace(std::make_pair(id.index, id.number), 3 - i);
                nodeRows_[i] = (*nodes)[i].row;
                enableNode(store, nodeRows_[i]);
            }
            if (entering) {
                restorePopulation();
                rollPopulation();
            }
            setPopulationTotal(store);
            clearCompetitiveError(store);
            nodesDirty_ = false;
        }
        if (length < 3 || length > 32 || !layoutTiles(page, tiles, source, length)) return false;
        tiles_ = tiles;
        gfxSetBool(gfxObject(page, L"errorPlaylistLabel"), L"visible", false);
        const auto geometry = grid(tiles);
        int decorated = 0;
        if (geometry) {
            const int active = mouseTile(tiles);
            for (int i = 0; i < 3; ++i) {
                const auto name = rankClipName(i);
                const auto clip = attachRankClip(rowContainer(tiles, i), name.c_str());
                if (!clip) continue;
                gfxInvoke(clip, L"validateNow", nullptr, 0);
                gfxSetBool(clip, L"visible", true);
                gfxSetInt(clip, L"x", geometry->left + (i == 1 ? geometry->width : 0));
                gfxSetInt(clip, L"y", i == 2 ? 0 : geometry->top);
                gfxSetBool(clip, L"mouseChildren", false);
                gfxSetBool(clip, L"mouseEnabled", false);
                gfxSetBool(clip, L"tabEnabled", false);
                for (const auto* element : {L"banner", L"opaqueOverlay", L"backgroundSelected", L"selectedIcon",
                        L"lockIcon", L"lockTextField", L"actionTextField",
                        L"secondaryTitleTextField", L"mmrMC", L"engagementEvent"})
                    gfxSetBool(gfxObject(clip, element), L"visible", false);
                gfxSetBool(gfxObject(gfxObject(clip, L"baseElements"), L"engagementEvent"), L"visible", false);
                cardText(clip, i, *geometry, active == i);
                if (gfxObject(clip, L"rankIcon")) ++decorated;
            }
            hoveredSlot_ = active;
        }
        countersPage_ = page;
        showPopulation(page, hoveredSlot_ >= 0 ? hoveredSlot_ : gfxInt(tiles, L"selectedIndex").value_or(-1));
        if (!menuLogged_ && decorated == 3) {
            menuLogged_ = true;
            cvarManager->log("Overhaul ranked: Competitive ready; native rank clips=" + std::to_string(decorated));
        }
        return decorated == 3;
    }

    void queue(int mode) {
        const auto now = GetTickCount64();
        if (mode < 1 || mode > 3 || owner_.empty() || !phase_.empty() || now < requestUntil_ ||
            !session().starts_with(owner_ + '\t')) return;
        if (sendRequest(owner_, "ranked-queue", mode)) {
            requestUntil_ = now + 1500;
            cvarManager->log("Overhaul ranked: forwarded local Competitive tile " + std::to_string(mode));
        }
    }

    void handleInputs() {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        const bool mouse = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
        const bool accept = process == GetCurrentProcessId() &&
            ((GetAsyncKeyState(VK_RETURN) & 0x8000) ||
             (confirmKeys_[0] > 0 && gameWrapper->IsKeyPressed(confirmKeys_[0])) ||
             (confirmKeys_[1] > 0 && gameWrapper->IsKeyPressed(confirmKeys_[1])));
        const bool edge = mouse != mouseDown_ || (accept && !acceptDown_);
        const auto stack = (edge && tree_ && !owner_.empty() && offline())
            ? gameWrapper->GetMenuStack() : MenuStackWrapper(0);
        if (stack && isCompetitive(tree_)) {
            const auto page = currentPage(stack.memory_address);
            const auto live = gfxObject(page, L"playTileList");
            if (live) {
                if (mouse != mouseDown_) {
                    const auto slot = mouseTile(live);
                    if (mouse) pressedTile_ = slot;
                    else if (std::exchange(pressedTile_, -1) == slot && slot >= 0) queue(displayModes[slot]);
                }
                if (accept && !acceptDown_) {
                    const auto slot = gfxInt(live, L"selectedIndex").value_or(-1);
                    if (slot >= 0 && slot < 3) queue(displayModes[slot]);
                }
            }
        } else if (mouse != mouseDown_) pressedTile_ = -1;
        POINT position{};
        const auto now = GetTickCount64();
        if (process == GetCurrentProcessId() && GetCursorPos(&position) && now >= nextHover_ &&
            (position.x != pointer_.x || position.y != pointer_.y)) {
            pointer_ = position;
            nextHover_ = now + 90;
            const auto slot = mouseTile(tiles_);
            if (slot != hoveredSlot_) {
                setHover(tiles_, slot);
                if (countersPage_) showPopulation(countersPage_, slot);
            }
        }
        mouseDown_ = mouse;
        acceptDown_ = accept;
    }

    void syncQueue(std::uintptr_t stack) {
        std::string next;
        std::ifstream input(folder_ / "overhaul-ranked-queue.tsv");
        std::string queueOwner, pid;
        if (!owner_.empty() && std::getline(input, queueOwner, '\t') && std::getline(input, pid, '\t') &&
            queueOwner == owner_ && pid == std::to_string(GetCurrentProcessId())) std::getline(input, next);
        if (next != "searching" && next != "ready") next.clear();
        if (next == phase_) return;
        const auto view = findFromMenu(stack, "OnlineMatchStatus", "GFxData_OnlineMatchStatus_TA");
        const auto store = objectProperty(objectProperty(view, "Shell"), "DataStore");
        const auto table = findName("OnlineMatchStatus");
        const auto column = findName("SearchState");
        if (!view || table.index < 0 || column.index < 0 || !isKind(store, "GFxDataStore_X")) return;
        const std::wstring state = next.empty() ? L"NONE" : next == "ready" ? L"JOINING" : L"SEARCHING";
        const int length = static_cast<int>(state.size()) + 1;
        StringParams args{table, 0, column, 0, {reinterpret_cast<std::uintptr_t>(state.c_str()), length, length}};
        callOn(store, "SetStringValue", args, sizeof(args));
        // StatusOwner is deliberately left at None. The local queue never
        // calls the online matchmaking owner's cancel operation.
        if (!setFlag(store, "OnlineMatchStatus", 0, "bSearching", !next.empty())) return;
        int seconds = 3;
        if (phase_ == "ready") callOn(view, "OnCountdownEnded", seconds, 0);
        if (next == "ready") callOn(view, "OnCountdownStarted", seconds, sizeof(seconds));
        phase_ = next;
    }

    void resetMenu() {
        tiles_ = tree_ = 0;
        localNodes_.clear();
        pressedTile_ = hoveredSlot_ = -1;
        nextHover_ = 0;
        countersPage_ = 0;
        layoutDirty_ = nodesDirty_ = true;
        menuLogged_ = false;
        nextLayout_ = nextNodeCheck_ = 0;
    }

    void playAgain(std::uintptr_t data, void* parameters, const std::weak_ptr<int>& life) {
        if (!readyRenamed_ || !resultMode_ || resultOwner_.empty() || gameWrapper->IsInOnlineGame()) return;
        auto server = gameWrapper->GetGameEventAsServer();
        if (!server || server.memory_address != resultServer_ || !server.GetbMatchEnded()) return;

        // The native menu calls SetReadyToPlay(true, true). Neutralize both
        // input flags independently of the transition back to the menu.
        if (parameters) {
            std::uintptr_t function = 0;
            auto cls = classOf(data);
            for (unsigned depth = 0; cls && !function && depth < 16; ++depth, cls = superOf(cls))
                function = field(cls, "SetReadyToPlay");
            const auto paramSize = read<std::uint16_t>(function + 0x146).value_or(0);
            const auto ready = property(function, "bReady", 4);
            const auto all = property(function, "bReadyAllLocalPlayers", 4);
            if (ready && all && *ready + 4 <= paramSize && *all + 4 <= paramSize) {
                auto* args = static_cast<unsigned char*>(parameters);
                *reinterpret_cast<std::uint32_t*>(args + *ready) = 0;
                *reinterpret_cast<std::uint32_t*>(args + *all) = 0;
            } else if (paramSize == 8) {
                // The shipped callback has two 32-bit Unreal bool arguments.
                auto* args = static_cast<std::uint32_t*>(parameters);
                args[0] = args[1] = 0;
            }
        }
        if (rematch_) return;
        rematch_ = RematchRequest{resultOwner_, resultMode_, GetTickCount64() + 12000};
        leaveAt_ = 0;
        cvarManager->log("Overhaul ranked: Play Again returning to menu for playlist " + std::to_string(resultMode_));
        gameWrapper->SetTimeout([this, life, match = resultServer_](GameWrapper*) {
            if (life.expired() || gameWrapper->IsInOnlineGame()) return;
            auto current = gameWrapper->GetGameEventAsServer();
            if (current && current.memory_address == match)
                cvarManager->executeCommand("unreal_command \"disconnect\"");
        }, 0.01f);
    }

    void tick() {
        const auto now = GetTickCount64();
        if (now < nextPoll_) return;
        if (rematch_ && now >= rematch_->expires) {
            cvarManager->log("Overhaul ranked: Play Again timed out before the menu was ready");
            rematch_.reset();
        }
        nextPoll_ = now + (layoutDirty_ && now - pageOpenedAt_ < 1800 ? 75 : 700);
        auto server = gameWrapper->GetGameEventAsServer();
        if (forfeitStore_ && (!server || server.GetbMatchEnded() || gameWrapper->IsInOnlineGame()))
            restoreForfeitMenu();
        if (server && server.GetbMatchEnded() && !gameWrapper->IsInOnlineGame() &&
            !gameWrapper->IsInFreeplay() && !gameWrapper->IsInReplay()) {
            if (const auto stack = gameWrapper->GetMenuStack()) {
                updateResult(server, stack.memory_address, now);
            }
        } else {
            if (rankedStore_) clearRankedPresentation();
            resultServer_ = 0;
            nextResultRead_ = 0;
            resultMode_ = 0;
            leaveAt_ = 0;
            scoreboardVisible_ = false;
        }
        if (!offline()) {
            owner_.clear();
            phase_.clear();
            resetMenu();
            ratingsStamp_.reset();
            ratings_ = {};
            restoreCompetitiveError();
            restorePopulation();
            return;
        }
        const auto stack = gameWrapper->GetMenuStack();
        if (!stack) return;
        const auto snapshot = session();
        const auto owner = snapshot.empty() ? "" : snapshot.substr(0, snapshot.find('\t'));
        if (owner != owner_) {
            restoreCompetitiveError();
            restorePopulation();
            resetMenu();
            ratingsStamp_.reset();
            ratings_ = {};
            owner_ = owner;
        }
        syncQueue(stack.memory_address);
        const auto tree = owner_.empty() ? 0 : findFromMenu(stack.memory_address, "MenuTree", "GFxData_MenuTree_TA");
        if (rematch_ && tree && rematch_->owner == owner_ && phase_.empty() &&
            sendRequest(rematch_->owner, "ranked-queue", rematch_->mode)) {
            cvarManager->log("Overhaul ranked: Play Again queued playlist " + std::to_string(rematch_->mode) + " from the menu");
            rematch_.reset();
        }
        if (!tree || !isCompetitive(tree)) {
            resetMenu();
            restoreCompetitiveError();
            restorePopulation();
            return;
        }

        if (loadRatings()) {
            layoutDirty_ = true;
            nextLayout_ = 0;
        }
        const auto page = currentPage(stack.memory_address);
        const auto live = gfxObject(page, L"playTileList");
        const auto source = gfxObject(live, L"dataProvider");
        const auto length = gfxInt(source, L"length").value_or(0);
        if (length < 3 || length > 32) {
            if (tiles_) resetMenu();
            return;
        }
        if (phase_.empty() && length > 3) {
            layoutDirty_ = nodesDirty_ = true;
        }
        if (!layoutDirty_ && phase_.empty() && now >= nextNodeCheck_) {
            nextNodeCheck_ = now + 2100;
            if (gfxBool(gfxObject(page, L"errorPlaylistLabel"), L"visible"))
                layoutDirty_ = nodesDirty_ = true;
            const auto store = objectProperty(objectProperty(tree, "Shell"), "DataStore");
            for (const int row : nodeRows_) {
                if (numberCell(store, "MenuTreePlaylistNode", row, "BannerType") > 0 ||
                    !stringCell(store, "MenuTreePlaylistNode", row, "Title").empty() ||
                    !stringCell(store, "MenuTreePlaylistNode", row, "SecondaryTitle").empty()) {
                    layoutDirty_ = nodesDirty_ = true;
                    break;
                }
            }
            for (int i = 0; i < 3; ++i) {
                const auto clip = rankClipName(i);
                if (!gfxObject(rowContainer(live, i), clip.c_str())) {
                    layoutDirty_ = true;
                    break;
                }
            }
        }
        if (layoutDirty_) {
            if (now < nextLayout_) return;
            nextLayout_ = now + (now - pageOpenedAt_ < 1800 ? 125 : 1250);
            layoutDirty_ = !updateCompetitive(tree, page, live, source, length);
            return;
        }
        const auto slot = gfxInt(live, L"selectedIndex").value_or(-1);
        const int shown = hoveredSlot_ >= 0 ? hoveredSlot_ : slot;
        if (live && (shown != displayedSlot_ ||
            gfxInt(gfxObject(page, L"populationNumberTextField"), L"length") == 1 ||
            gfxInt(gfxObject(page, L"playlistPopulationNumberTextField"), L"length") == 1))
            showPopulation(page, shown);
    }

public:
    void onLoad() override {
        folder_ = gameWrapper->GetDataFolder() / "rlcareermode";
        life_ = std::make_shared<int>(0);
        const std::weak_ptr<int> life = life_;
        cancelKeys_[0] = gameWrapper->GetFNameIndexByString("Escape");
        cancelKeys_[1] = gameWrapper->GetFNameIndexByString("XboxTypeS_B");
        confirmKeys_[0] = gameWrapper->GetFNameIndexByString("XboxTypeS_A");
        confirmKeys_[1] = gameWrapper->GetFNameIndexByString("Enter");
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(pauseOpen,
            [this, life](ActorWrapper caller, void*, std::string) {
                if (!life.expired()) enableForfeitMenu(caller.memory_address);
            });
        gameWrapper->HookEventPost(pauseClose, [this, life](std::string) {
            if (!life.expired()) restoreForfeitMenu();
        });
        gameWrapper->HookEvent(forfeitEvent, [this, life](std::string) {
            if (!life.expired()) forfeitRanked();
        });
        gameWrapper->HookEventWithCaller<ActorWrapper>(readyEvent,
            [this, life](ActorWrapper caller, void* parameters, std::string) {
                if (!life.expired()) playAgain(caller.memory_address, parameters, life);
            });
        gameWrapper->RegisterDrawable([this, life](CanvasWrapper) {
            if (life.expired()) return;
            tick();
            if (tiles_) handleInputs();
            bool cancel = false;
            if (!phase_.empty() && !owner_.empty() && offline()) {
                for (const int key : cancelKeys_) if (key > 0 && gameWrapper->IsKeyPressed(key)) cancel = true;
                if (cancel && !cancelHeld_) sendRequest(owner_, "ranked-cancel", 0);
            }
            cancelHeld_ = cancel;
        });
        gameWrapper->HookEventWithCaller<ActorWrapper>(clickEvent,
            [this, life](ActorWrapper caller, void* parameters, std::string) {
                if (life.expired() || owner_.empty() || !offline() || !parameters ||
                    caller.memory_address != tree_ || !isCompetitive(tree_)) return;
                const auto input = read<Name>(reinterpret_cast<std::uintptr_t>(parameters));
                if (!input) return;
                const auto mode = localNodes_.find({input->index, input->number});
                const auto none = findName("None");
                if (mode == localNodes_.end() || none.index < 0 || !session().starts_with(owner_ + '\t')) return;
                // The native click still executes, with no matching child.
                // This mirrors the existing career inventory's input reroute.
                *static_cast<Name*>(parameters) = none;
                queue(mode->second);
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(pageEvent,
            [this, life](ActorWrapper, void*, std::string) {
                if (life.expired()) return;
                restorePopulation();
                resetMenu();
                pageOpenedAt_ = GetTickCount64();
                nextPoll_ = 0;
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(xpEvent,
            [this, life](ActorWrapper caller, void* params, std::string) {
                if (life.expired() || !params || !tree_ || owner_.empty() ||
                    !isKind(caller.memory_address, "GFxData_MenuTreeNode_Playlist_TA")) return;
                const auto data = reinterpret_cast<std::uintptr_t>(params);
                // ENGAGEMENTEVENTTYPE_DOUBLEXP is zero in the shipped menu.
                if (read<unsigned char>(data).value_or(255) != 0) return;
                const auto node = objectProperty(caller.memory_address, "ProxyObject");
                const auto offset = inheritedProperty<Name>(classOf(node), "NodeID");
                const auto id = offset ? read<Name>(node + *offset) : std::nullopt;
                if (!id || !localNodes_.contains({id->index, id->number})) return;
                if (!offline() || !isCompetitive(tree_)) return;
                auto cls = classOf(caller.memory_address);
                std::uintptr_t fn = 0;
                for (int i = 0; cls && !fn && i < 16; ++i, cls = superOf(cls))
                    fn = field(cls, "CanShowEngagementEventType");
                auto result = property(fn, "ReturnValue", 4);
                if (!result) result = property(fn, "ReturnValue", 1);
                const auto size = read<std::uint16_t>(fn + 0x146).value_or(0);
                if (result && *result > 0 && *result < size)
                    *reinterpret_cast<unsigned char*>(data + *result) = 0;
            });
    }

    void onUnload() override {
        life_.reset();
        restoreForfeitMenu();
        clearRankedPresentation();
        gameWrapper->UnhookEvent(clickEvent);
        gameWrapper->UnhookEvent(readyEvent);
        gameWrapper->UnhookEventPost(pageEvent);
        gameWrapper->UnhookEventPost(xpEvent);
        gameWrapper->UnhookEventPost(pauseOpen);
        gameWrapper->UnhookEventPost(pauseClose);
        gameWrapper->UnhookEvent(forfeitEvent);
        restoreCompetitiveError();
        restorePopulation();
        owner_.clear();
        if (offline()) {
            const auto stack = gameWrapper->GetMenuStack();
            if (stack) syncQueue(stack.memory_address);
        }
    }
};

BAKKESMOD_PLUGIN(NativeCareerRanked, "Overhaul Native Career Ranked", "0.1.11", 0)
