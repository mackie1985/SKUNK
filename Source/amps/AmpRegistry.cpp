#include "AmpRegistry.h"
#include "JubileeModel.h"
#include "Lead2203Model.h"
#include "Super59Model.h"
#include "SuperBass70Model.h"
#include "SuperBass80Model.h"
#include "Black65Model.h"
#include "Chime30Model.h"
#include "Hot100Model.h"
#include "Crystal120Model.h"
#include "Dual100Model.h"
#include "Block120Model.h"
#include "Bass300Model.h"
#include "Bass800Model.h"
#include "RackDiModel.h"
#if SKUNK_WITH_NAM
 #include "NamModel.h"
#endif
// #include "YourNextAmp.h"

namespace amp {

const std::vector<AmpFactory>& ampFactories()
{
    // Menu order: guitar amps by era (which also runs from clean to high gain), then bass.
    static const std::vector<AmpFactory> list {
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Black65Model>(); },  // 1965
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Chime30Model>(); },  // 1960s
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Super59Model>(); },  // late 1960s
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<SuperBass70Model>(); }, // 1970s Super Bass
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Crystal120Model>(); }, // 1975
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Lead2203Model>(); }, // 1981
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<SuperBass80Model>(); }, // 1981 Super Bass (JCM800 era)
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<JubileeModel>(); },  // 1987
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Hot100Model>(); },   // 1987
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Dual100Model>(); },  // 1991
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Block120Model>(); }, // 1992
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Bass300Model>(); },  // bass (1969)
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Bass800Model>(); },  // bass, solid state (1980)
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<RackDiModel>(); },   // bass preamp / DI (2001)
       #if SKUNK_WITH_NAM
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<NamModel>(); },      // Neural Amp Modeler captures
       #endif
        // [] () -> std::unique_ptr<AmpModel> { return std::make_unique<YourNextAmp>(); },
    };
    return list;
}

} // namespace amp
