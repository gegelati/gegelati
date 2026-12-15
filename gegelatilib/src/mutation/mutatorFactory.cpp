#include "mutation/mutatorFactory.h"

#include "mutation/nodeTransferMutation.h"
#include "mutation/pointMutator.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void Mutation::MutatorFactory::registerDefaultTypes()
{
    this->add("PointMutator", [](File::JsonParameters& parameters) {
        return std::make_unique<PointMutator>(parameters.getDouble("pMutateNode"), parameters.getDouble("pAddNode", 0.0),
                                              parameters.getDouble("pRemoveNode", 0.0), parameters.getDouble("pSwapNodes", 0.0),
                                              parameters.getString("name", "PointMutator"));
    });
    this->add("NodeTransferMutation", [](File::JsonParameters& parameters) {
        return std::make_unique<NodeTransferMutation>(parameters.getDouble("pMutateNode"), parameters.getDouble("pAddNode", 0.1),
                                                      parameters.getDouble("pRemoveNode", 0.0), parameters.getDouble("pSwapNodes", 0.0),
                                                      parameters.getString("name", "NodeTransferMutation"));
    });
}
