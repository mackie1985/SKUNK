#include "AmpRegistry.h"
#include "JubileeModel.h"
#include "Lead2203Model.h"
#include "Super59Model.h"
#include "Black65Model.h"
#include "Chime30Model.h"
#include "Hot100Model.h"
#include "Crystal120Model.h"
// #include "YourNextAmp.h"

namespace amp {

const std::vector<AmpFactory>& ampFactories()
{
    // Menu order: by era, which also runs from clean to high gain.
    static const std::vector<AmpFactory> list {
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Black65Model>(); },  // 1965
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Chime30Model>(); },  // 1960s
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Super59Model>(); },  // late 1960s
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Crystal120Model>(); }, // 1975
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Lead2203Model>(); }, // 1981
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<JubileeModel>(); },  // 1987
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Hot100Model>(); },   // 1987
        // [] () -> std::unique_ptr<AmpModel> { return std::make_unique<YourNextAmp>(); },
    };
    return list;
}

} // namespace amp
