#include "AmpRegistry.h"
#include "JubileeModel.h"
#include "Lead2203Model.h"
#include "Super59Model.h"
#include "Black65Model.h"
#include "Chime30Model.h"
#include "Hot100Model.h"
// #include "YourNextAmp.h"

namespace amp {

const std::vector<AmpFactory>& ampFactories()
{
    static const std::vector<AmpFactory> list {
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<JubileeModel>(); },
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Lead2203Model>(); },
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Super59Model>(); },
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Black65Model>(); },
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Chime30Model>(); },
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Hot100Model>(); },
        // [] () -> std::unique_ptr<AmpModel> { return std::make_unique<YourNextAmp>(); },
    };
    return list;
}

} // namespace amp
