#include <array>
#include <Windows.h>
#include <Xinput.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <ctime>
#include <span>
#include <initializer_list>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cwctype>
#include <map>
#include <set>
#include <charconv>
#include <bit>
#include <utility>
#include <sstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "bakkesmod/plugin/bakkesmodplugin.h"
#include "bakkesmod/wrappers/MenuStackWrapper.h"
#include "bakkesmod/wrappers/Engine/WorldInfoWrapper.h"
#include "bakkesmod/wrappers/items/attributes/ProductAttributeWrapper.h"
#include "bakkesmod/wrappers/items/attributes/ProductAttribute_PaintedWrapper.h"

namespace {
constexpr auto selectedEvent = "Function TAGame.GFxData_PlayerTitles_TA.UpdateSelectedTitle";
constexpr auto refreshEvent = "Function TAGame.GFxData_PlayerTitles_TA.UpdatePlayerTitles";
constexpr auto tableEvent = "Function ProjectX.GFxDataStore_X.SetASValue";
constexpr auto equipEvent = "Function TAGame.GFxData_PlayerTitles_TA.SetPlayerTitle";
constexpr auto removeEvent = "Function TAGame.GFxData_PlayerTitles_TA.OnRemoved";
constexpr auto menuEvent = "Function TAGame.GFxData_MainMenu_TA.HandleTopMenuChange";
constexpr auto shellEvent = "Function TAGame.GFxData_PlayerTitles_TA.OnShellSet";
constexpr auto enteredMenuEvent = "Function TAGame.GFxData_MainMenu_TA.OnEnteredMainMenu";
constexpr auto mainShellEvent = "Function TAGame.GFxData_MainMenu_TA.OnShellSet";
constexpr auto mainRemoveEvent = "Function TAGame.GFxData_MainMenu_TA.OnRemoved";
constexpr auto garageSlotEvent = "Function TAGame.GFxData_Garage_TA.SetSlot";
constexpr auto garageRemoveEvent = "Function TAGame.GFxData_Garage_TA.OnRemoved";
constexpr auto garageEquipEvent = "Function TAGame.GFxData_Garage_TA.EquipProduct";
constexpr auto clearHoverEvent = "Function TAGame.GFxData_Garage_TA.ClearPreviewProduct";
constexpr auto hoverEvent = "Function TAGame.GFxData_Garage_TA.SetPreviewProduct";
constexpr auto productDataEvent = "Function TAGame.GFxData_Products_TA.UpdateProductData";
constexpr auto productLoadedEvent = "Function TAGame.GFxData_Products_TA.OnProductLoaded";
constexpr auto productRemoveEvent = "Function TAGame.GFxData_Products_TA.OnRemoved";
constexpr auto favoriteEvent = "Function TAGame.GFxData_Products_TA.SetIsFavorited";
constexpr auto createRowEvent = "Function ProjectX.GFxDataStore_X.CreateObject";
constexpr auto dropSeenEvent = "Function TAGame.GFxData_MultiItemDrops_TA.ShowedGroup";
constexpr auto allDropsSeenEvent = "Function TAGame.GFxData_MultiItemDrops_TA.AllGroupsShown";
constexpr auto acceptFriendNoticeEvent = "Function TAGame.GFxData_NotificationManager_TA.AcceptNotification";
constexpr auto rejectFriendNoticeEvent = "Function TAGame.GFxData_NotificationManager_TA.RejectNotification";
constexpr auto acceptFriendRowEvent = "Function TAGame.GFxData_Notification_TA.ClickAccept";
constexpr auto rejectFriendRowEvent = "Function TAGame.GFxData_Notification_TA.ClickDeny";
constexpr auto friendsListShownEvent = "Function TAGame.GFxData_Friends_TA.OnFriendsListShown";
constexpr auto dropEquipEvent = "Function TAGame.GFxData_MultiItemDrops_TA.EquipNow";
constexpr auto dropCanEquipEvent = "Function TAGame.GFxData_MultiItemDrops_TA.CanEquipNow";
constexpr auto dropCanEquipProductEvent = "Function TAGame.GFxData_MultiItemDrops_TA.CanEquipNowByProduct";
constexpr auto filterEvent = "Function TAGame.GFxData_ProductFilter_TA.FilterProducts";
constexpr auto crateFinishedEvent = "Function TAGame.PremiumGaragePreviewSet_TA.OnRevealFinished";
constexpr auto crateSetEntered = "Function TAGame.PremiumGaragePreviewSet_TA.EnterPremiumGarage";
constexpr auto crateBaseLoadout = "Function TAGame.PremiumGaragePreviewSet_TA.SetPreviewBaseLoadout";
constexpr auto nativeCrateRevealEvent = "Function TAGame.GFxData_MTXGarage_TA.ProductReveal";
constexpr auto unseenCrateEvent = "Function TAGame.GFxData_MultiItemDrops_TA.GetUnseenContainerDrops";
constexpr auto crateContentsEvent = "Function TAGame.GFxData_ContainerDrops_TA.GetPossibleContainerDrops";
constexpr auto crateButtonEvent = "Function TAGame.GFxData_MenuStack_TA.ButtonTriggered";
constexpr int firstCareerShopOfferId = 2000000060;
constexpr std::array shopDropIds{5298, 5299, 5300, 5301, 5302, 5303};
constexpr wchar_t careerPurchaseButtonName[] = L"OverhaulCareerShopPurchase";
constexpr auto crateClickEvent = "Function TAGame.GFxData_Privileges_TA.TryToUsePsyNet";
constexpr auto cratePreviewQuery = "Function TAGame.GFxData_LocalPlayer_TA.HasContainerToOpen";
constexpr auto cratePreviewClear = "Function TAGame.GFxData_LocalPlayer_TA.ClearContainerToOpen";

struct Name { int index, number; };
struct Array { std::uintptr_t data; int count, capacity; };
// An Unknown-platform persona used only by the career's friends-list view.
constexpr std::uint64_t zenPersonaUid = 0x524C435F5A454E01ull;
struct CareerPersonaId {
    std::uint64_t uid = zenPersonaUid;
    std::uint8_t rest[0x40]{};
};
static_assert(sizeof(CareerPersonaId) == 0x48);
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

class NativeTitleLayout final : public BakkesMod::Plugin::BakkesModPlugin {
    ULONGLONG deadline_ = 0;
    unsigned mutations_ = 0;
    bool reported_ = false;
    bool testing_ = true;
    struct CareerTitle {
        std::wstring label;
        std::string key, nativeId;
        std::wstring markup, icon;
        Name id{-1, 0};
        int row = -1, color = 0xEAF6FF, glow = 0;
        bool native = false;
    };
    struct Definition { Name id; std::wstring text; int color, glow; std::wstring markup, icon; };
    std::vector<CareerTitle> added_;
    std::filesystem::path folder_;
    std::string token_;
    std::string exportedTournamentTitles_;
    std::uintptr_t caller_ = 0, store_ = 0, lastCaller_ = 0;
    std::uintptr_t mainMenu_ = 0;
    bool garageMenuOpen_ = false;
    std::string layout_;
    int baseCount_ = 0, nativeSelection_ = 0;
    int inserted_ = 0, shown_ = -2;
    int mirrored_ = -1;
    bool profileOpen_ = false;
    ULONGLONG nextPoll_ = 0;
    std::shared_ptr<int> life_;
    struct CareerItem {
        std::size_t index;
        bool equipped, favorite;
        int quantity = 1;
        bool operator==(const CareerItem&) const = default;
    };
    struct ProductView { int id, slot; };
    struct EquipParams { int slot; std::uint32_t hash; std::uint8_t teamAction; };
    std::map<int, CareerItem> careerItems_;
    struct PaintedItem { CareerItem item; int product, slot, paint; std::uintptr_t online; ProductInstanceID instance; };
    std::map<std::uint32_t, PaintedItem> paintedItems_;
    std::string paintedOwnership_;
    std::map<std::uint32_t, ProductView> visibleItems_;
    std::map<std::uint32_t, std::wstring> productLabels_;
    std::set<int> unlockedHere_;
    std::uintptr_t itemCache_ = 0, localPlayer_ = 0;
    std::uintptr_t garage_ = 0, menuShell_ = 0, previewActor_ = 0;
    std::uintptr_t refreshedTitleCaller_ = 0, titleClass_ = 0, lastPreviewActor_ = 0;
    std::vector<int> lastPreviewCosmetics_;
    std::string titleWaitReason_;
    ULONGLONG nextCaseExport_ = 0;
    std::uintptr_t exportedLootTable_ = 0;
    int exportedLootCount_ = 0;
    bool casesExported_ = false;
    static constexpr int rewardItemsSlot = 11;
    std::map<int, std::uint32_t> containerHashes_;
    std::map<std::pair<int, int>, std::uint32_t> rewardHashes_;
    std::set<std::uint32_t> containers_, displayedCases_;
    std::set<int> availableCases_;
    std::string crateProbeSession_;
    struct ShopRow {
        std::size_t index;
        std::string label, state, revision, cost, amount;
        int product = 0, price = 0, code = 0, paint = 0, tab = 0, expires = 0;
        bool container = false;
        bool personal = false;
        int stock = 0;
        std::vector<std::pair<int, int>> bundleItems;
        std::string description;
    };
    struct ShopTab { std::wstring name; bool bundle; };
    std::optional<ShopRow> shopPack_;
    std::vector<ShopRow> shopOffers_;
    std::vector<ShopTab> shopTabs_;
    std::string shopToken_, shopMessage_, shopConfirmedRevision_, shopRevisionPending_;
    std::string shopBalanceShown_;
    ULONGLONG shopWaitUntil_ = 0;
    bool shopMouseWas_ = false, shopWasVisible_ = false, shopCreditConfirm_ = false;
    bool nativeShopEntry_ = false, nativeSwitchEntry_ = false, nativeCreditButtons_ = false;
    std::string rootControlStatus_;
    int shopPreviewProduct_ = 0, shopPendingProduct_ = 0;
    int shopQuantity_ = 1;
    std::uintptr_t shopQuantityParent_ = 0;
    bool shopQuantityReady_ = false, friendControlsReady_ = false;
    std::uintptr_t zenNotification_ = 0, zenNotificationManager_ = 0;
    int zenNotificationId_ = 0;
    ULONGLONG zenNoticeAttemptAfter_ = 0, zenResponseUntil_ = 0;
    std::string zenNoticeOwner_, zenNoticeKey_, zenToastKey_;
    std::string zenNoticeStatus_, zenFriendsStatus_;
    std::uintptr_t zenProjectedFriends_ = 0;
    std::uintptr_t zenAvatarRow_ = 0, zenAvatarStore_ = 0;
    ULONGLONG zenPortraitAttemptAfter_ = 0;
    std::string zenPortraitStatus_;
    ULONGLONG shopConfirmAfter_ = 0, lastShopClick_ = 0;
    bool shopBuyMouseDown_ = false, shopBuyMouseOver_ = false;
    std::wstring shopNativeLabel_;
    std::uint32_t crateProbeHash_ = 0, careerPreviewHash_ = 0;
    ULONGLONG crateRequestUntil_ = 0;
    bool careerButtonReady_ = false, careerButtonMissing_ = false;
    std::uintptr_t crateProbePlayer_ = 0, cratePreviewStateStore_ = 0;
    ULONGLONG crateProbeDeadline_ = 0, crateProbeObserveUntil_ = 0;
    // This temporary row is borrowed by the synchronous native getter.
    alignas(Array) std::array<unsigned char, 128> crateContentsRow_{};
    std::optional<Array> originalCrateContents_;
    std::uintptr_t crateContentsAddress_ = 0, crateContentsCall_ = 0;
    std::wstring crateContentsHashes_;
    std::uintptr_t crateCar_ = 0;
    std::vector<int> crateCosmetics_;
    int cratePreviewPaint_ = 0;
    std::uint32_t crateContentsLogged_ = 0;
    std::map<std::uint32_t, int> crateRarityTiles_;
    std::map<int, std::uint32_t> stockRarityThumbnails_;
    std::vector<bool> crateHasNativeThumbnail_;
    bool lookedForRarityThumbnails_ = false;

    std::string revealBlocked_;
    std::uintptr_t observedPremiumSet_ = 0, observedPremiumWorld_ = 0;
    bool requestedPremiumSet_ = false, crateRarityLogged_ = false;
    int previewStock_ = -1;
    std::uintptr_t crateUiView_ = 0;
    bool cratePreviewHidden_ = false, rarityPreviewDetached_ = false;
    bool crateOpenFocused_ = false;
    std::optional<WORD> previousCrateButtons_;
    std::array<int, 3> crateInputKeys_{};
    int hoveredGarageSlot_ = -1;
    int heldCrateReceipt_ = 0, heldCrateProduct_ = 0, heldCratePaint_ = 0;

    ULONGLONG directPreviewDeadline_ = 0, crateNoticeDeadline_ = 0;
    int crateNoticeReceipt_ = 0, crateNoticeAttempted_ = 0;
    bool crateNoticeSeen_ = false;
    std::uint32_t noticeContainerHash_ = 0;
    struct NativeCrateFlow {
        std::uintptr_t mtx = 0, drops = 0, set = 0, preview = 0;
        std::uintptr_t unseenAddress = 0, productSetAddress = 0;
        std::uintptr_t projectionOwner = 0, originalProductSet = 0;
        Array originalUnseen{};
        ProductInstanceID reward{}, noticeProduct{};
        std::uint32_t itemHash = 0;
        bool started = false, finishing = false, delivered = false, painted = false;
    } nativeCrate_;






    std::set<std::uint32_t> nativeContainerHashes_;
    bool loggedContainerView_ = false;
    std::uintptr_t products_ = 0;
    bool productsDirty_ = false, previewFailureReported_ = false;
    bool hoverActive_ = false, previewPending_ = false, legacyPreviewChecked_ = false, applyingPreview_ = false;
    std::uintptr_t dropMenu_ = 0, receiptGroup_ = 0;
    int displayedShopBatch_ = 0;
    int pendingShopBatchAck_ = 0;
    std::string shopBatchAckOwner_;
    ULONGLONG shopBatchAckRetry_ = 0;
    std::uintptr_t queuingReceiptProduct_ = 0;
    std::uint32_t receiptHash_ = 0;
    int receiptNumber_ = 0, pendingReceiptEquip_ = 0;
    ULONGLONG pendingReceiptEquipUntil_ = 0;

