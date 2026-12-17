#include "mod/MyMod.h"

#include <filesystem>

#include <pl/Mod.hpp>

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
    return true;
}

bool LMod::enable() {
    getSelf().getLogger().info("Hello Log enabled");
    return true;
}

bool LMod::disable() {
    getSelf().getLogger().info("Hello Log disabled");
    return true;
}

bool LMod::unload() {
    getSelf().getLogger().info("Hello Log unloaded");
    return true;
}

} // namespace lmod
