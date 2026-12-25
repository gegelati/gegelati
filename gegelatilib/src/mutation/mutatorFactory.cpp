#include "mutation/mutatorFactory.h"

#include "mutation/nodeTransferMutation.h"
#include "mutation/pointMutator.h"

// The settings are named as the parameters of the C++ constructors. The defaults are the mutators used by default by BasicEvolutionConfig and
// OriginTPGEvolutionConfig, as the ones of the constructors never add a node.
void Mutation::MutatorFactory::registerDefaultTypes()
{
    this->add<PointMutator>("PointMutator",
        [](File::Parameters& parameters) {
            return std::make_unique<PointMutator>(parameters.getDouble("pMutateNode", 0.2), parameters.getDouble("pAddNode", 0.5),
                                                  parameters.getDouble("pRemoveNode", 0.5), parameters.getDouble("pSwapNodes", 0.5),
                                                  parameters.getString("name", "PointMutator"));
        },
        [](const PointMutator& mutator, File::ExportedSettings& settings) {
            settings.set("pMutateNode", mutator.getPMutateNode());
            settings.set("pAddNode", mutator.getPAddNode());
            settings.set("pRemoveNode", mutator.getPRemoveNode());
            settings.set("pSwapNodes", mutator.getPSwapNodes());
        });
    this->add<NodeTransferMutation>("NodeTransferMutation",
        [](File::Parameters& parameters) {
            return std::make_unique<NodeTransferMutation>(parameters.getDouble("pMutateNode", 0.1), parameters.getDouble("pAddNode", 0.7),
                                                          parameters.getDouble("pRemoveNode", 0.7), parameters.getDouble("pSwapNodes", 0.0),
                                                          parameters.getString("name", "NodeTransferMutation"));
        },
        [](const NodeTransferMutation& mutator, File::ExportedSettings& settings) {
            settings.set("pMutateNode", mutator.getPMutateNode());
            settings.set("pAddNode", mutator.getPAddNode());
            settings.set("pRemoveNode", mutator.getPRemoveNode());
            settings.set("pSwapNodes", mutator.getPSwapNodes());
        });
}
