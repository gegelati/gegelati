#ifndef METRICS_METRIC_FACTORY_H
#define METRICS_METRIC_FACTORY_H

#include <cstdint>
#include <memory>
#include <string>

#include "file/factory.h"
#include "metrics/metric.h"

namespace Metrics {

    /**
     * \brief Build the metrics of an evolution file: the metrics of a template, the metric read by an assigner (see File::EvolutionLoader).
     *
     * Default types: RewardsMetric, PredictionMetric, InputMetric, OutputMetric, SampledInputMetric (probability = 0.05, maxInputs = 50, seed = 0).
     */
    class MetricFactory : public File::Factory<Metric> {
      public:
        /// Constructor, with the default types (see registerDefaultTypes).
        MetricFactory() : Factory("metric")
        {
            this->registerDefaultTypes();
        }

        /**
         * \brief Return the type of a metric, empty if no type gives this metric with its default settings.
         *
         * \param[in] hash hash of the metric.
         */
        std::string findType(uint64_t hash) const;

        /**
         * \brief Return the type of the metric used by default: the default fitness metric of the problem.
         *
         * \param[in] parameters the settings of the object reading the metric, with the data holding the problem.
         * \return the type, empty if there is no problem, if several problems have different metrics, or if the metric has no type.
         */
        std::string findDefaultType(const File::Parameters& parameters) const;

      private:
        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace Metrics

#endif // METRICS_METRIC_FACTORY_H
