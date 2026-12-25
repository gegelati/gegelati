#ifndef FITNESS_ASSIGNMENT_ASSIGNER_FACTORY_H
#define FITNESS_ASSIGNMENT_ASSIGNER_FACTORY_H

#include "file/factory.h"
#include "fitnessAssignment/assigner.h"
#include "metrics/metricFactory.h"

namespace FitnessAssignment {

    /**
     * \brief Build the assigners of an evolution file (see File::EvolutionLoader).
     *
     * Default types: DefaultAssigner (metric: the metric it reads, built by the metric factory to get its hash, the one of the problem by default) and
     * ClassificationF1Assigner, each with an optional name, the name of its class by default.
     */
    class AssignerFactory : public File::Factory<Assigner> {
      public:
        /**
         * \brief Constructor, with the default types (see registerDefaultTypes).
         *
         * \param[in] metrics the factory building the metrics read by the assigners. It must outlive this factory.
         */
        explicit AssignerFactory(const Metrics::MetricFactory& metrics) : Factory("assigner"), metrics{metrics}
        {
            this->registerDefaultTypes();
        }

      private:
        /// The factory building the metrics read by the assigners.
        const Metrics::MetricFactory& metrics;

        /// Add the default types to the factory.
        void registerDefaultTypes();
    };

}; // namespace FitnessAssignment

#endif // FITNESS_ASSIGNMENT_ASSIGNER_FACTORY_H
