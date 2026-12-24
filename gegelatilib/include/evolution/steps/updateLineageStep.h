#ifndef EVOLUTION_UPDATE_LINEAGE_STEP_H
#define EVOLUTION_UPDATE_LINEAGE_STEP_H

#include <string>
#include <utility>
#include <vector>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step updating the family tree of the individuals of a representation, a Util::Lineage created by the first run.
     *
     * It must be run at each generation, after the reproduction of these individuals. An individual is alive if it is in one of the lists, or
     * referenced by an individual of the lists (e.g. a member of a team).
     */
    class UpdateLineageStep : public Module {
        protected:
            /// Name of the updated family tree, a Util::Lineage.
            std::string lineage;

            /// Names of the lists of living individuals.
            std::vector<std::string> individuals;

            /// Name of the representation of the individuals of the family tree, a component of the data (const Representations::Representation).
            std::string representation;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] lineage name of the updated family tree, a Util::Lineage.
             * \param[in] individuals names of the lists of living individuals (e.g. a population, its offspring and the teams using them).
             * \param[in] representation name of the representation of the individuals of the family tree, stored in the data. The other individuals
             * are ignored.
             * \param[in] name name of the step.
             */
            UpdateLineageStep(std::string lineage, std::vector<std::string> individuals, std::string representation, std::string name = "UpdateLineage")
                : Module(std::move(name)), lineage{std::move(lineage)}, individuals{std::move(individuals)}, representation{std::move(representation)}
            {
                for(const std::string& key: this->individuals) {
                    this->require(key);
                }
                this->require(this->representation);
                this->provide(this->lineage);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;
    };

}; // namespace Evolution

#endif // EVOLUTION_UPDATE_LINEAGE_STEP_H
