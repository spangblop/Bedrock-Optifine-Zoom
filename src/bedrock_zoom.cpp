#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <reshade.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cwchar>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

extern "C" __declspec(dllexport) const char *NAME = "Bedrock Hold Zoom";
extern "C" __declspec(dllexport) const char *DESCRIPTION = "Hold C to zoom the native Bedrock camera.";

namespace {
using namespace reshade::api;
std::once_flag checkImage;
bool supported = false;
std::atomic<HWND> inputWindow{nullptr};
std::mutex inputHooksMutex;
HHOOK messageHook = nullptr;
HHOOK focusHook = nullptr;

template<class... Args>
void log(Args &&...args) {
    std::ostringstream message;
    (message << ... << args);
    reshade::log::message(reshade::log::level::info, message.str().c_str());
}

template<class T>
bool observe(uintptr_t address, T &value) {
    SIZE_T bytes = 0;
    return address != 0 &&
        ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(address),
                          &value, sizeof(value), &bytes) && bytes == sizeof(value);
}

constexpr uintptr_t kCoreOptionsVtableRva = 0x0f4522b0;
constexpr uintptr_t kSetFloatOptionRva = 0x0bf50fd0;
constexpr uintptr_t kFovNameRva = 0x0f29618d;
constexpr uintptr_t kFloatOptionTableRva = 0x0f292a70;
constexpr uintptr_t kWindowStateGlobalRva = 0x128c1f90;
constexpr uint32_t kFovOptionId = 0x2f;
constexpr float kZoomFov = 30.0f;
constexpr auto kZoomDuration = std::chrono::milliseconds(150);
const std::string fovName = "FIELD_OF_VIEW";

bool gameCodeAddress(uintptr_t image, uintptr_t address) {
    MEMORY_BASIC_INFORMATION code{};
    return VirtualQuery(reinterpret_cast<void *>(address), &code, sizeof(code)) &&
        code.AllocationBase == reinterpret_cast<void *>(image) && code.Protect == PAGE_EXECUTE_READ;
}

template<size_t N>
bool matchesGameCode(uintptr_t image, uintptr_t rva, const std::array<uint8_t, N> &expected) {
    std::array<uint8_t, N> actual{};
    return gameCodeAddress(image, image + rva) && observe(image + rva, actual) && actual == expected;
}

bool matchesNativeZoomLayout(uintptr_t image) {
    // Validate the code and data used by zoom without checking the game version or file hash.
    // These RVAs still require the same native layout. Do not guess new addresses when they change.
    constexpr auto setterEntry = std::to_array<uint8_t>({
        0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x50,
        0x0f, 0x29, 0x74, 0x24, 0x40, 0x0f, 0x28, 0xf2, 0x48, 0x89, 0xce
    });
    constexpr auto optionLookupCall = std::to_array<uint8_t>({
        0x48, 0x8b, 0x8e, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x01,
        0x48, 0x8b, 0x80, 0xe8, 0x00, 0x00, 0x00, 0x48, 0x8d, 0x54, 0x24, 0x28, 0x41, 0x89, 0xf8
    });
    constexpr auto storeFov = std::to_array<uint8_t>({0xf3, 0x0f, 0x11, 0x56, 0x18});
    constexpr auto coreVtableReference = std::to_array<uint8_t>({
        0x48, 0x8d, 0x05, 0xe2, 0x15, 0x50, 0x03, 0x48, 0x89, 0x01
    });
    constexpr auto windowGlobalReference = std::to_array<uint8_t>({0x4c, 0x8b, 0x3d, 0xb3, 0x43, 0x84, 0x12});
    constexpr auto mouseGrab = std::to_array<uint8_t>({0xc6, 0x86, 0x98, 0x03, 0x00, 0x00, 0x01});
    constexpr auto mouseRelease = std::to_array<uint8_t>({0xc6, 0x86, 0x98, 0x03, 0x00, 0x00, 0x00});

    struct OptionNameEntry {
        uintptr_t name;
        size_t length;
    } entry{};
    static_assert(sizeof(OptionNameEntry) == 16);
    std::array<char, 14> name{};
    uintptr_t coreVtableEntry = 0;

    return matchesGameCode(image, kSetFloatOptionRva, setterEntry) &&
        matchesGameCode(image, kSetFloatOptionRva + 0x89, optionLookupCall) &&
        matchesGameCode(image, kSetFloatOptionRva + 0x100, storeFov) &&
        matchesGameCode(image, 0x0bf50cc7, coreVtableReference) &&
        matchesGameCode(image, 0x0007dbd6, windowGlobalReference) &&
        matchesGameCode(image, 0x00092438, mouseGrab) && matchesGameCode(image, 0x000924a9, mouseRelease) &&
        observe(image + kCoreOptionsVtableRva, coreVtableEntry) && gameCodeAddress(image, coreVtableEntry) &&
        observe(image + kFloatOptionTableRva + kFovOptionId * sizeof(entry), entry) &&
        entry.name == image + kFovNameRva && entry.length == fovName.size() && observe(entry.name, name) &&
        name.back() == '\0' && std::equal(fovName.begin(), fovName.end(), name.begin());
}

