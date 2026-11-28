#include "AmpRegistry.h"
#include "JubileeModel.h"
// #include "YourNextAmp.h"

namespace amp {

const std::vector<AmpFactory>& ampFactories()
{
    static const std::vector<AmpFactory> list {
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<JubileeModel>(); },
        // [] () -> std::unique_ptr<AmpModel> { return std::make_unique<YourNextAmp>(); },
    };
    return list;
}

} // namespace amp