    ULONGLONG lastReceiptAttempt_ = 0;
    std::uintptr_t revealSet_ = 0, revealSequenceOwner_ = 0;
    Name revealSequenceName_{-1, 0};
    ULONGLONG revealDeadline_ = 0, revealReadyDeadline_ = 0;
    int revealReceipt_ = 0;
    struct Receipt { std::size_t index; int number, product, paint = 0, batch = 0; };
    struct NativeShopReceipt { Receipt receipt; std::uint32_t hash; };
    std::map<std::uintptr_t, NativeShopReceipt> nativeShopReceipts_;
    int queuingReceiptNumber_ = 0;
    std::uint32_t pendingHash_ = 0;
    int garageSlot_ = -1;
    ULONGLONG pendingUntil_ = 0;
    Name nativeTitle_{}, list_{}, selector_{}, id_{}, text_{}, color_{}, glow_{}, selected_{};
    static constexpr int firstSyntheticId = 42000;
    static bool same(Name left, Name right) {
        return left.index == right.index && left.number == right.number;
    }
    static std::wstring normalize(std::wstring value) {
        std::erase_if(value, [](wchar_t c) { return !std::iswalnum(c); });
        std::transform(value.begin(), value.end(), value.begin(),
            [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
        return value;
    }
    static std::wstring fromUtf8(const std::string& value) {
        if (value.empty()) return {};
        const int size = static_cast<int>(value.size());
        const int wideSize = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, nullptr, 0);
        if (wideSize <= 0) return {};
        std::wstring wide(wideSize, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), size, wide.data(), wideSize);
        return wide;
    }
    static std::string toUtf8(const std::wstring& value) {
        if (value.empty()) return {};
        const auto size = static_cast<int>(value.size());
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, value.data(), size, nullptr, 0, nullptr, nullptr);
        if (bytes <= 0) return {};
        std::string result(bytes, '\0');
        WideCharToMultiByte(CP_UTF8, 0, value.data(), size, result.data(), bytes, nullptr, nullptr);
        return result;
    }
    static std::string canonicalId(std::string id) {
        std::transform(id.begin(), id.end(), id.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return id;
    }
    std::string fullName(Name value) {
        auto id = name(value);
        if (id != "?" && value.number > 0) id += "_" + std::to_string(value.number - 1);
        return id;
    }
    void exportTournamentTitles(const std::map<std::string, Definition>& catalog) {
        std::ostringstream buffer;
        for (const auto& [lower, title] : catalog) {
            if (!lower.starts_with("autotour_")) continue;
            const bool ssl = lower.find("_supersoniclegend_") != std::string::npos;
            const bool gc = lower.find("_grandchampion_") != std::string::npos;
            if (!ssl && !gc) continue;
            const auto requestedColor = [](int rgb) {
                const int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
                return r >= 172 && b >= 125 && (g >= 172 || r > g + 24);
            };
            if (ssl && !requestedColor(title.glow ? title.glow : title.color)) continue;
            auto label = toUtf8(title.text);
            for (auto& ch : label) if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
            if (label.empty() || label.size() > 256) continue;
            buffer << fullName(title.id) << '\t' << label << '\t' << title.color << '\t' << title.glow << '\n';
        }
        const auto content = buffer.str();
        if (content.empty() || content == exportedTournamentTitles_) return;
        const auto target = folder_ / "overhaul-tournament-titles.tsv";
        const auto temporary = folder_ / "overhaul-tournament-titles.tmp";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            file << content;
            if (!file) return;
        }
        if (MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            exportedTournamentTitles_ = content;
            cvarManager->log("Overhaul native titles: exported available GC and SSL tournament definitions");
        }
    }
    static std::wstring getText(std::uintptr_t address, int maxLength = 512) {
        const auto str = read<Array>(address);
        if (!str || str->count <= 1 || str->count > maxLength || str->capacity < str->count) return {};
        std::wstring value(str->count, L'\0');
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(str->data),
            value.data(), value.size() * sizeof(wchar_t), nullptr) || value.back() != L'\0') return {};
        value.pop_back();
        return value;
    }
    static Definition definition(std::uintptr_t row) {
        return {read<Name>(row).value_or(Name{-1, 0}), getText(row + 8),
            read<int>(row + 0x24).value_or(0xEAF6FF) & 0xFFFFFF,
            read<int>(row + 0x28).value_or(0) & 0xFFFFFF, getText(row + 0x30), getText(row + 0x40)};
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
    bool call(const char* function, Params& args) {
        return callOn(store_, function, args, sizeof(Params));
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
    std::map<int, CareerItem> purchasedItems(const std::string& contents) {
        std::map<int, CareerItem> result;
        std::istringstream input(contents);
        std::string line;
        std::getline(input, line);
        for (std::size_t index = 0; result.size() < 1024 && std::getline(input, line); ++index) {
            const bool loot = line.starts_with("loot\t");
            if (!loot && !line.starts_with("equip\t")) continue;
            if (line.back() == '\r') line.pop_back();
            const auto labelEnd = line.find('\t', 6);
            if (labelEnd == std::string::npos || labelEnd + 3 >= line.size() || line[labelEnd + 2] != '\t') continue;
            const auto separator = line.find(':', labelEnd + 3);
            if (separator == std::string::npos) continue;
            const auto category = line.substr(labelEnd + 3, separator - labelEnd - 3);
            if (category != "decal" && category != "wheels" && category != "boost" &&
                category != "antenna" && category != "topper" && category != "engine" &&
                category != "trail" && category != "goal" && category != "finish" &&
                category != "accent" && category != "anthem" && !loot) continue;
            int id = 0;
            const auto flag = line.find('\t', separator + 1);
            const auto idEnd = flag == std::string::npos ? line.size() : flag;
            const auto parsed = std::from_chars(line.data() + separator + 1, line.data() + idEnd, id);
            if (id > 0 && parsed.ec == std::errc{} && parsed.ptr == line.data() + idEnd) {
                const auto quantityStart = flag == std::string::npos ? std::string::npos : line.find('\t', flag + 1);
                const bool favorite = flag != std::string::npos && flag + 1 < line.size() && line[flag + 1] == '1';
                int quantity = 1;
                if (quantityStart != std::string::npos) {
                    const auto end = line.data() + line.size();
                    const auto parsedQuantity = std::from_chars(line.data() + quantityStart + 1, end, quantity);
                    if (parsedQuantity.ec != std::errc{} || parsedQuantity.ptr != end || quantity < 1) quantity = 1;
                }
                result.try_emplace(id, CareerItem{index, line[labelEnd + 1] == '1', favorite, quantity});
            }
        }
        return result;
    }
    std::optional<std::set<int>> cachedIds(std::uintptr_t cache) {
        const auto offset = property(classOf(cache), "Products", 16);
        if (!offset) return {};
        const auto array = read<Array>(cache + *offset);
        if (!array || array->count < 0 || array->count > 65536 || array->capacity < array->count) return {};
        std::vector<int> values(array->count);
        if (!values.empty() && !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(array->data),
            values.data(), values.size() * sizeof(int), nullptr)) return {};
        return std::set<int>(values.begin(), values.end());
    }
    void clearItems() {
        lastPreviewActor_ = 0;
        lastPreviewCosmetics_.clear();
        hoverActive_ = false;
        previewPending_ = false;
        if (objectName(classOf(itemCache_)) == "CachedUnlockedProducts_TA") {
            for (int id : unlockedHere_) callOn(itemCache_, "Remove", id, sizeof(id));
        }
        itemCache_ = 0;
        unlockedHere_.clear();
        careerItems_.clear();
        paintedItems_.clear();
        paintedOwnership_.clear();
        visibleItems_.clear();
        productLabels_.clear();
        displayedCases_.clear();
        availableCases_.clear();
        pendingHash_ = 0;
        productsDirty_ = false;
    }
    void clearLegacyItemOverride() {
        if (legacyPreviewChecked_) return;
        std::ifstream preview(folder_ / "overhaul-garage-preview.txt");
        std::string value;
        if (!std::getline(preview, value) || value.empty() || value.size() > 4096) return;
        auto code = cvarManager->getCvar("cl_itemmod_code");
        auto enabled = cvarManager->getCvar("cl_itemmod_enabled");
        if (!code || !enabled) return;
        legacyPreviewChecked_ = true;
        if (enabled.getBoolValue() && code.getStringValue() == value) {
            enabled.setValue(0);
            cvarManager->log("Overhaul native garage: cleared legacy career item override");
        }
    }
    void refreshItems(std::uintptr_t screen = 0) {
        const auto snapshot = session();
        if (!testing_ || !offline() || snapshot.empty()) { clearItems(); return; }
        if (screen) {
            const auto player = objectProperty(objectProperty(screen, "Shell"), "Player");
            if (player) localPlayer_ = player;
        }
        const auto profile = objectProperty(localPlayer_, "Profile");
        const auto save = objectProperty(profile, "SaveData");
        const auto cache = objectProperty(save, "CachedUnlockedProducts");
        if (cache != itemCache_) clearItems();
        if (objectName(classOf(cache)) != "CachedUnlockedProducts_TA") return;
        itemCache_ = cache;
        auto nextItems = purchasedItems(snapshot);
        const bool changedPaints = refreshPaintedItems(snapshot);
        if (!screen && nextItems == careerItems_ && !changedPaints) return;
        if (nextItems != careerItems_) {
            productsDirty_ = true;
            previewPending_ = true;
        }
        careerItems_ = std::move(nextItems);
        for (auto it = unlockedHere_.begin(); it != unlockedHere_.end();) {
            if (careerItems_.contains(*it)) { ++it; continue; }
            int id = *it;
            if (callOn(cache, "Remove", id, sizeof(id))) {
                it = unlockedHere_.erase(it);
                productsDirty_ = true;
            }
            else ++it;
        }
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        const auto existing = cachedIds(cache);
        if (!existing) return;
        for (const auto& [productId, item] : careerItems_) {
            if (existing->contains(productId) || !items.GetProduct(productId)) continue;
            int id = productId;
            if (callOn(cache, "Add", id, sizeof(id))) {
                unlockedHere_.insert(id);
                productsDirty_ = true;
                cvarManager->log("Overhaul native garage: unlocked career item " + std::to_string(id));
            }
        }
    }
    bool refreshPaintedItems(const std::string& snapshot) {
        std::istringstream input(snapshot);
        std::string line, signature;
        std::map<std::pair<int, int>, CareerItem> owned;
        std::getline(input, line);
        for (std::size_t index = 0; std::getline(input, line); ++index) {
            if (!line.starts_with("equip\t") && !line.starts_with("loot\t")) continue;
            std::istringstream row(line);
            std::string type, label, selected, key, favorite, quantity;
            std::getline(row, type, '\t');
            std::getline(row, label, '\t');
            std::getline(row, selected, '\t');
            std::getline(row, key, '\t');
            std::getline(row, favorite, '\t');
            std::getline(row, quantity, '\t');
            const auto first = key.find(':');
            const auto second = first == std::string::npos ? first : key.find(':', first + 1);
            if (second == std::string::npos) continue;
            const auto product = shopNumber(key.substr(first + 1, second - first - 1));
            const auto paint = shopNumber(key.substr(second + 1));
            if (!product || paint < 1 || paint > 31) continue;
            owned[{product, paint}] = CareerItem{index, selected == "1", favorite == "1",
                std::max(1, shopNumber(quantity))};
            signature += std::to_string(index) + ':' + line + '\n';
        }
        if (signature == paintedOwnership_) return false;
        const auto drops = findFromMenu(mainMenu_, "ContainerDrops", "GFxData_ContainerDrops_TA");
        auto items = gameWrapper->GetItemsWrapper();
        if (!owned.empty() && (!drops || !items)) return false;
        std::map<std::uint32_t, PaintedItem> next;
        for (const auto& [identity, item] : owned) {
            const auto [id, paint] = identity;
            const auto old = std::find_if(paintedItems_.begin(), paintedItems_.end(), [id, paint](const auto& entry) {
                return entry.second.product == id && entry.second.paint == paint;
            });
            if (old != paintedItems_.end()) {
                auto projected = old->second;
                projected.item = item;
                next.emplace(old->first, projected);
                continue;
            }
            auto product = items.GetProduct(id);
            if (!product) continue;
            auto slot = product.GetSlot();
            if (!slot) continue;
            const auto online = transientCrateReward(drops, id, paint);
            const auto instanceField = inheritedProperty<ProductInstanceID>(classOf(online), "InstanceID");
            const auto instance = instanceField ? read<ProductInstanceID>(online + *instanceField) : std::nullopt;
            std::uint32_t hash = 0;
            if (!instance || !callOn(online, "OnlineProductHash", hash, sizeof(hash)) || !hash) continue;
            next.emplace(hash, PaintedItem{item, id, slot.GetSlotIndex(), paint, online, *instance});
            cvarManager->log("Overhaul native garage: projected career paint " + std::to_string(id) + ':' + std::to_string(paint));
        }
        paintedItems_ = std::move(next);
        paintedOwnership_ = std::move(signature);
        productsDirty_ = previewPending_ = true;
        return true;
    }
    template<typename T>
    std::optional<int> inheritedProperty(std::uintptr_t cls, const char* key) {
        for (unsigned depth = 0; cls && depth < 16; ++depth, cls = superOf(cls)) {
            if (const auto offset = property(cls, key, sizeof(T))) return offset;
        }
        return {};
    }
    bool setMenuValue(std::uintptr_t object, const char* key, int value, bool flag = false) {
        const auto cls = classOf(object);
        const auto table = inheritedProperty<Name>(cls, "TableName");
        const auto index = inheritedProperty<int>(cls, "RowIndex");
        const auto column = findName(key);
        if (!table || !index || column.index < 0) return false;
        const auto tableName = read<Name>(object + *table);
        const auto row = read<int>(object + *index);
        if (!tableName || tableName->index < 0 || !row || *row < 0 || *row >= 65536) return false;
        const auto data = objectProperty(objectProperty(object, "Shell"), "DataStore");
        if (objectName(classOf(data)) != "GFxDataStore_X") return false;
        CountParams countArgs{*tableName, -1};
        if (!callOn(data, "GetRowCount", countArgs, sizeof(countArgs)) || *row >= countArgs.value) return false;
        IntParams args{*tableName, *row, column, value};
        return callOn(data, flag ? "SetBoolValue" : "SetIntValue", args, sizeof(args));
    }
    void styleCrateRarity(std::uintptr_t view, std::uint32_t hash) {
        const auto tile = crateRarityTiles_.find(hash);
        if (!careerPreviewHash_ || tile == crateRarityTiles_.end() || !offline() || !mainMenu_) return;
        // Product icons can complete while the new preview is opening and
        // before MenuStack reports it as the top view.
        const auto cls = classOf(view);
        const auto table = inheritedProperty<Name>(cls, "TableName");
        const auto index = inheritedProperty<int>(cls, "RowIndex");
        const auto row = index ? read<int>(view + *index) : std::nullopt;
        const auto binding = table ? read<Name>(view + *table) : std::nullopt;
        const auto data = objectProperty(objectProperty(view, "Shell"), "DataStore");
        if (!binding || !row || *row < 0 || objectName(classOf(data)) != "GFxDataStore_X") return;
        static constexpr const wchar_t* labels[] = {L"Base Drop", L"Sport Drop", L"Special Drop", L"Deluxe Drop",
            L"Import Drop", L"Exotic Drop", L"Black Market Drop"};
        if (tile->second < 0 || tile->second >= static_cast<int>(std::size(labels))) return;
        const std::wstring label(labels[tile->second]);
        const auto length = static_cast<int>(label.size() + 1);
        for (const auto* key : {"ProductLabel", "ProductLongLabel"}) {
            const auto fieldName = findName(key);
            if (fieldName.index < 0) continue;
            StringParams args{*binding, *row, fieldName, 0,
                {reinterpret_cast<std::uintptr_t>(label.c_str()), length, length}};
            callOn(data, "SetStringValue", args, sizeof(args));
        }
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
    std::uint32_t clickedCrate(std::uintptr_t menu) {
        const auto inventory = gfxObject(topScaleformScreen(menu), L"premiumMenu");
        if (!inventory) {
            cvarManager->log("Overhaul crate click: inventory Scaleform object unavailable");
            return 0;
        }
        const auto cached = gfxInt(inventory, L"m_cachedContainerHashId").value_or(0);
        if (cached && cached != -1) return std::bit_cast<std::uint32_t>(cached);
        // Public fallback: accept only if the details and selected tile both reference the same product.
        const auto listView = gfxObject(inventory, L"premiumListView");
        const auto tiles = gfxObject(listView, L"tileList");
        const auto data = gfxObject(tiles, L"dataProvider");
        const auto index = gfxInt(tiles, L"selectedIndex");
        const auto details = gfxObject(inventory, L"productDetailsMovie");
        const auto product = gfxActionScriptObject(details, L"getProduct");
        const auto hash = gfxInt(product, L"hashId");
        if (!data || objectName(classOf(data)) != "GFxObject" || !index || *index < 0 || *index >= 2500 ||
            !hash || !*hash || *hash == -1) return 0;
        struct TileParams { int index, hash; };
        TileParams tile{*index, 0};
        return callOn(data, "GetElementInt", tile, sizeof(tile)) && tile.hash == *hash
            ? std::bit_cast<std::uint32_t>(*hash) : 0;
    }
    void handleCrateClick() {
        if (crateProbeHash_ || cratePreviewStateStore_ || !offline() || session().empty()) return;
        const auto stack = gameWrapper->GetMenuStack();
        const auto top = stack ? stack.GetTopMenu() : "";
        if (top != "PremiumInventoryMenuMovie" && top != "PremiumInventoryMenu") return;
        const auto hash = clickedCrate(stack.memory_address);
        if (!hash) {
            cvarManager->log("Overhaul crate click: no exact selection could be read");
            return;
        }
        armCratePreviewProbe(hash);
        if (crateProbeHash_ != hash) return;
        cvarManager->log("Overhaul crate click: matched career crate " + std::to_string(hash));
        const std::weak_ptr<int> life = life_;
        gameWrapper->SetTimeout([this, life, hash](GameWrapper*) {
            if (life.expired() || crateProbeHash_ != hash) return;
            const auto menu = gameWrapper->GetMenuStack();
            const auto current = menu ? menu.GetTopMenu() : "";
            if (offline() && session().starts_with(crateProbeSession_ + '\t') &&
                (current == "PremiumInventoryMenuMovie" || current == "PremiumInventoryMenu")) {
                if (!openCrateFromInventory(menu.memory_address, hash)) rebuildMainMenuForCrate();
            } else {
                finishCratePreview(0);
            }
        }, .05f);
    }
    static bool isCratePreviewMenu(const std::string& top) {
        return top == "PremiumContainerMenuMovie" || top == "PreviewListMenuMovie" ||
               top == "PremiumContainerMenu" || top == "PremiumContainerMenuScreen" ||
               top == "PreviewListMenu";
    }
    struct CareerCrateRow {
        std::size_t index;
        int product;
        bool hasLoot;
    };
    static std::optional<CareerCrateRow> careerCrateRow(
            const std::string& snapshot, std::uint32_t hash) {
        if (!hash) return {};
        std::istringstream input(snapshot);
        std::string line;
        std::getline(input, line);
        for (std::size_t index = 0; std::getline(input, line); ++index) {
            if (!line.starts_with("open-container\t")) continue;
            const auto loot = line.rfind('\t');
            if (loot == std::string::npos || loot + 2 != line.size() ||
                (line.back() != '0' && line.back() != '1')) continue;
            const auto hashStart = line.rfind('\t', loot - 1);
            if (hashStart == std::string::npos || hashStart == 0) continue;
            const auto idStart = line.rfind('\t', hashStart - 1);
            if (idStart == std::string::npos) continue;
            std::uint32_t rowHash{};
            int product{};
            const auto* base = line.data();
            const auto id = std::from_chars(base + idStart + 1, base + hashStart, product);
            const auto parsedHash = std::from_chars(base + hashStart + 1, base + loot, rowHash);
            if (id.ec == std::errc{} && id.ptr == base + hashStart && product > 0 &&
                parsedHash.ec == std::errc{} && parsedHash.ptr == base + loot && rowHash == hash)
                return CareerCrateRow{index, product, line.back() == '1'};
        }
        return {};
    }
    void findStockRarityThumbnails() {
        if (lookedForRarityThumbnails_) return;
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        auto products = items.GetAllProducts();
        if (products.Count() <= 0 || products.Count() > 40000) return;
        lookedForRarityThumbnails_ = true;
        for (int i = 0; i < products.Count(); ++i) {
            auto product = products.Get(i);
            if (!product || std::ranges::find(shopDropIds, product.GetID()) != shopDropIds.end()) continue;
            auto slot = product.GetSlot();
            if (!slot || slot.GetSlotIndex() != rewardItemsSlot) continue;
            const auto quality = product.GetQuality();
            if (quality > 6) continue;
            const auto label = canonicalId(product.GetLabel().ToString());
            if (label.find("drop") == std::string::npos) continue;
            auto attributes = product.GetAttributes();
            bool previewOnly = false;
            for (int index = 0; index < attributes.Count(); ++index) {
                const auto attribute = attributes.Get(index);
                if (attribute && isKind(attribute.memory_address, "ProductAttribute_PreviewOnly_TA")) {
                    previewOnly = true;
                    break;
                }
            }
            const auto thumbnail = product.GetThumbnailPackageName();
            if (!previewOnly || thumbnail.empty() || canonicalId(thumbnail).starts_with("giftbox_")) continue;
            std::uint32_t hash{};
            if (callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) && hash) {
                stockRarityThumbnails_.emplace(quality, hash);
                cvarManager->log("Overhaul crate: found native rarity preview " + std::to_string(quality) +
                    " in " + thumbnail);
            }
        }
        if (stockRarityThumbnails_.empty())
            cvarManager->log("Overhaul crate: historical rarity thumbnails absent from the installed product catalogue");
    }
    void supplyCareerCrateContents(std::uintptr_t drops, void* params) {
        if (originalCrateContents_ || !careerPreviewHash_ || !offline() || !params) return;
        const auto snapshot = session();
        const auto crate = careerCrateRow(snapshot, careerPreviewHash_);
        const auto parameter = reinterpret_cast<std::uintptr_t>(params);
        const auto cls = classOf(drops);
        const auto getter = field(cls, "GetPossibleContainerDrops");
        const auto productParam = property(getter, "ProductID", 4);
        if (!crate || !crate->hasLoot || !productParam || read<int>(parameter + *productParam) != crate->product) return;
        const auto list = property(cls, "ContainerDropList", 16);
        const auto inner = read<std::uintptr_t>(field(cls, "ContainerDropList") + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto stride = read<int>(inner + 0x74).value_or(0);
        const auto idOffset = property(type, "ProductID", 4);
        const auto contentsOffset = property(type, "PossibleContents", 16);
        if (!list || objectName(type) != "ContainerInfo" || !idOffset || !contentsOffset ||
            stride < 24 || stride > static_cast<int>(crateContentsRow_.size()) ||
            *idOffset + 4 > stride || *contentsOffset + 16 > stride) return;
        const auto location = drops + *list;
        const auto original = read<Array>(location);
        if (!original || original->count < 0 || original->count > 2500 ||
            original->capacity < original->count || (original->count && !original->data)) return;
        if (std::ranges::find(shopDropIds, crate->product) == shopDropIds.end()) {
            for (int i = 0; i < original->count; ++i) {
                if (read<int>(original->data + i * stride + *idOffset) == crate->product) return;
            }
        }

        const auto prefix = "\ncrate-qualities\t" + std::to_string(crate->product) + '\t';
        const auto start = snapshot.find(prefix);
        if (start == std::string::npos) return;
        const auto end = snapshot.find('\n', start + prefix.size());
        auto qualities = snapshot.substr(start + prefix.size(),
            end == std::string::npos ? std::string::npos : end - start - prefix.size());
        if (qualities.empty() || qualities.size() > 128) return;
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        findStockRarityThumbnails();
        // Keep the installed preview-only assets when available. The physical
        // drops only supply the existing tile's rarity and label otherwise.
        std::map<int, std::uint32_t> tiles = stockRarityThumbnails_;
        for (const int id : shopDropIds) {
            auto product = items.GetProduct(id);
            if (!product) continue;
            std::uint32_t hash{};
            if (callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) && hash)
                tiles.emplace(product.GetQuality(), hash);
        }
        std::istringstream input(qualities);
        std::wstring hashes;
        std::vector<bool> usesNativeThumbnails;
        std::string entry;
        while (std::getline(input, entry, ',')) {
            const auto colon = entry.find(':');
            if (colon == std::string::npos) return;
            int quality{}, product{};
            const auto rarity = std::from_chars(entry.data(), entry.data() + colon, quality);
            const auto item = std::from_chars(entry.data() + colon + 1, entry.data() + entry.size(), product);
            if (rarity.ec != std::errc{} || rarity.ptr != entry.data() + colon || quality < 0 || quality > 9 ||
                item.ec != std::errc{} || item.ptr != entry.data() + entry.size() || product <= 0) return;
            std::uint32_t hash{};
            if (const auto tile = tiles.find(quality); tile != tiles.end()) {
                hash = tile->second;
            } else {
                auto example = items.GetProduct(product);
                if (!example || !callOn(example.memory_address, "GetHashID", hash, sizeof(hash)) || !hash) return;
            }
            if (quality <= 6) crateRarityTiles_.insert_or_assign(hash, quality);
            usesNativeThumbnails.push_back(stockRarityThumbnails_.contains(quality));
            if (!hashes.empty()) hashes += L',';
            hashes += std::to_wstring(std::bit_cast<std::int32_t>(hash));
        }
        if (hashes.empty()) return;
        crateContentsHashes_ = std::move(hashes);
        crateHasNativeThumbnail_ = std::move(usesNativeThumbnails);
        crateContentsRow_.fill(0);
        std::memcpy(crateContentsRow_.data() + *idOffset, &crate->product, sizeof(crate->product));
        const auto characters = static_cast<int>(crateContentsHashes_.size() + 1);
        const Array contents{reinterpret_cast<std::uintptr_t>(crateContentsHashes_.c_str()), characters, characters};
        std::memcpy(crateContentsRow_.data() + *contentsOffset, &contents, sizeof(contents));
        const Array oneRow{reinterpret_cast<std::uintptr_t>(crateContentsRow_.data()), 1, 1};
        if (!WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(location), &oneRow, sizeof(oneRow), nullptr))
            return;
        originalCrateContents_ = original;
        crateContentsAddress_ = location;
        crateContentsCall_ = parameter;
    }
    void restoreCareerCrateContents() {
        if (!originalCrateContents_) return;
        if (!WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(crateContentsAddress_),
                &*originalCrateContents_, sizeof(Array), nullptr)) return;
        originalCrateContents_.reset();
        crateContentsAddress_ = crateContentsCall_ = 0;
        if (crateContentsLogged_ != careerPreviewHash_) {
            crateContentsLogged_ = careerPreviewHash_;
            cvarManager->log("Overhaul crate: supplied local rarity tiles to the native preview");
        }
    }
    std::uintptr_t careerCrateControls(std::uintptr_t screen, std::uintptr_t movie) {
        if (const auto direct = gfxObject(screen, L"containerInfoContainer")) return direct;
        const auto view = gfxObject(screen, L"m_previewMenu");
        if (const auto nested = gfxObject(view, L"containerInfoContainer")) return nested;
        for (const auto* path : {L"projectx.core.UIMenu", L"projectx.core::UIMenu"}) {
            const auto menuClass = gfxObject(movie, path, "GetVariableObject");
            const auto active = gfxActionScriptObject(menuClass, L"getActiveMenu");
            if (const auto activeView = gfxObject(active, L"containerInfoContainer")) return activeView;
        }
        const auto active = gfxActionScriptObject(movie, L"projectx.core.UIMenu.getActiveMenu");
        if (const auto activeView = gfxObject(active, L"containerInfoContainer")) return activeView;
        // Keep the content control for this preview when focus moves to the
        // confirmation modal or to the game after the cinematic.
        if (objectName(classOf(crateUiView_)) == "GFxObject" && gfxObject(crateUiView_, L"stage"))
            return crateUiView_;
        auto focused = gfxObject(gfxObject(screen, L"stage"), L"focus");
        for (int i = 0; focused && i < 12; ++i, focused = gfxObject(focused, L"parent")) {
            if (const auto controls = gfxObject(focused, L"containerInfoContainer")) return controls;
        }
        return 0;
    }
    void setCratePreviewHidden(bool hidden) {
        auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu()) || !careerPreviewHash_) return;
        const auto screen = topScaleformScreen(stack.memory_address);
        const auto hash = gfxInt(screen, L"data").value_or(0);
        if (!hash || std::bit_cast<std::uint32_t>(hash) != careerPreviewHash_) return;
        // Keep the screen on the native stack so the stock receipt can
        // open and close normally above it.
        const bool changed = gfxSetInt(screen, L"alpha", hidden ? 0 : 1);
        if (changed) {
            gfxSetBool(screen, L"mouseChildren", !hidden);
            gfxSetBool(screen, L"tabChildren", !hidden);
            cratePreviewHidden_ = hidden;
        }
    }
    bool gfxSetObject(std::uintptr_t object, const wchar_t* member, std::uintptr_t value) {
        if (!object || !value || objectName(classOf(object)) != "GFxObject" ||
            objectName(classOf(value)) != "GFxObject") return false;
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; std::uintptr_t value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, value};
        return callOn(object, "SetObject", args, sizeof(args));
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
    static int crateStock(const std::string& snapshot, std::uint32_t hash, int defaultValue) {
        const auto key = "\ncrate-stock\t" + std::to_string(hash) + '\t';
        const auto start = snapshot.find(key);
        if (start == std::string::npos) return defaultValue;
        const auto* first = snapshot.data() + start + key.size();
        const auto newline = snapshot.find('\n', start + key.size());
        const auto* end = snapshot.data() + (newline == std::string::npos ? snapshot.size() : newline);
        int quantity{};
        const auto parsed = std::from_chars(first, end, quantity);
        return parsed.ec == std::errc{} && parsed.ptr == end && quantity > 0 ? quantity : defaultValue;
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
    std::optional<float> gfxFloat(std::uintptr_t object, const wchar_t* member) {
        if (!object || objectName(classOf(object)) != "GFxObject") return {};
        const auto length = static_cast<int>(std::wcslen(member) + 1);
        struct Params { Array path; float value; };
        Params args{{reinterpret_cast<std::uintptr_t>(member), length, length}, 0};
        if (!callOn(object, "GetFloat", args, offsetof(Params, value) + sizeof(args.value)) &&
            !callOn(object, "GetFloat", args, sizeof(args))) return {};
        return args.value;
    }
    std::uintptr_t gfxElementObject(std::uintptr_t list, int index) {
        struct Params { int index; int padding; std::uintptr_t type, result; };
        Params args{index, 0, 0, 0};
        if (callOn(list, "GetElementObject", args, sizeof(args)) && args.result) return args.result;
        return gfxObject(list, std::to_wstring(index).c_str());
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
    bool gfxDraw(std::uintptr_t graphics, const wchar_t* method, std::initializer_list<float> numbers) {
        if (numbers.size() > 5) return false;
        std::array<ScaleformValue, 5> values{};
        auto output = values.begin();
        for (const float number : numbers) *output++ = ScaleformValue::real(number);
        return gfxInvoke(graphics, method, values.data(), static_cast<int>(numbers.size()));
    }

    std::uintptr_t attachNativeMenuButton(std::uintptr_t parent, const wchar_t* name) {
        if (const auto existing = gfxObject(parent, name)) return existing;
        if (objectName(classOf(parent)) != "GFxObject") return 0;
        // This is the actual BranchingMenu control linked into Rocket League's UI.
        // Attach the game's symbol and let its own ActionScript dispatch the click.
        constexpr wchar_t symbol[] = L"NewBasicMenuButtonWithIcon";
        const auto length = static_cast<int>(std::wcslen(name) + 1);
        struct Attach {
            Array symbol, name;
            int depth, pad;
            std::uintptr_t type, result;
        };
        Attach args{{reinterpret_cast<std::uintptr_t>(symbol), std::size(symbol), std::size(symbol)},
            {reinterpret_cast<std::uintptr_t>(name), length, length}, -1, 0, 0, 0};
        const auto fn = field(classOf(parent), "AttachMovie");
        if (property(fn, "symbolname", sizeof(Array)) != 0 ||
            property(fn, "instancename", sizeof(Array)) != offsetof(Attach, name) ||
            property(fn, "Depth", sizeof(int)) != offsetof(Attach, depth) ||
            property(fn, "Type", sizeof(std::uintptr_t)) != offsetof(Attach, type) ||
            property(fn, "ReturnValue", sizeof(std::uintptr_t)) != offsetof(Attach, result)) return 0;
        return callOn(parent, "AttachMovie", args, sizeof(args)) && gfxObject(args.result, L"stage")
            ? args.result : 0;
    }

    bool syncNativeMenuButton(std::uintptr_t parent, const wchar_t* name, const wchar_t* label,
        int x, int y, int width, bool visible, bool enabled = true) {
        const auto control = visible ? attachNativeMenuButton(parent, name) : gfxObject(parent, name);
        if (!control) return false;
        if (!visible) {
            gfxSetBool(control, L"visible", false);
            return false;
        }
        if (!gfxSetString(control, L"name", name) || !gfxSetString(control, L"label", label) ||
            !gfxSetInt(control, L"width", width) || !gfxSetInt(control, L"x", x) || !gfxSetInt(control, L"y", y)) {
            gfxSetBool(control, L"visible", false);
            return false;
        }
        gfxSetBool(control, L"enabled", enabled);
        gfxSetBool(control, L"mouseEnabled", enabled);
        gfxSetBool(control, L"focusable", enabled);
        gfxSetBool(control, L"tabEnabled", enabled);
        gfxInvoke(control, L"validateNow", nullptr, 0);
        gfxSetBool(control, L"visible", true);
        const bool bound = gfxInt(control, L"width").value_or(0) > 40 &&
            gfxInt(control, L"height").value_or(0) > 12 && gfxBool(control, L"visible");
        if (!bound) gfxSetBool(control, L"visible", false);
        return bound;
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

    void setNativeEntryState(const char* key, bool ready, bool& previous) {
        if (previous == ready) return;
        previous = ready;
        auto value = cvarManager->getCvar(key);
        if (value) value.setValue(ready ? 1 : 0);
        if (ready) cvarManager->log(std::string("Overhaul menu: native control ready (") + key + ')');
    }

    static bool isCareerRoot(const std::string& top) {
        return top == "RootMenuMovie" || top == "RootMenu" || top == "MainMenuMovie" ||
            top == "MainMenu" || top == "MainMenuRoot" || top == "Main";
    }

    struct RootControlLayout { std::uintptr_t menu; int x, y, height; };

    std::optional<RootControlLayout> rootControlLayout(std::uintptr_t stack) {
        const auto readLayout = [this](std::uintptr_t menu) -> std::optional<RootControlLayout> {
            const auto point = gfxActionScriptObject(menu, L"getControlContainerPosition");
            const auto x = gfxInt(point, L"x"), y = gfxInt(point, L"y");
            int height = 0;
            if (!x || !y || *x < 0 || *x > 64 || *y < 40 ||
                !gfxInvoke(menu, L"getControlContainerHeight", nullptr, 0, nullptr, &height) ||
                height < 52 || height > 400) return {};
            return RootControlLayout{menu, *x, *y, height};
        };
        const auto active = activeNativeMenu(stack);
        if (const auto layout = readLayout(active)) return layout;
        std::uintptr_t movie = 0;
        const auto screen = topScaleformScreen(stack, &movie);
        if (const auto layout = readLayout(screen)) return layout;
        if (const auto layout = readLayout(gfxActionScriptObject(movie, L"projectx.core.UIMenu.getActiveMenu"))) return layout;
        auto stage = gfxObject(active, L"stage");
        if (!stage) stage = gfxObject(screen, L"stage");
        auto focus = gfxObject(stage, L"focus");
        for (int i = 0; focus && i < 12; ++i, focus = gfxObject(focus, L"parent")) {
            if (const auto layout = readLayout(focus)) return layout;
        }
        return {};
    }

    void syncNativeCareerEntries(const std::string& snapshot) {
        friendControlsReady_ = false;
        bool shop = false, sw = false;
        if (!snapshot.empty() && offline()) {
            const auto stack = gameWrapper->GetMenuStack();
            if (stack && isCareerRoot(stack.GetTopMenu())) {
                std::string status = "public root layout unavailable";
                if (const auto layout = rootControlLayout(stack.memory_address)) {
                    constexpr int spacing = 35, width = 240; // BranchingMenu geometry.
                    const bool offers = snapshot.find("\nshop-credits\t") != std::string::npos;
                    const auto inset = gfxObject(layout->menu, L"m_initControlPosition");
                    const auto x = layout->x + gfxInt(inset, L"x").value_or(6);
                    shop = syncNativeMenuButton(layout->menu, L"OverhaulLiveCareerShop", L"ITEM SHOP",
                        x, layout->y - spacing, width, offers);
                    sw = syncNativeMenuButton(layout->menu, L"OverhaulLiveSwitchToHub", L"SWITCH TO HUB",
                        x, layout->y - spacing * (offers ? 2 : 1), width, true);
                    const bool pendingFriend = zenRequestRow(snapshot).has_value() &&
                        !isZenNoticeInNativePanel();
                    const int friendX = x + 340, friendY = layout->y - spacing;
                    const bool friendTitle = syncNativeMenuButton(layout->menu, L"OverhaulZenRequest",
                        L"ZEN - FRIEND REQUEST", friendX, friendY, 248, pendingFriend, false);
                    const bool accept = syncNativeMenuButton(layout->menu, L"OverhaulZenAccept",
                        L"ACCEPT", friendX, friendY + spacing, 120, pendingFriend);
                    const bool decline = syncNativeMenuButton(layout->menu, L"OverhaulZenDecline",
                        L"DECLINE", friendX + 128, friendY + spacing, 120, pendingFriend);
                    friendControlsReady_ = friendTitle && accept && decline;
                    status = std::string("root layout resolved; Career Shop=") + (shop ? "native" : offers ? "fallback" : "unavailable") +
                        ", Switch to Hub=" + (sw ? "native" : "fallback");
                }
                if (rootControlStatus_ != status) {
                    rootControlStatus_ = status;
                    cvarManager->log("Overhaul menu: " + status);
                }
            }
        }
        setNativeEntryState("rlc_native_shop_entry", shop, nativeShopEntry_);
        setNativeEntryState("rlc_native_switch_entry", sw, nativeSwitchEntry_);
    }

    struct ZenRequestRow { std::size_t index; int revision; };
    static std::optional<ZenRequestRow> zenRequestRow(const std::string& snapshot) {
        std::istringstream input(snapshot);
        std::string row;
        std::getline(input, row);
        constexpr std::string_view prefix = "friend-request\t";
        for (std::size_t index = 0; std::getline(input, row); ++index) {
            if (!row.starts_with(prefix)) continue;
            std::istringstream columns(row.substr(prefix.size()));
            std::string display, id, revision;
            std::getline(columns, display, '\t');
            std::getline(columns, id, '\t');
            std::getline(columns, revision);
            if (id == "zen") return ZenRequestRow{index, shopNumber(revision)};
        }
        return {};
    }

    bool resolveZenRequest(bool accept) {
        if (!offline() || GetTickCount64() < zenResponseUntil_) return false;
        const auto snapshot = session();
        const auto request = zenRequestRow(snapshot);
        const auto owner = snapshot.substr(0, snapshot.find('\t'));
        if (!request || !sendRequest(owner, accept ? "accept-friend" : "decline-friend", request->index)) return false;
        zenResponseUntil_ = GetTickCount64() + 4000;
        return true;
    }

    void logSocialStage(std::string& stage, const char* message) {
        if (stage == message) return;
        stage = message;
        cvarManager->log("Overhaul social: " + stage);
    }
    std::uintptr_t nativeSocialClass(std::uintptr_t receiver, const wchar_t* path, const char* expected) {
        if (!receiver) return 0;
        const auto meta = classOf(classOf(receiver));
        if (objectName(meta) != "Class") return 0;
        const int length = static_cast<int>(std::wcslen(path) + 1);
        const Array name{reinterpret_cast<std::uintptr_t>(path), length, length};
        struct Find { Array name; std::uintptr_t type, result; };
        Find query{name, meta, 0};
        if (callOn(receiver, "FindObject", query, sizeof(query)) && objectName(query.result) == expected &&
            classOf(query.result) == meta) return query.result;
        struct Load { Array name; std::uintptr_t type; std::uint32_t mayFail, padding; std::uintptr_t result; };
        Load load{name, meta, 1, 0, 0};
        if (callOn(receiver, "DynamicLoadObject", load, sizeof(load)) && objectName(load.result) == expected &&
            classOf(load.result) == meta) return load.result;
        return 0;
    }
    std::uintptr_t nativeSocialSingleton(std::uintptr_t anchor, const char* table,
        const char* expected, const wchar_t* path, bool create) {
        if (const auto bound = findFromMenu(anchor, table, expected)) return bound;
        const auto store = objectProperty(objectProperty(anchor, "Shell"), "DataStore");
        if (!isKind(store, "GFxDataStore_X")) return 0;
        const auto type = nativeSocialClass(store, path, expected);
        if (!type) return 0;
        struct Row { std::uintptr_t type; int row, placed; std::uintptr_t result; };
        Row args{type, 0, 0, 0};
        if (callOn(store, "GetObject", args, sizeof(args)) && classOf(args.result) == type) return args.result;
        if (create && callOn(store, "CreateObject", args, sizeof(args)) && classOf(args.result) == type) return args.result;
        return 0;
    }
    std::uintptr_t nativeNotificationPanel(bool create = false) {
        constexpr auto path = L"TAGame.GFxData_NotificationManager_TA";
        const auto panel = nativeSocialSingleton(mainMenu_, "NotificationManager", "GFxData_NotificationManager_TA", path, create);
        if (panel) return panel;
        const auto stack = gameWrapper->GetMenuStack();
        return nativeSocialSingleton(stack ? stack.memory_address : 0, "NotificationManager",
            "GFxData_NotificationManager_TA", path, create);
    }
    static Array zenDisplayName() {
        static constexpr wchar_t name[] = L"Zen";
        return {reinterpret_cast<std::uintptr_t>(name), 4, 4};
    }
    std::uintptr_t ensureZenPersona(std::uintptr_t anchor) {
        const auto factory = nativeSocialSingleton(anchor, "PersonaFactory", "GFxData_Personas_TA",
            L"TAGame.GFxData_Personas_TA", true);
        auto personas = objectProperty(factory, "PersonasData");
        if (!personas) personas = objectProperty(anchor, "PersonasData");
        if (!isKind(personas, "Personas_TA")) return 0;
        struct FindPersona { CareerPersonaId id; Array name; std::uint64_t origin; std::uintptr_t result; };
        FindPersona query{{}, zenDisplayName(), 0, 0};
        if (!callOn(personas, "GetOrCreate", query, sizeof(query)) || !isKind(query.result, "Persona_TA")) return 0;
        const auto cls = classOf(query.result);
        const auto id = property(cls, "PlayerID", sizeof(CareerPersonaId));
        if (!id || read<std::uint64_t>(query.result + *id) != zenPersonaUid) return 0;
        const auto name = property(cls, "PlayerName", sizeof(Array));
        if (name && getText(query.result + *name, 32) != L"Zen") {
            struct NameParams { Array original, sanitized; };
            NameParams args{zenDisplayName(), zenDisplayName()};
            if (!callOn(query.result, "SetPlayerNameSanitized", args, sizeof(args)) ||
                getText(query.result + *name, 32) != L"Zen")
                logSocialStage(zenFriendsStatus_, "Zen name blocked: local persona name did not synchronize");
        }
        struct PersonaRow { std::uintptr_t persona, result; };
        PersonaRow row{query.result, 0};
        if (!callOn(factory, "GetOrCreatePersonaData", row, sizeof(row)) || !isKind(row.result, "GFxData_Persona_TA")) return 0;
        return query.result;
    }
    std::uintptr_t loadZenPortraitTexture(std::uintptr_t anchor) {
        const auto path = folder_ / "photos" / "zen.png";
        std::error_code error;
        const auto size = std::filesystem::file_size(path, error);
        if (error || size < 24 || size > 1024 * 1024) return 0;
        std::ifstream file(path, std::ios::binary);
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), {});
        constexpr std::array<std::uint8_t, 16> header{137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82};
        if (bytes.size() != size || !std::equal(header.begin(), header.end(), bytes.begin())) return 0;
        const auto dimension = [&](int offset) {
            return (std::uint32_t(bytes[offset]) << 24) | (std::uint32_t(bytes[offset + 1]) << 16) |
                (std::uint32_t(bytes[offset + 2]) << 8) | bytes[offset + 3];
        };
        const auto width = dimension(16), height = dimension(20);
        if (!width || !height || width > 1024 || height > 1024) return 0;
        const auto type = nativeSocialClass(anchor, L"Engine.Texture2DDynamic", "Texture2DDynamic");
        if (!type) return 0;
        static constexpr wchar_t templateName[] = L"Engine.Default__Texture2DDynamic";
        constexpr int length = static_cast<int>(std::size(templateName));
        struct Find { Array name; std::uintptr_t type, result; };
        Find lookup{{reinterpret_cast<std::uintptr_t>(templateName), length, length}, type, 0};
        if (!callOn(anchor, "FindObject", lookup, sizeof(lookup)) || classOf(lookup.result) != type) return 0;
        struct Create { int width, height; std::uint32_t format, resolveTarget; std::uintptr_t result; };
        Create create{static_cast<int>(width), static_cast<int>(height), 2, 0, 0}; // PF_A8R8G8B8
        if (!callOn(lookup.result, "Create", create, sizeof(create)) || classOf(create.result) != type) return 0;
        const auto count = static_cast<int>(bytes.size());
        struct Upload { int mip, padding; Array png; };
        Upload upload{0, 0, {reinterpret_cast<std::uintptr_t>(bytes.data()), count, count}};
        return callOn(create.result, "UpdateMipFromPNG", upload, sizeof(upload)) ? create.result : 0;
    }
    void clearZenPortrait() {
        auto row = std::exchange(zenAvatarRow_, 0);
        const auto store = std::exchange(zenAvatarStore_, 0);
        if (isKind(row, "GFxData_PlayerAvatar_TA") &&
            objectProperty(objectProperty(row, "Shell"), "DataStore") == store)
            callOn(store, "RemoveObject", row, sizeof(row));
    }
    void ensureZenPortrait(std::uintptr_t anchor) {
        const auto shell = objectProperty(anchor, "Shell");
        const auto store = objectProperty(shell, "DataStore");
        if (!store || (zenAvatarStore_ == store && isKind(zenAvatarRow_, "GFxData_PlayerAvatar_TA") &&
            objectProperty(zenAvatarRow_, "PlayerAvatar"))) return;
        if (GetTickCount64() < zenPortraitAttemptAfter_) return;
        zenPortraitAttemptAfter_ = GetTickCount64() + 3000;
        clearZenPortrait();
        const auto vanity = nativeSocialSingleton(anchor, "PlayerVanity", "GFxData_PlayerVanity_TA",
            L"TAGame.GFxData_PlayerVanity_TA", false);
        const auto manager = objectProperty(vanity, "VanityMgr");
        if (!isKind(manager, "VanitySetManager_TA"))
            return logSocialStage(zenPortraitStatus_, "Zen portrait waiting for native vanity data");
        struct PlayerAvatar { CareerPersonaId id{}; std::uintptr_t result; };
        PlayerAvatar player{};
        if (!callOn(manager, "GetAvatar", player, sizeof(player)) || !isKind(player.result, "PlayerAvatar_TA"))
            return logSocialStage(zenPortraitStatus_, "Zen portrait blocked: local avatar component unavailable");
        auto texture = objectProperty(player.result, "ToPlayer");
        if (!isKind(texture, "Texture2DDynamic")) {
            texture = loadZenPortraitTexture(store);
            if (!texture || !callOn(player.result, "HandleUpdateTexture", texture, sizeof(texture)))
                return logSocialStage(zenPortraitStatus_, "Zen portrait blocked: local match PNG did not load");
        }
        const auto type = nativeSocialClass(store, L"TAGame.GFxData_PlayerAvatar_TA", "GFxData_PlayerAvatar_TA");
        struct Row { std::uintptr_t type; int row, placed; std::uintptr_t result; };
        Row row{type, -1, 0, 0};
        if (!type || !callOn(store, "CreateObject", row, sizeof(row)) || classOf(row.result) != type)
            return logSocialStage(zenPortraitStatus_, "Zen portrait blocked: native Avatars row unavailable");
        if (!callOn(row.result, "SetAvatar", player.result, sizeof(player.result))) {
            callOn(store, "RemoveObject", row.result, sizeof(row.result));
            return logSocialStage(zenPortraitStatus_, "Zen portrait blocked: avatar row binding failed");
        }
        zenAvatarRow_ = row.result;
        zenAvatarStore_ = store;
        Array ids{reinterpret_cast<std::uintptr_t>(&player.id), 1, 1};
        callOn(vanity, "OnPlayerAvatarsUpdated", ids, sizeof(ids));
        logSocialStage(zenPortraitStatus_, "Zen portrait bound to the native Avatars table");
    }
    bool isZenNoticeInNativePanel() {
        if (!zenNotification_) return false;
        const auto panel = nativeNotificationPanel();
        const auto cls = classOf(panel);
        const auto offset = property(cls, "Notifications", sizeof(Array));
        const auto inner = read<std::uintptr_t>(field(cls, "Notifications") + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto stride = read<int>(inner + 0x74).value_or(0);
        const auto item = property(type, "Notification", sizeof(std::uintptr_t));
        if (!offset || !item || stride < *item + static_cast<int>(sizeof(std::uintptr_t)) || stride > 128 ||
            objectName(type) != "GFXNotificationInfo") return false;
        const auto rows = read<Array>(panel + *offset);
        if (!rows || rows->count < 1 || rows->count > 1024 || rows->capacity < rows->count) return false;
        for (int i = 0; i < rows->count; ++i) {
            if (read<std::uintptr_t>(rows->data + i * stride + *item) == zenNotification_) return true;
        }
        return false;
    }
    void clearZenNotice() {
        const auto notice = std::exchange(zenNotification_, 0);
        if (!notice || !isKind(zenNotificationManager_, "NotificationManager_TA")) return;
        const auto offset = property(classOf(zenNotificationManager_), "Notifications", sizeof(Array));
        if (!offset) return;
        const auto notices = readArray<std::uintptr_t>(zenNotificationManager_ + *offset);
        if (std::find(notices.begin(), notices.end(), notice) == notices.end()) return;
        int unused = 0;
        callOn(notice, "RemoveNotification", unused, 0);
    }
    void syncZenNotice(const std::string& snapshot) {
        const auto owner = snapshot.substr(0, snapshot.find('\t'));
        const auto request = zenRequestRow(snapshot);
        if (!offline() || !request) {
            clearZenNotice();
            return;
        }
        const auto now = GetTickCount64();
        const auto key = owner + ':' + std::to_string(request->revision);
        if (zenNoticeKey_ != key) {
            clearZenNotice();
            zenNoticeOwner_ = owner;
            zenNoticeKey_ = key;
            zenNoticeAttemptAfter_ = zenResponseUntil_ = 0;
            zenNoticeStatus_.clear();
        }
        if (isZenNoticeInNativePanel()) {
            if (const auto panel = nativeNotificationPanel()) {
                if (!zenAvatarRow_) ensureZenPortrait(panel);
            }
            logSocialStage(zenNoticeStatus_, "Zen is present in the native notification table");
            return;
        }
        if (now < zenNoticeAttemptAfter_ || now < zenResponseUntil_) return;
        const auto stack = gameWrapper->GetMenuStack();
        if (!stack || (!isCareerRoot(stack.GetTopMenu()) && !mainMenu_))
            return logSocialStage(zenNoticeStatus_, "Zen request received; waiting for the menu shell");
        clearZenNotice();
        zenNoticeAttemptAfter_ = now + 8000;
        const auto panel = nativeNotificationPanel(true);
        if (!panel) return logSocialStage(zenNoticeStatus_, "Zen blocked: native notification binding unavailable");
        if (!ensureZenPersona(panel))
            logSocialStage(zenFriendsStatus_, "Zen name blocked: local persona could not be named for the request");
        ensureZenPortrait(panel);
        const auto player = objectProperty(objectProperty(panel, "Shell"), "Player");
        const auto online = objectProperty(player, "OnlinePlayer");
        std::uintptr_t manager = 0;
        if (!callOn(panel, "GetNotificationManager", manager, sizeof(manager)) || !manager)
            callOn(online, "GetNotificationManager", manager, sizeof(manager));
        if (!manager) manager = objectProperty(online, "NotificationManager");
        if (!isKind(manager, "NotificationManager_TA"))
            return logSocialStage(zenNoticeStatus_, "Zen blocked: local player notification manager unavailable");
        const auto type = nativeSocialClass(manager, L"TAGame.FriendRequestNotification_TA", "FriendRequestNotification_TA");
        if (!type) return logSocialStage(zenNoticeStatus_, "Zen blocked: native friend request class unavailable");
        struct Add { std::uintptr_t type; std::uint32_t suppress, padding; std::uintptr_t result; };
        Add add{type, zenToastKey_ == key ? 1u : 0u, 0, 0};
        if (!callOn(manager, "AddNotification", add, sizeof(add)) || classOf(add.result) != type)
            return logSocialStage(zenNoticeStatus_, "Zen blocked: AddNotification did not create an object");
        zenNotification_ = add.result;
        zenNotificationManager_ = manager;
        const auto id = property(superOf(type), "NotificationID", sizeof(int));
        zenNotificationId_ = id ? read<int>(add.result + *id).value_or(0) : 0;
        struct Toggle { std::uint32_t value, padding; std::uintptr_t result; };
        Toggle save{0, 0, 0};
        const auto setText = [&](const char* setter, const wchar_t* value) {
            const auto size = static_cast<int>(std::wcslen(value) + 1);
            struct Text { Array value; std::uintptr_t result; };
            Text args{{reinterpret_cast<std::uintptr_t>(value), size, size}, 0};
            return callOn(add.result, setter, args, sizeof(args));
        };
        // Supply a local display identity with no platform, account or Epic delegates.
        struct Sender { CareerPersonaId id{}; std::uintptr_t result; };
        Sender sender{};
        if (!id || !callOn(add.result, "SetSave", save, sizeof(save)) ||
            !callOn(add.result, "SetPlayerID", sender, sizeof(sender)) ||
            !setText("SetTitle", L"Zen") || !setText("SetBody", L"Zen sent you a career friend request.")) {
            clearZenNotice();
            return logSocialStage(zenNoticeStatus_, "Zen blocked: native notification fields did not initialize");
        }
        std::uint32_t allowed = 0;
        if (callOn(add.result, "ShouldShow", allowed, sizeof(allowed)) && !allowed) {
            clearZenNotice();
            return logSocialStage(zenNoticeStatus_, "Zen blocked: native eligibility excluded the local sender");
        }
        zenToastKey_ = key;
        logSocialStage(zenNoticeStatus_, "Zen submitted to the native notification manager");
    }
    struct NativeFriendsRows {
        std::uintptr_t propertyAddress, data;
        int count, stride, idOffset;
    };
    std::optional<NativeFriendsRows> nativeFriendsRows(std::uintptr_t friends, const char* fieldName) {
        const auto cls = classOf(friends);
        if (objectName(cls) != "GFxData_Friends_TA") return {};
        const auto offset = property(cls, fieldName, sizeof(Array));
        const auto inner = read<std::uintptr_t>(field(cls, fieldName) + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto stride = read<int>(inner + 0x74).value_or(0);
        const auto idOffset = property(type, "PersonaId", sizeof(CareerPersonaId));
        if (!offset || !idOffset || objectName(type) != "PersonaDataId" ||
            stride < *idOffset + static_cast<int>(sizeof(CareerPersonaId)) || stride > 128) return {};
        const auto rows = read<Array>(friends + *offset);
        if (!rows || rows->count < 0 || rows->count > 2048 || rows->capacity < rows->count) return {};
        return NativeFriendsRows{friends + *offset, rows->data, rows->count, stride, *idOffset};
    }
    static int zenFriendIndex(const NativeFriendsRows& rows) {
        for (int i = 0; i < rows.count; ++i) {
            const auto id = read<CareerPersonaId>(rows.data + i * rows.stride + rows.idOffset);
            if (id && id->uid == zenPersonaUid &&
                std::all_of(std::begin(id->rest), std::end(id->rest), [](auto byte) { return byte == 0; })) return i;
        }
        return -1;
    }
    void refreshNativeFriends(std::uintptr_t friends) {
        const auto store = objectProperty(objectProperty(friends, "Shell"), "DataStore");
        const auto rows = nativeFriendsRows(friends, "PlatformFriends");
        const auto table = findName("PersonasPlatformFriends");
        if (!isKind(store, "GFxDataStore_X") || !rows || table.index < 0) return;
        // The AS3 view builds its groups using the DataStore count before asking
        // Unreal for the sorted IDs. A native array write alone can leave it stale.
        CountParams visible{table, 0};
        if (callOn(store, "GetRowCount", visible, sizeof(visible)) && visible.value >= 0 &&
            std::abs(visible.value - rows->count) == 1) {
            CountParams updated{table, rows->count};
            callOn(store, "SetRowCount", updated, sizeof(updated));
        }
        struct Dirty { Name table; int row; Name column; };
        Dirty args{table, -1, Name{0, 0}};
        callOn(store, "SetDirty", args, sizeof(args));
    }
    void syncZenFriendProjection(const std::string& snapshot, std::uintptr_t friends = 0) {
        if (!offline() || snapshot.find("\ncareer-friend\tZen\tzen\n") == std::string::npos) {
            clearZenFriendProjection();
            return;
        }
        if (!friends) friends = findFromMenu(mainMenu_, "Personas", "GFxData_Friends_TA");
        if (!friends) return;
        if (zenProjectedFriends_ && zenProjectedFriends_ != friends) clearZenFriendProjection();
        const auto platform = nativeFriendsRows(friends, "PlatformFriends");
        const auto scratch = nativeFriendsRows(friends, "Friends");
        if (!platform || !scratch || platform->stride != scratch->stride || platform->idOffset != scratch->idOffset)
            return logSocialStage(zenFriendsStatus_, "Zen Friends List blocked: native collection layout differs");
        if (zenFriendIndex(*platform) >= 0) return;
        auto persona = ensureZenPersona(friends);
        if (!persona) return logSocialStage(zenFriendsStatus_, "Zen Friends List blocked: named persona row unavailable");
        ensureZenPortrait(friends);
        // Use the engine's AddFriendData allocator for the Scaleform platform list.
        // Restore the aggregate Friends list immediately. It is used by avatar permissions.
        const auto previous = read<Array>(scratch->propertyAddress);
        const auto target = read<Array>(platform->propertyAddress);
        if (!previous || !target) return;
        const auto writeArray = [](std::uintptr_t address, const Array& value) {
            return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), &value, sizeof(value), nullptr) != FALSE;
        };
        if (!writeArray(scratch->propertyAddress, *target)) return;
        const bool added = callOn(friends, "AddFriendData", persona, sizeof(persona));
        const auto updated = read<Array>(scratch->propertyAddress);
        if (!writeArray(scratch->propertyAddress, *previous) || !added || !updated ||
            !writeArray(platform->propertyAddress, *updated)) return;
        const auto actual = nativeFriendsRows(friends, "PlatformFriends");
        if (!actual || zenFriendIndex(*actual) < 0)
            return logSocialStage(zenFriendsStatus_, "Zen Friends List blocked: platform row was not retained");
        zenProjectedFriends_ = friends;
        refreshNativeFriends(friends);
        logSocialStage(zenFriendsStatus_, "Zen is present in the native platform friends view");
    }
    void clearZenFriendProjection() {
        const auto friends = std::exchange(zenProjectedFriends_, 0);
        if (!friends) return;
        const auto rows = nativeFriendsRows(friends, "PlatformFriends");
        if (!rows) return;
        const int index = zenFriendIndex(*rows);
        if (index < 0) return;
        const auto entry = rows->data + index * rows->stride;
        const int count = rows->count - 1;
        std::memmove(reinterpret_cast<void*>(entry), reinterpret_cast<const void*>(entry + rows->stride),
            (count - index) * rows->stride);
        WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(rows->propertyAddress + offsetof(Array, count)),
            &count, sizeof(count), nullptr);
        refreshNativeFriends(friends);
    }
    void initializeCareerCrateUi(std::uint32_t hash) {
        careerPreviewHash_ = hash;
        crateContentsLogged_ = 0;
        crateUiView_ = 0;
        cratePreviewHidden_ = false;
        rarityPreviewDetached_ = false;
        crateRarityLogged_ = false;
        requestedPremiumSet_ = false;
        previewStock_ = -1;
        crateRarityTiles_.clear();
        crateHasNativeThumbnail_.clear();
        crateOpenFocused_ = false;
        previousCrateButtons_.reset();
        crateCar_ = 0;
        crateCosmetics_.clear();
        careerButtonReady_ = careerButtonMissing_ = false;
        crateRequestUntil_ = 0;
    }
    // A read-only native Item Shop probe for the retained offline session.
    void openCareerShopProbe() {
        auto stack = gameWrapper->GetMenuStack();
        const auto top = stack ? stack.GetTopMenu() : "";
        if (!offline() || session().empty() ||
            (top != "RootMenuMovie" && top != "MainMenuMovie" && top != "MainMenu" &&
             top != "MainMenuRoot" && top != "Main")) {
            cvarManager->log("Overhaul shop: use Start Rocket League and return to the main menu first");
            return;
        }
        const auto blocked = [this](const char* reason) {
            shopToken_.clear();
            cvarManager->log(std::string("Overhaul shop: probe stopped at ") + reason);
        };
        const auto snapshot = session();
        shopToken_ = snapshot.substr(0, snapshot.find('\t'));
        updateShop(snapshot);
        if (!shopPack_ || shopOffers_.empty() || shopTabs_.empty()) return blocked("career offer snapshot");
        std::uintptr_t manager = 0;
        topScaleformScreen(stack.memory_address, nullptr, &manager);
        if (!manager || gfxBool(manager, L"isLoadingScreens")) return blocked("native screen manager");
        const auto shops = findFromMenu(stack.memory_address, "Shops", "GFxData_Shops_TA");
        const auto shopsField = inheritedProperty<Array>(classOf(shops), "Shops");
        const auto current = shopsField ? read<Array>(shops + *shopsField) : std::nullopt;
        if (!current || current->count < 0 || current->count > current->capacity) return blocked("catalogue list");
        if (!objectProperty(shops, "ShopManager") || !objectProperty(shops, "ImageDownloader"))
            return blocked("offline shop services");

        const auto structType = [this](std::uintptr_t member, const char* expected) {
            const auto type = read<std::uintptr_t>(member + 0xC8).value_or(0);
            return objectName(type) == expected ? type : std::uintptr_t{0};
        };
        const auto arrayType = [this, &structType](std::uintptr_t owner, const char* member, const char* expected) {
            const auto inner = read<std::uintptr_t>(field(owner, member) + 0xC8).value_or(0);
            if (!inner || objectName(classOf(inner)) != "StructProperty") return std::pair<std::uintptr_t, int>{};
            const auto type = structType(inner, expected);
            const auto size = read<int>(inner + 0x74).value_or(0);
            return type && size > 0 && size <= 512 ? std::pair{type, size} : std::pair<std::uintptr_t, int>{};
        };
        const auto put = [this](auto& bytes, std::uintptr_t type, const char* member, const auto& value) {
            const auto offset = property(type, member, sizeof(value));
            if (!offset || static_cast<std::size_t>(*offset) + sizeof(value) > bytes.size()) return false;
            std::memcpy(bytes.data() + *offset, &value, sizeof(value));
            return true;
        };
        const auto one = [](auto& value) {
            return Array{reinterpret_cast<std::uintptr_t>(value.data()), 1, 1};
        };
        const auto wide = [](const wchar_t* text) {
            const auto n = static_cast<int>(std::wcslen(text) + 1);
            return Array{reinterpret_cast<std::uintptr_t>(text), n, n};
        };

        constexpr int catalogueId = 52;
        struct CatalogueLookup { int id, padding, index, resultPadding; std::uintptr_t catalogue; };
        const auto lookupFn = field(classOf(shops), "GetCatalogueFromShopID");
        const auto resultType = structType(field(lookupFn, "ReturnValue"), "ShopsMapEntry");
        const auto catalogueAt = [&](int id) -> std::uintptr_t {
            CatalogueLookup lookup{id, 0, 0, 0, 0};
            if (property(lookupFn, "ReturnValue", 16) != std::optional<int>{8} ||
                property(resultType, "Catalogue", sizeof(lookup.catalogue)) != std::optional<int>{8} ||
                !callOn(shops, "GetCatalogueFromShopID", lookup, sizeof(lookup)) ||
                !isKind(lookup.catalogue, "GFxData_ShopCatalogue_TA")) return 0;
            return lookup.catalogue;
        };
        const auto existing = current->count ? catalogueAt(catalogueId) : 0;
        const auto existingName = inheritedProperty<Array>(classOf(existing), "ShopName");
        if (current->count && (!existingName || getText(existing + *existingName, 64) != L"Item Shop"))
            return blocked("existing Rocket League shop catalogue");
        bool rebuildTabs = current->count != static_cast<int>(shopTabs_.size());
        for (std::size_t tab = 0; !rebuildTabs && tab < shopTabs_.size(); ++tab) {
            const auto row = catalogueAt(catalogueId + static_cast<int>(tab));
            const auto offset = inheritedProperty<Array>(classOf(row), "ShopName");
            rebuildTabs = !offset || getText(row + *offset, 64) != shopTabs_[tab].name;
        }
        if (rebuildTabs) {
            const auto fn = field(classOf(shops), "HandleGetAllShops");
            const auto [shopType, shopSize] = arrayType(fn, "InShops", "ShopData");
            if (!shopType) return blocked("ShopData layout");
            const auto count = static_cast<int>(shopTabs_.size());
            std::vector<std::uint8_t> rows(shopSize * count);
            for (int tab = 0; tab < count; ++tab) {
                auto shop = std::span(rows).subspan(tab * shopSize, shopSize);
                if (!put(shop, shopType, "Id", catalogueId + tab) ||
                    !put(shop, shopType, "Name", wide(shopTabs_[tab].name.c_str())) ||
                    !put(shop, shopType, "Type", wide(shopTabs_[tab].bundle ? L"Bundle" : L"Featured")))
                    return blocked("ShopData fields");
            }
            Array list{reinterpret_cast<std::uintptr_t>(rows.data()), count, count};
            if (!callOn(shops, "HandleGetAllShops", list, sizeof(list))) return blocked("native catalogue setup");
        }
        for (std::size_t tab = 0; tab < shopTabs_.size(); ++tab) {
            const auto catalogueObject = catalogueAt(catalogueId + static_cast<int>(tab));
            if (!catalogueObject) return blocked("career tab lookup");
            const auto rowClass = classOf(catalogueObject);
            const auto nameOffset = inheritedProperty<Array>(rowClass, "ShopName");
            if (!nameOffset || getText(catalogueObject + *nameOffset, 64) != shopTabs_[tab].name)
                return blocked("career tab identity");
            std::vector<const ShopRow*> offers;
            for (const auto& offer : shopOffers_) if (offer.tab == tab) offers.push_back(&offer);
            if (offers.empty()) continue;
            const auto fn = field(rowClass, "NotifyCatalogueBatchLoadSuccess");
            const auto [itemType, itemSize] = arrayType(fn, "InItems", "ShopItem");
            const auto [deliverableType, deliverableSize] = arrayType(itemType, "DeliverableProducts", "ShopDeliverable");
            const auto [costType, costSize] = arrayType(itemType, "Costs", "ShopCost");
            const auto [priceType, priceSize] = arrayType(costType, "Price", "ShopPrice");
            const auto productType = structType(field(deliverableType, "Product"), "OnlineProductData");
            const auto productSize = read<int>(field(deliverableType, "Product") + 0x74).value_or(0);
            if (!productType || productSize <= 0 || productSize > 512 || !itemType || !deliverableType || !costType || !priceType)
                return blocked("offer struct layout");
            auto items = gameWrapper->GetItemsWrapper();
            if (!items) return blocked("item catalogue");
            constexpr std::size_t featuredCount = 2;
            const auto now = static_cast<std::uint64_t>(std::time(nullptr));
            const auto productOffset = property(deliverableType, "Product", productSize);
            const auto itemIdOffset = property(itemType, "ShopItemID", sizeof(int));
            if (!productOffset || static_cast<std::size_t>(*productOffset + productSize) > static_cast<std::size_t>(deliverableSize) ||
                !itemIdOffset || static_cast<std::size_t>(*itemIdOffset) + sizeof(int) > static_cast<std::size_t>(itemSize))
                return blocked("offer product layout");

            struct PaintFields { std::vector<std::uint8_t> attribute; std::wstring value; };
            struct OfferFields {
                std::vector<std::uint8_t> deliverables, cost, price;
                std::vector<PaintFields> paints;
                std::wstring title, description;
            };
            std::vector<OfferFields> fields(offers.size());
            std::vector<std::uint8_t> catalogue(itemSize * fields.size());
            std::vector<int> offerIds;
            for (std::size_t i = 0; i < fields.size(); ++i) {
                const auto& offer = *offers[i];
                const auto amount = offer.price;
                const auto bundle = !offer.bundleItems.empty();
                if (bundle != shopTabs_[tab].bundle) continue;
                const auto products = bundle ? offer.bundleItems : std::vector{std::pair{offer.product, offer.paint}};
                const auto productCount = static_cast<int>(products.size());
                auto& [deliverables, cost, price, paints, title, description] = fields[i];
                deliverables.resize(deliverableSize * products.size());
                paints.resize(products.size());
                cost.resize(costSize);
                price.resize(priceSize);
                auto item = std::span(catalogue).subspan(offerIds.size() * itemSize, itemSize);
                std::fill(item.begin(), item.end(), std::uint8_t{0});
                const int offerId = firstCareerShopOfferId + offer.code;
                const std::uint64_t endDate = offer.expires > now ? offer.expires :
                    now + (i < featuredCount ? 48u : 24u) * 3600u;
                bool complete = true;
                for (std::size_t n = 0; n < products.size(); ++n) {
                    const auto [productId, paint] = products[n];
                    auto product = items.GetProduct(productId);
                    std::uint32_t hash = 0;
                    if (!product || product.GetID() != productId ||
                        !callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) || !hash) {
                        complete = false;
                        break;
                    }
                    auto deliverable = std::span(deliverables).subspan(n * deliverableSize, deliverableSize);
                    auto productData = deliverable.subspan(*productOffset, productSize);
                    if (paint) {
                        const auto drops = findFromMenu(stack.memory_address, "ContainerDrops", "GFxData_ContainerDrops_TA");
                        const auto variant = product.IsPaintable() ? transientCrateReward(drops, productId, paint) : 0;
                        if (!variant || !putShopPaint(productData, productType, paint, paints[n].attribute, paints[n].value) ||
                            !callOn(variant, "OnlineProductHash", hash, sizeof(hash)) || !hash) {
                            complete = false;
                            break;
                        }
                    }
                    if (!put(productData, productType, "ProductID", productId) ||
                        !put(deliverable, deliverableType, "Count", 1) ||
                        !put(deliverable, deliverableType, "HashID", hash)) return blocked("offer product fields");
                }
                if (!complete) {
                    cvarManager->log("Overhaul shop: one or more products unavailable in " + offer.label);
                    continue;
                }
                const Array deliverableList{reinterpret_cast<std::uintptr_t>(deliverables.data()), productCount, productCount};
                if (!put(price, priceType, "Id", 13) ||
                    !put(price, priceType, "Amount", amount) ||
                    !put(cost, costType, "ShopItemCostID", offerId) ||
                    !put(cost, costType, "DisplayTypeID", std::uint8_t{0}) ||
                    !put(cost, costType, "EndDate", endDate) ||
                    !put(cost, costType, "Price", one(price)) ||
                    !put(item, itemType, "ShopItemID", offerId) ||
                    !put(item, itemType, "MaxQuantityPerPlayer", 0) ||
                    !put(item, itemType, "EndDate", endDate) ||
                    !put(item, itemType, "DeliverableProducts", deliverableList) ||
                    !put(item, itemType, "Costs", one(cost))) return blocked("offer fields");
                if (bundle) {
                    title = fromUtf8(offer.label);
                    description = fromUtf8(offer.description);
                    if (!put(item, itemType, "Title", wide(title.c_str())) ||
                        !put(item, itemType, "Description", wide(description.c_str()))) {
                        cvarManager->log("Overhaul shop: native bundle metadata unavailable for " + offer.label);
                        continue;
                    }
                }
                offerIds.push_back(offerId);
            }
            const auto count = static_cast<int>(offerIds.size());
            if (!count) {
                if (tab == 0) return blocked("career products unavailable");
                continue;
            }
            struct CatalogueItems { Array items; float requestStart; };
            CatalogueItems args{{reinterpret_cast<std::uintptr_t>(catalogue.data()), count, count}, 0.f};
            if (property(fn, "RequestStartTime", sizeof(float)) != std::optional<int>{16} ||
                property(fn, "InItems", sizeof(Array)) != std::optional<int>{0} ||
                (!callOn(catalogueObject, "NotifyCatalogueBatchLoadSuccess", args, 20) &&
                 !callOn(catalogueObject, "NotifyCatalogueBatchLoadSuccess", args, sizeof(args)))) return blocked("native offer loading");
            const auto cachedField = inheritedProperty<Array>(rowClass, "CachedItems");
            const auto cached = cachedField ? read<Array>(catalogueObject + *cachedField) : std::nullopt;
            if (!cached || !cached->data || cached->count != count || cached->capacity < count)
                return blocked("native catalogue readback");
            for (int i = 0; i < count; ++i) {
                if (read<int>(cached->data + i * itemSize + *itemIdOffset) != offerIds[i])
                    return blocked("native offer order");
            }
        }
        const ScaleformValue open[]{ScaleformValue::text(L"ShopPrimeMenu"), ScaleformValue::text(L""), ScaleformValue::real(-1.f)};
        if (!gfxInvoke(manager, L"openScreen", open, 3)) return blocked("ShopPrimeMenu dispatch");
        shopWasVisible_ = false;
        shopMessage_.clear();
        cvarManager->log("Overhaul shop: requested ShopPrimeMenu with " + std::to_string(shopOffers_.size()) + " career offers");
        const std::weak_ptr<int> life = life_;
        gameWrapper->SetTimeout([this, life](GameWrapper*) {
            if (life.expired() || !offline() || session().empty()) return;
            auto currentStack = gameWrapper->GetMenuStack();
            if (!currentStack) return;
            std::uintptr_t currentManager = 0;
            topScaleformScreen(currentStack.memory_address, nullptr, &currentManager);
            bool shown = false;
            const ScaleformValue query[]{ScaleformValue::text(L"ShopPrimeMenu")};
            gfxInvoke(currentManager, L"isScreenOpen", query, 1, &shown);
            cvarManager->log(std::string("Overhaul shop: native screen ") + (shown ? "open" : "not observed") +
                ", top=" + currentStack.GetTopMenu());
        }, 2.f);
    }
    static int shopNumber(const std::string& value) {
        int number = 0;
        const auto end = value.data()+value.size();
        const auto result = std::from_chars(value.data(), end, number);
        return result.ec == std::errc{} && result.ptr == end && number > 0 ? number : 0;
    }

    void updateShop(const std::string& snapshot) {
        shopPack_.reset();
        shopOffers_.clear();
        shopTabs_.clear();
        std::istringstream input(snapshot);
        std::string line, owner, message;
        if (!std::getline(input, line)) return;
        std::istringstream header(line);
        std::getline(header, owner, '\t');
        std::getline(header, message, '\t');
        if (shopToken_.empty() || owner != shopToken_) return;
        for (std::size_t index = 0; std::getline(input, line); ++index) {
            std::istringstream row(line);
            std::string action;
            std::getline(row, action, '\t');
            if (action == "shop-tab") {
                std::string tab, position, type;
                std::getline(row, tab, '\t');
                std::getline(row, position, '\t');
                std::getline(row, type, '\t');
                if (!tab.empty() && shopTabs_.size() < 10 && position == std::to_string(shopTabs_.size()))
                    shopTabs_.push_back({fromUtf8(tab), type == "Bundle"});
                continue;
            }
            if (action != "shop-credits" && action != "shop-buy") continue;
            ShopRow data{};
            data.index = index;
            std::getline(row, data.label, '\t');
            std::getline(row, data.state, '\t');
            std::getline(row, data.revision, '\t');
            std::getline(row, data.cost, '\t');
            std::getline(row, data.amount, '\t');
            data.price = shopNumber(data.cost);
            if (action == "shop-credits") {
                std::string source;
                std::getline(row,source,'\t');
                data.personal = source == "1";
                if (data.price && shopNumber(data.amount)) shopPack_ = std::move(data);
            } else {
                data.product = shopNumber(data.amount);
                std::string value;
                for (auto number : {&data.code, &data.paint, &data.tab, &data.expires}) {
                    if (std::getline(row, value, '\t')) *number = shopNumber(value);
                }
                std::string contents;
                std::getline(row, contents, '\t');
                std::getline(row, data.description, '\t');
                std::getline(row, value, '\t');
                data.container = value == "1";
                if (std::getline(row, value, '\t')) data.stock = shopNumber(value);
                if (!contents.empty()) {
                    std::istringstream bundle(contents);
                    std::string item;
                    while (data.bundleItems.size() < 8 && std::getline(bundle, item, ',')) {
                        const auto delimiter = item.find(':');
                        if (delimiter == std::string::npos) break;
                        const auto product = shopNumber(item.substr(0, delimiter));
                        const auto paint = shopNumber(item.substr(delimiter + 1));
                        if (!product || paint > 31) break;
                        data.bundleItems.emplace_back(product, paint);
                    }
                    if (data.bundleItems.size() < 2) continue;
                }
                if (data.product && data.price && data.code && data.tab < 10 && shopOffers_.size() < 80)
                    shopOffers_.push_back(std::move(data));
            }
        }
        if (shopWaitUntil_ && shopPack_ && shopPack_->revision != shopRevisionPending_) {
            shopMessage_ = "Purchase saved.";
            shopWaitUntil_ = 0;
        } else if (shopWaitUntil_ && GetTickCount64() >= shopWaitUntil_) {
            shopMessage_ = message.empty() ? "Purchase unconfirmed. Check the balance before retrying." : message;
            shopWaitUntil_ = 0;
        }
    }

    void syncShopBalance() {
        if (shopToken_.empty() || !offline()) {
            shopBalanceShown_.clear();
            return;
        }
        const auto stack = gameWrapper->GetMenuStack();
        if (!stack) return;
        const auto top = stack.GetTopMenu();
        const bool active = shopPack_ && (top == "ShopPrimeMenuMovie" || top == "ShopPrimeMenu");
        const auto amount = active ? shopPack_->label : std::string{};
        if (amount == shopBalanceShown_) return;
        if (active && (amount.empty() || amount.size() > 16 || amount.find_first_not_of("0123456789") != std::string::npos))
            return;
        std::uintptr_t movie = 0;
        topScaleformScreen(stack.memory_address, &movie);
        auto view = gfxObject(movie, L"_root.currencyView", "GetVariableObject");
        if (!view) view = gfxObject(movie, L"root.currencyView", "GetVariableObject");
        const auto textField = gfxObject(view, L"textField");
        if (!view || !textField) return;
        if (active) {
            // The native wallet label contains CU_13C followed by the amount.
            // CurrencyManager has already installed an image substitution for
            // that token. Replace only the digits and preserve that mapping.
            constexpr int iconLength = 6;
            const auto length = gfxInt(textField, L"length");
            if (!length || *length <= iconLength || *length > 32) return;
            const std::wstring digits(amount.begin(), amount.end());
            const ScaleformValue values[]{ScaleformValue::whole(iconLength), ScaleformValue::whole(*length),
                ScaleformValue::text(digits.c_str())};
            if (!gfxInvoke(textField, L"replaceText", values, 3)) return;
            gfxInvoke(view, L"realignControls", nullptr, 0);
        } else if (!gfxInvoke(view, L"handleWalletCurrencyChanged", nullptr, 0)) {
            return;
        }
        shopBalanceShown_ = amount;
    }

    bool localShopOnTop() {
        if (!shopPack_ || !offline() || !session().starts_with(shopToken_ + '\t')) return false;
        const auto stack = gameWrapper->GetMenuStack();
        const auto top = stack ? stack.GetTopMenu() : "";
        return top == "ShopPrimeMenuMovie" || top == "ShopPrimeMenu";
    }

    struct ShopControl { std::uintptr_t button, screen, movie, view, item; int code; };

    std::optional<ShopControl> checkedShopControl(std::uintptr_t item, std::uintptr_t button,
        std::uintptr_t screen, std::uintptr_t movie, std::uintptr_t view, bool bundle) {
        const auto id = gfxInt(item, L"ShopItemID");
        const auto limit = gfxInt(item, L"MaxQuantityPerPlayer");
        if (!button || !id || *id <= firstCareerShopOfferId || !limit || *limit != 0 ||
            gfxBool(item, L"Purchasable")) return {};
        const auto code = *id - firstCareerShopOfferId;
        const auto row = shopOffer(code);
        if (!row || bundle != !row->bundleItems.empty()) return {};
        return ShopControl{button, screen, movie, view, item, code};
    }

    std::optional<ShopControl> shopControl() {
        const auto stack = gameWrapper->GetMenuStack();
        const auto top = stack ? stack.GetTopMenu() : "";
        if (!shopPack_ || !offline() || (top != "ShopPrimeMenuMovie" && top != "ShopPrimeMenu")) return {};
        std::uintptr_t movie = 0;
        auto screen = topScaleformScreen(stack.memory_address, &movie);
        auto bundle = gfxObject(screen, L"bundleShopView");
        if (!bundle) {
            for (const auto* path : {L"projectx.core.UIMenu", L"projectx.core::UIMenu"}) {
                const auto cls = gfxObject(movie, path, "GetVariableObject");
                const auto menu = gfxActionScriptObject(cls, L"getActiveMenu");
                bundle = gfxObject(menu, L"bundleShopView");
                if (bundle) {
                    screen = menu;
                    break;
                }
            }
        }
        if (bundle && gfxBool(bundle, L"visible")) {
            const auto item = gfxActionScriptObject(bundle, L"getBundleShopItem");
            const auto button = gfxObject(bundle, L"purchaseButton");
            if (const auto control = checkedShopControl(item, button, screen, movie, bundle, true)) return control;
        }
        auto view = gfxObject(gfxObject(screen, L"featuredShopView"), L"fsProductListView");
        for (const auto* path : {L"projectx.core.UIMenu", L"projectx.core::UIMenu"}) {
            if (view) break;
            const auto cls = gfxObject(movie, path, "GetVariableObject");
            const auto menu = gfxActionScriptObject(cls, L"getActiveMenu");
            view = gfxObject(gfxObject(menu, L"featuredShopView"), L"fsProductListView");
        }
        if (!view) {
            const auto menu = gfxActionScriptObject(movie, L"projectx.core.UIMenu.getActiveMenu");
            view = gfxObject(gfxObject(menu, L"featuredShopView"), L"fsProductListView");
        }
        auto focus = gfxObject(gfxObject(screen, L"stage"), L"focus");
        for (int i = 0; !view && focus && i < 12; ++i, focus = gfxObject(focus, L"parent")) {
            view = gfxObject(focus, L"fsProductListView");
            if (!view) view = gfxObject(gfxObject(focus, L"featuredShopView"), L"fsProductListView");
        }
        if (!view || !gfxBool(view, L"bIsPreviewing")) return {};
        const auto item = gfxActionScriptObject(view, L"getPreviewedShopItem");
        const auto button = gfxObject(view, L"purchaseButton");
        return checkedShopControl(item, button, screen, movie, gfxObject(view, L"parent"), false);
    }

    const ShopRow* shopOffer(int code) const {
        const auto row = std::find_if(shopOffers_.begin(), shopOffers_.end(),
            [code](const ShopRow& entry) { return entry.code == code; });
        return row == shopOffers_.end() ? nullptr : &*row;
    }

    int maxShopQuantity(const ShopRow& row) const {
        return row.container ? std::max(1, std::min({99, 9999 - row.stock, shopNumber(shopPack_->label) / row.price})) : 1;
    }

    void clearShopQuantityControls() {
        for (const auto* name : {L"OverhaulDropMinus", L"OverhaulDropPlus"})
            syncNativeMenuButton(shopQuantityParent_, name, L"", 0, 0, 0, false);
        shopQuantityParent_ = 0;
        shopQuantityReady_ = false;
        shopQuantity_ = 1;
    }

    void adjustShopQuantity(int step) {
        if (!localShopOnTop() || shopWaitUntil_ || !shopQuantityReady_) return;
        const auto control = shopControl();
        const auto row = control ? shopOffer(control->code) : nullptr;
        if (!row || !row->container || row->code != shopPreviewProduct_) return;
        shopQuantity_ = std::clamp(shopQuantity_ + step, 1, maxShopQuantity(*row));
        shopPendingProduct_ = 0;
        syncShopPurchaseButton();
    }

    std::uintptr_t shopButtonLegend(std::uintptr_t movie) {
        auto legend = gfxObject(movie, L"_root.buttonLegend", "GetVariableObject");
        if (!legend) legend = gfxObject(movie, L"root.buttonLegend", "GetVariableObject");
        return legend;
    }

    void hideNativeShopCredits() {
        if (!localShopOnTop()) return;
        const auto stack = gameWrapper->GetMenuStack();
        std::uintptr_t movie = 0;
        topScaleformScreen(stack.memory_address, &movie);
        const auto legend = shopButtonLegend(movie);
        const ScaleformValue markup[]{ScaleformValue::text(L"GP_X")};
        int index = -1;
        if (legend && gfxInvoke(legend, L"getIndexByGamepadMarkup", markup, 1, nullptr, &index) && index >= 0)
            gfxInvoke(legend, L"removeElementByGamepadMarkup", markup, 1);
    }

    void syncShopPurchaseButton() {
        const auto control = shopControl();
        const auto row = control ? shopOffer(control->code) : nullptr;
        if (!row) {
            clearShopQuantityControls();
            shopPreviewProduct_ = shopPendingProduct_ = 0;
            shopNativeLabel_.clear();
            return;
        }
        const bool changed = shopPreviewProduct_ != row->code;
        if (changed || row->revision != shopConfirmedRevision_) shopPendingProduct_ = 0;
        if (changed || !row->container) clearShopQuantityControls();
        shopQuantity_ = std::min(shopQuantity_, maxShopQuantity(*row));
        if (row->container) {
            const auto details = gfxObject(gfxObject(control->screen, L"previewDetailsView"), L"pricesView");
            if (const auto owned = gfxObject(details, L"ownedView")) gfxSetBool(owned, L"visible", false);
            shopQuantityParent_ = gfxObject(control->button, L"parent");
            const auto x = gfxInt(control->button, L"x"), y = gfxInt(control->button, L"y");
            const auto height = gfxInt(control->button, L"height");
            if (x && y && height && *height > 10) {
                const int top = *y + *height + 5;
                const bool minus = syncNativeMenuButton(shopQuantityParent_, L"OverhaulDropMinus", L"-",
                    *x, top, 54, true, shopQuantity_ > 1 && !shopWaitUntil_);
                const bool plus = syncNativeMenuButton(shopQuantityParent_, L"OverhaulDropPlus", L"+",
                    *x + 62, top, 54, true, shopQuantity_ < maxShopQuantity(*row) && !shopWaitUntil_);
                shopQuantityReady_ = minus && plus;
                if (!shopQuantityReady_) clearShopQuantityControls();
            }
        }
        const int total = row->price * shopQuantity_;
        const auto price = std::to_wstring(total);
        const auto quantityLabel = row->container ? std::to_wstring(shopQuantity_) + L" x - " : std::wstring{};
        const auto details = gfxObject(gfxObject(control->screen, L"previewDetailsView"), L"pricesView");
        const auto bundlePrice = gfxObject(control->view, L"priceView");
        for (auto view : {details, bundlePrice, gfxObject(control->button, L"parent")}) {
            for (const auto* name : {L"mainPrice", L"bundleMainPrice"}) {
                const auto priceView = gfxObject(view, name);
                if (gfxBool(priceView, L"visible")) gfxSetBool(priceView, L"visible", false);
            }
        }
        const bool owned = !row->container && row->state == "1";
        if (gfxBool(control->item, L"bOwnsAllDeliverables") != owned)
            gfxSetBool(control->item, L"bOwnsAllDeliverables", owned);
        if (row->container && gfxBool(control->item, L"bOwnsAllUntradeableProducts"))
            gfxSetBool(control->item, L"bOwnsAllUntradeableProducts", false);
        const bool enough = shopNumber(shopPack_->label) >= total;
        const bool full = row->container && row->stock + shopQuantity_ > 9999;
        const auto label = owned ? L"OWNED" : shopWaitUntil_ ? L"SAVING..." : !enough ? L"NEED " + price + L" CREDITS"
            : full ? L"STOCK FULL" : (shopPendingProduct_ == row->code ? L"CONFIRM " : L"BUY ") + quantityLabel + price + L" CR";
        const auto enabled = !owned && !shopWaitUntil_ && enough && !full;
        if (!changed && label == shopNativeLabel_ && gfxBool(control->button, L"visible") &&
            gfxBool(control->button, L"enabled") == enabled && gfxBool(control->button, L"mouseEnabled") == enabled) return;
        if (!gfxSetString(control->button, L"name", careerPurchaseButtonName) ||
            !gfxSetString(control->button, L"label", label.c_str())) return;
        gfxSetBool(control->button, L"enabled", enabled);
        gfxSetBool(control->button, L"tabEnabled", enabled);
        gfxSetBool(control->button, L"focusable", enabled);
        gfxSetBool(control->button, L"mouseEnabled", enabled);
        gfxInvoke(control->button, L"validateNow", nullptr, 0);
        gfxSetBool(control->button, L"visible", true);
        if (changed) cvarManager->log("Overhaul shop: purchase button for " + row->label +
            " at its native preview position");
        shopPreviewProduct_ = row->code;
        shopNativeLabel_ = label;
    }

    void handleCareerShopPurchase() {
        if (!localShopOnTop() || shopWaitUntil_ || receiptGroup_ || !nativeShopReceipts_.empty()) return;
        const auto control = shopControl();
        const auto row = control ? shopOffer(control->code) : nullptr;
        if (!row || row->code != shopPreviewProduct_ || (!row->container && row->state == "1") ||
            (row->expires && row->expires <= std::time(nullptr)) ||
            shopNumber(shopPack_->label) < row->price * shopQuantity_ ||
            (row->container && row->stock + shopQuantity_ > 9999)) return;
        const auto now = GetTickCount64();
        if (now < lastShopClick_ + 250) return;
        lastShopClick_ = now;
        if (shopPendingProduct_ != row->code || shopConfirmedRevision_ != row->revision) {
            shopPendingProduct_ = row->code;
            shopConfirmedRevision_ = row->revision;
            shopConfirmAfter_ = now + 250;
            cvarManager->log("Overhaul shop: native purchase click for " + row->label);
        } else if (now >= shopConfirmAfter_ && sendRequest(shopToken_, "shop-buy", row->code,
            row->container ? row->revision + ':' + std::to_string(shopQuantity_) : row->revision)) {
            shopRevisionPending_ = row->revision;
            shopPendingProduct_ = 0;
            shopWaitUntil_ = now + 3500;
            cvarManager->log("Overhaul shop: native purchase confirmed for " + row->label);
        }
        syncShopPurchaseButton();
    }

    void readShopPurchaseMouse() {
        if (!shopPreviewProduct_ || receiptGroup_ || !nativeShopReceipts_.empty()) {
            shopBuyMouseDown_ = shopBuyMouseOver_ = false;
            return;
        }
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        const auto nowDown = process == GetCurrentProcessId() && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        if (nowDown == shopBuyMouseDown_) return;
        const auto control = process == GetCurrentProcessId() ? shopControl() : std::nullopt;
        if (!control || !gfxBool(control->button, L"enabled") || receiptGroup_) {
            shopBuyMouseDown_ = shopBuyMouseOver_ = false;
            return;
        }
        shopBuyMouseDown_ = nowDown;
        const auto stage = gfxObject(control->button, L"stage");
        const auto x = gfxInt(stage, L"mouseX");
        const auto y = gfxInt(stage, L"mouseY");
        if (!x || !y) return;
        bool hit = false;
        const ScaleformValue point[]{ScaleformValue::real(static_cast<float>(*x)),
            ScaleformValue::real(static_cast<float>(*y)), ScaleformValue::flag(true)};
        if (!gfxInvoke(control->button, L"hitTestPoint", point, 3, &hit)) return;
        if (nowDown) shopBuyMouseOver_ = hit;
        else if (std::exchange(shopBuyMouseOver_, false) && hit) handleCareerShopPurchase();
    }

    void beginCreditExchange() {
        if (!localShopOnTop() || shopPreviewProduct_ || shopWaitUntil_) return;
        shopMessage_.clear();
        shopCreditConfirm_ = true;
        shopConfirmedRevision_ = shopPack_->revision;
    }

    void confirmCreditExchange() {
        if (!localShopOnTop() || shopPreviewProduct_ || shopWaitUntil_ || !shopCreditConfirm_) return;
        shopCreditConfirm_ = false;
        if (shopPack_->revision != shopConfirmedRevision_) {
            shopMessage_ = "The balance changed. Please select the pack again.";
            return;
        }
        if (sendRequest(shopToken_, "shop-credits", shopPack_->index, shopPack_->revision)) {
            shopRevisionPending_ = shopPack_->revision;
            shopWaitUntil_ = GetTickCount64() + 3500;
            shopMessage_ = "Saving purchase...";
        } else shopMessage_ = "Could not contact the Hub.";
    }

    void syncNativeCreditButtons() {
        if (!localShopOnTop()) {
            nativeCreditButtons_ = false;
            return;
        }
        const auto stack = gameWrapper->GetMenuStack();
        const auto screen = activeNativeMenu(stack.memory_address);
        auto view = gfxObject(screen, L"featuredShopView");
        if (!view) view = gfxObject(screen, L"bundleShopView");
        const auto centerX = gfxInt(view, L"x"), centerY = gfxInt(view, L"y");
        const bool available = centerX && centerY && *centerX >= 320 && *centerY >= 200 && !shopPreviewProduct_;
        const int x = centerX.value_or(0) - 164, y = centerY.value_or(0) * 2 - 88;
        const auto price = fromUtf8(shopPack_->cost);
        const auto credits = fromUtf8(shopPack_->amount);
        const auto label = shopWaitUntil_ ? L"SAVING..." : L"BUY CAREER CREDITS";
        const bool primary = syncNativeMenuButton(screen, L"OverhaulLiveBuyCredits", label,
            x, y, 328, available && !shopCreditConfirm_, !shopWaitUntil_);
        const bool confirm = syncNativeMenuButton(screen, L"OverhaulLiveConfirmCredits",
            (L"$" + price + L" FOR " + credits + L" CR").c_str(), x, y, 192, available && shopCreditConfirm_);
        const bool cancel = syncNativeMenuButton(screen, L"OverhaulLiveCancelCredits", L"CANCEL",
            x + 204, y, 124, available && shopCreditConfirm_);
        if (confirm != cancel) {
            syncNativeMenuButton(screen, L"OverhaulLiveConfirmCredits", L"", 0, 0, 0, false);
            syncNativeMenuButton(screen, L"OverhaulLiveCancelCredits", L"", 0, 0, 0, false);
        }
        const bool ready = primary || (confirm && cancel);
        if (ready && !nativeCreditButtons_) cvarManager->log("Overhaul shop: native career credit controls ready");
        nativeCreditButtons_ = ready;
    }

    void drawShop(CanvasWrapper canvas) {
        if (shopToken_.empty()) return;
        auto menu = gameWrapper->GetMenuStack();
        const auto top = menu ? menu.GetTopMenu() : "";
        const bool visible = offline() && (top == "ShopPrimeMenuMovie" || top == "ShopPrimeMenu");
        if (!visible) {
            if (shopWasVisible_) {
                shopCreditConfirm_ = shopWasVisible_ = false;
                shopMouseWas_ = false;
            }
            return;
        }
        shopWasVisible_ = true;
        if (!shopPack_ || shopPreviewProduct_ || nativeCreditButtons_) return;
        const auto window = GetForegroundWindow();
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        RECT client{};
        POINT cursor{};
        const auto screen = canvas.GetSize();
        if (screen.X <= 0 || screen.Y <= 0) return;
        const float scale = std::min(screen.X / 1920.f, screen.Y / 1080.f);
        const bool focused = process == GetCurrentProcessId();
        const bool pressed = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
        const bool wasPressed = std::exchange(shopMouseWas_, pressed);
        const bool clicked = pressed && !wasPressed;
        const bool located = focused && GetCursorPos(&cursor) && ScreenToClient(window, &cursor)
            && GetClientRect(window, &client) && client.right > 0 && client.bottom > 0;
        const float px = located ? cursor.x * screen.X / (client.right * scale) : -1.f;
        const float py = located ? cursor.y * screen.Y / (client.bottom * scale) : -1.f;
        const float x = screen.X / (2.f * scale) - 320.f;
        const float y = screen.Y / scale - 130.f;
        const auto box = [&](float left, float top, float w, float h, unsigned char r, unsigned char g, unsigned char b) {
            canvas.SetPosition(Vector2F{left * scale, top * scale});
            canvas.SetColor(r, g, b, static_cast<char>(255));
            canvas.FillBox(Vector2F{w * scale, h * scale});
        };
        const auto text = [&](float left, float top, const std::string& name) {
            canvas.SetPosition(Vector2F{left * scale, top * scale});
            canvas.SetColor(static_cast<char>(246), static_cast<char>(244), static_cast<char>(250), static_cast<char>(255));
            canvas.DrawString(name, 1.15f * scale, 1.15f * scale);
        };
        const auto button = [&](float left, float width, const std::string& name, bool enabled) {
            const float top = y + 70;
            const bool hover = enabled && px >= left && px < left + width && py >= top && py < top + 36;
            box(left, top, width, 36, hover ? 116 : 64, hover ? 82 : 48, hover ? 162 : 92);
            text(left + 12, top + 10, name);
            return hover && clicked;
        };
        box(x, y, 640, 116, 34, 24, 49);
        text(x + 16, y + 12, "Item Shop   /   " + shopPack_->label + " career credits");
        if (shopCreditConfirm_) {
            if (shopPack_->revision != shopConfirmedRevision_) {
                shopCreditConfirm_ = false;
                shopMessage_ = "The balance changed. Please select the pack again.";
                return;
            }
            const auto funds = shopPack_->personal ? " of personal funds for " : " of club budget for ";
            text(x + 16, y + 42, "Exchange $" + shopPack_->cost + funds + shopPack_->amount + " credits?");
            if (button(x + 16, 160, "Confirm", true)) {
                confirmCreditExchange();
            } else if (button(x + 186, 120, "Cancel", true)) {
                shopCreditConfirm_ = false;
            }
            return;
        }
        const auto balanceLabel = shopPack_->personal ? "Personal funds: $" : "Club budget: $";
        text(x + 16, y + 42, shopMessage_.empty() ? balanceLabel + shopPack_->state : shopMessage_);
        if (button(x + 16, 226, "Buy Career Credits", !shopWaitUntil_)) {
            beginCreditExchange();
        }
    }

    bool openCrateFromInventory(std::uintptr_t menu, std::uint32_t hash) {
        std::uintptr_t manager = 0;
        topScaleformScreen(menu, nullptr, &manager);
        if (!manager || gfxBool(manager, L"isLoadingScreens")) return false;
        const ScaleformValue args[]{ScaleformValue::text(L"PremiumContainerMenu"), ScaleformValue::text(L""),
            ScaleformValue::real(-1.f), ScaleformValue::whole(std::bit_cast<int>(hash))};
        initializeCareerCrateUi(hash);
        crateProbeObserveUntil_ = GetTickCount64() + 8000;
        directPreviewDeadline_ = GetTickCount64() + 2400;
        if (!gfxInvoke(manager, L"openScreen", args, static_cast<int>(std::size(args)))) {
            careerPreviewHash_ = 0;
            directPreviewDeadline_ = 0;
            return false;
        }
        cvarManager->log("Overhaul crate: requested the native preview directly from Reward Items");
        return true;
    }

    void styleCratePreviewTiles(std::uintptr_t contents) {
        if (!contents || crateRarityTiles_.empty()) return;
        const auto tiles = gfxObject(contents, L"tileList");
        if (tiles && !rarityPreviewDetached_) {
            // Detach the product-preview listeners, not the tile list. The
            // renderer continues to handle its ordinary hover and focus.
            gfxSetBool(contents, L"bOnlyPreviewOnClick", true);
            const ScaleformValue clear[]{ScaleformValue::null()};
            const ScaleformValue detach[]{ScaleformValue::null(), ScaleformValue::flag(false)};
            rarityPreviewDetached_ = gfxInvoke(contents, L"setActiveProductList", detach, 2) &&
                gfxInvoke(contents, L"setPreviewItem", clear, 1);
            gfxSetBool(tiles, L"mouseChildren", true);
            gfxSetBool(tiles, L"mouseEnabled", true);
        }
        gfxSetBool(gfxObject(contents, L"tintedImageContainer"), L"visible", false);
        gfxSetBool(gfxObject(gfxObject(contents, L"parent"), L"previewDetailsView"), L"visible", false);
        const auto renderers = gfxObject(tiles, L"itemRendererList");
        const auto count = gfxInt(renderers, L"length").value_or(0);
        for (int i = 0; i < std::min(count, static_cast<int>(crateHasNativeThumbnail_.size())); ++i) {
            if (crateHasNativeThumbnail_[i]) continue;
            const auto renderer = gfxElementObject(renderers, i);
            const auto thumbnail = gfxObject(renderer, L"imageLoaderContainer");
            const auto image = gfxObject(renderer, L"imageLoader");
            const auto graphics = gfxObject(thumbnail, L"graphics");
            if (!image || !graphics) continue;
            if (gfxBool(thumbnail, L"overhaulRarityDrawn")) {
                if (gfxBool(image, L"visible")) gfxSetBool(image, L"visible", false);
                continue;
            }
            const auto x = gfxFloat(image, L"x"), y = gfxFloat(image, L"y");
            const auto width = gfxFloat(image, L"width"), height = gfxFloat(image, L"height");
            if (!x || !y || !width || !height || !std::isfinite(*x) || !std::isfinite(*y) ||
                !std::isfinite(*width) || !std::isfinite(*height) ||
                *width < 16 || *height < 16 || *width > 1024 || *height > 1024) continue;
            const auto unit = std::min(*width, *height) * .32f;
            const auto cx = *x + *width * .5f, cy = *y + *height * .5f;
            const auto move = [&](float dx, float dy) {
                return gfxDraw(graphics, L"moveTo", {cx + dx * unit, cy + dy * unit});
            };
            const auto line = [&](float dx, float dy) {
                return gfxDraw(graphics, L"lineTo", {cx + dx * unit, cy + dy * unit});
            };
            // Draw the mystery marker on the existing native tile, keeping
            // the tile's own rarity border, background and selection.
            const bool icon = gfxDraw(graphics, L"clear", {}) &&
                gfxDraw(graphics, L"lineStyle", {unit * .08f, 0xDCEEFF, 1.f}) &&
                move(0.f, -.92f) && line(.78f, -.47f) && line(.78f, .43f) &&
                line(0.f, .9f) && line(-.78f, .43f) && line(-.78f, -.47f) && line(0.f, -.92f) &&
                move(-.2f, -.24f) && line(-.12f, -.35f) && line(.17f, -.35f) &&
                line(.27f, -.23f) && line(.27f, -.06f) && line(.04f, .1f) && line(.04f, .23f) &&
                move(.04f, .42f) && line(.04f, .48f);
            if (icon) {
                gfxSetBool(thumbnail, L"overhaulRarityDrawn", true);
                gfxSetBool(image, L"visible", false);
                if (!crateRarityLogged_) {
                    crateRarityLogged_ = true;
                    cvarManager->log("Overhaul crate: drew the rarity marker on the native tile");
                }
            }
        }
    }
    void updateCareerCrateButton(const std::string& snapshot) {
        if (!careerPreviewHash_ || revealSet_ || heldCrateReceipt_ || crateNoticeReceipt_) return;
        if (cratePreviewHidden_) restoreCratePreviewControls();
        if (cratePreviewHidden_) return;
        const auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu())) return;
        const auto row = careerCrateRow(snapshot, careerPreviewHash_);
        std::uintptr_t uiMovie = 0;
        const auto screen = topScaleformScreen(stack.memory_address, &uiMovie);
        const auto hash = gfxInt(screen, L"data").value_or(0);
        if (!hash || std::bit_cast<std::uint32_t>(hash) != careerPreviewHash_) return;
        updateCrateCar();
        const auto contents = careerCrateControls(screen, uiMovie);
        if (contents) crateUiView_ = contents;
        const int stock = row ? crateStock(snapshot, careerPreviewHash_, 1) : 0;
        if (contents) styleCratePreviewTiles(contents);
        if (contents && gfxSetInt(contents, L"containerCount", stock) && stock != previewStock_) {
            previewStock_ = stock;
            cvarManager->log("Overhaul crate: native preview quantity " + std::to_string(stock));
        }
        auto button = gfxObject(contents, L"openButton");
        if (!button) button = gfxObject(gfxObject(contents, L"contentContainer"), L"openUnlockedCrateButton");
        if (!button) {
            if (row && row->hasLoot && !careerButtonMissing_) {
                careerButtonMissing_ = true;
                cvarManager->log("Overhaul crate: native Open Drop could not be resolved (view=" +
                    std::to_string(contents != 0) + ")");
            }
            return;
        }
        if (!row || !row->hasLoot) {
            if (gfxBool(button, L"enabled")) gfxSetBool(button, L"enabled", false);
            if (gfxBool(button, L"visible")) gfxSetBool(button, L"visible", false);
            careerButtonReady_ = false;
            return;
        }
        // The displayed button still emits the stock MenuStack event. Keep the
        // native ownership flag untouched so its server action stays unavailable.
        const bool armed = gfxSetBool(button, L"tabEnabled", true) &&
            gfxSetBool(button, L"mouseEnabled", true) &&
            gfxSetBool(button, L"visible", true) &&
            gfxSetBool(button, L"enabled", true);
        if (armed && !careerButtonReady_) cvarManager->log("Overhaul crate: native Open Drop armed for the career");
        careerButtonReady_ = armed;
    }
    void updateCareerCrateController() {
        DWORD foregroundPid = 0;
        if (careerButtonReady_ && !cratePreviewHidden_ && !heldCrateReceipt_ &&
            !receiptGroup_ && !crateNoticeReceipt_)
            GetWindowThreadProcessId(GetForegroundWindow(), &foregroundPid);
        if (foregroundPid != GetCurrentProcessId()) {
            previousCrateButtons_.reset();
            return;
        }

        constexpr std::array<WORD, 3> bindings{XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_A};
        WORD buttons = 0;
        XINPUT_STATE controller{};
        if (XInputGetState(0, &controller) == ERROR_SUCCESS) {
            buttons = controller.Gamepad.wButtons;
            if (controller.Gamepad.sThumbLY < -16000) buttons |= XINPUT_GAMEPAD_DPAD_DOWN;
            if (controller.Gamepad.sThumbLY > 16000) buttons |= XINPUT_GAMEPAD_DPAD_UP;
        }
        for (std::size_t i = 0; i < bindings.size(); ++i) {
            if (crateInputKeys_[i] > 0 && gameWrapper->IsKeyPressed(crateInputKeys_[i])) buttons |= bindings[i];
        }
        const WORD prior = std::exchange(previousCrateButtons_, buttons).value_or(buttons);
        const auto pressed = static_cast<WORD>(buttons & ~prior);
        const auto released = static_cast<WORD>(prior & ~buttons);
        if (!(pressed & (XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_UP)) &&
            !(released & XINPUT_GAMEPAD_A)) return;

        auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu()) || !offline()) return;
        std::uintptr_t movie = 0;
        const auto screen = topScaleformScreen(stack.memory_address, &movie);
        const auto hash = gfxInt(screen, L"data").value_or(0);
        if (!hash || std::bit_cast<std::uint32_t>(hash) != careerPreviewHash_) return;
        const auto controls = careerCrateControls(screen, movie);
        const auto preview = gfxObject(controls, L"parent");
        const auto tiles = gfxObject(controls, L"tileList");
        auto button = gfxObject(controls, L"openButton");
        if (!button) button = gfxObject(gfxObject(controls, L"contentContainer"), L"openUnlockedCrateButton");
        if (!preview || !tiles || !button || !gfxBool(button, L"enabled")) return;

        if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
            // The stock validateFocus selects the tiles while they are
            // focusable. Yield their controller focus until Up is pressed.
            gfxSetBool(tiles, L"focusable", false);
            const auto stage = gfxObject(preview, L"stage");
            crateOpenFocused_ = gfxSetObject(preview, L"currentFocus", button);
            if (crateOpenFocused_) gfxSetObject(stage, L"focus", button);
            else gfxSetBool(tiles, L"focusable", true);
        } else if ((pressed & XINPUT_GAMEPAD_DPAD_UP) && crateOpenFocused_) {
            gfxSetBool(tiles, L"focusable", true);
            gfxSetObject(preview, L"currentFocus", tiles);
            gfxSetObject(gfxObject(preview, L"stage"), L"focus", tiles);
            crateOpenFocused_ = false;
        } else if ((released & XINPUT_GAMEPAD_A) && (crateOpenFocused_ || gfxBool(button, L"hasFocus"))) {
            handleCareerOpen();
        }
    }
    void handleCareerOpen() {
        if (!careerButtonReady_ || revealSet_ || cratePreviewHidden_ || receiptGroup_ ||
            heldCrateReceipt_ || crateNoticeReceipt_ ||
            GetTickCount64() < crateRequestUntil_ || !offline()) return;
        const auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu())) return;
        const auto screen = topScaleformScreen(stack.memory_address);
        const auto hash = gfxInt(screen, L"data").value_or(0);
        if (!hash || std::bit_cast<std::uint32_t>(hash) != careerPreviewHash_) return;
        const auto snapshot = session();
        const auto row = careerCrateRow(snapshot, careerPreviewHash_);
        if (!row || !row->hasLoot || snapshot.find("\ncrate-reveal\t") != std::string::npos) return;
        const auto owner = snapshot.substr(0, snapshot.find('\t'));
        if (sendRequest(owner, "open-container-native", row->index, std::to_string(row->product))) {
            crateRequestUntil_ = GetTickCount64() + 4000;
            lastReceiptAttempt_ = 0;
            cvarManager->log("Overhaul crate: forwarded native Open Drop to the career");
        }
    }
    void armCratePreviewProbe(std::uint32_t requestedHash = 0) {
        const auto snapshot = session();
        auto stack = gameWrapper->GetMenuStack();
        const auto top = stack ? stack.GetTopMenu() : "";
        if (!offline() || snapshot.empty() ||
            (top != "PremiumInventoryMenuMovie" && top != "PremiumInventoryMenu")) {
            cvarManager->log("Overhaul preview probe: open Reward Items in the offline Hub session first");
            return;
        }
        if (crateProbeHash_) return;
        crateProbeObserveUntil_ = 0;
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        std::set<int> candidates;
        if (requestedHash) {
            const auto row = careerCrateRow(snapshot, requestedHash);
            if (!row || !displayedCases_.contains(requestedHash)) {
                cvarManager->log("Overhaul crate click: selection is not stocked in the career Reward Items");
                return;
            }
            candidates.insert(row->product);
        } else {
            candidates = availableCases(snapshot);
        }
        for (const auto id : candidates) {
            const auto hash = containerHashes_.find(id);
            auto product = items.GetProduct(id);
            unsigned isContainer = 0;
            if (hash == containerHashes_.end() || !hash->second ||
                (requestedHash && requestedHash != hash->second) || !product ||
                !callOn(product.memory_address, "IsContainer", isContainer, sizeof(isContainer)) ||
                !(isContainer & 1)) continue;
            crateProbeHash_ = hash->second;
            crateProbeSession_ = snapshot.substr(0, snapshot.find('	'));
            crateProbeDeadline_ = GetTickCount64() + 10000;
            cvarManager->log("Overhaul preview probe: armed crate " + product.GetLabel().ToString() +
                " for a menu-only rebuild (preview only)");
            return;
        }
        cvarManager->log("Overhaul preview probe: no matching career container in the native catalogue");
    }
    bool writeCrateMenuState(std::uintptr_t store, const std::wstring& value) {
        if (!isKind(store, "GFxDataStore_X")) return false;
        const auto table = findName("System");
        const auto column = findName("UIState");
        if (table.index < 0 || column.index < 0) return false;
        const auto size = static_cast<int>(value.size()) + 1;
        StringParams args{table, 0, column, 0, {reinterpret_cast<std::uintptr_t>(value.c_str()), size, size}};
        return callOn(store, "SetStringValue", args, sizeof(args));
    }
    void restoreCrateMenuState() {
        const auto store = std::exchange(cratePreviewStateStore_, 0);
        if (!store) return;
        if (writeCrateMenuState(store, L"MainMenu"))
            cvarManager->log("Overhaul preview probe: restored native MainMenu UI state");
        else
            cvarManager->log("Overhaul preview probe: original UI data store is no longer available");
    }
    void rebuildMainMenuForCrate() {
        auto stack = gameWrapper->GetMenuStack();
        const auto menu = stack ? stack.memory_address : 0;
        const auto shell = objectProperty(menu, "Shell");
        const auto system = findFromMenu(menu, "System", "GFxData_System_TA");
        const auto state = inheritedProperty<Array>(classOf(system), "UIState");
        const auto store = objectProperty(shell, "DataStore");
        if (!state || !store || objectProperty(system, "Shell") != shell ||
            getText(system + *state, 64) != L"MainMenu") {
            finishCratePreview(0);
            cvarManager->log("Overhaul preview probe: MainMenu UI state could not be verified");
            return;
        }
        cratePreviewStateStore_ = store;
        if (!writeCrateMenuState(store, L"")) {
            cratePreviewStateStore_ = 0;
            finishCratePreview(0);
            cvarManager->log("Overhaul preview probe: could not signal the UI-only menu transition");
            return;
        }
        cvarManager->log("Overhaul preview probe: requested native menu rebuild without level travel");
        const std::weak_ptr<int> life = life_;
        gameWrapper->SetTimeout([this, life](GameWrapper*) {
            if (!life.expired()) restoreCrateMenuState();
        }, .15f);
    }
    void supplyCratePreview(std::uintptr_t player) {
        if (!crateProbeHash_ || crateProbePlayer_ || GetTickCount64() >= crateProbeDeadline_ ||
            !offline() || !session().starts_with(crateProbeSession_ + '	')) return;
        const auto cls = classOf(player);
        const auto fieldOffset = inheritedProperty<std::uint32_t>(cls, "ContainerToOpenId");
        if (objectName(cls) != "GFxData_LocalPlayer_TA" || !fieldOffset ||
            read<std::uint32_t>(player + *fieldOffset) != 0u) {
            cvarManager->log("Overhaul preview probe: pending crate field unavailable or already used");
            return;
        }
        const auto address = reinterpret_cast<void*>(player + *fieldOffset);
        if (!WriteProcessMemory(GetCurrentProcess(), address, &crateProbeHash_, sizeof(crateProbeHash_), nullptr)) return;
        if (!setMenuValue(player, "ContainerToOpenId", std::bit_cast<int>(crateProbeHash_))) {
            const std::uint32_t empty = 0;
            WriteProcessMemory(GetCurrentProcess(), address, &empty, sizeof(empty), nullptr);
            cvarManager->log("Overhaul preview probe: Scaleform value was unavailable");
            return;
        }
        crateProbePlayer_ = player;
        cvarManager->log("Overhaul preview probe: supplied the career hash to the native return event");
    }
    void finishCratePreview(std::uintptr_t player) {
        if (!crateProbeHash_) return;
        const auto cls = classOf(player);
        if (player && player == crateProbePlayer_ && objectName(cls) == "GFxData_LocalPlayer_TA") {
            const auto offset = inheritedProperty<std::uint32_t>(cls, "ContainerToOpenId");
            if (offset) {
                const auto value = read<std::uint32_t>(player + *offset);
                if (value == crateProbeHash_) {
                    const std::uint32_t empty = 0;
                    WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(player + *offset),
                        &empty, sizeof(empty), nullptr);
                }
                if (value == 0u || value == crateProbeHash_) setMenuValue(player, "ContainerToOpenId", 0);
            }
        }
        crateProbeHash_ = 0;
        crateProbePlayer_ = 0;
        crateProbeDeadline_ = 0;
        crateProbeSession_.clear();
    }
    void captureProduct(std::uintptr_t productView) {
        const auto cls = classOf(productView);
        if (objectName(cls) != "GFxData_Products_TA") return;
        products_ = productView;
        const auto baseId = property(cls, "BaseProductID", 4);
        const auto hashId = property(cls, "HashID", 4);
        const auto slotId = property(cls, "ProductSlot", 4);
        if (!baseId || !hashId || !slotId) return;
        const auto id = read<int>(productView + *baseId);
        const auto hash = read<std::uint32_t>(productView + *hashId);
        const auto slot = read<int>(productView + *slotId);
        if (!id || !hash || !*hash || !slot) return;
        if (const auto label = property(cls, "ProductLabel", 16)) {
            productLabels_[*hash] = normalize(getText(productView + *label));
        }
        visibleItems_[*hash] = {*id, *slot};
        styleCrateRarity(productView, *hash);
        if (!offline()) return;
        if (const auto variant = paintedItems_.find(*hash); variant != paintedItems_.end()) {
            setMenuValue(productView, "bProductUnlocked", 1, true);
            setMenuValue(productView, "ProductQuantity", variant->second.item.quantity);
            setMenuValue(productView, "bProductEquipped", variant->second.item.equipped, true);
            setMenuValue(productView, "bProductEquipped_1", variant->second.item.equipped, true);
            setMenuValue(productView, "bIsFavorited", variant->second.item.favorite, true);
            return;
        }
        const auto purchased = careerItems_.find(*id);
        if (careerItems_.empty() && paintedItems_.empty()) return;
        bool otherEquipped = std::any_of(paintedItems_.begin(), paintedItems_.end(), [slot](const auto& entry) {
            return entry.second.slot == *slot && entry.second.item.equipped;
        });
        if (purchased == careerItems_.end()) {
            auto items = gameWrapper->GetItemsWrapper();
            if (!items) return;
            for (const auto& [careerId, careerItem] : careerItems_) {
                if (!careerItem.equipped) continue;
                auto product = items.GetProduct(careerId);
                if (!product) continue;
                auto category = product.GetSlot();
                if (category && category.GetSlotIndex() == *slot) { otherEquipped = true; break; }
            }
            if (!otherEquipped) return;
        }
        const bool equipped = purchased != careerItems_.end() && purchased->second.equipped;
        setMenuValue(productView, "bProductEquipped", equipped, true);
        setMenuValue(productView, "bProductEquipped_1", equipped, true);
        if (purchased != careerItems_.end()) setMenuValue(productView, "bIsFavorited", purchased->second.favorite, true);
    }
    std::uintptr_t productFilter(std::uintptr_t object, int mode, std::uintptr_t& type) {
        const auto prop = field(classOf(object), "Filters");
        const auto bytes = read<int>(prop + 0x74);
        const auto offset = read<int>(prop + 0x98);
        const auto count = read<int>(prop + 0x70);
        type = read<std::uintptr_t>(prop + 0xC8).value_or(0);
        if (objectName(type) != "ProductFilter" || !bytes || *bytes < 256 || *bytes > 1024 ||
            !offset || *offset < 0 || *offset > 4096 || !count || *count <= mode) return 0;
        return object + *offset + mode * *bytes;
    }
    template<typename T>
    std::vector<T> readArray(std::uintptr_t address) {
        const auto array = read<Array>(address);
        if (!array || array->count <= 0 || array->count > 65536 || array->capacity < array->count) return {};
        std::vector<T> values(array->count);
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(array->data),
            values.data(), values.size() * sizeof(T), nullptr)) return {};
        return values;
    }
    static std::set<int> availableCases(const std::string& snapshot) {
        std::set<int> ids;
        std::istringstream input(snapshot);
        std::string line;
        while (std::getline(input, line)) {
            if (!line.starts_with("open-container\t")) continue;
            const auto labelEnd = line.find('\t', 15);
            if (labelEnd == std::string::npos || labelEnd + 2 >= line.size()) continue;
            const auto idStart = labelEnd + 3;
            const auto idStop = line.find('\t', idStart);
            int id{};
            const auto end = line.data() + (idStop == std::string::npos ? line.size() : idStop);
            const auto parsed = std::from_chars(line.data() + idStart, end, id);
            if (parsed.ec == std::errc{} && parsed.ptr == end && id > 0) ids.insert(id);
        }
        return ids;
    }
    void exposeCaseProduct(std::uintptr_t productView, void* params) {
        const auto hash = read<std::uint32_t>(reinterpret_cast<std::uintptr_t>(params));
        if (!hash || !offline() || session().empty()) return;
        if (displayedCases_.contains(*hash)) {
            setMenuValue(productView, "bProductUnlocked", 1, true);
            setMenuValue(productView, "ProductQuantity", crateStock(session(), *hash, 1));
            return;
        }
        if (const auto variant = paintedItems_.find(*hash); variant != paintedItems_.end()) {
            setMenuValue(productView, "bProductUnlocked", 1, true);
            setMenuValue(productView, "ProductQuantity", variant->second.item.quantity);
            return;
        }
        const auto view = visibleItems_.find(*hash);
        if (view == visibleItems_.end()) return;
        const auto item = careerItems_.find(view->second.id);
        if (item != careerItems_.end() && item->second.quantity > 1)
            setMenuValue(productView, "ProductQuantity", item->second.quantity);
    }
    void appendGarageProducts(std::uintptr_t filter, void* params) {
        if (!params || !testing_ || !offline() || !itemCache_) return;
        const auto snapshot = session();
        if (snapshot.empty()) return;
        const auto base = reinterpret_cast<std::uintptr_t>(params);
        const auto mode = read<std::uint8_t>(base);
        if (!mode || (*mode != 2 && *mode != 3) || (*mode == 2 && garageSlot_ < 0)) return;
        std::uintptr_t filterType = 0;
        const auto activeFilter = productFilter(filter, *mode, filterType);
        if (!activeFilter) return;
        const auto slotsOffset = property(filterType, "Slots", 16);
        const auto labelOffset = property(filterType, "Label", 16);
        if (!slotsOffset || !labelOffset) return;
        const auto slots = readArray<int>(activeFilter + *slotsOffset);
        const auto label = normalize(getText(activeFilter + *labelOffset));
        const auto paintOffset = property(filterType, "PaintIDs", 16);
        const auto paintFilter = paintOffset ? readArray<int>(activeFilter + *paintOffset) : std::vector<int>{};
        if (const auto offset = property(filterType, "SeriesIDs", 16)) {
            const auto series = read<Array>(activeFilter + *offset);
            if (series && series->count > 0) return;
        }
        const auto getByte = [&](const char* key) {
            const auto offset = property(filterType, key, 1);
            return offset ? read<std::uint8_t>(activeFilter + *offset).value_or(0) : 0;
        };
        const auto quality = property(filterType, "ExclusiveQualities", 16);
        const auto qualities = quality ? readArray<std::uint8_t>(activeFilter + *quality) : std::vector<std::uint8_t>{};
        const auto prohibited = property(filterType, "ProhibitedQualities", 16);
        const auto excluded = prohibited ? readArray<std::uint8_t>(activeFilter + *prohibited) : std::vector<std::uint8_t>{};
        const auto favoriteFilter = getByte("FavoritedProductFilter");
        const auto attributeList = [&](const char* key) {
            const auto offset = property(filterType, key, 16);
            return offset ? readArray<std::uintptr_t>(activeFilter + *offset) : std::vector<std::uintptr_t>{};
        };
        const auto requiredAttributes = attributeList("ExclusiveAttributes");
        const auto prohibitedAttributes = attributeList("ProhibitedAttributes");
        if (getByte("ArchivedProductFilter") == 2) return;
        const auto fn = field(classOf(filter), "FilterProducts");
        const auto resultOffset = property(fn, "ReturnValue", 16);
        const auto resultInner = read<std::uintptr_t>(field(fn, "ReturnValue") + 0xC8).value_or(0);
        if (!resultOffset || *resultOffset != 8 || read<int>(resultInner + 0x74) != 4 ||
            read<std::uint16_t>(fn + 0x146) != 24) return;
        const auto result = read<Array>(base + *resultOffset);
        const auto cacheOffset = property(classOf(itemCache_), "Products", 16);
        if (!result || !cacheOffset || result->count < 0 || result->count > 65536 ||
            result->capacity < result->count) return;
        const auto cacheAddress = itemCache_ + *cacheOffset;
        const auto previous = read<Array>(cacheAddress);
        if (!previous || (previous->data && previous->data == result->data)) return;
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        int body = -1;
        const auto teamOffset = property(classOf(garage_), "PreviewTeam", 4);
        const int team = teamOffset ? read<int>(garage_ + *teamOffset).value_or(0) : 0;
        auto loadout = items.GetCurrentLoadout(team == 1 ? 1 : 0);
        if (loadout) {
            auto loadoutSlots = loadout.GetLoadout();
            if (!loadoutSlots.IsNull() && loadoutSlots.Count() > 0) body = loadoutSlots.Get(0);
        }
        std::vector<std::pair<std::uint32_t, int>> hashes;
        for (const auto& [id, item] : careerItems_) {
            if (!paintFilter.empty()) break;
            auto product = items.GetProduct(id);
            if (!product) continue;
            auto slot = product.GetSlot();
            if (!slot || (*mode == 2 && slot.GetSlotIndex() != garageSlot_)) continue;
            if (!slots.empty() && std::find(slots.begin(), slots.end(), slot.GetSlotIndex()) == slots.end()) continue;
            if (!qualities.empty() && std::find(qualities.begin(), qualities.end(), product.GetQuality()) == qualities.end()) continue;
            if (std::find(excluded.begin(), excluded.end(), product.GetQuality()) != excluded.end()) continue;
            if (favoriteFilter == 2 && !item.favorite) continue;
            if (!requiredAttributes.empty() || !prohibitedAttributes.empty()) {
                auto attributes = product.GetAttributes();
                bool matchesRequired = requiredAttributes.empty();
                bool forbidden = false;
                if (!attributes.IsNull()) for (int i = 0; i < attributes.Count(); ++i) {
                    const auto attribute = attributes.Get(i);
                    auto cls = classOf(attribute.memory_address);
                    for (unsigned depth = 0; cls && depth < 16; ++depth, cls = superOf(cls)) {
                        if (std::find(requiredAttributes.begin(), requiredAttributes.end(), cls) != requiredAttributes.end()) matchesRequired = true;
                        if (std::find(prohibitedAttributes.begin(), prohibitedAttributes.end(), cls) != prohibitedAttributes.end()) forbidden = true;
                    }
                }
                if (!matchesRequired || forbidden) continue;
            }
            auto required = product.GetRequiredProduct();
            if (*mode == 2 && required && required.GetID() != body) continue;
            std::uint32_t hash = 0;
            if (callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) && hash) {
                auto normalized = normalize(fromUtf8(product.GetLabel().ToString()));
                if (!label.empty() && normalized.find(label) == std::wstring::npos &&
                    !(id == 32 && std::wstring(L"alphaboostgoldrush").find(label) != std::wstring::npos)) continue;
                productLabels_[hash] = std::move(normalized);
                hashes.emplace_back(hash, id);
            }
        }
        for (const auto& [hash, variant] : paintedItems_) {
            if ((*mode == 2 && variant.slot != garageSlot_) ||
                (!slots.empty() && std::find(slots.begin(), slots.end(), variant.slot) == slots.end()) ||
                (!paintFilter.empty() && std::find(paintFilter.begin(), paintFilter.end(), variant.paint) == paintFilter.end()) ||
                (favoriteFilter == 2 && !variant.item.favorite)) continue;
            auto product = items.GetProduct(variant.product);
            if (!product || !isKind(variant.online, "OnlineProduct_TA")) continue;
            auto online = OnlineProductWrapper(variant.online);
            const auto rarity = online.GetQuality();
            if ((!qualities.empty() && std::find(qualities.begin(), qualities.end(), rarity) == qualities.end()) ||
                std::find(excluded.begin(), excluded.end(), rarity) != excluded.end()) continue;
            auto required = product.GetRequiredProduct();
            if (*mode == 2 && required && required.GetID() != body) continue;
            auto attributes = online.GetAttributes();
            bool matchesRequired = requiredAttributes.empty(), forbidden = false;
            if (!attributes.IsNull()) for (int i = 0; i < attributes.Count(); ++i) {
                const auto attribute = attributes.Get(i);
                for (auto cls = classOf(attribute.memory_address); cls; cls = superOf(cls)) {
                    if (std::find(requiredAttributes.begin(), requiredAttributes.end(), cls) != requiredAttributes.end())
                        matchesRequired = true;
                    if (std::find(prohibitedAttributes.begin(), prohibitedAttributes.end(), cls) != prohibitedAttributes.end())
                        forbidden = true;
                }
            }
            if (!matchesRequired || forbidden) continue;
            auto normalized = normalize(fromUtf8(online.GetLongLabel().ToString()));
            if (!label.empty() && normalized.find(label) == std::wstring::npos &&
                normalize(fromUtf8(product.GetLabel().ToString())).find(label) == std::wstring::npos) continue;
            productLabels_[hash] = std::move(normalized);
            hashes.emplace_back(hash, variant.product);
        }
        // Both arrays hold trivial four-byte values. Let the game's AddUniqueItem
        // resize the returned array using its own allocator, then restore the cache.
        const bool replaceContainers = *mode == 3 && casesExported_ && !containers_.empty()
            && snapshot.find("\ncontainer-view\t") != std::string::npos;
        const bool rewardItems = replaceContainers && slots.size() == 1 && slots.front() == rewardItemsSlot;
        auto& scratch = *reinterpret_cast<Array*>(cacheAddress);
        struct RestoreArray {
            Array& target;
            Array saved;
            ~RestoreArray() { target = saved; }
        } restore{scratch, *previous};
        scratch = *result;
        if (rewardItems) {
            // The native filter has already selected the Reward Items slot. Its
            // account rows have no counterpart in the career's inventory.
            scratch.count = 0;
            hashes.clear();
            displayedCases_.clear();
            for (const int id : availableCases(snapshot)) {
                const auto entry = containerHashes_.find(id);
                if (entry == containerHashes_.end()) continue;
                auto product = items.GetProduct(id);
                if (!product) continue;
                const int caseQuality = product.GetQuality();
                if (!qualities.empty() && std::find(qualities.begin(), qualities.end(), caseQuality) == qualities.end()) continue;
                if (std::find(excluded.begin(), excluded.end(), caseQuality) != excluded.end() || favoriteFilter == 2) continue;
                auto name = normalize(fromUtf8(product.GetLabel().ToString()));
                if (!label.empty() && name.find(label) == std::wstring::npos) continue;
                const auto hash = entry->second;
                productLabels_[hash] = std::move(name);
                displayedCases_.insert(hash);
                hashes.emplace_back(hash, id);
            }
            if (!loggedContainerView_) {
                loggedContainerView_ = true;
                cvarManager->log("Overhaul Reward Items: replaced the native slot with " +
                    std::to_string(hashes.size()) + " career crates");
            }
        }
        for (const auto& [hash, id] : hashes) {
            auto bits = std::bit_cast<int>(hash);
            if (callOn(itemCache_, "Add", bits, sizeof(bits))) {
                auto product = items.GetProduct(id);
                if (product) {
                    auto slot = product.GetSlot();
                    if (slot) visibleItems_[hash] = {id, slot.GetSlotIndex()};
                }
            }
        }
        if (replaceContainers && !rewardItems && scratch.count >= 0 && scratch.count <= 65536
            && (scratch.count == 0 || scratch.data)) {
            if (scratch.count) {
                auto* existingHashes = reinterpret_cast<std::uint32_t*>(scratch.data);
                const auto end = std::remove_if(existingHashes, existingHashes+scratch.count, [&](std::uint32_t hash) {
                    return containers_.contains(hash) || nativeContainerHashes_.contains(hash);
                });
                scratch.count = static_cast<int>(end-existingHashes);
            }
        }
        if (scratch.data && scratch.count >= 0 && scratch.count <= 65536) {
            auto* values = reinterpret_cast<std::uint32_t*>(scratch.data);
            const auto favorite = [&](std::uint32_t hash) {
                if (const auto variant = paintedItems_.find(hash); variant != paintedItems_.end())
                    return variant->second.item.favorite;
                const auto view = visibleItems_.find(hash);
                if (view == visibleItems_.end()) return false;
                const auto item = careerItems_.find(view->second.id);
                return item != careerItems_.end() && item->second.favorite;
            };
            const auto alphabetical = getByte("SortType") == 0;
            const auto boundary = std::stable_partition(values, values + scratch.count, favorite);
            if (alphabetical) {
                const auto sortKnown = [&](std::uint32_t* first, std::uint32_t* last) {
                    std::vector<std::uint32_t*> positions;
                    std::vector<std::uint32_t> known;
                    for (auto cursor = first; cursor != last; ++cursor) {
                        if (!productLabels_.contains(*cursor)) continue;
                        positions.push_back(cursor);
                        known.push_back(*cursor);
                    }
                    std::stable_sort(known.begin(), known.end(), [&](std::uint32_t a, std::uint32_t b) {
                        return productLabels_.at(a) < productLabels_.at(b);
                    });
                    for (std::size_t i = 0; i < known.size(); ++i) *positions[i] = known[i];
                };
                sortKnown(values, boundary);
                sortKnown(boundary, values + scratch.count);
            }
        }
        *reinterpret_cast<Array*>(base + *resultOffset) = scratch;
        if (!replaceContainers && scratch.count > result->count) {
            cvarManager->log("Overhaul native garage: restored " +
                std::to_string(scratch.count - result->count) + " purchased entries to slot " + std::to_string(garageSlot_));
        }
    }
    std::optional<std::pair<int, int>> resolveCareerProduct(std::uint32_t hash, int expectedSlot = -1) {
        if (!hash) return {};
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return {};
        for (const auto& [id, item] : careerItems_) {
            auto product = items.GetProduct(id);
            if (!product) continue;
            auto slot = product.GetSlot();
            if (!slot || (expectedSlot >= 0 && slot.GetSlotIndex() != expectedSlot)) continue;
            std::uint32_t productHash = 0;
            if (callOn(product.memory_address, "GetHashID", productHash, sizeof(productHash)) && productHash == hash)
                return std::pair{id, slot.GetSlotIndex()};
        }
        return {};
    }
    void chooseItem(std::uintptr_t garage, EquipParams* args) {
        if (!args || !testing_ || !offline()) return;
        const auto value = read<EquipParams>(reinterpret_cast<std::uintptr_t>(args));
        if (!value || value->slot <= 0 || value->teamAction > 2) return;
        refreshItems(garage);
        if (const auto variant = paintedItems_.find(value->hash); variant != paintedItems_.end()) {
            if (variant->second.slot != value->slot) return;
            const auto snapshot = session();
            const auto end = snapshot.find('\t');
            if (end == std::string::npos) return;
            args->teamAction = 3;
            if (!variant->second.item.equipped)
                sendRequest(snapshot.substr(0, end), "equip", variant->second.item.index);
            garage_ = garage;
            pendingHash_ = value->hash;
            pendingUntil_ = GetTickCount64() + 4000;
            return;
        }
        const auto product = resolveCareerProduct(value->hash, value->slot);
        if (!product) return;
        const auto snapshot = session();
        const auto current = purchasedItems(snapshot);
        const auto purchase = current.find(product->first);
        const auto end = snapshot.find('\t');
        if (end == std::string::npos || purchase == current.end()) return;
        // Keep the offline purchase out of Rocket League's profile save.
        args->teamAction = 3;
        if (!purchase->second.equipped && !sendRequest(snapshot.substr(0, end), "equip", purchase->second.index)) return;
        garage_ = garage;
        pendingHash_ = value->hash;
        visibleItems_[value->hash] = {product->first, product->second};
        pendingUntil_ = GetTickCount64() + 4000;
        cvarManager->log("Overhaul native garage: selected career item " + std::to_string(product->first));
    }
    void applyGarageSlot(std::uintptr_t garage, int slot, std::uint32_t hash) {
        const auto array = property(classOf(garage), "GarageProductSlots", 16);
        if (!array) return;
        const auto slots = readArray<std::uintptr_t>(garage + *array);
        if (slots.size() > 128) return;
        for (auto row : slots) {
            const auto cls = classOf(row);
            if (objectName(cls) != "GFxData_GarageProductSlot_TA") continue;
            const auto offset = inheritedProperty<int>(cls, "SlotIndex");
            if (!offset || read<int>(row + *offset) != slot) continue;
            setMenuValue(row, "EquippedHashID0", std::bit_cast<int>(hash));
            setMenuValue(row, "EquippedHashID1", std::bit_cast<int>(hash));
            return;
        }
    }
    Name configuredTitle(const std::string& snapshot) {
        std::istringstream input(snapshot);
        std::string line;
        std::getline(input, line);
        while (std::getline(input, line)) {
            if (!line.starts_with("title\t")) continue;
            const auto labelEnd = line.find('\t', 6);
            if (labelEnd == std::string::npos || line.substr(labelEnd, 3) != "\t1\t") continue;
            const auto end = line.find('\t', labelEnd+3);
            const auto nativeId = line.substr(labelEnd+3, end == std::string::npos ? end : end-labelEnd-3);
            if (nativeId.empty()) return {-1, 0};
            const auto direct = findName(nativeId.c_str());
            if (direct.index >= 0) return direct;
            const auto suffix = nativeId.rfind('_');
            if (suffix == std::string::npos) return {-1, 0};
            int number = 0;
            const auto parsed = std::from_chars(nativeId.data()+suffix+1, nativeId.data()+nativeId.size(), number);
            if (parsed.ec != std::errc{} || parsed.ptr != nativeId.data()+nativeId.size() ||
                number < 0 || number > 100000) return {-1, 0};
            auto base = findName(nativeId.substr(0, suffix).c_str());
            if (base.index >= 0) base.number = number+1;
            return base;
        }
        return {-1, 0};
    }
    void syncTrainingTitle(const std::string& snapshot) {
        auto car = gameWrapper->GetLocalCar();
        if (!car) return;
        auto pri = car.GetPRI();
        if (!pri || objectName(classOf(pri.memory_address)) != "PRI_TA") return;
        auto title = configuredTitle(snapshot);
        const auto offset = property(classOf(pri.memory_address), "Title", 8);
        if (title.index >= 0 && offset) {
            const auto current = read<Name>(pri.memory_address + *offset);
            if (current && !same(*current, title)) callOn(pri.memory_address, "SetTitle", title, sizeof(title));
        }
    }
    std::set<int> crateProductPaints(ProductWrapper product) {
        if (!product.IsPaintable()) return {};
        std::set<int> colors;
        for (int paint = 1; paint <= 13; ++paint) colors.insert(paint);
        auto attributes = product.GetAttributes();
        if (attributes.IsNull()) return colors;
        for (int index = 0; index < attributes.Count(); ++index) {
            const auto attribute = attributes.Get(index).memory_address;
            if (!isKind(attribute, "ProductAttribute_PaintSettings_TA")) continue;
            const auto cls = classOf(attribute);
            std::set<int> included;
            const auto collect = [&](const char* key, std::set<int>& target) {
                if (const auto offset = inheritedProperty<Array>(cls, key)) {
                    for (auto paint : readArray<std::uintptr_t>(attribute + *offset)) {
                        int id = 0;
                        if (isKind(paint, "ProductPaint_TA") && callOn(paint, "GetID", id, sizeof(id)) && id > 0)
                            target.insert(id);
                    }
                }
            };
            if (const auto offset = inheritedProperty<Array>(cls, "IncludePaintIDs")) {
                const auto ids = readArray<int>(attribute + *offset);
                included.insert(ids.begin(), ids.end());
            }
            collect("IncludePaints", included);
            if (!included.empty()) std::erase_if(colors, [&](int id) { return !included.contains(id); });
            std::set<int> excluded;
            for (const auto* key : {"ExcludePaints", "UnsupportedPaints", "ShopExclusivePaints"}) collect(key, excluded);
            std::erase_if(colors, [&](int id) { return excluded.contains(id); });
        }
        return colors;
    }
    void exportCases() {
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        auto entries = items.GetAllProducts();
        if (entries.Count() <= 0 || entries.Count() > 40000) return;
        std::map<int, std::string> containers;
        std::set<std::uint32_t> views;
        std::map<int, std::uint32_t> hashes;
        std::ostringstream paintCatalogue;
        paintCatalogue << "# Career crate paint catalogue\n";
        for (int index = 0; index < entries.Count(); ++index) {
            auto product = entries.Get(index);
            if (!product) continue;
            unsigned isContainer = 0;
            if (!callOn(product.memory_address, "IsContainer", isContainer, sizeof(isContainer)) ||
                !(isContainer & 1)) {
                const auto colors = crateProductPaints(product);
                if (!colors.empty()) {
                    paintCatalogue << product.GetID() << '\t';
                    for (auto color = colors.begin(); color != colors.end(); ++color) {
                        if (color != colors.begin()) paintCatalogue << ',';
                        paintCatalogue << *color;
                    }
                    paintCatalogue << '\n';
                }
                continue;
            }
            auto label = product.GetLabel().ToString();
            if (label.empty() || label.size() > 240) continue;
            std::replace_if(label.begin(), label.end(), [](char ch) {
                return ch == '\r' || ch == '\n' || ch == '\t';
            }, ' ');
            std::uint32_t hash = 0;
            if (callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) && hash) {
                views.insert(hash);
                hashes.emplace(product.GetID(), hash);
            }
            containers.try_emplace(product.GetID(), std::move(label));
        }
        if (containers.empty() || containers.size() > 2500) return;
        const auto paintTemp = folder_ / "overhaul-case-paints.tmp";
        const auto paintFile = folder_ / "overhaul-case-paints.tsv";
        {
            std::ofstream output(paintTemp, std::ios::binary | std::ios::trunc);
            output << paintCatalogue.str();
        }
        if (!MoveFileExW(paintTemp.c_str(), paintFile.c_str(), MOVEFILE_REPLACE_EXISTING))
            cvarManager->log("Overhaul crate: could not export the local paint catalogue");
        const auto file = folder_ / "overhaul-case-catalog.tsv";
        const auto temp = folder_ / "overhaul-case-catalog.tmp";
        {
            std::ofstream output(temp, std::ios::binary | std::ios::trunc);
            for (const auto& [id, label] : containers) {
                output << id << '\t' << label;
                if (const auto hash = hashes.find(id); hash != hashes.end()) output << '\t' << hash->second;
                output << '\n';
            }
            if (!output) return;
        }
        if (MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            auto owned = items.GetOwnedProducts();
            if (!owned.IsNull() && owned.Count() <= 100000) {
                for (int index = 0; index < owned.Count(); ++index) {
                    auto item = owned.Get(index);
                    if (!item) continue;
                    if (!containers.contains(item.GetProductID())) {
                        auto product = items.GetProduct(item.GetProductID());
                        if (!product) continue;
                        auto slot = product.GetSlot();
                        if (!slot || slot.GetSlotIndex() != 11 ||
                            normalize(fromUtf8(product.GetLabel().ToString())) != L"no1crate") continue;
                    }
                    for (auto method : {"OnlineProductHash", "OnlineProductHashV1"}) {
                        std::uint32_t hash = 0;
                        if (callOn(item.memory_address, method, hash, sizeof(hash)) && hash)
                            nativeContainerHashes_.insert(hash);
                    }
                }
            }
            containerHashes_ = std::move(hashes);
            containers_ = std::move(views);
            casesExported_ = true;
            cvarManager->log("Overhaul career inventory: catalogued " + std::to_string(containers.size()) + " containers");
        }
    }
    void exportCaseLoot(std::uintptr_t menu) {
        const auto drops = findFromMenu(menu, "ContainerDrops", "GFxData_ContainerDrops_TA");
        if (!drops) return;
        const auto cls = classOf(drops);
        const auto list = property(cls, "ContainerDropList", 16);
        const auto inner = read<std::uintptr_t>(field(cls, "ContainerDropList") + 0xC8).value_or(0);
        const auto rowClass = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto stride = read<int>(inner + 0x74);
        const auto idField = property(rowClass, "ProductID", 4);
        const auto contentsField = property(rowClass, "PossibleContents", 16);
        const auto set = objectProperty(drops, "ContainerDropsSet");
        if (!list || !stride || *stride < 24 || *stride > 128 || !idField || !contentsField ||
            objectName(classOf(set)) != "OnlineProductStoreSet_TA") return;
        const auto rows = read<Array>(drops + *list);
        if (!rows || !rows->data || rows->count <= 0 || rows->count > 2500 || rows->capacity < rows->count ||
            (rows->data == exportedLootTable_ && rows->count == exportedLootCount_)) return;
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        std::ostringstream result;
        std::size_t count = 0;
        std::map<std::pair<int, int>, std::uint32_t> exported;
        for (int i = 0; i < rows->count; ++i) {
            const auto row = rows->data + i * *stride;
            const auto id = read<int>(row + *idField);
            if (!id || !containerHashes_.contains(*id)) continue;
            auto contents = getText(row + *contentsField, 24576);
            for (auto& c : contents) if (c == L',' || c == L';' || c == L'|') c = L' ';
            std::wistringstream hashes(contents);
            long long signedHash{};
            while (hashes >> signedHash) {
                if (signedHash < INT32_MIN || signedHash > UINT32_MAX || !signedHash) continue;
                struct Lookup { std::uint32_t hash, padding; std::uintptr_t product; };
                Lookup lookup{static_cast<std::uint32_t>(signedHash), 0, 0};
                if (!callOn(set, "FindProductFromHash", lookup, sizeof(lookup)) || !lookup.product) continue;
                const auto idOffset = inheritedProperty<int>(classOf(lookup.product), "ProductID");
                if (!idOffset) continue;
                const auto productId = read<int>(lookup.product + *idOffset);
                if (!productId || *productId <= 0 || containerHashes_.contains(*productId)) continue;
                auto product = items.GetProduct(*productId);
                if (!product) continue;
                auto slot = product.GetSlot();
                if (!slot || slot.GetSlotIndex() == rewardItemsSlot) continue;
                std::uint8_t quality = 0;
                if (!callOn(lookup.product, "GetQuality", quality, sizeof(quality)) || quality > 9) continue;
                auto label = product.GetLabel().ToString();
                if (label.empty() || label.size() > 240 ||
                    !exported.emplace(std::pair{*id, *productId}, lookup.hash).second) continue;
                std::replace_if(label.begin(), label.end(), [](char c) { return c == '\r' || c == '\n' || c == '\t'; }, ' ');
                result << *id << '\t' << *productId << '\t' << int(quality) << '\t' << slot.GetSlotIndex() << '\t' << label << '\n';
                if (++count >= 30000) return;
            }
        }
        if (!count) return;
        const auto temp = folder_ / "overhaul-case-loot.tmp";
        const auto file = folder_ / "overhaul-case-loot.tsv";
        {
            std::ofstream output(temp, std::ios::binary | std::ios::trunc);
            output << result.str();
            if (!output) return;
        }
        if (MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            rewardHashes_ = std::move(exported);
            exportedLootTable_ = rows->data;
            exportedLootCount_ = rows->count;
            cvarManager->log("Overhaul inventory: exported " + std::to_string(count) + " crate rewards from Rocket League");
        }
    }
    void rebindMenu() {
        auto stack = gameWrapper->GetMenuStack();
        const auto anchor = stack ? stack.memory_address : 0;
        const auto shell = objectProperty(anchor, "Shell");
        if (!shell) return;
        if (shell != menuShell_) {
            clearRows();
            clearItems();
            menuShell_ = shell;
            lastCaller_ = garage_ = previewActor_ = refreshedTitleCaller_ = 0;
            products_ = localPlayer_ = 0;
            profileOpen_ = garageMenuOpen_ = false;
            exportedLootTable_ = 0;
            exportedLootCount_ = 0;
            cvarManager->log("Overhaul native garage and titles: bound the current menu shell");
        }
        if (casesExported_ && GetTickCount64() >= nextCaseExport_) {
            nextCaseExport_ = GetTickCount64() + 10000;
            exportCaseLoot(anchor);
        }
        auto titles = findFromMenu(anchor);
        if (!titles && titleClass_ && !lastCaller_) {
            const auto store = objectProperty(shell, "DataStore");
            if (objectName(classOf(store)) == "GFxDataStore_X" &&
                objectName(titleClass_) == "GFxData_PlayerTitles_TA") {
                struct RowLookup { std::uintptr_t cls; int row, padding; std::uintptr_t result; };
                RowLookup args{titleClass_, 0, 0, 0};
                if (callOn(store, "GetObject", args, sizeof(args)) &&
                    classOf(args.result) == titleClass_) titles = args.result;
            }
        }
        if (titles) {
            if (caller_ && titles != caller_) clearRows();
            lastCaller_ = titles;
        }
        if (const auto garage = findFromMenu(anchor, "Garage", "GFxData_Garage_TA")) {
            const auto actor = objectProperty(garage, "PreviewActor");
            if (garage != garage_ || actor != previewActor_) {
                garage_ = garage;
                previewActor_ = actor;
                previewPending_ = actor != 0;
                refreshItems(garage);
            }
        }
    }
    std::uintptr_t crateWorld() {
        auto controller = gameWrapper->GetPlayerController();
        if (controller) {
            const auto world = controller.GetWorldInfo();
            if (world) return world.memory_address;
        }
        const auto shell = objectProperty(mainMenu_, "Shell");
        const auto actor = objectProperty(objectProperty(shell, "Player"), "Actor");
        return objectProperty(actor, "WorldInfo");
    }
    std::uintptr_t largeObjectProperty(std::uintptr_t owner, const char* key) {
        auto cls = classOf(owner);
        for (unsigned depth = 0; cls && depth < 16; ++depth, cls = superOf(cls)) {
            const auto member = field(cls, key);
            if (!member || read<int>(member + 0x74) != sizeof(std::uintptr_t)) continue;
            const auto offset = read<int>(member + 0x98);
            if (offset && *offset >= 0 && *offset <= 32768)
                return read<std::uintptr_t>(owner + *offset).value_or(0);
        }
        return 0;
    }
    std::uintptr_t premiumPreviewSet() {
        const auto world = crateWorld();
        const auto game = largeObjectProperty(world, "Game");
        if (isKind(game, "GameInfo_GFxMenu_TA")) {
            const auto set = largeObjectProperty(game, "PremiumPreviewSet");
            if (isKind(set, "PremiumGaragePreviewSet_TA")) return set;
        }
        if (world && world == observedPremiumWorld_ && isKind(observedPremiumSet_, "PremiumGaragePreviewSet_TA"))
            return observedPremiumSet_;
        if (careerPreviewHash_ && mainMenu_ && !requestedPremiumSet_) {
            requestedPremiumSet_ = true;
            const auto seq = findFromMenu(mainMenu_, "MenuSequence", "GFxData_MenuSequence_TA");
            if (seq && isKind(game, "GameInfo_GFxMenu_TA")) {
                int unused = 0;
                callOn(mainMenu_, "SetPreviewBaseLoadout", unused, 0);
            }
            if (world && world == observedPremiumWorld_ && isKind(observedPremiumSet_, "PremiumGaragePreviewSet_TA"))
                return observedPremiumSet_;
            cvarManager->log("Overhaul crate: native scene lookup (world=" + objectName(classOf(world)) +
                ", game=" + objectName(classOf(game)) + ")");
        }
        return 0;
    }
    void updateCrateCar() {
        if ((revealSet_ && revealDeadline_) || !offline() || !careerPreviewHash_) return;
        const auto set = premiumPreviewSet();
        const auto actor = objectProperty(set, "CurrentCar");
        if (!isKind(actor, "CarPreviewActor_TA")) return;
        const auto garageActor = objectProperty(garage_, "PreviewActor");
        const auto source = objectName(classOf(garageActor)) == "CarPreviewActor_TA" ? garageActor : actor;
        const auto offset = inheritedProperty<std::array<unsigned char, 64>>(classOf(source), "Loadout");
        if (!offset) return;
        struct Loadout { Array products; std::uint8_t settings[32]; Array instances; };
        static_assert(sizeof(Loadout) == 64);
        const auto base = read<Loadout>(source + *offset);
        if (!base) return;
        auto products = readArray<int>(source + *offset);
        auto instances = readArray<ProductInstanceID>(source + *offset + offsetof(Loadout, instances));
        if (products.empty() || products.size() > 128 || instances.size() > products.size() ||
            static_cast<int>(instances.size()) != base->instances.count) return;
        for (auto index = instances.size(); index < products.size(); ++index)
            instances.push_back({0, static_cast<unsigned long long>(std::max(0, products[index]))});
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        for (const auto& [id, item] : careerItems_) {
            if (!item.equipped) continue;
            auto product = items.GetProduct(id);
            if (!product) continue;
            auto slot = product.GetSlot();
            if (!slot) continue;
            const auto index = slot.GetSlotIndex();
            if (index <= 0 || index >= static_cast<int>(products.size())) continue;
            auto required = product.GetRequiredProduct();
            if (required && required.GetID() != products.front()) continue;
            if (products[index] == id) continue;
            products[index] = id;
            instances[index] = {0, static_cast<unsigned long long>(id)};
        }
        int rewardPaint = 0;
        if (auto reward = items.GetProduct(heldCrateProduct_); heldCrateProduct_ && reward) {
            auto slot = reward.GetSlot();
            const auto index = slot ? slot.GetSlotIndex() : -1;
            if (index >= 0 && index < static_cast<int>(products.size()) && index != rewardItemsSlot) {
                auto required = reward.GetRequiredProduct();
                if (!required || required.GetID() == products.front()) {
                    products[index] = heldCrateProduct_;
                    instances[index] = {0, static_cast<unsigned long long>(heldCrateProduct_)};
                    if (const auto variant = findPaintedItem(heldCrateProduct_, heldCratePaint_); variant != paintedItems_.end()) {
                        instances[index] = variant->second.instance;
                        rewardPaint = heldCratePaint_;
                    }
                }
                if (index == 0) {
                    for (std::size_t i = 1; i < products.size(); ++i) {
                        auto part = items.GetProduct(products[i]);
                        auto body = part ? part.GetRequiredProduct() : ProductWrapper(0);
                        if (body && body.GetID() != products.front()) {
                            products[i] = 0;
                            instances[i] = {};
                        }
                    }
                }
            }
        }
        const auto actualOffset = inheritedProperty<std::array<unsigned char, 64>>(classOf(actor), "Loadout");
        if (actor == crateCar_ && products == crateCosmetics_ && rewardPaint == cratePreviewPaint_ && actualOffset &&
            readArray<int>(actor + *actualOffset) == products) return;
        const auto fn = field(classOf(set), "SetFullLoadout");
        const auto loadout = property(fn, "InLoadout", sizeof(Loadout));
        const auto slots = property(fn, "ChangedSlots", sizeof(Array));
        const auto delay = property(fn, "ActivateSlotDelay", sizeof(float));
        const auto bytes = read<std::uint16_t>(fn + 0x146).value_or(0);
        alignas(Array) unsigned char args[128]{};
        if (!loadout || !slots || !delay || bytes > sizeof(args) || *loadout != 0 ||
            *slots < static_cast<int>(sizeof(Loadout)) || *delay < *slots + static_cast<int>(sizeof(Array)) ||
            *delay + sizeof(float) > bytes) return;
        auto display = *base;
        const auto count = static_cast<int>(products.size());
        display.products = {reinterpret_cast<std::uintptr_t>(products.data()), count, count};
        display.instances = {reinterpret_cast<std::uintptr_t>(instances.data()), count, count};
        std::memcpy(args + *loadout, &display, sizeof(display));
        if (callOn(set, "SetFullLoadout", args, bytes)) {
            crateCar_ = actor;
            crateCosmetics_ = std::move(products);
            cratePreviewPaint_ = rewardPaint;
            cvarManager->log("Overhaul crate: applied the career loadout to the native turntable car");
        }
    }
    void updateGaragePreview() {
        if (objectName(classOf(garage_)) != "GFxData_Garage_TA" || !offline() || applyingPreview_) return;
        if (pendingHash_) {
            const auto product = visibleItems_.find(pendingHash_);
            if (product != visibleItems_.end()) {
                const auto purchase = careerItems_.find(product->second.id);
                const auto variant = paintedItems_.find(pendingHash_);
                const bool equipped = variant != paintedItems_.end() ? variant->second.item.equipped :
                    purchase != careerItems_.end() && purchase->second.equipped;
                if (equipped) {
                    pendingHash_ = 0;
                    hoverActive_ = false;
                    previewPending_ = true;
                }
            }
            if (GetTickCount64() >= pendingUntil_) pendingHash_ = 0;
        }
        if (!previewPending_) return;
        previewPending_ = false;
        const auto cls = classOf(garage_);
        const auto loadouts = property(cls, "Loadouts", 64);
        const auto team = property(cls, "PreviewTeam", 4);
        const auto type = read<std::uintptr_t>(field(cls, "Loadouts") + 0xC8).value_or(0);
        const auto preview = field(cls, "SetPreviewLoadout");
        if (!loadouts || !team || objectName(type) != "LoadoutData" ||
            property(type, "OnlineProducts", 16) != 0x30 || property(preview, "InLoadout", 64) != 0) return;
        const auto which = read<int>(garage_ + *team);
        if (!which || (*which != 0 && *which != 1)) return;
        const auto actor = objectProperty(garage_, "PreviewActor");
        if (!actor) return;
        struct PreviewLoadout { Array ids; std::uint8_t body[32]; Array instances; };
        static_assert(sizeof(PreviewLoadout) == 64);
        const auto original = read<PreviewLoadout>(garage_ + *loadouts + *which * sizeof(PreviewLoadout));
        if (!original) return;
        const auto products = readArray<int>(garage_ + *loadouts + *which * sizeof(PreviewLoadout));
        auto instances = readArray<ProductInstanceID>(garage_ + *loadouts + *which * sizeof(PreviewLoadout) + 0x30);
        if (products.empty() || products.size() > 128 || instances.size() > products.size() ||
            original->instances.count != static_cast<int>(instances.size())) return;
        for (auto index = instances.size(); index < products.size(); ++index) {
            instances.push_back({0, static_cast<unsigned long long>(std::max(0, products[index]))});
        }
        auto cosmeticIds = products;
        const auto hoverSlot = hoverActive_ ? hoveredGarageSlot_ : -1;
        if (hoverSlot >= 0 && hoverSlot < static_cast<int>(products.size())) {
            const auto offset = inheritedProperty<PreviewLoadout>(classOf(actor), "Loadout");
            if (!offset) return;
            const auto actorProducts = readArray<int>(actor + *offset);
            const auto actorInstances = readArray<ProductInstanceID>(actor + *offset + offsetof(PreviewLoadout, instances));
            if (hoverSlot >= static_cast<int>(actorProducts.size())) return;
            cosmeticIds[hoverSlot] = actorProducts[hoverSlot];
            instances[hoverSlot] = hoverSlot < static_cast<int>(actorInstances.size()) ? actorInstances[hoverSlot] :
                ProductInstanceID{0, static_cast<unsigned long long>(std::max(0, cosmeticIds[hoverSlot]))};
        }
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        for (const auto& [id, item] : careerItems_) {
            if (!item.equipped) continue;
            auto product = items.GetProduct(id);
            if (!product) continue;
            auto slot = product.GetSlot();
            if (!slot) continue;
            const auto index = slot.GetSlotIndex();
            if (index <= 0 || index == hoverSlot || index >= static_cast<int>(products.size())) continue;
            auto required = product.GetRequiredProduct();
            if (required && required.GetID() != cosmeticIds.front()) continue;
            cosmeticIds[index] = id;
            instances[index] = {0, static_cast<unsigned long long>(id)};
            std::uint32_t hash = 0;
            if (!hoverActive_ && callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) && hash) {
                applyGarageSlot(garage_, index, hash);
            }
        }
        bool usesPaintedItem = false;
        for (const auto& [hash, variant] : paintedItems_) {
            const auto index = variant.slot;
            if (!variant.item.equipped || index < 0 || index == hoverSlot ||
                index >= static_cast<int>(products.size())) continue;
            auto product = items.GetProduct(variant.product);
            if (!product) continue;
            auto required = product.GetRequiredProduct();
            if (required && required.GetID() != cosmeticIds.front()) continue;
            cosmeticIds[index] = variant.product;
            instances[index] = variant.instance;
            usesPaintedItem = true;
            if (!hoverActive_) applyGarageSlot(garage_, index, hash);
        }
        if (!usesPaintedItem && actor == lastPreviewActor_ && cosmeticIds == lastPreviewCosmetics_) return;
        auto display = *original;
        const auto count = static_cast<int>(products.size());
        display.ids = {reinterpret_cast<std::uintptr_t>(cosmeticIds.data()), count, count};
        display.instances = {reinterpret_cast<std::uintptr_t>(instances.data()), count, count};
        applyingPreview_ = true;
        const bool applied = callOn(garage_, "SetPreviewLoadout", display, sizeof(display));
        applyingPreview_ = false;
        if (applied) {
            lastPreviewActor_ = actor;
            lastPreviewCosmetics_ = std::move(cosmeticIds);
        }
        if (!applied && !previewFailureReported_) {
            previewFailureReported_ = true;
            cvarManager->log("Overhaul native garage: preview call layout could not be verified");
        }
    }
    int rowCount() {
        CountParams args{list_, -1};
        return call("GetRowCount", args) ? args.value : -1;
    }
    bool setCount(int count) {
        CountParams args{list_, count};
        return call("SetRowCount", args);
    }
    bool setText(int row, Name column, const std::wstring& value) {
        const auto size = static_cast<int>(value.size()) + 1;
        StringParams args{list_, row, column, 0, {reinterpret_cast<std::uintptr_t>(value.c_str()), size, size}};
        return call("SetStringValue", args);
    }
    bool setInt(Name table, int row, Name column, int value) {
        IntParams args{table, row, column, value};
        return call("SetIntValue", args);
    }
    void restoreCard() {
        const int row = mirrored_;
        mirrored_ = -1;
        if (row < 0 || !caller_ || !store_) return;
        const auto offset = property(classOf(caller_), "PlayerTitles", 16);
        if (!offset) return;
        const auto rows = read<Array>(caller_ + *offset);
        if (!rows || row >= rows->count) return;
        const auto native = definition(rows->data + 88ull * row);
        setText(row, text_, native.text);
        setInt(list_, row, color_, native.color);
        setInt(list_, row, glow_, native.glow);
    }
    void mirrorCard(int equipped) {
        if (profileOpen_ || equipped < 0 || equipped == nativeSelection_) {
            restoreCard();
            return;
        }
        const auto choice = std::find_if(added_.begin(), added_.end(), [&](const auto& row) {
            return row.row == equipped;
        });
        if (choice == added_.end() || nativeSelection_ < 0 || nativeSelection_ >= baseCount_) return;
        if (mirrored_ >= 0 && mirrored_ != nativeSelection_) restoreCard();
        mirrored_ = nativeSelection_;
        setText(mirrored_, text_, choice->label);
        setInt(list_, mirrored_, color_, choice->color);
        setInt(list_, mirrored_, glow_, choice->glow);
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
    static std::string layoutOf(const std::string& contents) {
        std::istringstream rows(contents);
        std::string line, result;
        std::getline(rows, line);
        result = line.substr(0, line.find('\t'));
        while (std::getline(rows, line)) {
            if (!line.starts_with("title\t")) continue;
            const auto selected = line.find('\t', 6);
            if (selected != std::string::npos && selected + 1 < line.size()) line[selected + 1] = '-';
            result += '\n';
            result += line;
        }
        return result;
    }
    static int colorValue(const std::string& value, int fallback) {
        if (value.size() != 6) return fallback;
        int color = 0;
        const auto parsed = std::from_chars(value.data(), value.data() + value.size(), color, 16);
        return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() ? color : fallback;
    }
    std::uintptr_t findFromMenu(std::uintptr_t menu, const char* tableId = "PlayerTitles",
        const char* classId = "GFxData_PlayerTitles_TA") {
        const auto ds = objectProperty(objectProperty(menu, "Shell"), "DataStore");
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
            if (!rows || rows->count != 1) return 0;
            const auto object = read<std::uintptr_t>(rows->data + *bound).value_or(0);
            return objectName(classOf(object)) == classId ? object : 0;
        }
        return 0;
    }
    static std::string titleKey(const std::string& line) {
        if (!line.starts_with("title\t") || std::count(line.begin(),line.end(),'\t') != 6) return {};
        return line.substr(line.rfind('\t') + 1);
    }
    bool stillOwns(const CareerTitle& row) {
        std::istringstream input(session());
        std::string line;
        if (!std::getline(input, line) || !line.starts_with(token_ + '\t')) return false;
        while (std::getline(input,line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (titleKey(line) == row.key) return true;
        }
        return false;
    }
    void syncEquipped(bool force = false) {
        if (!store_ || added_.empty()) return;
        std::istringstream input(session());
        std::string line;
        if (!offline() || !std::getline(input, line) || !line.starts_with(token_ + '\t')) {
            clearRows();
            return;
        }
        int equipped = -1;
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto key = titleKey(line);
            if (key.empty()) continue;
            const auto labelEnd = line.find('\t',6);
            if (line[labelEnd + 1] != '1') continue;
            const auto match = std::find_if(added_.begin(), added_.end(), [&](const auto& title) {
                return title.key == key;
            });
            if (match != added_.end()) { equipped = match->row; break; }
        }
        if (!force && equipped == shown_) return;
        if (rowCount() == baseCount_ + inserted_ &&
            setInt(selector_, 0, selected_, profileOpen_ && equipped >= 0 ? equipped : nativeSelection_)) {
            mirrorCard(equipped);
            if (equipped >= 0 && equipped != shown_) {
                cvarManager->log("Overhaul native titles: applied Hub equipped row " + std::to_string(equipped));
            }
            shown_ = equipped;
        }
    }
    void clearRows() {
        if (store_ && objectName(classOf(store_)) == "GFxDataStore_X" && !added_.empty() &&
            rowCount() == baseCount_ + inserted_) {
            restoreCard();
            setInt(selector_, 0, selected_, nativeSelection_);
            if (inserted_) setCount(baseCount_);
        }
        caller_ = store_ = 0;
        mirrored_ = -1;
        shown_ = -2;
        inserted_ = 0;
        added_.clear();
    }
    void waitForTitles(const char* reason) {
        if (titleWaitReason_ == reason) return;
        titleWaitReason_ = reason;
        cvarManager->log("Overhaul native titles: " + titleWaitReason_);
    }
    void appendTitles(std::uintptr_t caller) {
        if (!testing_ || !offline() || !added_.empty()) return;
        const auto snapshot = session();
        std::istringstream input(snapshot);
        std::string line;
        if (!std::getline(input, line)) return;
        const auto tab = line.find('\t');
        if (tab == std::string::npos || tab == 0 || tab > 80) return;
        token_ = line.substr(0, tab);
        std::vector<CareerTitle> rows;
        while (rows.size() < 512 && std::getline(input,line)) {
            if (!line.starts_with("title\t")) continue;
            const auto end = line.find('\t', 6);
            if (end == std::string::npos || end <= 6 || end > 262) continue;
            auto wide = fromUtf8(line.substr(6, end - 6));
            if (wide.empty()) continue;
            CareerTitle row{};
            row.label = std::move(wide);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            row.key = titleKey(line);
            if (row.key.empty() || row.key.size() > 160) continue;
            if (end + 2 < line.size() && line[end + 2] == '\t') {
                std::istringstream metadata(line.substr(end + 3));
                std::string ink, glow;
                std::getline(metadata, row.nativeId, '\t');
                std::getline(metadata, ink, '\t');
                std::getline(metadata, glow);
                row.color = colorValue(ink, row.color);
                row.glow = colorValue(glow, row.glow);
            }
            rows.push_back(std::move(row));
        }
        if (rows.empty()) return waitForTitles("career snapshot has no titles");
        const auto cls = classOf(caller);
        if (objectName(cls) != "GFxData_PlayerTitles_TA") return;
        titleClass_ = cls;
        const auto array = property(cls, "PlayerTitles", 16);
        const auto selection = property(cls, "SelectedTitle", 4);
        const auto inner = read<std::uintptr_t>(field(cls, "PlayerTitles") + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        if (!array || !selection || objectName(type) != "PlayerTitleData" ||
            read<int>(inner + 0x74) != 88 || property(type, "Id", 8) != 0) return;
        const auto values = read<Array>(caller + *array);
        const auto native = read<int>(caller + *selection);
        if (!values || !native || *native < 0 || *native >= values->count || values->count > 4096)
            return waitForTitles("native title list or selection is not ready");
        const auto title = read<Name>(values->data + 88ull * *native);
        if (!title || title->index < 0) return;
        const std::array bindings{
            std::pair{&list_, "PlayerTitlesPlayerTitles"}, std::pair{&selector_, "PlayerTitles"},
            std::pair{&id_, "Id"}, std::pair{&text_, "Text"}, std::pair{&color_, "Color"},
            std::pair{&glow_, "GlowColor"}, std::pair{&selected_, "SelectedTitle"}
        };
        for (const auto& [binding, label] : bindings) {
            // A valid FName from the first shell stays valid across a map change.
            if (binding->index > 0 && canonicalId(name(*binding)) == canonicalId(label)) continue;
            *binding = findName(label);
            if (binding->index < 0) {
                waitForTitles((std::string("waiting for title column ") + label).c_str());
                return;
            }
        }
        store_ = objectProperty(objectProperty(caller, "Shell"), "DataStore");
        if (objectName(classOf(store_)) != "GFxDataStore_X" || rowCount() != values->count) {
            store_ = 0;
            return waitForTitles("native table does not match the current title list");
        }
        caller_ = caller;
        nativeTitle_ = *title;
        nativeSelection_ = *native;
        baseCount_ = values->count;
        std::map<std::wstring, std::vector<Definition>> catalog;
        std::map<std::string, Definition> catalogById;
        const auto addDefinition = [&](Definition entry) {
            if (entry.id.index < 0 || entry.text.empty()) return;
            catalogById.try_emplace(canonicalId(fullName(entry.id)), entry);
            auto& candidates = catalog[normalize(entry.text)];
            if (std::none_of(candidates.begin(), candidates.end(),
                [&](const auto& candidate) { return same(candidate.id, entry.id); })) {
                candidates.push_back(std::move(entry));
            }
        };
        for (int i = 0; i < baseCount_; ++i) addDefinition(definition(values->data + 88ull * i));
        const auto config = objectProperty(caller, "TitleConfig");
        const auto configClass = classOf(config);
        const auto catalogField = field(configClass, "Titles");
        const auto catalogInner = read<std::uintptr_t>(catalogField + 0xC8).value_or(0);
        const auto entriesOffset = property(configClass, "Titles", 16);
        if (entriesOffset && objectName(configClass) == "TitleConfig_X" &&
            read<std::uintptr_t>(catalogInner + 0xC8) == type && read<int>(catalogInner + 0x74) == 88) {
            const auto entries = read<Array>(config + *entriesOffset);
            if (entries && entries->count > 0 && entries->count <= 16000 && entries->capacity >= entries->count) {
                for (int i = 0; i < entries->count; ++i) {
                    addDefinition(definition(entries->data + 88ull * i));
                }
            }
        }
        exportTournamentTitles(catalogById);
        int reused = 0, builtIn = 0, unresolvedTournaments = 0;
        int synthetic = firstSyntheticId;
        auto end = std::remove_if(rows.begin(), rows.end(), [&](const auto& row) {
            if (!canonicalId(row.nativeId).starts_with("autotour_") ||
                catalogById.contains(canonicalId(row.nativeId))) return false;
            ++unresolvedTournaments;
            return true;
        });
        rows.erase(end, rows.end());
        if (unresolvedTournaments)
            cvarManager->log("Overhaul native titles: " + std::to_string(unresolvedTournaments) +
                " tournament IDs missing from the game's title catalog");
        for (auto& row : rows) {
            const auto label = normalize(row.label);
            const auto match = catalog.find(label);
            const Definition* resolved = match != catalog.end() && match->second.size() == 1
                ? &match->second.front() : nullptr;
            if (!row.nativeId.empty()) {
                if (const auto found = catalogById.find(canonicalId(row.nativeId)); found != catalogById.end()) resolved = &found->second;
            }
            if (resolved) {
                const auto& entry = *resolved;
                row.native = true;
                row.id = entry.id;
                row.color = entry.color;
                row.glow = entry.glow;
                row.label = entry.text;
                row.markup = entry.markup;
                row.icon = entry.icon;
                for (int i = 0; i < baseCount_; ++i) {
                    const auto nativeId = read<Name>(values->data + 88ull * i);
                    if (nativeId && same(*nativeId, row.id)) { row.row = i; ++reused; break; }
                }
                ++builtIn;
            } else {
                row.id = {selector_.index, ++synthetic + 1};
            }
            if (row.row < 0) row.row = baseCount_ + inserted_++;
        }
        const auto total = baseCount_ + inserted_;
        if (inserted_ && (!setCount(total) || rowCount() != total)) {
            store_ = caller_ = 0;
            inserted_ = 0;
            return;
        }
        added_ = std::move(rows);
        const auto markup = findName("MarkupFragment");
        const auto icon = findName("IconTexture");
        for (const auto& entry : added_) {
            if (entry.row < baseCount_) continue;
            const auto id = fullName(entry.id);
            if (id == "?" || !setText(entry.row, id_, std::wstring(id.begin(), id.end())) ||
                !setText(entry.row, text_, entry.native ? entry.label : L"[Career] " + entry.label) ||
                !setInt(list_, entry.row, color_, entry.color) || !setInt(list_, entry.row, glow_, entry.glow)) {
                clearRows();
                return;
            }
            if (markup.index >= 0 && !entry.markup.empty()) setText(entry.row, markup, entry.markup);
            if (icon.index >= 0 && !entry.icon.empty()) setText(entry.row, icon, entry.icon);
        }
        cvarManager->log("Overhaul native titles: " + std::to_string(builtIn) +
            " catalog titles, " + std::to_string(reused) + " existing rows, " +
            std::to_string(added_.size() - builtIn) + " custom rows");
        titleWaitReason_.clear();
        layout_ = layoutOf(snapshot);
        syncEquipped(true);
    }
    void equip(std::uintptr_t caller, Name* title) {
        if (caller != caller_ || !title || added_.empty()) return;
        const auto value = read<Name>(reinterpret_cast<std::uintptr_t>(title));
        if (!value) return;
        const auto choice = std::find_if(added_.begin(), added_.end(), [&](const auto& row) {
            return same(row.id, *value);
        });
        if (choice == added_.end()) return;
        // The native setter only receives the unchanged native title.
        *title = nativeTitle_;
        if (!testing_ || !offline() || !stillOwns(*choice)) return;
        if (sendRequest(token_, "title-key", 0, choice->key)) {
            cvarManager->log("Overhaul native titles: forwarded the selection to the Hub");
        }
    }
    bool sendRequest(const std::string& owner, const char* action, std::size_t index, const std::string& argument = {}) {
        const auto temp = folder_ / "overhaul-session-native-request.tmp";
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
    static std::vector<Receipt> pendingReceipts(const std::string& snapshot) {
        std::istringstream input(snapshot);
        std::string line;
        std::getline(input, line);
        std::vector<Receipt> receipts;
        for (std::size_t index = 0; receipts.size() < 512 && std::getline(input, line); ++index) {
            if (!line.starts_with("receipt\t")) continue;
            if (line.back() == '\r') line.pop_back();
            std::istringstream row(line);
            std::string column;
            for (int i = 0; i < 3; ++i) std::getline(row, column, '\t');
            Receipt receipt{index, 0, 0};
            for (const auto value : {&receipt.number, &receipt.product, &receipt.paint, &receipt.batch}) {
                if (!std::getline(row, column, '\t')) break;
                *value = shopNumber(column);
            }
            if (receipt.number > 0 && receipt.product > 0) receipts.push_back(receipt);
        }
        return receipts;
    }
    static std::optional<Receipt> firstReceipt(const std::string& snapshot) {
        const auto receipts = pendingReceipts(snapshot);
        return receipts.empty() ? std::nullopt : std::optional<Receipt>{receipts.front()};
    }
    static int crateForReceipt(const std::string& snapshot, const Receipt& receipt) {
        const auto suffix = '\t' + std::to_string(receipt.number) + '\t' + std::to_string(receipt.product) + '\t';
        std::istringstream rows(snapshot);
        std::string line;
        while (std::getline(rows, line)) {
            if (!line.starts_with("crate-reveal\t")) continue;
            const auto afterLabel = line.find('\t', 13);
            if (afterLabel == std::string::npos || line.compare(afterLabel + 2, suffix.size(), suffix) != 0) continue;
            int id{};
            const auto end = line.data() + line.size();
            const auto parsed = std::from_chars(line.data() + afterLabel + 2 + suffix.size(), end, id);
            if (parsed.ec == std::errc{} && parsed.ptr == end && id > 0) return id;
        }
        return 0;
    }
    void finishCrateReveal() {
        const auto preview = revealSet_;
        const auto sequence = revealSequenceOwner_;
        revealSet_ = revealSequenceOwner_ = 0;
        revealDeadline_ = 0;
        if (!offline()) return;
        int unused = 0;
        if (objectName(classOf(preview)) == "PremiumGaragePreviewSet_TA")
            callOn(preview, "FinishReveal", unused, 0);
        if (objectName(classOf(sequence)) == "GFxData_MenuSequence_TA")
            callOn(sequence, "PopMenuSequence", revealSequenceName_, sizeof(revealSequenceName_));
        previewStock_ = -1;
    }
    bool putShopPaint(std::span<std::uint8_t> data, std::uintptr_t dataType, int id,
        std::vector<std::uint8_t>& attribute, std::wstring& storage) {
        const auto attributes = property(dataType, "Attributes", sizeof(Array));
        if (!attributes || *attributes < 0 || static_cast<std::size_t>(*attributes) + sizeof(Array) > data.size())
            return false;
        const auto inner = read<std::uintptr_t>(field(dataType, "Attributes") + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto size = read<int>(inner + 0x74).value_or(0);
        const auto key = property(type, "Key", sizeof(Name));
        const auto value = property(type, "Value", sizeof(Array));
        const auto painted = findName("Painted");
        if (objectName(type) != "OnlineProductAttribute" || size <= 0 || size > 256 || !key || !value ||
            *key < 0 || *value < 0 || *key + static_cast<int>(sizeof(Name)) > size ||
            *value + static_cast<int>(sizeof(Array)) > size || painted.index < 0) return false;
        storage = std::to_wstring(id);
        const auto length = static_cast<int>(storage.size()) + 1;
        const Array text{reinterpret_cast<std::uintptr_t>(storage.c_str()), length, length};
        attribute.resize(size);
        std::memcpy(attribute.data() + *key, &painted, sizeof(painted));
        std::memcpy(attribute.data() + *value, &text, sizeof(text));
        const Array list{reinterpret_cast<std::uintptr_t>(attribute.data()), 1, 1};
        std::memcpy(data.data() + *attributes, &list, sizeof(list));
        return true;
    }

    std::uintptr_t transientCrateReward(std::uintptr_t drops, int product, int paint = 0) {
        const auto fn = field(classOf(drops), "CreateTempOnlineProduct");
        if (!fn) return 0;
        const auto input = field(fn, "Data");
        const auto dataType = read<std::uintptr_t>(input + 0xC8).value_or(0);
        const auto dataBytes = read<int>(input + 0x74).value_or(0);
        const auto dataOffset = dataBytes ? property(fn, "Data", dataBytes) : std::nullopt;
        const auto outOffset = property(fn, "ReturnValue", sizeof(std::uintptr_t));
        const auto productOffset = property(dataType, "ProductID", sizeof(product));
        const auto bytes = read<std::uint16_t>(fn + 0x146).value_or(0);
        alignas(std::uintptr_t) std::uint8_t args[256]{};
        if (objectName(dataType) != "OnlineProductData" || !dataOffset || !outOffset || !productOffset ||
            !bytes || bytes > sizeof(args) || *dataOffset + dataBytes > *outOffset ||
            *productOffset + static_cast<int>(sizeof(product)) > dataBytes ||
            *outOffset + sizeof(std::uintptr_t) > bytes) return 0;
        std::memcpy(args + *dataOffset + *productOffset, &product, sizeof(product));
        std::vector<std::uint8_t> attribute;
        std::wstring storage;
        if (paint && !putShopPaint(std::span(args + *dataOffset, dataBytes), dataType, paint, attribute, storage))
            return 0;
        if (!callOn(drops, "CreateTempOnlineProduct", args, bytes)) return 0;
        std::uintptr_t reward = 0;
        std::memcpy(&reward, args + *outOffset, sizeof(reward));
        if (!isKind(reward, "OnlineProduct_TA")) return 0;
        if (!paint) return reward;
        auto attributes = OnlineProductWrapper(reward).GetAttributes();
        if (attributes.IsNull()) return 0;
        for (int i = 0; i < attributes.Count(); ++i) {
            const auto productAttribute = attributes.Get(i);
            if (isKind(productAttribute.memory_address, "ProductAttribute_Painted_TA") &&
                ProductAttribute_PaintedWrapper(productAttribute.memory_address).GetPaintID() == paint) return reward;
        }
        return 0;
    }
    bool startCrateReveal(int crate, int product, int paint) {
        const auto blocked = [this](const char* reason) {
            if (revealBlocked_ != reason) {
                revealBlocked_ = reason;
                cvarManager->log("Overhaul crate: waiting for native reveal (" + revealBlocked_ + ")");
            }
            return false;
        };
        auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu())) return blocked("preview menu");
        const auto preview = premiumPreviewSet();
        if (!preview) return blocked("premium preview set");
        const auto car = objectProperty(preview, "CurrentCar");
        if (!car || !objectProperty(car, "TurntableActor")) return blocked("turntable car");
        const auto drops = findFromMenu(mainMenu_, "ContainerDrops", "GFxData_ContainerDrops_TA");
        const auto set = objectProperty(drops, "ContainerDropsSet");
        if (objectName(classOf(set)) != "OnlineProductStoreSet_TA") return blocked("temporary product store");
        const auto sequence = findFromMenu(mainMenu_, "MenuSequence", "GFxData_MenuSequence_TA");
        struct Sequence { Name name, owner; } setup{findName("PremiumGarage_Reveal"), findName("PreviewListReveal")};
        // The AS-only owner can be absent from the offline name table. The
        // sequence identifier is already registered by the native garage.
        if (setup.owner.index < 0) setup.owner = setup.name;
        if (!sequence || setup.name.index < 0) return blocked("garage camera sequence");
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return blocked("product catalogue");
        auto definition = items.GetProduct(product);
        if (!definition) return blocked("reward definition");
        auto slot = definition.GetSlot();
        if (!slot) return blocked("reward slot");
        struct Lookup { std::uint32_t hash, padding; std::uintptr_t product; };
        std::uintptr_t reward = 0;
        if (const auto hash = rewardHashes_.find({crate, product}); !paint && hash != rewardHashes_.end()) {
            Lookup item{hash->second, 0, 0};
            if (callOn(set, "FindProductFromHash", item, sizeof(item))) reward = item.product;
        }
        if (!reward) reward = transientCrateReward(drops, product, paint);
        if (!reward) return blocked("temporary reward");
        const auto reveal = field(classOf(preview), "DoReveal");
        const auto rewardOffset = property(reveal, "OnlineProduct", sizeof(reward));
        const auto multiple = property(reveal, "bMultiProductDrop", 4);
        const auto bytes = read<std::uint16_t>(reveal + 0x146).value_or(0);
        alignas(std::uintptr_t) unsigned char args[24]{};
        if (!rewardOffset || *rewardOffset != 0 || !multiple || *multiple != sizeof(reward) ||
            bytes < *multiple + 4 || bytes > sizeof(args)) return blocked("reveal signature");
        std::memcpy(args + *rewardOffset, &reward, sizeof(reward));
        int unused = 0;
        if (!callOn(preview, "InitReveal", unused, 0)) return blocked("reveal initialization");
        setCratePreviewHidden(true);
        if (!callOn(preview, "SetupCarReveal", slot.memory_address, sizeof(slot.memory_address)) ||
            !callOn(sequence, "PushMenuSequence", setup, sizeof(setup)) ||
            !callOn(preview, "DoReveal", args, bytes)) {
            callOn(preview, "FinishReveal", unused, 0);
            callOn(sequence, "PopMenuSequence", setup.owner, sizeof(setup.owner));
            if (cratePreviewHidden_) setCratePreviewHidden(false);
            return blocked("native reveal call");
        }
        revealSet_ = preview;
        revealSequenceOwner_ = sequence;
        revealSequenceName_ = setup.owner;
        revealDeadline_ = GetTickCount64() + 8500;
        revealBlocked_.clear();
        cvarManager->log("Overhaul crate: started native premium garage reveal");
        return true;
    }
    bool isReceiptGroup(std::uintptr_t menu) {
        return receiptGroup_ && menu == dropMenu_ && objectProperty(menu, "ActiveGroup") == receiptGroup_;
    }
    std::uintptr_t activeShopReceiptGroup(std::uintptr_t menu) {
        return menu == dropMenu_ ? objectProperty(objectProperty(menu, "ActiveGroup"), "ProxyObject") : 0;
    }
    std::optional<Receipt> currentReceipt(std::uintptr_t menu, const std::string& snapshot) {
        const auto entry = nativeShopReceipts_.find(activeShopReceiptGroup(menu));
        if (entry == nativeShopReceipts_.end()) return firstReceipt(snapshot);
        for (const auto& receipt : pendingReceipts(snapshot)) {
            if (receipt.number == entry->second.receipt.number) return receipt;
        }
        return {};
    }
    static bool receiptCanEquip(const std::string& snapshot, int receipt) {
        return snapshot.find("\nreceipt-equip\t" + std::to_string(receipt) + '\t') != std::string::npos;
    }
    bool careerReceiptHash(std::uintptr_t owner, std::uint32_t hash, int number) {
        if (!number || !hash) return false;
        if (const auto entry = nativeShopReceipts_.find(activeShopReceiptGroup(owner)); entry != nativeShopReceipts_.end())
            return entry->second.receipt.number == number && entry->second.hash == hash;
        return (number == receiptNumber_ && hash == receiptHash_ && isReceiptGroup(owner)) ||
            (number == crateNoticeReceipt_ && nativeCrate_.delivered && owner == nativeCrate_.drops &&
                hash == nativeCrate_.itemHash);
    }
    void equipReceipt(std::uintptr_t owner, void* params) {
        if (!offline() || !params) return;
        const auto snapshot = session();
        const auto receipt = currentReceipt(owner, snapshot);
        const auto hash = read<std::uint32_t>(reinterpret_cast<std::uintptr_t>(params));
        const auto native = field(classOf(owner), "EquipNow");
        if (!receipt || !hash || !careerReceiptHash(owner, *hash, receipt->number) ||
            property(native, "HashID", sizeof(*hash)) != 0) return;
        // Hash zero resolves to no product. The stock EquipProduct exits
        // before writing a profile loadout when there is no product or slot.
        *static_cast<std::uint32_t*>(params) = 0;
        const auto end = snapshot.find('\t');
        if (end == std::string::npos || !receiptCanEquip(snapshot, receipt->number)) return;
        if (!sendRequest(snapshot.substr(0, end), "equip-receipt", receipt->index)) return;
        pendingReceiptEquip_ = receipt->number;
        pendingReceiptEquipUntil_ = GetTickCount64() + 5000;
        cvarManager->log("Overhaul receipt: forwarded Equip Now to the active career preset");
    }
    void acknowledgeReceipt(std::uintptr_t menu, bool all) {
        if (!offline()) return;
        const auto snapshot = session();
        const auto tokenEnd = snapshot.find('\t');
        const auto entry = nativeShopReceipts_.find(activeShopReceiptGroup(menu));
        if (all && menu == dropMenu_ && displayedShopBatch_ &&
            (entry != nativeShopReceipts_.end() || !objectProperty(menu, "ActiveGroup"))) {
            if (tokenEnd != std::string::npos) {
                pendingShopBatchAck_ = std::exchange(displayedShopBatch_,0);
                shopBatchAckOwner_ = snapshot.substr(0,tokenEnd);
                shopBatchAckRetry_ = GetTickCount64() + 800;
                sendRequest(shopBatchAckOwner_, "receipt-batch", pendingShopBatchAck_, "1");
                nativeShopReceipts_.clear();
                lastReceiptAttempt_ = GetTickCount64() + 1600;
            }
            return;
        }
        if (entry != nativeShopReceipts_.end()) {
            const auto group = entry->second.receipt;
            const auto receipt = currentReceipt(menu, snapshot);
            if (tokenEnd != std::string::npos && receipt && (all || receipt->number != pendingReceiptEquip_)) {
                const auto token = snapshot.substr(0, tokenEnd);
                if (group.batch) sendRequest(token, "receipt-batch", all ? group.batch : group.number, all ? "1" : "0");
                else sendRequest(token, "receipt", receipt->index);
            }
            if (all) nativeShopReceipts_.clear();
            else nativeShopReceipts_.erase(entry);
            lastReceiptAttempt_ = GetTickCount64() + 1600;
            return;
        }
        if (!isReceiptGroup(menu)) return;
        const auto receipt = firstReceipt(snapshot);
        if (receipt && receipt->number == pendingReceiptEquip_) {
            receiptGroup_ = 0;
            return;
        }
        if (receipt && receipt->number == receiptNumber_ && tokenEnd != std::string::npos &&
            sendRequest(snapshot.substr(0, tokenEnd), "receipt", receipt->index)) {
            const auto number = receipt->number;
            const std::weak_ptr<int> life = life_;
            gameWrapper->SetTimeout([this, life, number](GameWrapper*) {
                if (!life.expired() && heldCrateReceipt_ == number) releaseCrateReward();
            }, .05f);
            cvarManager->log("Overhaul purchase: acknowledged native popup " + std::to_string(receiptNumber_));
        }
        receiptGroup_ = 0;
        lastReceiptAttempt_ = GetTickCount64() + 1600;
    }
    void releaseCrateReward() {
        heldCrateReceipt_ = heldCrateProduct_ = heldCratePaint_ = 0;
        if (revealSet_) finishCrateReveal();
        else {
            if (nativeCrate_.started && offline()) {
                int unused = 0;
                callOn(nativeCrate_.mtx, "ProductRevealExit", unused, 0);
                const auto sequence = findFromMenu(mainMenu_, "MenuSequence", "GFxData_MenuSequence_TA");
                auto owner = findName("PreviewListReveal");
                if (owner.index >= 0) callOn(sequence, "PopMenuSequence", owner, sizeof(owner));
            }
            nativeCrate_ = {};
        }
    }
    void restoreCratePreviewControls(bool restoreVisibility = true) {
        auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu())) return;
        std::uintptr_t movie = 0;
        const auto screen = topScaleformScreen(stack.memory_address, &movie);
        const auto contents = careerCrateControls(screen, movie);
        const auto preview = gfxObject(contents, L"parent");
        if (restoreVisibility) {
            setCratePreviewHidden(false);
            if (preview) {
                crateOpenFocused_ = false;
                gfxSetBool(gfxObject(contents, L"tileList"), L"focusable", true);
                gfxSetBool(preview, L"visible", true);
                gfxSetInt(preview, L"alpha", 1);
                gfxSetBool(preview, L"mouseChildren", true);
                gfxSetBool(preview, L"tabChildren", true);
            }
        }
        if (!preview) return;
        const wchar_t state[] = L"state", normal[] = L"default";
        struct Setter { Array member, value; std::uint32_t context; };
        Setter value{{reinterpret_cast<std::uintptr_t>(state), 6, 6},
            {reinterpret_cast<std::uintptr_t>(normal), 8, 8}, 0};
        callOn(preview, "SetString", value, offsetof(Setter, context) + 1) ||
            callOn(preview, "SetString", value, offsetof(Setter, context) + sizeof(value.context)) ||
            callOn(preview, "SetString", value, sizeof(value));
    }
    void completeNativeNoticePayload(std::uintptr_t owner, void* params) {
        if (!params || !crateNoticeReceipt_ || owner != nativeCrate_.projectionOwner ||
            owner != nativeCrate_.drops || !nativeCrate_.itemHash) return;
        const auto fn = field(classOf(owner), "GetUnseenContainerDrops");
        const auto offset = property(fn, "ReturnValue", sizeof(Array));
        if (!offset || *offset != 0 || read<std::uint16_t>(fn + 0x146) != sizeof(Array)) return;
        const auto& payload = *static_cast<const Array*>(params);
        const auto hash = payload.count == 1 && payload.capacity >= 1
            ? read<std::uint32_t>(payload.data).value_or(0) : 0;
        nativeCrate_.delivered = hash == nativeCrate_.itemHash;
        crateNoticeDeadline_ = GetTickCount64() + (nativeCrate_.delivered ? 3000 : 500);
        cvarManager->log("Overhaul crate: stock GetUnseenContainerDrops returned " +
            std::to_string(payload.count) + " rows, hash " + std::to_string(hash) +
            ", expected " + std::to_string(nativeCrate_.itemHash));
    }
    void restoreCrateProjection(std::uintptr_t owner) {
        if (!owner || nativeCrate_.projectionOwner != owner) return;
        if (nativeCrate_.originalProductSet) {
            *reinterpret_cast<std::uintptr_t*>(nativeCrate_.productSetAddress) = nativeCrate_.originalProductSet;
            nativeCrate_.originalProductSet = 0;
        }
        *reinterpret_cast<Array*>(nativeCrate_.unseenAddress) = nativeCrate_.originalUnseen;
        nativeCrate_.projectionOwner = 0;
    }
    void projectCrateReward(std::uintptr_t owner, bool forReveal) {
        if (!crateNoticeReceipt_ || !offline() || !owner || nativeCrate_.projectionOwner ||
            (forReveal ? owner != nativeCrate_.mtx : owner != nativeCrate_.drops || !nativeCrate_.finishing)) return;
        const auto originalList = read<Array>(nativeCrate_.unseenAddress);
        if (!originalList || originalList->count != 0 || originalList->capacity < 0 ||
            originalList->capacity > 65536) return;
        if (forReveal || nativeCrate_.painted) {
            const auto originalSet = read<std::uintptr_t>(nativeCrate_.productSetAddress).value_or(0);
            if (!isKind(originalSet, "OnlineProductStoreSet_TA") ||
                !isKind(nativeCrate_.set, "OnlineProductStoreSet_TA")) return;
            updateCrateCar();
            nativeCrate_.originalProductSet = originalSet;
            *reinterpret_cast<std::uintptr_t*>(nativeCrate_.productSetAddress) = nativeCrate_.set;
            if (forReveal) {
                nativeCrate_.started = true;
                crateNoticeDeadline_ = GetTickCount64() + 12000;
                cvarManager->log("Overhaul crate: stock ProductReveal resolved the local reward");
            }
        }
        // ProductReveal needs an online instance for the scene. The notice
        // reader maps offline IDs to base product hashes using the catalogue.
        auto& projected = forReveal ? nativeCrate_.reward : nativeCrate_.noticeProduct;
        if (!forReveal) cvarManager->log("Overhaul crate: stock reveal completion requested the local reward");
        nativeCrate_.originalUnseen = *originalList;
        nativeCrate_.projectionOwner = owner;
        *reinterpret_cast<Array*>(nativeCrate_.unseenAddress) =
            {reinterpret_cast<std::uintptr_t>(&projected), 1, 1};
    }
    bool dispatchNativeCrateUnlock(const Receipt& receipt, int crate) {
        const auto stack = gameWrapper->GetMenuStack();
        if (!stack || !isCratePreviewMenu(stack.GetTopMenu())) return false;
        const auto blocked = [this](const char* reason) {
            if (revealBlocked_ != reason) {
                revealBlocked_ = reason;
                cvarManager->log("Overhaul crate: could not submit stock OnUnlock (" + revealBlocked_ + ")");
            }
            return false;
        };
        const auto hash = containerHashes_.find(crate);
        if (hash == containerHashes_.end() || hash->second != careerPreviewHash_) return blocked("crate identity");
        const auto preview = premiumPreviewSet();
        const auto car = objectProperty(preview, "CurrentCar");
        if (!preview || !car || !objectProperty(car, "TurntableActor")) return blocked("turntable");
        const auto mtx = findFromMenu(mainMenu_, "MTXGarage", "GFxData_MTXGarage_TA");
        const auto unseen = findFromMenu(mainMenu_, "MultiItemDrops", "GFxData_MultiItemDrops_TA");
        const auto binding = findFromMenu(mainMenu_, "ProductsSave", "GFxData_ProductsSave_TA");
        const auto savedProducts = objectProperty(binding, "ProxyObject");
        const auto savedData = objectProperty(objectProperty(localPlayer_, "Profile"), "SaveData");
        const auto list = inheritedProperty<Array>(classOf(savedProducts), "UnseenContainerProducts128");
        const auto setField = inheritedProperty<std::uintptr_t>(classOf(savedData), "OnlineProductSet");
        const auto original = list ? read<Array>(savedProducts + *list) : std::nullopt;
        if (!mtx || !unseen || !isKind(savedProducts, "ProductsSave_TA") || !isKind(savedData, "SaveData_TA")
            || !list || !setField || !original || original->count ||
            !isKind(objectProperty(savedData, "OnlineProductSet"), "OnlineProductStoreSet_TA"))
            return blocked("native reward state");
        const auto drops = findFromMenu(mainMenu_, "ContainerDrops", "GFxData_ContainerDrops_TA");
        const auto set = objectProperty(drops, "ContainerDropsSet");
        if (!isKind(set, "OnlineProductStoreSet_TA")) return blocked("temporary product store");
        const auto reward = transientCrateReward(drops, receipt.product, receipt.paint);
        const auto instanceField = inheritedProperty<ProductInstanceID>(classOf(reward), "InstanceID");
        const auto instance = instanceField ? read<ProductInstanceID>(reward + *instanceField) : std::nullopt;
        std::uint32_t itemHash = 0;
        if (!instance || !callOn(reward, "OnlineProductHash", itemHash, sizeof(itemHash)) || !itemHash)
            return blocked("temporary product identity");
        struct Lookup { std::uint32_t hash, padding; std::uintptr_t product; };
        Lookup lookup{itemHash, 0, 0};
        if (!callOn(set, "FindProductFromHash", lookup, sizeof(lookup)) || !isKind(lookup.product, "OnlineProduct_TA"))
            return blocked("temporary product lookup");
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return blocked("item catalogue");
        auto product = items.GetProduct(receipt.product);
        if (!product) return blocked("reward definition");
        auto slot = product.GetSlot();
        if (!slot) return blocked("reward slot");

        std::uint32_t noticeHash = 0;
        if (receipt.paint) noticeHash = itemHash;
        else if (!callOn(product.memory_address, "GetHashID", noticeHash, sizeof(noticeHash)) || !noticeHash)
            return blocked("reward catalogue hash");

        const auto fn = field(classOf(mtx), "OnUnlock");
        struct Notice { Array hashes, products; };
        if (property(fn, "HashIDs", sizeof(Array)) != 0 || property(fn, "ProductIDs", sizeof(Array)) != sizeof(Array) ||
            read<std::uint16_t>(fn + 0x146) != sizeof(Notice)) return blocked("OnUnlock signature");
        int unused = 0;
        if (!callOn(preview, "InitReveal", unused, 0) ||
            !callOn(preview, "SetupCarReveal", slot.memory_address, sizeof(slot.memory_address))) return blocked("stage setup");
        nativeCrate_ = {};
        nativeCrate_.mtx = mtx;
        nativeCrate_.drops = unseen;
        nativeCrate_.set = set;
        nativeCrate_.preview = preview;
        nativeCrate_.unseenAddress = savedProducts + *list;
        nativeCrate_.productSetAddress = savedData + *setField;
        nativeCrate_.reward = *instance;
        nativeCrate_.painted = receipt.paint != 0;
        nativeCrate_.noticeProduct = receipt.paint ? *instance :
            ProductInstanceID{0, static_cast<unsigned long long>(receipt.product)};
        nativeCrate_.itemHash = noticeHash;
        crateNoticeReceipt_ = receipt.number;
        noticeContainerHash_ = hash->second;
        crateNoticeSeen_ = false;
        crateNoticeDeadline_ = GetTickCount64() + 15000;
        heldCrateReceipt_ = receipt.number;
        heldCrateProduct_ = receipt.product;
        heldCratePaint_ = receipt.paint;
        updateCrateCar();
        Notice args{{reinterpret_cast<std::uintptr_t>(&itemHash), 1, 1},
            {reinterpret_cast<std::uintptr_t>(&heldCrateProduct_), 1, 1}};
        if (!callOn(mtx, "OnUnlock", args, sizeof(args))) {
            nativeCrate_ = {};
            crateNoticeReceipt_ = 0;
            releaseCrateReward();
            callOn(preview, "FinishReveal", unused, 0);
            return blocked("OnUnlock call");
        }
        cvarManager->log("Overhaul crate: submitted the saved reward to stock OnUnlock");
        return true;
    }
    bool pollCareerCrateNotice(const std::string& snapshot, const Receipt& receipt) {
        if (crateNoticeReceipt_ != receipt.number) return false;
        auto stack = gameWrapper->GetMenuStack();
        std::uintptr_t manager = 0;
        const auto screen = stack ? topScaleformScreen(stack.memory_address, nullptr, &manager) : 0;
        const auto data = gfxObject(screen, L"data");
        const auto container = gfxInt(data, L"containerHashId").value_or(0);
        const ScaleformValue request[]{ScaleformValue::text(L"UnlockMenu")};
        bool nativeNoticeOpen = false;
        gfxInvoke(manager, L"isScreenOpen", request, 1, &nativeNoticeOpen);
        if ((std::bit_cast<std::uint32_t>(container) == noticeContainerHash_ && gfxBool(data, L"bReveal")) ||
            (nativeCrate_.delivered && nativeNoticeOpen)) {
            if (!crateNoticeSeen_)
                cvarManager->log("Overhaul crate: native ScreenManager presented the reward");
            crateNoticeSeen_ = true;
            return true;
        }
        const auto top = stack ? stack.GetTopMenu() : "";
        const bool returned = isCratePreviewMenu(top) || top == "PremiumInventoryMenuMovie" ||
            top == "PremiumInventoryMenu" || top == "RootMenuMovie";
        if (crateNoticeSeen_ && !nativeNoticeOpen && returned) {
            const auto tokenEnd = snapshot.find('\t');
            if (tokenEnd == std::string::npos ||
                !sendRequest(snapshot.substr(0, tokenEnd), "receipt", receipt.index)) return true;
            crateNoticeReceipt_ = 0;
            crateNoticeSeen_ = false;
            nativeCrate_ = {};
            releaseCrateReward();
            restoreCratePreviewControls();
            lastReceiptAttempt_ = GetTickCount64() + 1600;
            return true;
        }
        if (crateNoticeSeen_ || GetTickCount64() < crateNoticeDeadline_) return true;
        crateNoticeReceipt_ = 0;
        if (nativeCrate_.started) revealReceipt_ = receipt.number;
        else {
            int unused = 0;
            if (isKind(nativeCrate_.preview, "PremiumGaragePreviewSet_TA"))
                callOn(nativeCrate_.preview, "FinishReveal", unused, 0);
            nativeCrate_ = {};
        }
        cvarManager->log("Overhaul crate: stock sequence did not present a container notice; presenting the standard receipt");
        return false;
    }
    auto findPaintedItem(int product, int paint) -> decltype(paintedItems_)::iterator {
        if (!paint) return paintedItems_.end();
        return std::find_if(paintedItems_.begin(), paintedItems_.end(), [&](const auto& entry) {
            return entry.second.paint == paint && entry.second.product == product;
        });
    }
    bool setPaintedDrop(std::uintptr_t group, const PaintedItem& item, std::uint32_t hash) {
        const auto cls = classOf(group);
        const auto products = inheritedProperty<Array>(cls, "Products");
        const auto inner = read<std::uintptr_t>(field(cls, "Products") + 0xC8).value_or(0);
        const auto type = read<std::uintptr_t>(inner + 0xC8).value_or(0);
        const auto size = read<int>(inner + 0x74).value_or(0);
        const auto id = property(type, "DropID", sizeof(item.instance));
        const auto groupId = property(type, "GroupId", sizeof(hash));
        const auto values = products ? read<Array>(group + *products) : std::nullopt;
        if (objectName(type) != "ProductDrop" || !id || !groupId || !values || !values->data ||
            values->count != 1 || *id < 0 || *groupId < 0 || size > 256 ||
            *id + static_cast<int>(sizeof(item.instance)) > size || *groupId + static_cast<int>(sizeof(hash)) > size)
            return false;
        std::array<std::uint8_t, 256> storage{};
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(values->data), storage.data(), size, nullptr))
            return false;
        std::memcpy(storage.data() + *id, &item.instance, sizeof(item.instance));
        std::memcpy(storage.data() + *groupId, &hash, sizeof(hash));
        return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(values->data), storage.data(), size, nullptr);
    }

    void queueShopReceipts(const std::string& snapshot, const Receipt& first, int pendingOffset) {
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        const auto knownGroups = [&]() {
            auto groups = readArray<std::uintptr_t>(dropMenu_ + pendingOffset);
            if (const auto active = activeShopReceiptGroup(dropMenu_)) groups.push_back(active);
            return groups;
        };
        for (const auto& receipt : pendingReceipts(snapshot)) {
            if (receipt.number != first.number && (!first.batch || receipt.batch != first.batch)) break;
            auto product = items.GetProduct(receipt.product);
            if (!product) break;
            std::uint32_t hash = 0;
            if (!callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) || !hash) break;
            const auto painted = findPaintedItem(receipt.product, receipt.paint);
            if (receipt.paint && painted == paintedItems_.end()) break;
            const auto before = knownGroups();
            struct DropParams { std::uintptr_t product; std::uint64_t timestamp; };
            DropParams args{product.memory_address, 0};
            queuingReceiptProduct_ = product.memory_address;
            queuingReceiptNumber_ = receipt.number;
            const bool added = callOn(dropMenu_, "AddOfflineProductToGroup", args, sizeof(args));
            queuingReceiptProduct_ = 0;
            queuingReceiptNumber_ = 0;
            if (!added) break;
            const auto after = knownGroups();
            const auto group = std::find_if(after.begin(), after.end(), [&](std::uintptr_t value) {
                return std::find(before.begin(), before.end(), value) == before.end();
            });
            if (group == after.end()) break;
            if (painted != paintedItems_.end()) {
                if (setPaintedDrop(*group, painted->second, painted->first)) hash = painted->first;
                else cvarManager->log("Overhaul purchase: native paint receipt layout could not be verified");
            }
            nativeShopReceipts_.emplace(*group, NativeShopReceipt{receipt, hash});
        }
        cvarManager->log("Overhaul purchase: queued " + std::to_string(nativeShopReceipts_.size()) + " native shop receipts");
    }
    void showPurchaseReceipt() {
        if (!offline() || !mainMenu_ || profileOpen_ || garageMenuOpen_) return;
        const auto snapshot = session();
        if (pendingShopBatchAck_) {
            const auto receipts = pendingReceipts(snapshot);
            if (!snapshot.empty() && (!snapshot.starts_with(shopBatchAckOwner_ + '\t') ||
                std::ranges::none_of(receipts,[this](const Receipt& entry) { return entry.batch == pendingShopBatchAck_; }))) {
                pendingShopBatchAck_ = 0;
                shopBatchAckOwner_.clear();
            } else if (snapshot.empty()) {
                return;
            } else {
                const auto now = GetTickCount64();
                if (now >= shopBatchAckRetry_) {
                    sendRequest(shopBatchAckOwner_, "receipt-batch", pendingShopBatchAck_, "1");
                    shopBatchAckRetry_ = now + 800;
                }
                return;
            }
        }
        if (GetTickCount64() < lastReceiptAttempt_) return;
        const auto receipt = firstReceipt(snapshot);
        if (pendingReceiptEquip_) {
            if (!receipt || receipt->number != pendingReceiptEquip_) {
                if (crateNoticeReceipt_ == pendingReceiptEquip_) {
                    crateNoticeReceipt_ = 0;
                    crateNoticeSeen_ = false;
                    nativeCrate_ = {};
                }
                if (heldCrateReceipt_ == pendingReceiptEquip_) releaseCrateReward();
                pendingReceiptEquip_ = 0;
                previewPending_ = true;
                crateCar_ = 0;
                updateCareerCrateButton(snapshot);
            } else if (GetTickCount64() < pendingReceiptEquipUntil_) {
                return;
            } else {
                pendingReceiptEquip_ = 0;
                lastReceiptAttempt_ = 0;
            }
        }
        if (!receipt) {
            if (heldCrateReceipt_) releaseCrateReward();
            return;
        }
        const int crate = crateForReceipt(snapshot, *receipt);
        if (revealSet_ && revealDeadline_) {
            if (GetTickCount64() < revealDeadline_) return;
            revealDeadline_ = 0;
            if (crate && revealReceipt_ == receipt->number) {
                heldCrateReceipt_ = receipt->number;
                heldCrateProduct_ = receipt->product;
                heldCratePaint_ = receipt->paint;
                updateCrateCar();
            } else {
                finishCrateReveal();
            }
        }
        if (!crateNoticeReceipt_ && heldCrateReceipt_ == receipt->number && !receiptGroup_) updateCrateCar();
        if (crate && pollCareerCrateNotice(snapshot, *receipt)) return;
        if (crate && revealReceipt_ != receipt->number) {
            if (crateNoticeAttempted_ != receipt->number) {
                crateNoticeAttempted_ = receipt->number;
                if (dispatchNativeCrateUnlock(*receipt, crate)) return;
            }
            if (!revealReadyDeadline_) revealReadyDeadline_ = GetTickCount64() + 1200;
            if (startCrateReveal(crate, receipt->product, receipt->paint)) {
                revealReceipt_ = receipt->number;
                revealReadyDeadline_ = 0;
                return;
            }
            if (GetTickCount64() < revealReadyDeadline_) return;
            revealReceipt_ = receipt->number;
            revealReadyDeadline_ = 0;
            cvarManager->log("Overhaul crate: native scene unavailable; presenting the saved receipt (" + revealBlocked_ + ")");
            revealBlocked_.clear();
        }
        if (!dropMenu_ || objectName(classOf(dropMenu_)) != "GFxData_MultiItemDrops_TA") {
            dropMenu_ = findFromMenu(mainMenu_, "MultiItemDrops", "GFxData_MultiItemDrops_TA");
        }
        if (!dropMenu_ || objectProperty(dropMenu_, "ActiveGroup")) return;
        const auto pending = property(classOf(dropMenu_), "PendingGroups", 16);
        const auto groups = pending ? read<Array>(dropMenu_ + *pending) : std::nullopt;
        if (!groups || groups->count != 0) return;
        if (!crate && (receipt->batch || receipt->paint)) {
            nativeShopReceipts_.clear();
            displayedShopBatch_ = receipt->batch;
            lastReceiptAttempt_ = GetTickCount64() + 5000;
            queueShopReceipts(snapshot, *receipt, *pending);
            return;
        }
        auto items = gameWrapper->GetItemsWrapper();
        if (!items) return;
        auto product = items.GetProduct(receipt->product);
        if (!product) return;
        const auto painted = findPaintedItem(receipt->product, receipt->paint);
        if (receipt->paint && painted == paintedItems_.end()) return;
        std::uint32_t hash = 0;
        if (!callOn(product.memory_address, "GetHashID", hash, sizeof(hash)) || !hash) return;
        struct DropParams { std::uintptr_t product; std::uint64_t timestamp; };
        DropParams args{product.memory_address, 0};
        lastReceiptAttempt_ = GetTickCount64() + 5000;
        if (crate) {
            setCratePreviewHidden(true);
            // PreviewListMenu disables the shell's item-drop callbacks in
            // ITEM_RECEIVED. Return its state to default before adding the
            // standard group, while leaving its UI hidden until dismissal.
            restoreCratePreviewControls(false);
        }
        queuingReceiptProduct_ = product.memory_address;
        const bool added = callOn(dropMenu_, "AddOfflineProductToGroup", args, sizeof(args));
        queuingReceiptProduct_ = 0;
        if (added) {
            receiptGroup_ = objectProperty(dropMenu_, "ActiveGroup");
            if (receiptGroup_) {
                if (painted != paintedItems_.end() &&
                    setPaintedDrop(activeShopReceiptGroup(dropMenu_), painted->second, painted->first)) hash = painted->first;
                receiptHash_ = hash;
                receiptNumber_ = receipt->number;
                if (crate && cratePreviewHidden_) {
                    heldCrateReceipt_ = receipt->number;
                    heldCrateProduct_ = receipt->product;
                    heldCratePaint_ = receipt->paint;
                }
                cvarManager->log("Overhaul purchase: queued native receipt for " + std::to_string(receipt->product));
            }
        }
        if (crate && !receiptGroup_ && cratePreviewHidden_) restoreCratePreviewControls();
    }

    bool active() {
        return GetTickCount64() < deadline_ && !gameWrapper->IsInOnlineGame()
            && !gameWrapper->GetGameEventAsServer();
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
    void inspect(std::uintptr_t caller, const Name* title) {
        if (!active() || reported_) return;
        const auto cls = read<std::uintptr_t>(caller + 0x50).value_or(0);
        if (objectName(cls) != "GFxData_PlayerTitles_TA") return;
        const auto selected = property(cls, "SelectedTitle", 4);
        const auto array = property(cls, "PlayerTitles", 16);
        const auto titles = field(cls, "PlayerTitles");
        const auto inner = titles ? read<std::uintptr_t>(titles + 0xC8).value_or(0) : 0;
        const auto type = inner ? read<std::uintptr_t>(inner + 0xC8).value_or(0) : 0;
        const auto stride = read<int>(inner + 0x74);
        if (!selected || !array || objectName(type) != "PlayerTitleData" ||
            !stride || *stride < 32 || *stride > 512) {
            cvarManager->log("Overhaul native title layout: reflected layout mismatch");
            reported_ = true;
            return;
        }
        const auto id = property(type, "Id", 8);
        const auto text = property(type, "Text", 16);
        const auto rows = read<Array>(caller + *array);
        const auto index = read<int>(caller + *selected);
        if (!id || !text || *id + 8 > *stride || *text + 16 > *stride ||
            !rows || rows->count <= 0 || rows->capacity < rows->count || rows->capacity > 8192 ||
            !index || *index < 0 || *index >= rows->count) return;
        const auto current = read<Name>(rows->data + (*index * *stride) + *id);
        const auto incoming = read<Name>(reinterpret_cast<std::uintptr_t>(title));
        if (!current || (incoming && (current->index != incoming->index || current->number != incoming->number))) return;
        reported_ = true;
        cvarManager->log("Overhaul native title layout: array=" + std::to_string(*array) +
            " selected=" + std::to_string(*selected) + " stride=" + std::to_string(*stride) +
            " id=" + std::to_string(*id) + " text=" + std::to_string(*text) +
            " rows=" + std::to_string(rows->count) + " capacity=" + std::to_string(rows->capacity) +
            " selection=" + name(*current));
    }
    void onLoad() override {
        folder_ = gameWrapper->GetDataFolder() / "rlcareermode";
        for (const auto* key : {"rlc_native_shop_entry", "rlc_native_switch_entry"})
            cvarManager->registerCvar(key, "0", "Native career menu control state", false, false, 0, false, 0, false);
        life_ = std::make_shared<int>(0);
        crateInputKeys_ = {gameWrapper->GetFNameIndexByString("XboxTypeS_DPad_Down"),
            gameWrapper->GetFNameIndexByString("XboxTypeS_DPad_Up"),
            gameWrapper->GetFNameIndexByString("XboxTypeS_A")};
        const std::weak_ptr<int> life = life_;
        gameWrapper->RegisterDrawable([this, life](CanvasWrapper canvas) {
            if (life.expired() || !testing_) return;
            drawShop(canvas);
            readShopPurchaseMouse();
            updateCareerCrateController();
            const auto now = GetTickCount64();
            if (now < nextPoll_) return;
            nextPoll_ = now + 400;
            const auto snapshot = session();
            if (snapshot.empty() || !offline()) clearZenPortrait();
            syncZenNotice(snapshot);
            syncZenFriendProjection(snapshot);
            syncNativeCareerEntries(snapshot);
            if (!shopToken_.empty()) {
                updateShop(snapshot);
                syncShopBalance();
                hideNativeShopCredits();
                syncShopPurchaseButton();
                syncNativeCreditButtons();
            }
            if (!offline() || snapshot.empty()) {
                if (menuShell_) {
                    clearRows();
                    clearItems();
                    menuShell_ = lastCaller_ = garage_ = previewActor_ = refreshedTitleCaller_ = 0;
                    mainMenu_ = products_ = localPlayer_ = 0;
                    careerPreviewHash_ = 0;
                    crateProbeObserveUntil_ = 0;
                    careerButtonReady_ = careerButtonMissing_ = false;
                    crateRequestUntil_ = 0;
                }
                if (!snapshot.empty() && !gameWrapper->IsInOnlineGame() &&
                    (gameWrapper->IsInFreeplay() || gameWrapper->IsInCustomTraining())) {
                    syncTrainingTitle(snapshot);
                }
                return;
            }
            if (directPreviewDeadline_ && now >= directPreviewDeadline_) {
                directPreviewDeadline_ = 0;
                const auto stack = gameWrapper->GetMenuStack();
                const auto top = stack ? stack.GetTopMenu() : "";
                if (crateProbeHash_ && (top == "PremiumInventoryMenuMovie" || top == "PremiumInventoryMenu")) {
                    careerPreviewHash_ = 0;
                    rebuildMainMenuForCrate();
                } else if (crateProbeHash_) finishCratePreview(0);
            }
            if (crateProbeHash_ && now >= crateProbeDeadline_) {
                const auto stack = gameWrapper->GetMenuStack();
                finishCratePreview(findFromMenu(stack ? stack.memory_address : 0, "LocalPlayer", "GFxData_LocalPlayer_TA"));
                cvarManager->log("Overhaul preview probe: timed out waiting for the native return event");
            }
            rebindMenu();
            if (!casesExported_ && now >= nextCaseExport_) {
                nextCaseExport_ = now + 10000;
                exportCases();
            }
            const auto nextCases = availableCases(snapshot);
            if (nextCases != availableCases_) {
                availableCases_ = nextCases;
                productsDirty_ = true;
            }
            if (localPlayer_ || itemCache_) {
                refreshItems();
                if (productsDirty_ && objectName(classOf(products_)) == "GFxData_Products_TA") {
                    productsDirty_ = false;
                    int noArgs = 0;
                    callOn(products_, "OnProductsRefreshed", noArgs, 0);
                }
                updateGaragePreview();
            }
            clearLegacyItemOverride();
            updateCareerCrateButton(snapshot);
            showPurchaseReceipt();
            if (!lastCaller_ && mainMenu_) lastCaller_ = findFromMenu(mainMenu_);
            if (!lastCaller_) return;
            if (added_.empty() && refreshedTitleCaller_ != lastCaller_
                && objectName(classOf(lastCaller_)) == "GFxData_PlayerTitles_TA") {
                const auto shell = objectProperty(lastCaller_, "Shell");
                const auto player = objectProperty(shell, "Player");
                if (objectProperty(player, "Actor")) {
                    refreshedTitleCaller_ = lastCaller_;
                    int noArgs = 0;
                    if (callOn(lastCaller_, "UpdatePlayerTitles", noArgs, 0)) {
                        cvarManager->log("Overhaul native titles: refreshed titles for the current menu");
                    }
                }
            }
            if (!added_.empty() && (layoutOf(snapshot) != layout_ || rowCount() != baseCount_ + inserted_)) clearRows();
            if (added_.empty()) appendTitles(lastCaller_);
            else syncEquipped();
        });
        gameWrapper->HookEventWithCaller<ActorWrapper>(filterEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                const auto filter = read<std::uint8_t>(reinterpret_cast<std::uintptr_t>(params));
                if (filter && (*filter == 2 || *filter == 3)) refreshItems(caller.memory_address);
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(filterEvent,
            [this](ActorWrapper caller, void* params, std::string) { appendGarageProducts(caller.memory_address, params); });
        gameWrapper->HookEventWithCaller<ActorWrapper>(garageSlotEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                garage_ = caller.memory_address;
                garageSlot_ = read<int>(reinterpret_cast<std::uintptr_t>(params)).value_or(-1);
                refreshItems(garage_);
                hoverActive_ = false;
                previewPending_ = true;
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(hoverEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                if (caller.memory_address != garage_ || applyingPreview_ || !offline()) return;
                hoveredGarageSlot_ = read<int>(reinterpret_cast<std::uintptr_t>(params)).value_or(-1);
                hoverActive_ = hoveredGarageSlot_ >= 0;
                lastPreviewActor_ = 0;
                previewPending_ = true;
                updateGaragePreview();
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(clearHoverEvent,
            [this](ActorWrapper caller, void*, std::string) {
                if (caller.memory_address != garage_ || applyingPreview_ || !hoverActive_) return;
                hoverActive_ = false;
                previewPending_ = true;
                updateGaragePreview();
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(garageRemoveEvent,
            [this](ActorWrapper caller, void*, std::string) {
                if (garage_ == caller.memory_address) {
                    garage_ = 0;
                    garageSlot_ = -1;
                }
                clearItems();
                localPlayer_ = 0;
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(productLoadedEvent,
            [this](ActorWrapper caller, void* params, std::string) { exposeCaseProduct(caller.memory_address, params); });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(productDataEvent,
            [this](ActorWrapper caller, void*, std::string) { captureProduct(caller.memory_address); });
        gameWrapper->HookEventWithCaller<ActorWrapper>(favoriteEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                if (!params || !offline()) return;
                const auto address = reinterpret_cast<std::uintptr_t>(params);
                const auto hash = read<std::uint32_t>(address);
                const auto flag = read<std::uint32_t>(address + 4);
                if (!hash || !flag) return;
                refreshItems(caller.memory_address);
                const auto snapshot = session();
                const auto items = purchasedItems(snapshot);
                const auto variant = paintedItems_.find(*hash);
                const auto product = variant != paintedItems_.end() ? std::nullopt : resolveCareerProduct(*hash);
                const auto item = product ? items.find(product->first) : items.end();
                const auto row = variant != paintedItems_.end() ? &variant->second.item :
                    item != items.end() ? &item->second : nullptr;
                const auto tokenEnd = snapshot.find('\t');
                if (!row || tokenEnd == std::string::npos) return;
                const auto save = objectProperty(caller.memory_address, "FavoriteSave");
                const auto offset = inheritedProperty<Array>(classOf(save), "HashIDs");
                if (!offset) return;
                const auto native = readArray<std::uint32_t>(save + *offset);
                *reinterpret_cast<std::uint32_t*>(address + 4) =
                    std::find(native.begin(), native.end(), *hash) != native.end() ? 1u : 0u;
                sendRequest(snapshot.substr(0, tokenEnd), "favorite", row->index, (*flag & 1) ? "1" : "0");
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(productRemoveEvent,
            [this](ActorWrapper caller, void*, std::string) {
                if (products_ == caller.memory_address) products_ = 0;
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(garageEquipEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                chooseItem(caller.memory_address, static_cast<EquipParams*>(params));
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(equipEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                equip(caller.memory_address, static_cast<Name*>(params));
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(equipEvent,
            [this](ActorWrapper caller, void*, std::string) {
                if (caller.memory_address == caller_) syncEquipped(true);
            });
        for (const auto event : {refreshEvent, removeEvent}) {
            gameWrapper->HookEventWithCaller<ActorWrapper>(event, [this](ActorWrapper caller, void*, std::string eventName) {
                if (caller.memory_address == caller_) clearRows();
                if (eventName == removeEvent && caller.memory_address == lastCaller_) lastCaller_ = 0;
            });
        }
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(menuEvent,
            [this](ActorWrapper menu, void* params, std::string) {
                mainMenu_ = menu.memory_address;
                const auto address = reinterpret_cast<std::uintptr_t>(params);
                const auto top = read<Name>(address + 8);
                const auto prior = read<Name>(address);
                if (top) {
                    if (offline() && (!prior || !same(*prior, *top))) {
                        lastPreviewActor_ = 0;
                        hoverActive_ = false;
                        previewPending_ = true;
                    }
                    auto label = name(*top);
                    if (!isCratePreviewMenu(label) && !crateNoticeReceipt_ && !heldCrateReceipt_ &&
                        GetTickCount64() >= crateProbeObserveUntil_) {
                        careerPreviewHash_ = 0;
                        crateUiView_ = 0;
                        cratePreviewHidden_ = false;
                        careerButtonReady_ = careerButtonMissing_ = false;
                        crateRequestUntil_ = 0;
                    }
                    if (GetTickCount64() < crateProbeObserveUntil_ && isCratePreviewMenu(label)) {
                        crateProbeObserveUntil_ = 0;
                        if (directPreviewDeadline_) {
                            directPreviewDeadline_ = 0;
                            finishCratePreview(0);
                        }
                        cvarManager->log("Overhaul preview probe: native preview screen entered (" + label + ")");
                    }
                    std::transform(label.begin(), label.end(), label.begin(), [](unsigned char c) {
                        return static_cast<char>(std::tolower(c));
                    });
                    profileOpen_ = label.find("profile") != std::string::npos || label.find("tag") != std::string::npos;
                    garageMenuOpen_ = label.find("garage") != std::string::npos || label.find("custom") != std::string::npos;
                    const bool inGarage = garageMenuOpen_ ||
                        label.find("inventory") != std::string::npos;
                    if (!inGarage) {
                        garageSlot_ = -1;
                        hoverActive_ = false;
                    }
                }
                if (!offline() || session().empty()) return;
                if (const auto titles = findFromMenu(menu.memory_address)) lastCaller_ = titles;
                if (added_.empty() && lastCaller_) appendTitles(lastCaller_);
                else syncEquipped(true);
            });
        for (const auto event : {enteredMenuEvent, mainShellEvent}) {
            gameWrapper->HookEventWithCallerPost<ActorWrapper>(event, [this](ActorWrapper menu, void*, std::string) {
                mainMenu_ = menu.memory_address;
                if (const auto titles = findFromMenu(mainMenu_)) lastCaller_ = titles;
            });
        }
        gameWrapper->HookEventWithCaller<ActorWrapper>(mainRemoveEvent,
            [this](ActorWrapper menu, void*, std::string) {
                if (mainMenu_ == menu.memory_address) {
                    mainMenu_ = 0;
                    previewActor_ = 0;
                    dropMenu_ = 0;
                    receiptGroup_ = 0;
                    nativeShopReceipts_.clear();
                    displayedShopBatch_ = 0;
                }
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(createRowEvent,
            [this](ActorWrapper store, void* params, std::string) {
                if (!params) return;
                const auto fn = field(classOf(store.memory_address), "CreateObject");
                const auto result = property(fn, "ReturnValue", 8);
                if (!result || *result != 16) return;
                const auto row = read<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(params) + *result).value_or(0);
                const auto name = objectName(classOf(row));
                if (name == "GFxData_PlayerTitles_TA") {
                    if (lastCaller_ != row) refreshedTitleCaller_ = 0;
                    lastCaller_ = row;
                }
                if (name == "GFxData_MultiItemDrops_TA") dropMenu_ = row;
            });
        for (const auto event : {dropSeenEvent, allDropsSeenEvent}) {
            gameWrapper->HookEventWithCaller<ActorWrapper>(event,
                [this, event](ActorWrapper caller, void*, std::string) {
                    acknowledgeReceipt(caller.memory_address, event == allDropsSeenEvent);
                });
        }
        gameWrapper->HookEventWithCaller<ActorWrapper>(crateFinishedEvent,
            [this](ActorWrapper caller, void*, std::string) {
                if (nativeCrate_.started && nativeCrate_.preview == caller.memory_address)
                    nativeCrate_.finishing = true;
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(crateFinishedEvent,
            [this](ActorWrapper caller, void*, std::string) {
                if (nativeCrate_.preview == caller.memory_address) {
                    nativeCrate_.finishing = false;
                    if (nativeCrate_.started && heldCrateReceipt_) {
                        setCratePreviewHidden(true);
                        crateNoticeDeadline_ = GetTickCount64() + 350;
                        lastReceiptAttempt_ = 0;
                    }
                }
                if (caller.memory_address == revealSet_) revealDeadline_ = GetTickCount64();
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(dropEquipEvent,
            [this](ActorWrapper caller, void* params, std::string) { equipReceipt(caller.memory_address, params); });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(dropCanEquipEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                if (!params || !offline()) return;
                const auto snapshot = session();
                const auto receipt = currentReceipt(caller.memory_address, snapshot);
                const auto hash = read<std::uint32_t>(reinterpret_cast<std::uintptr_t>(params));
                if (!receipt || !hash || !careerReceiptHash(caller.memory_address, *hash, receipt->number)) return;
                const auto offset = property(field(classOf(caller.memory_address), "CanEquipNow"), "ReturnValue", 4);
                if (offset && *offset == 4) *(static_cast<std::uint32_t*>(params) + 1) =
                    receiptCanEquip(snapshot, receipt->number) ? 1 : 0;
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(dropCanEquipProductEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                if (!queuingReceiptProduct_ || caller.memory_address != dropMenu_ || !params ||
                    read<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(params)) != queuingReceiptProduct_) return;
                const auto snapshot = session();
                const auto receipt = firstReceipt(snapshot);
                const int number = queuingReceiptNumber_ ? queuingReceiptNumber_ : receipt ? receipt->number : 0;
                const auto fn = field(classOf(caller.memory_address), "CanEquipNowByProduct");
                const auto offset = property(fn, "ReturnValue", 4);
                if (offset && *offset == 8) *(static_cast<std::uint32_t*>(params) + 2) =
                    receiptCanEquip(snapshot, number) ? 1 : 0;
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(shellEvent,
            [this](ActorWrapper caller, void*, std::string) { lastCaller_ = caller.memory_address; });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(selectedEvent,
            [this](ActorWrapper caller, void* params, std::string) {
                lastCaller_ = caller.memory_address;
                inspect(caller.memory_address, static_cast<const Name*>(params));
                if (caller.memory_address == caller_ && params && offline()) {
                    if (const auto title = read<Name>(reinterpret_cast<std::uintptr_t>(params))) {
                        nativeTitle_ = *title;
                        const auto offset = property(classOf(caller_), "SelectedTitle", 4);
                        if (offset) nativeSelection_ = read<int>(caller_ + *offset).value_or(nativeSelection_);
                    }
                    syncEquipped(true);
                } else {
                    appendTitles(caller.memory_address);
                }
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(refreshEvent,
            [this](ActorWrapper caller, void*, std::string) {
                lastCaller_ = caller.memory_address;
                inspect(caller.memory_address, nullptr);
                appendTitles(caller.memory_address);
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(tableEvent,
            [this](ActorWrapper, void* params, std::string) {
                if (mutations_ >= 25 || !active() || !params) return;
                const auto address = reinterpret_cast<std::uintptr_t>(params);
                const auto table = read<Name>(address);
                if (!table) return;
                const auto label = name(*table);
                if (label != "PlayerTitles" && label != "PlayerTitlesPlayerTitles") return;
                const auto row = read<int>(address + 8);
                const auto column = read<Name>(address + 12);
                if (!row || !column) return;
                ++mutations_;
                cvarManager->log("Overhaul native title binding: " + label + " row=" +
                    std::to_string(*row) + " column=" + name(*column));
            });
        for (const auto event : {crateSetEntered, crateBaseLoadout}) {
            gameWrapper->HookEventWithCallerPost<ActorWrapper>(event,
                [this, life](ActorWrapper caller, void*, std::string) {
                    if (life.expired() || !offline() || !isKind(caller.memory_address, "PremiumGaragePreviewSet_TA")) return;
                    observedPremiumSet_ = caller.memory_address;
                    observedPremiumWorld_ = crateWorld();
                });
        }
        for (const auto event : {nativeCrateRevealEvent, unseenCrateEvent}) {
            gameWrapper->HookEventWithCaller<ActorWrapper>(event,
                [this, life](ActorWrapper caller, void*, std::string name) {
                    if (!life.expired()) projectCrateReward(caller.memory_address, name == nativeCrateRevealEvent);
                });
            gameWrapper->HookEventWithCallerPost<ActorWrapper>(event,
                [this, life](ActorWrapper caller, void* params, std::string name) {
                    if (life.expired()) return;
                    if (name == unseenCrateEvent) completeNativeNoticePayload(caller.memory_address, params);
                    restoreCrateProjection(caller.memory_address);
                });
        }
        gameWrapper->HookEventWithCaller<ActorWrapper>(crateContentsEvent,
            [this, life](ActorWrapper caller, void* params, std::string) {
                if (!life.expired()) supplyCareerCrateContents(caller.memory_address, params);
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(crateContentsEvent,
            [this, life](ActorWrapper, void* params, std::string) {
                if (!life.expired() && crateContentsCall_ == reinterpret_cast<std::uintptr_t>(params))
                    restoreCareerCrateContents();
            });
        for (const auto* event : {acceptFriendNoticeEvent, rejectFriendNoticeEvent, acceptFriendRowEvent, rejectFriendRowEvent}) {
            gameWrapper->HookEventWithCaller<ActorWrapper>(event,
                [this](ActorWrapper caller, void* params, const std::string& invoked) {
                    if (!zenNotification_ || !offline()) return;
                    const auto snapshot = session();
                    const auto request = zenRequestRow(snapshot);
                    if (!request || !snapshot.starts_with(zenNoticeOwner_ + '\t') ||
                        zenNoticeKey_ != zenNoticeOwner_ + ':' + std::to_string(request->revision)) return;
                    const bool row = invoked == acceptFriendRowEvent || invoked == rejectFriendRowEvent;
                    const bool ours = row ? objectProperty(caller.memory_address, "ProxyObject") == zenNotification_ :
                        caller.memory_address == nativeNotificationPanel() && params &&
                        *static_cast<const int*>(params) == zenNotificationId_ && isZenNoticeInNativePanel();
                    if (ours) resolveZenRequest(invoked == acceptFriendNoticeEvent || invoked == acceptFriendRowEvent);
                });
        }
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(friendsListShownEvent,
            [this](ActorWrapper caller, void*, const std::string&) {
                const auto friends = caller.memory_address;
                const std::weak_ptr<int> life = life_;
                gameWrapper->SetTimeout([this, life, friends](GameWrapper*) {
                    if (life.expired() || !offline() || !isKind(friends, "GFxData_Friends_TA")) return;
                    const auto snapshot = session();
                    const bool existingProjection = zenProjectedFriends_ == friends;
                    syncZenFriendProjection(snapshot, friends);
                    if (existingProjection && zenProjectedFriends_ == friends)
                        refreshNativeFriends(friends);
                    syncZenNotice(snapshot);
                }, 0.01f);
            });
        gameWrapper->HookEventWithCaller<ActorWrapper>(crateButtonEvent,
            [this, life](ActorWrapper, void* params, std::string) {
                if (life.expired() || (!careerButtonReady_ && !shopPreviewProduct_ && !nativeShopEntry_ &&
                    !nativeCreditButtons_ && !friendControlsReady_)) return;
                const auto button = read<Name>(reinterpret_cast<std::uintptr_t>(params));
                if (!button) return;
                const auto id = canonicalId(name(*button));
                if (friendControlsReady_ && (id == "overhaulzenaccept" || id == "overhaulzendecline")) {
                    resolveZenRequest(id == "overhaulzenaccept");
                    return;
                }
                if (shopQuantityReady_ && (id == "overhauldropminus" || id == "overhauldropplus")) {
                    adjustShopQuantity(id == "overhauldropplus" ? 1 : -1);
                    return;
                }
                if (id == "overhaullivecareershop" && nativeShopEntry_) {
                    gameWrapper->SetTimeout([this, life](GameWrapper*) {
                        if (!life.expired()) openCareerShopProbe();
                    }, .05f);
                    return;
                }
                if (nativeCreditButtons_ && (id == "overhaullivebuycredits" || id == "overhaulliveconfirmcredits" ||
                    id == "overhaullivecancelcredits")) {
                    gameWrapper->SetTimeout([this, life, id](GameWrapper*) {
                        if (life.expired() || !localShopOnTop() || shopPreviewProduct_) return;
                        if (id == "overhaullivebuycredits") beginCreditExchange();
                        else if (id == "overhaulliveconfirmcredits") confirmCreditExchange();
                        else shopCreditConfirm_ = false;
                        syncNativeCreditButtons();
                    }, .05f);
                    return;
                }
                if ((id == "overhaulcareershoppurchase" || id == "purchasebutton") && shopPreviewProduct_) {
                    gameWrapper->SetTimeout([this, life](GameWrapper*) {
                        if (!life.expired()) handleCareerShopPurchase();
                    }, .05f);
                    return;
                }
                if (!careerButtonReady_ || id != "openunlockedcratebutton") return;
                gameWrapper->SetTimeout([this, life](GameWrapper*) {
                    if (!life.expired()) handleCareerOpen();
                }, .05f);
            });
        gameWrapper->HookEvent(crateClickEvent, [this, life](std::string) {
            if (!life.expired()) handleCrateClick();
        });
        gameWrapper->HookEventWithCaller<ActorWrapper>(cratePreviewQuery,
            [this, life](ActorWrapper caller, void*, std::string) {
                if (!life.expired()) supplyCratePreview(caller.memory_address);
            });
        gameWrapper->HookEventWithCallerPost<ActorWrapper>(cratePreviewClear,
            [this, life](ActorWrapper caller, void*, std::string) {
                if (!life.expired() && crateProbePlayer_ && caller.memory_address == crateProbePlayer_) {
                    cvarManager->log("Overhaul preview probe: native return flow consumed the pending crate");
                    initializeCareerCrateUi(crateProbeHash_);
                    finishCratePreview(caller.memory_address);
                    crateProbeObserveUntil_ = GetTickCount64() + 8000;
                }
            });
        cvarManager->registerNotifier("rlc_probe_career_shop", [this, life](std::vector<std::string>) {
            if (!life.expired()) openCareerShopProbe();
        }, "Open the read-only career catalogue in the native Item Shop", PERMISSION_ALL);
        cvarManager->registerNotifier("rlc_probe_crate_preview", [this, life](std::vector<std::string>) {
            if (life.expired() || crateProbeHash_ || cratePreviewStateStore_) return;
            armCratePreviewProbe();
            if (crateProbeHash_) rebuildMainMenuForCrate();
        }, "Test the native career crate preview without loading a level", PERMISSION_ALL);
        cvarManager->registerNotifier("rlc_native_title_layout", [this](std::vector<std::string>) {
            reported_ = false;
            mutations_ = 0;
            deadline_ = GetTickCount64() + 45000;
            cvarManager->log("Overhaul native title layout: open Profile > Tag and change a native title");
        }, "Reads the offline title selector layout for 45 seconds", PERMISSION_ALL);
        cvarManager->registerNotifier("rlc_native_titles", [this](std::vector<std::string> args) {
            if (args.size() == 2 && args[1] == "off") {
                testing_ = false;
                clearRows();
                clearItems();
                return;
            }
            if (!offline() || session().empty()) {
                cvarManager->log("Overhaul native titles: start an offline Hub session first");
                return;
            }
            testing_ = true;
            if (lastCaller_) appendTitles(lastCaller_);
            cvarManager->log("Overhaul native titles: automatic refresh enabled");
        }, "Tests career titles in the offline native selector. Pass off to disable.", PERMISSION_ALL);
    }
    void onUnload() override {
        testing_ = false;
        clearZenPortrait();
        clearZenFriendProjection();
        gameWrapper->UnhookEventPost(friendsListShownEvent);
        clearZenNotice();
        for (const auto* event : {acceptFriendNoticeEvent, rejectFriendNoticeEvent, acceptFriendRowEvent, rejectFriendRowEvent})
            gameWrapper->UnhookEvent(event);
        clearShopQuantityControls();
        const auto currentStack = gameWrapper->GetMenuStack();
        if (currentStack && offline()) {
            const auto view = activeNativeMenu(currentStack.memory_address);
            if (const auto layout = rootControlLayout(currentStack.memory_address)) {
                for (const auto* key : {L"OverhaulLiveCareerShop", L"OverhaulLiveSwitchToHub",
                    L"OverhaulZenRequest", L"OverhaulZenAccept", L"OverhaulZenDecline"})
                    syncNativeMenuButton(layout->menu, key, L"", 0, 0, 0, false);
            }
            for (const auto* key : {L"OverhaulLiveBuyCredits", L"OverhaulLiveConfirmCredits", L"OverhaulLiveCancelCredits"})
                syncNativeMenuButton(view, key, L"", 0, 0, 0, false);
        }
        cvarManager->removeCvar("rlc_native_shop_entry");
        cvarManager->removeCvar("rlc_native_switch_entry");
        shopPack_.reset();
        syncShopBalance();
        restoreCrateMenuState();
        if ((cratePreviewHidden_ || crateOpenFocused_) && offline()) restoreCratePreviewControls();
        if (crateProbeHash_ && offline()) {
            const auto stack = gameWrapper->GetMenuStack();
            finishCratePreview(findFromMenu(stack ? stack.memory_address : 0, "LocalPlayer", "GFxData_LocalPlayer_TA"));
        }
        life_.reset();
        restoreCareerCrateContents();
        gameWrapper->UnhookEventPost(crateSetEntered);
        gameWrapper->UnhookEventPost(crateBaseLoadout);
        restoreCrateProjection(nativeCrate_.projectionOwner);
        for (const auto event : {nativeCrateRevealEvent, unseenCrateEvent}) {
            gameWrapper->UnhookEvent(event);
            gameWrapper->UnhookEventPost(event);
        }
        gameWrapper->UnhookEvent(crateFinishedEvent);
        gameWrapper->UnhookEvent(crateContentsEvent);
        gameWrapper->UnhookEventPost(crateContentsEvent);
        gameWrapper->UnhookEvent(crateClickEvent);
        gameWrapper->UnhookEvent(cratePreviewQuery);
        gameWrapper->UnhookEventPost(cratePreviewClear);
        cvarManager->removeNotifier("rlc_probe_career_shop");
        cvarManager->removeNotifier("rlc_probe_crate_preview");
        clearRows();
        clearItems();
        for (const auto event : {filterEvent, garageSlotEvent, garageRemoveEvent, garageEquipEvent, productRemoveEvent}) {
            gameWrapper->UnhookEvent(event);
        }
        gameWrapper->UnhookEventPost(productDataEvent);
        gameWrapper->UnhookEventPost(hoverEvent);
        gameWrapper->UnhookEventPost(clearHoverEvent);
        gameWrapper->UnhookEvent(favoriteEvent);
        gameWrapper->UnhookEventPost(filterEvent);
        gameWrapper->UnhookEvent(mainRemoveEvent);
        gameWrapper->UnhookEventPost(enteredMenuEvent);
        gameWrapper->UnhookEventPost(mainShellEvent);
        gameWrapper->UnhookEventPost(createRowEvent);
        gameWrapper->UnhookEvent(dropSeenEvent);
        gameWrapper->UnhookEvent(allDropsSeenEvent);
        gameWrapper->UnhookEvent(dropEquipEvent);
        gameWrapper->UnhookEventPost(dropCanEquipEvent);
        gameWrapper->UnhookEventPost(dropCanEquipProductEvent);
        gameWrapper->UnhookEvent(equipEvent);
        gameWrapper->UnhookEventPost(equipEvent);
        for (const auto event : {refreshEvent, removeEvent}) gameWrapper->UnhookEvent(event);
        gameWrapper->UnhookEventPost(menuEvent);
        gameWrapper->UnhookEventPost(shellEvent);
        gameWrapper->UnhookEventPost(selectedEvent);
        gameWrapper->UnhookEventPost(refreshEvent);
        gameWrapper->UnhookEventPost(tableEvent);
        cvarManager->removeNotifier("rlc_native_title_layout");
        cvarManager->removeNotifier("rlc_native_titles");
    }
};

BAKKESMOD_PLUGIN(NativeTitleLayout, "Overhaul Native Career Inventory", "0.9.0", 0)
