#include "mod/MyMod.h"

#include <atomic>
#include <cstdint>
#include <filesystem>

#include <pl/Mod.hpp>

namespace {

// Number of open() calls intercepted by the test hook below.
std::atomic<std::uint64_t> gOpenCallCount{0};

[[nodiscard]] const char *archName(minsa::Architecture arch) {
    using A = minsa::Architecture;
    switch (arch) {
        case A::Unknown:
            return "unknown";
        case A::ARM32:
            return "arm32";
        case A::AArch64:
            return "aarch64";
        case A::X86:
            return "x86";
        case A::X86_64:
            return "x86_64";
    }
    return "unknown";
}

// Test hook: intercepts libc's open() for as long as liblmod.so is loaded.
// Installed automatically at library load time, removed at unload.
// NOTE: bionic's open() is variadic (open(const char*, int, ...)); like the
// Minsa README example this detour declares only (path, flags). Calls that
// pass a creation mode still reach the original through the registers, but
// treat this as a smoke test, not a production hooking pattern.
MINSA_AUTO_STATIC_HOOK(OpenHook, minsa::memory::HookPriority::Normal,
                       minsa::memory::symbol("open").in("libc.so"),
                       int, const char *path, int flags) {
    ++gOpenCallCount;
    return origin(path, flags);
}

} // namespace

namespace lmod {

LMod &LMod::instance() {
    static LMod instance;
    return instance;
}

LMod::LMod() : mSelf(*pl::mod::NativeMod::current()) {}

bool LMod::load() {
    auto &self = getSelf();
    auto &logger = self.getLogger();

    std::error_code ec;
    std::filesystem::create_directories(self.getDataDir(), ec);
    if (ec) {
        logger.error("Failed to create data directory {}: {}",
                     self.getDataDir().string(), ec.message());
        return false;
    }

    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (ec) {
        logger.error("Failed to create config directory {}: {}",
                     self.getConfigDir().string(), ec.message());
        return false;
    }

    logger.info("Hello Log loaded");
    mMinSaLog.info("Minsa mod loaded (libminsa {}, arch {})",
                   minsa::version().toString(), archName(minsa::architecture()));
    return true;
}

bool LMod::enable() {
    getSelf().getLogger().info("Hello Log enabled");
    mMinSaLog.info("open() hook active, {} calls intercepted so far",
                   gOpenCallCount.load());
    return true;
}

bool LMod::disable() {
    getSelf().getLogger().info("Hello Log disabled");
    mMinSaLog.info("open() hook intercepted {} calls in total",
                   gOpenCallCount.load());
    return true;
}

bool LMod::unload() {
    getSelf().getLogger().info("Hello Log unloaded");
    return true;
}

} // namespace lmod
