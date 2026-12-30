#pragma once

namespace luma {

class WindowsStartupService final {
public:
    bool isEnabled() const;
    bool setEnabled(bool enabled) const;
};

}
