#ifndef EVOLUTION_SELECT_STEP_H
#define EVOLUTION_SELECT_STEP_H

#include <memory>
#include <set>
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
     * and the offspring, concatenated by a ConcatIndividualsStep, back to the population, each one at most once). Only the fitness of the candidates is used,
     * so the fitness may contain other individuals (e.g. individuals that did not survive).
     */
    class SelectStep : public Module {
        protected:
            /// Name of the candidates, a list of individuals.
            std::string candidates;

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
             * \param[in] candidates name of the candidates, a list of individuals (see ConcatIndividualsStep to select among several lists).
             * \param[in] fitness name of the fitness used by the selector, a fitness map.
             * \param[in] selector name of the selector choosing the individuals, stored in the data as a Selection::Selector.
             * \param[in] nbSelected number of selections.
             * \param[in] selected name of the selected individuals, a list of individuals (e.g. the candidates, which are then replaced).
             * \param[in] name name of the step (e.g. "ParentSelection").
             */
            SelectStep(std::string candidates, std::string fitness, std::string selector, size_t nbSelected, std::string selected, std::string name = "Select")
                : Module(std::move(name)), candidates{std::move(candidates)}, fitness{std::move(fitness)}, selector{std::move(selector)}, nbSelected{nbSelected},
                  selected{std::move(selected)}
            {
                this->require(this->fitness);
                this->require(this->selector);
                this->require(this->candidates);
                this->provide(this->selected);
            }

            /// Inherited from Module
            virtual std::string details() const override;
            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the candidates, a list of individuals.
            const std::string& getCandidates() const { return this->candidates; }

            /// Return the name of the fitness used by the selector.
            const std::string& getFitness() const { return this->fitness; }

            /// Return the name of the selector choosing the individuals, a component of the data (Selection::Selector).
            const std::string& getSelector() const { return this->selector; }

            /// Return the number of selections.
            size_t getNbSelected() const { return this->nbSelected; }

            /// Return the name of the selected individuals, a list of individuals.
            const std::string& getSelected() const { return this->selected; }
    };

}; // namespace Evolution

#endif // EVOLUTION_SELECT_STEP_H
