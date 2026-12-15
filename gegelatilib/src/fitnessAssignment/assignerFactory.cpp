#include "fitnessAssignment/assignerFactory.h"

#include "fitnessAssignment/classificationF1Assigner.h"
#include "fitnessAssignment/defaultAssigner.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void FitnessAssignment::AssignerFactory::registerDefaultTypes()
{
    // The metric read is built to get its hash.
    this->add("DefaultAssigner", [this](File::JsonParameters& parameters) {
        File::JsonParameters metric = parameters.getObject("metric");
        return std::make_unique<DefaultAssigner>(this->metrics.build(metric)->hash(), parameters.getString("name", "DefaultAssigner"));
    });
    this->add("ClassificationF1Assigner", [](File::JsonParameters& parameters) {
        return std::make_unique<ClassificationF1Assigner>(parameters.getString("name", "ClassificationF1Assigner"));
    });

    // Novelty Search and QD methods requires hand-designed descriptors so cannot be done as "default".
}
