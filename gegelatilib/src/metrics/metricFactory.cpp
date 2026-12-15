#include "metrics/metricFactory.h"

#include "metrics/inputMetric.h"
#include "metrics/outputMetric.h"
#include "metrics/predictionMetric.h"
#include "metrics/rewardsMetric.h"
#include "metrics/sampledInputMetric.h"

// The settings are named as the parameters of the C++ constructors, with the same defaults.
void Metrics::MetricFactory::registerDefaultTypes()
{
    this->add("RewardsMetric", [](File::JsonParameters&) {
        return std::make_unique<RewardsMetric>();
    });
    this->add("PredictionMetric", [](File::JsonParameters&) {
        return std::make_unique<PredictionMetric>();
    });
    this->add("InputMetric", [](File::JsonParameters&) {
        return std::make_unique<InputMetric>();
    });
    this->add("OutputMetric", [](File::JsonParameters&) {
        return std::make_unique<OutputMetric>();
    });
    this->add("SampledInputMetric", [](File::JsonParameters& parameters) {
        return std::make_unique<SampledInputMetric>(parameters.getDouble("probability"), parameters.getSize("maxInputs"), parameters.getUInt64("seed", 0));
    });
}
