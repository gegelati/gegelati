#ifndef EVOLUTION_REPRODUCE_STEP_H
#define EVOLUTION_REPRODUCE_STEP_H

#include <memory>
#include <set>
#include <string>

#include "individual.h"
#include "evolution/module.h"
#include "reproduction/reproducer.h"

namespace Evolution {

    /**
     * \brief Step creating offspring from parents.
     */
    class ReproduceStep : public Module {
        protected:
            /// Name of the parents.
            std::string parents;

            /// Name of the created offspring.
            std::string offspring;

            /// Name of the reproducer creating the offspring, a component of the data (Reproduction::Reproducer).
            std::string reproducer;

            /// Number of offspring created.
            size_t nbOffspring;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] parents name of the parents, a list of individuals.
             * \param[in] reproducer name of the reproducer creating the offspring, stored in the data as a Reproduction::Reproducer.
             * \param[in] nbOffspring number of offspring created.
             * \param[in] offspring name of the created offspring, a list of mutable individuals.
             * \param[in] name name of the step.
             */
            ReproduceStep(std::string parents, std::string reproducer, size_t nbOffspring, std::string offspring,
                          std::string name = "Reproduce")
                : Module(std::move(name)), parents{std::move(parents)}, offspring{std::move(offspring)}, reproducer{std::move(reproducer)}, nbOffspring{nbOffspring}
            {
                this->require(this->parents);
                this->require(this->reproducer);
                this->provide(this->offspring);
            }

            /// Inherited from Module
            virtual std::string details() const override;
            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the parents.
            const std::string& getParents() const { return this->parents; }

            /// Return the name of the reproducer creating the offspring, a component of the data (Reproduction::Reproducer).
            const std::string& getReproducer() const { return this->reproducer; }

            /// Return the number of offspring created.
            size_t getNbOffspring() const { return this->nbOffspring; }

            /// Return the name of the created offspring.
            const std::string& getOffspring() const { return this->offspring; }
    };

}; // namespace Evolution

#endif // EVOLUTION_REPRODUCE_STEP_H
