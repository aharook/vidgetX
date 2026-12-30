#pragma once
#include "luma/core/SystemSnapshot.h"

namespace luma {

class IMetricsProvider {
public:
    virtual ~IMetricsProvider() = default;
    virtual SystemSnapshot read() = 0;
};

}
