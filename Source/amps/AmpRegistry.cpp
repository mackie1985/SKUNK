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
#include "Tweed57Model.h"
#include "CaliCPlusModel.h"
#include "RackMPModel.h"
#include "Citrus50Model.h"
#include "Brown100Model.h"
#if SKUNK_WITH_NAM
 #include "NamModel.h"
#endif
// #include "YourNextAmp.h"

namespace amp {

const std::vector<AmpFactory>& ampFactories()
{
    // List order = the saved "amp" value. The menu shows guitar amps by era, then bass (year()).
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
        // added in 2.0 (layout 9); the menu sorts each family by year()
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Tweed57Model>(); },  // 1957
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<CaliCPlusModel>(); },// 1984
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<RackMPModel>(); },   // 1987 (rack preamp)
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Citrus50Model>(); }, // 2003
        // added in 2.2 (layout 10)
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<Brown100Model>(); }, // 2010
       #if SKUNK_WITH_NAM
        [] () -> std::unique_ptr<AmpModel> { return std::make_unique<NamModel>(); },      // Neural Amp Modeler captures
       #endif
        // [] () -> std::unique_ptr<AmpModel> { return std::make_unique<YourNextAmp>(); },
    };
    return list;
}

} // namespace amp