bool compatibleGame() {
    wchar_t path[32768];
    const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (!length || length == std::size(path))
        return false;
    const auto separator = std::wcsrchr(path, L'\\');
    return separator && _wcsicmp(separator + 1, L"Minecraft.Windows.exe") == 0 &&
        matchesNativeZoomLayout(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
}

struct LiveFov {
    uintptr_t core;
    uintptr_t option;
    float degrees;
    float tolerance;
};

using ZoomClock = std::chrono::steady_clock;
struct ZoomTransition {
    float from;
    float target;
    ZoomClock::time_point start;
    unsigned int steps = 0;
};

enum class ZoomMessage : LPARAM { cancel, runtimeExit, advance };

// The native option and the saved value are only used from the game window thread.
uintptr_t coreOptions = 0;
std::optional<LiveFov> previousFov;
std::optional<ZoomTransition> zoomTransition;
bool zoomHeld = false;
uintptr_t nextZoomGeneration = 0;
std::atomic<uintptr_t> zoomGeneration{0};
std::atomic<bool> zoomAnimating{false};
std::atomic<uintptr_t> queuedZoomTick{0};
std::atomic<uintptr_t> queuedZoomCancellation{0};
std::atomic<UINT> zoomMessageId{0};
std::atomic<bool> zoomOverlayOpen{false};

uintptr_t optionService(uintptr_t image, uintptr_t core) {
    uintptr_t vtable = 0, service = 0;
    if (!observe(core, vtable) || vtable != image + kCoreOptionsVtableRva ||
        !observe(core + 0x80, service))
        return 0;
    return service;
}

uintptr_t findCoreOptions(uintptr_t image) {
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    const auto limit = reinterpret_cast<uintptr_t>(system.lpMaximumApplicationAddress);
    const auto expected = image + kCoreOptionsVtableRva;
    std::vector<uintptr_t> buffer(128 * 1024);
    for (uintptr_t address = reinterpret_cast<uintptr_t>(system.lpMinimumApplicationAddress); address < limit;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void *>(address), &region, sizeof(region)))
            break;
        const auto start = reinterpret_cast<uintptr_t>(region.BaseAddress);
        address = start + region.RegionSize;
        if (region.State != MEM_COMMIT || region.Type != MEM_PRIVATE || region.Protect != PAGE_READWRITE)
            continue;
        for (size_t offset = 0; offset < region.RegionSize; offset += buffer.size() * sizeof(uintptr_t)) {
            const size_t count = std::min(buffer.size() * sizeof(uintptr_t), region.RegionSize - offset);
            SIZE_T read = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(start + offset),
                                   buffer.data(), count, &read))
                continue;
            const auto end = buffer.begin() + static_cast<ptrdiff_t>(read / sizeof(uintptr_t));
            for (auto match = std::find(buffer.begin(), end, expected); match != end;
                 match = std::find(match + 1, end, expected)) {
                const auto candidate = start + offset + static_cast<size_t>(match - buffer.begin()) * sizeof(uintptr_t);
                if (optionService(image, candidate))
                    return candidate;
            }
        }
    }
    return 0;
}

std::optional<LiveFov> readLiveFov(uintptr_t image, uintptr_t core) {
    const auto service = optionService(image, core);
    uintptr_t vtable = 0, lookupAddress = 0;
    if (!observe(service, vtable) || !vtable || !observe(vtable + 0xe8, lookupAddress) ||
        !gameCodeAddress(image, lookupAddress))
        return std::nullopt;

    // This is the return buffer filled by the lookup that the native float setter uses.
    struct OptionLookupResult {
        uintptr_t option;
        uint8_t found;
    } result{};
    static_assert(offsetof(OptionLookupResult, found) == 8 && sizeof(OptionLookupResult) == 16);
    using Lookup = void *(__fastcall *)(void *, OptionLookupResult *, uint32_t);
    reinterpret_cast<Lookup>(lookupAddress)(reinterpret_cast<void *>(service), &result, kFovOptionId);

    float minimum = 0, maximum = 0, current = 0, tolerance = 0;
    if (result.found != 1 || !result.option || !observe(result.option + 0x10, minimum) ||
        !observe(result.option + 0x14, maximum) || !observe(result.option + 0x18, current) ||
        !observe(result.option + 0x20, tolerance) || !std::isfinite(tolerance) || tolerance < 0 ||
        !(minimum <= kZoomFov && maximum >= kZoomFov && current >= minimum && current <= maximum))
        return std::nullopt;
    return LiveFov{core, result.option, current, tolerance};
}

