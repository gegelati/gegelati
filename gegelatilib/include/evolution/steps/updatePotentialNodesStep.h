#ifndef EVOLUTION_UPDATE_POTENTIAL_NODES_STEP_H
#define EVOLUTION_UPDATE_POTENTIAL_NODES_STEP_H

#include <string>
#include <utility>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step updating the individuals whose nodes are transferred by a Mutation::NodeTransferMutation.
     *
     * It must be run before the steps mutating with this mutation (see MutateStep). The mutation, found in the data, is updated
     * in place: it shares the individuals, and keeps them alive, until the next update.
     */
    class UpdatePotentialNodesStep : public Module {
        protected:
            /// Name of the individuals whose nodes can be transferred.
            std::string individuals;

            /// Name of the updated mutation, a component of the data (Mutation::Mutator, a Mutation::NodeTransferMutation).
            std::string mutator;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] individuals name of the individuals whose nodes can be transferred, a list of individuals (e.g. the individuals of a population).
             * \param[in] mutator name of the updated mutation, stored in the data as a Mutation::Mutator that is a Mutation::NodeTransferMutation.
             * \param[in] name name of the step.
             */
            UpdatePotentialNodesStep(std::string individuals, std::string mutator, std::string name = "UpdatePotentialNodes")
                : Module(std::move(name)), individuals{std::move(individuals)}, mutator{std::move(mutator)}
            {
                this->require(this->individuals);
                this->require(this->mutator);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the individuals whose nodes can be transferred.
            const std::string& getIndividuals() const { return this->individuals; }

            /// Return the name of the updated mutation, a component of the data (Mutation::Mutator, a Mutation::NodeTransferMutation).
            const std::string& getMutator() const { return this->mutator; }
    };

}; // namespace Evolution

#endif // EVOLUTION_UPDATE_POTENTIAL_NODES_STEP_H
