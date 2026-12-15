#ifndef EVOLUTION_SELECT_STEP_H
#define EVOLUTION_SELECT_STEP_H

#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "individual.h"
#include "evolution/module.h"
#include "selection/selector.h"

namespace Evolution {

    /**
     * \brief Step selecting individuals among candidates according to a fitness, and storing them in a list.
     *
     * Used to select the parents (from the population to a list of parents), or the survivors (from the population
     * and the offspring back to the population, each one at most once). Only the fitness of the candidates is used,
     * so the fitness may contain other individuals (e.g. individuals that did not survive).
     */
    class SelectStep : public Module {
        protected:
            /// Names of the lists of candidates.
            std::vector<std::string> candidates;

            /// Name of the fitness used by the selector.
            std::string fitness;

            /// Name of the selector choosing the individuals, a component of the data (Selection::Selector).
            std::string selector;

            /// Number of selections.
            size_t nbSelected;

            /// Name of the selected individuals, a list of individuals.
            std::string selected;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] candidates names of the lists of candidates (list of individuals or list of mutable individuals).
             * \param[in] fitness name of the fitness used by the selector, a fitness map.
             * \param[in] selector name of the selector choosing the individuals, stored in the data as a Selection::Selector.
             * \param[in] nbSelected number of selections.
             * \param[in] selected name of the selected individuals, a list of individuals (e.g. one of the candidates).
             * \param[in] name name of the step (e.g. "ParentSelection").
             * \throw std::runtime_error if there is no candidates.
             */
            SelectStep(std::vector<std::string> candidates, std::string fitness, std::string selector, size_t nbSelected, std::string selected, std::string name = "Select")
                : Module(std::move(name)), candidates{std::move(candidates)}, fitness{std::move(fitness)}, selector{std::move(selector)}, nbSelected{nbSelected},
                  selected{std::move(selected)}
            {
                this->require(this->fitness);
                this->require(this->selector);
                for(const std::string& key: this->candidates) {
                    this->require(key);
                }
                this->provide(this->selected);
                if(this->candidates.empty()) {
                    throw std::runtime_error("Evolution::SelectStep: the candidates cannot be empty");
                }
            }

            /// Inherited from Module
            virtual std::string details() const override;
            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;
    };

}; // namespace Evolution

#endif // EVOLUTION_SELECT_STEP_H
