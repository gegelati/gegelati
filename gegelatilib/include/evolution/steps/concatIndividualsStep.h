#ifndef EVOLUTION_CONCAT_INDIVIDUALS_STEP_H
#define EVOLUTION_CONCAT_INDIVIDUALS_STEP_H

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step concatenating several lists of individuals into a single one, read by the next steps.
     *
     * Used for example to concatenate the population and its offspring into the candidates, which are evaluated, then selected.
     * The individuals are not copied, and they are kept in the order of the lists. An individual present several times
     * stays so, unless unique is true: only its first occurrence is then kept.
     *
     * The result is not updated when the lists change: this step must be run after the steps creating or replacing them.
     */
    class ConcatIndividualsStep : public Module {
        protected:
            /// Names of the concatenated lists.
            std::vector<std::string> lists;

            /// Name of the resulting list of individuals.
            std::string result;

            /// True to keep each individual only once.
            bool unique;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] lists names of the lists of individuals to concatenate, in this order.
             * \param[in] result name of the resulting list of individuals (it can be one of the concatenated lists, which is then replaced).
             * \param[in] unique true to keep only the first occurrence of each individual, identified by its ID.
             * \param[in] name name of the step (e.g. "ConcatCandidates").
             * \throw std::runtime_error if there is no list to concatenate.
             */
            ConcatIndividualsStep(std::vector<std::string> lists, std::string result, bool unique = false, std::string name = "ConcatIndividuals")
                : Module(std::move(name)), lists{std::move(lists)}, result{std::move(result)}, unique{unique}
            {
                if(this->lists.empty()) {
                    throw std::runtime_error("Evolution::ConcatIndividualsStep: the lists cannot be empty");
                }
                for(const std::string& key: this->lists) {
                    this->require(key);
                }
                this->provide(this->result);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the names of the concatenated lists.
            const std::vector<std::string>& getLists() const { return this->lists; }

            /// Return the name of the resulting list of individuals.
            const std::string& getResult() const { return this->result; }

            /// Return true if each individual is kept only once.
            bool isUnique() const { return this->unique; }
    };

}; // namespace Evolution

#endif // EVOLUTION_CONCAT_INDIVIDUALS_STEP_H
