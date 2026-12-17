#pragma once

#include <pl/Mod.hpp>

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
};

} // namespace lmod
