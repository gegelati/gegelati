#ifndef EVOLUTION_UPDATE_LINEAGE_STEP_H
#define EVOLUTION_UPDATE_LINEAGE_STEP_H

#include <string>
#include <utility>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step updating the family tree of the individuals of a representation, a Util::Lineage created by the first run.
     *
     * It must be run at each generation, after the reproduction of these individuals. An individual is alive if it is in the list, or
     * referenced by an individual of the list (e.g. a member of a team).
     */
    class UpdateLineageStep : public Module {
        protected:
            /// Name of the updated family tree, a Util::Lineage.
            std::string lineage;

            /// Name of the living individuals, a list of individuals.
            std::string individuals;

            /// Name of the representation of the individuals of the family tree, a component of the data (const Representations::Representation).
            std::string representation;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] lineage name of the updated family tree, a Util::Lineage.
             * \param[in] individuals name of the living individuals, a list of individuals (e.g. a population, its offspring and the teams using them,
             * concatenated by a ConcatIndividualsStep).
             * \param[in] representation name of the representation of the individuals of the family tree, stored in the data. The other individuals
             * are ignored.
             * \param[in] name name of the step.
             */
            UpdateLineageStep(std::string lineage, std::string individuals, std::string representation, std::string name = "UpdateLineage")
                : Module(std::move(name)), lineage{std::move(lineage)}, individuals{std::move(individuals)}, representation{std::move(representation)}
            {
                this->require(this->individuals);
                this->require(this->representation);
                this->provide(this->lineage);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the updated family tree, a Util::Lineage.
            const std::string& getLineage() const { return this->lineage; }

            /// Return the name of the living individuals, a list of individuals.
            const std::string& getIndividuals() const { return this->individuals; }

            /// Return the name of the representation of the individuals of the family tree, a component of the data (const Representations::Representation).
            const std::string& getRepresentation() const { return this->representation; }
    };

}; // namespace Evolution

#endif // EVOLUTION_UPDATE_LINEAGE_STEP_H
