#pragma once

#include <pl/Mod.hpp>

#include "minsa/api/Minsa.h"

namespace lmod {

class LMod {
  public:
    static LMod &instance();

    LMod();

    [[nodiscard]] pl::mod::NativeMod &getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();
    bool unload();

  private:
    pl::mod::NativeMod &mSelf;
    // Minsa logger; ConsoleSink writes to logcat on Android.
    minsa::io::Logger mMinSaLog{"Hello Log"};
};

} // namespace lmod
