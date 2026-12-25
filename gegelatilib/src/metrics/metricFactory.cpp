#include "metrics/metricFactory.h"

#include <set>
#include <stdexcept>

#include "evaluation/problem.h"
#include "metrics/inputMetric.h"
#include "metrics/outputMetric.h"
#include "metrics/predictionMetric.h"
#include "metrics/rewardsMetric.h"
#include "metrics/sampledInputMetric.h"

// The settings are named as the parameters of the C++ constructors. The defaults of SampledInputMetric are the ones of OriginTPGEvolutionConfig.
void Metrics::MetricFactory::registerDefaultTypes()
{
    this->add<RewardsMetric>("RewardsMetric",
        [](File::Parameters&) {
            return std::make_unique<RewardsMetric>();
        },
        [](const RewardsMetric&, File::ExportedSettings&) {});
    this->add<PredictionMetric>("PredictionMetric",
        [](File::Parameters&) {
            return std::make_unique<PredictionMetric>();
        },
        [](const PredictionMetric&, File::ExportedSettings&) {});
    this->add<InputMetric>("InputMetric",
        [](File::Parameters&) {
            return std::make_unique<InputMetric>();
        },
        [](const InputMetric&, File::ExportedSettings&) {});
    this->add<OutputMetric>("OutputMetric",
        [](File::Parameters&) {
            return std::make_unique<OutputMetric>();
        },
        [](const OutputMetric&, File::ExportedSettings&) {});
    this->add<SampledInputMetric>("SampledInputMetric",
        [](File::Parameters& parameters) {
            return std::make_unique<SampledInputMetric>(parameters.getDouble("probability", 0.05), parameters.getSize("maxInputs", 50), parameters.getUInt64("seed", 0));
        },
        [](const SampledInputMetric& metric, File::ExportedSettings& settings) {
            settings.set("probability", metric.getProbability());
            settings.set("maxInputs", metric.getMaxInputs());
            settings.set("seed", metric.getSeed());
        });
}

std::string Metrics::MetricFactory::findType(uint64_t hash) const
{
    for(const std::string& type: this->types()) {
        File::Parameters noSettings(std::make_shared<File::ConfigNode>(File::ConfigNode::Kind::OBJECT), type, type);
        try {
            if(this->build(noSettings)->hash() == hash) {
                return type;
            }
        } catch(const std::runtime_error&) {
            // This type has no default settings: it is not the searched one.
        }
    }
    return "";
}

std::string Metrics::MetricFactory::findDefaultType(const File::Parameters& parameters) const
{
    std::set<uint64_t> hashes;
    if(const Evolution::EvolutionData* data = parameters.getData()) {
        for(const std::string& name: data->namesOf<Evaluation::Problem>()) {
            hashes.insert(data->get<Evaluation::Problem>(name)->getDefaultFitnessMetric()->hash());
        }
    }
    return hashes.size() == 1 ? this->findType(*hashes.begin()) : "";
}