bool applyFov(uintptr_t image, const LiveFov &fov, float degrees, float &applied) {
    using Setter = void (__fastcall *)(void *, const std::string &, float);
    reinterpret_cast<Setter>(image + kSetFloatOptionRva)(reinterpret_cast<void *>(fov.core), fovName, degrees);
    return observe(fov.option + 0x18, applied) && applied == degrees;
}

void endZoom(const char *reason) {
    if (zoomGeneration.exchange(0, std::memory_order_acq_rel) == 0)
        return;
    zoomAnimating.store(false, std::memory_order_release);
    zoomHeld = false;
    const auto transition = std::exchange(zoomTransition, std::nullopt);
    const auto previous = std::exchange(previousFov, std::nullopt);
    const auto image = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto current = readLiveFov(image, previous->core);
    float applied = 0;
    const bool restored = current && current->option == previous->option &&
        applyFov(image, *current, previous->degrees, applied);
    log("FOV_ZOOM_END reason=", reason, " previous=", previous->degrees,
        " actual=", applied, " restored=", restored, " steps=", transition ? transition->steps : 0,
        " elapsed_ms=", transition ? std::chrono::duration_cast<std::chrono::milliseconds>(
            ZoomClock::now() - transition->start).count() : 0);
}

void requestZoomCancellation(HWND hwnd) {
    const auto generation = zoomGeneration.load(std::memory_order_acquire);
    if (generation == 0 || queuedZoomCancellation.exchange(generation, std::memory_order_acq_rel) == generation)
        return;
    if (!PostMessageW(hwnd, zoomMessageId.load(std::memory_order_acquire), generation,
                      static_cast<LPARAM>(ZoomMessage::cancel)))
        queuedZoomCancellation.store(0, std::memory_order_release);
}

void requestZoomTick(HWND hwnd) {
    if (!zoomAnimating.load(std::memory_order_acquire))
        return;
    const auto generation = zoomGeneration.load(std::memory_order_acquire);
    uintptr_t idle = 0;
    if (generation != 0 && queuedZoomTick.compare_exchange_strong(idle, generation, std::memory_order_acq_rel) &&
        !PostMessageW(hwnd, zoomMessageId.load(std::memory_order_acquire), generation,
                      static_cast<LPARAM>(ZoomMessage::advance)))
        queuedZoomTick.store(0, std::memory_order_release);
}

bool activeGameplay(HWND hwnd) {
    if (hwnd == nullptr || GetForegroundWindow() != hwnd)
        return false;
    uintptr_t globalState = 0, windowState = 0, mouse = 0;
    const auto image = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (!observe(image + kWindowStateGlobalRva, globalState) || !globalState ||
        !observe(globalState + 8, windowState) || !windowState ||
        !observe(windowState + 0x78, mouse) || !mouse)
        return false;
    uint8_t grabbed = 0;
    HWND mouseHwnd = nullptr;
    return observe(mouse + 0x398, grabbed) && grabbed == 1 &&
        observe(mouse + 0x3a0, mouseHwnd) && mouseHwnd == hwnd;
}

bool zoomEligible(HWND hwnd) {
    return !zoomOverlayOpen.load(std::memory_order_acquire) && activeGameplay(hwnd);
}

void animateFov(float from, float target) {
    zoomTransition = ZoomTransition{from, target, ZoomClock::now()};
    zoomAnimating.store(true, std::memory_order_release);
    log("FOV_ZOOM_TRANSITION from=", from, " target=", target, " duration_ms=", kZoomDuration.count());
}

void beginZoom(HWND hwnd) {
    if (zoomHeld || !zoomMessageId.load(std::memory_order_acquire) || !zoomEligible(hwnd))
        return;

    const auto image = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (!optionService(image, coreOptions))
        coreOptions = findCoreOptions(image);
    const auto fov = readLiveFov(image, coreOptions);
    if (!fov || (previousFov && fov->option != previousFov->option)) {
        log("FOV_ZOOM_UNAVAILABLE reason=live_option_lookup");
        endZoom("option_changed");
        return;
    }
    if (!previousFov) {
        if (fov->degrees == kZoomFov)
            return;
        previousFov = fov;
        zoomGeneration.store(++nextZoomGeneration, std::memory_order_release);
    }
    zoomHeld = true;
    animateFov(fov->degrees, kZoomFov);
}

