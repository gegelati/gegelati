#include "fitnessAssignment/assignerFactory.h"

#include "fitnessAssignment/classificationF1Assigner.h"
#include "fitnessAssignment/defaultAssigner.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void FitnessAssignment::AssignerFactory::registerDefaultTypes()
{
    // The metric read is built to get its hash. By default, it is the one of the problem.
    this->add<DefaultAssigner>("DefaultAssigner",
        [this](File::Parameters& parameters) {
            const std::string defaultMetric = this->metrics.findDefaultType(parameters);
            if(!defaultMetric.empty()) {
                parameters.addDefaultObject("metric", defaultMetric);
            }
            File::Parameters metric = parameters.getObject("metric");
            return std::make_unique<DefaultAssigner>(this->metrics.build(metric)->hash(), parameters.getString("name", "DefaultAssigner"));
        },
        [](const DefaultAssigner& assigner, File::ExportedSettings& settings) {
            settings.setMetric("metric", assigner.getMetricHash());
        });
    this->add<ClassificationF1Assigner>("ClassificationF1Assigner",
        [](File::Parameters& parameters) {
            return std::make_unique<ClassificationF1Assigner>(parameters.getString("name", "ClassificationF1Assigner"));
        },
        [](const ClassificationF1Assigner&, File::ExportedSettings&) {});

    // Novelty Search and QD methods requires hand-designed descriptors so cannot be done as "default".
}
