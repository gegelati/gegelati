#ifndef METRICS_METRIC_FACTORY_H
#define METRICS_METRIC_FACTORY_H

#include <memory>

#include "file/factory.h"
#include "metrics/metric.h"

namespace Metrics {

    /**
     * \brief Build the metrics of an evolution file: the metrics of a template, the metric read by an assigner (see File::EvolutionLoader).
     *
     * Default types: RewardsMetric, PredictionMetric, InputMetric, OutputMetric, SampledInputMetric (probability, maxInputs, seed = 0).
     */
    class MetricFactory : public File::Factory<Metric> {
      public:
        /// Constructor, with the default types (see registerDefaultTypes).
        MetricFactory() : Factory("metric")
        {
            this->registerDefaultTypes();
        }

      private:
        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace Metrics

#endif // METRICS_METRIC_FACTORY_H