void releaseZoom(HWND hwnd) {
    if (!zoomHeld)
        return;
    zoomHeld = false;
    float current = 0;
    if (!zoomEligible(hwnd) || !observe(previousFov->option + 0x18, current) ||
        current == previousFov->degrees) {
        endZoom("release");
        return;
    }
    animateFov(current, previousFov->degrees);
}

void advanceZoom(HWND hwnd, uintptr_t generation) {
    auto pending = generation;
    if (!queuedZoomTick.compare_exchange_strong(pending, 0, std::memory_order_acq_rel) ||
        !zoomTransition || generation != zoomGeneration.load(std::memory_order_acquire))
        return;
    if (!zoomEligible(hwnd)) {
        endZoom("gameplay");
        return;
    }

    const auto elapsed = ZoomClock::now() - zoomTransition->start;
    const bool finished = elapsed >= kZoomDuration;
    if (finished && !zoomHeld) {
        endZoom("release");
        return;
    }

    const auto image = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto current = readLiveFov(image, previousFov->core);
    if (!current || current->option != previousFov->option) {
        endZoom("option_changed");
        return;
    }
    const float t = finished ? 1.0f : std::chrono::duration<float>(elapsed) / kZoomDuration;
    const float ease = t * t * (3.0f - 2.0f * t);
    const float target = std::lerp(zoomTransition->from, zoomTransition->target, ease);
    // The setter ignores small differences. Reserve a large enough final step to hit the exact endpoint.
    if (!finished && std::abs(zoomTransition->target - target) <= current->tolerance)
        return;
    float applied = current->degrees;
    const bool matched = target == applied || applyFov(image, *current, target, applied);
    if (generation != zoomGeneration.load(std::memory_order_acquire))
        return;
    if (applied != current->degrees)
        ++zoomTransition->steps;
    if (!finished)
        return;

    log("FOV_ZOOM_BEGIN previous=", previousFov->degrees, " actual=", applied, " applied=", matched,
        " steps=", zoomTransition->steps, " elapsed_ms=",
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
    zoomTransition.reset();
    zoomAnimating.store(false, std::memory_order_release);
    if (!matched)
        endZoom("apply_failed");
}

bool onZoomOverlay(effect_runtime *runtime, bool open, input_source) {
    const auto hwnd = static_cast<HWND>(runtime->get_hwnd());
    if (hwnd && hwnd == inputWindow.load(std::memory_order_acquire)) {
        zoomOverlayOpen.store(open, std::memory_order_release);
        if (open)
            requestZoomCancellation(hwnd);
    }
    return false;
}

LRESULT CALLBACK observeKeyMessage(int code, WPARAM removed, LPARAM data) {
    if (code == HC_ACTION && removed == PM_REMOVE) {
        const auto &message = *reinterpret_cast<const MSG *>(data);
        const auto hwnd = inputWindow.load(std::memory_order_acquire);
        if (hwnd && message.hwnd == hwnd) {
            if (message.message == zoomMessageId.load(std::memory_order_acquire)) {
                const auto action = static_cast<ZoomMessage>(message.lParam);
                if (action == ZoomMessage::advance)
                    advanceZoom(hwnd, message.wParam);
                else if (action == ZoomMessage::cancel && message.wParam == zoomGeneration.load(std::memory_order_acquire))
                    endZoom("gameplay");
            } else if (message.wParam == 'C') {
                if (message.message == WM_KEYUP || message.message == WM_SYSKEYUP)
                    releaseZoom(hwnd);
                else if (message.message == WM_KEYDOWN &&
                         (static_cast<uintptr_t>(message.lParam) & (1u << 30)) == 0)
                    beginZoom(hwnd);
            }
        }
    }
    return CallNextHookEx(nullptr, code, removed, data);
}

LRESULT CALLBACK observeFocusMessage(int code, WPARAM sent, LPARAM data) {
    if (code == HC_ACTION) {
        const auto &message = *reinterpret_cast<const CWPSTRUCT *>(data);
        const auto hwnd = inputWindow.load(std::memory_order_acquire);
        if (hwnd && message.hwnd == hwnd) {
            if (message.message == zoomMessageId.load(std::memory_order_acquire) &&
                static_cast<ZoomMessage>(message.lParam) == ZoomMessage::runtimeExit &&
                message.wParam == zoomGeneration.load(std::memory_order_acquire))
                endZoom("runtime_exit");
            else if (message.message == WM_CLOSE || message.message == WM_NCDESTROY)
                endZoom("window_exit");
            else if (message.message == WM_KILLFOCUS || message.message == WM_CANCELMODE ||
                     (message.message == WM_ACTIVATEAPP && message.wParam == FALSE) ||
                     message.message == WM_CAPTURECHANGED)
                endZoom("focus_or_capture");
        }
    }
    return CallNextHookEx(nullptr, code, sent, data);
}

void clearHooks() {
    if (messageHook)
        UnhookWindowsHookEx(messageHook);
    if (focusHook)
        UnhookWindowsHookEx(focusHook);
    messageHook = nullptr;
    focusHook = nullptr;
}

void onInitRuntime(effect_runtime *runtime) {
    if (runtime->get_device()->get_api() != device_api::d3d12)
        return;
    const auto hwnd = static_cast<HWND>(runtime->get_hwnd());
    DWORD process = 0;
    const DWORD thread = GetWindowThreadProcessId(hwnd, &process);
    if (!thread || process != GetCurrentProcessId())
        return;
    std::call_once(checkImage, [] {
        supported = compatibleGame();
        if (!supported)
            log("HOLD_ZOOM_UNSUPPORTED: The native zoom layout was not recognized.");
    });
    if (!supported)
        return;

    std::lock_guard lock(inputHooksMutex);
    if (inputWindow.load(std::memory_order_acquire))
        return;
    const auto id = RegisterWindowMessageW(L"BedrockHoldZoom.Fov");
    if (!id) {
        log("HOLD_ZOOM_HOOK_FAILED: Could not register the window message.");
        return;
    }
    zoomMessageId.store(id, std::memory_order_release);
    messageHook = SetWindowsHookExW(WH_GETMESSAGE, observeKeyMessage, nullptr, thread);
    focusHook = SetWindowsHookExW(WH_CALLWNDPROC, observeFocusMessage, nullptr, thread);
    if (!messageHook || !focusHook) {
        log("HOLD_ZOOM_HOOK_FAILED error=", GetLastError());
        clearHooks();
        return;
    }
    inputWindow.store(hwnd, std::memory_order_release);
    if (zoomGeneration.load(std::memory_order_acquire))
        requestZoomCancellation(hwnd);
    log("HOLD_ZOOM_READY");
}

void onDestroyRuntime(effect_runtime *runtime) {
    std::lock_guard lock(inputHooksMutex);
    const auto hwnd = static_cast<HWND>(runtime->get_hwnd());
    if (!hwnd || inputWindow.load(std::memory_order_acquire) != hwnd)
        return;
    if (const auto generation = zoomGeneration.load(std::memory_order_acquire)) {
        if (GetWindowThreadProcessId(hwnd, nullptr) == GetCurrentThreadId())
            endZoom("runtime_exit");
        else if (!SendMessageTimeoutW(hwnd, zoomMessageId.load(std::memory_order_acquire), generation,
                                      static_cast<LPARAM>(ZoomMessage::runtimeExit), SMTO_ABORTIFHUNG | SMTO_BLOCK,
                                      100, nullptr))
            log("HOLD_ZOOM_RESTORE_PENDING reason=runtime_exit");
    }
    inputWindow.store(nullptr, std::memory_order_release);
    queuedZoomTick.store(0, std::memory_order_release);
    queuedZoomCancellation.store(0, std::memory_order_release);
    zoomOverlayOpen.store(false, std::memory_order_release);
    clearHooks();
}

void onPresent(effect_runtime *runtime) {
    const auto hwnd = static_cast<HWND>(runtime->get_hwnd());
    if (!hwnd || inputWindow.load(std::memory_order_acquire) != hwnd ||
        !zoomGeneration.load(std::memory_order_acquire))
        return;
    if (zoomEligible(hwnd))
        requestZoomTick(hwnd);
    else
        requestZoomCancellation(hwnd);
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (!reshade::register_addon(module))
            return FALSE;
        reshade::register_event<reshade::addon_event::init_effect_runtime>(onInitRuntime);
        reshade::register_event<reshade::addon_event::destroy_effect_runtime>(onDestroyRuntime);
        reshade::register_event<reshade::addon_event::reshade_present>(onPresent);
        reshade::register_event<reshade::addon_event::reshade_open_overlay>(onZoomOverlay);
    } else if (reason == DLL_PROCESS_DETACH) {
        reshade::unregister_addon(module);
    }
    return TRUE;
}
