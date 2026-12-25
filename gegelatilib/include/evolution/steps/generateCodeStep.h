#ifndef EVOLUTION_GENERATE_CODE_STEP_H
#define EVOLUTION_GENERATE_CODE_STEP_H

#include <optional>
#include <string>
#include <utility>

#include "evolution/module.h"

namespace Evolution {

    /**
     * \brief Step generating the C code of a list of individuals, or only of its best individual, in a folder (see File::CodeGeneration).
     *
     * It is usually put in the finalization of the evolution (see Module::setFinalization), as only the last code is needed. The files of the folder
     * with the same names are replaced. Nothing is written when there is no individual: the list is empty, or only the best one is exported and none has a fitness.
     */
    class GenerateCodeStep : public Module {
        protected:
            /// Name of the exported individuals.
            std::string individuals;

            /// Path of the folder.
            std::string folderPath;

            /// Name of the fitness ranking the individuals to only export the best one, none to export them all.
            std::optional<std::string> bestFitness;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] individuals name of the exported individuals, a list of individuals.
             * \param[in] folderPath path of the folder, created if needed.
             * \param[in] bestFitness name of a fitness to only export the best individual, none to export them all.
             * \param[in] name name of the step.
             */
            GenerateCodeStep(std::string individuals, std::string folderPath, std::optional<std::string> bestFitness = std::nullopt, std::string name = "GenerateCode")
                : Module(std::move(name)), individuals{std::move(individuals)}, folderPath{std::move(folderPath)}, bestFitness{std::move(bestFitness)}
            {
                this->require(this->individuals);
                if(this->bestFitness.has_value()) {
                    this->require(*this->bestFitness);
                }
            }

            /**
             * \brief Inherited from Module
             *
             * \throw std::runtime_error if an individual cannot be written in C, e.g. if an instruction has no print template, or if a file cannot be
             * written.
             */
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the exported individuals.
            const std::string& getIndividuals() const { return this->individuals; }

            /// Return the path of the folder.
            const std::string& getFolderPath() const { return this->folderPath; }

            /// Return the name of the fitness ranking the individuals to only export the best one, none to export them all.
            const std::optional<std::string>& getBestFitness() const { return this->bestFitness; }
    };

}; // namespace Evolution

#endif // EVOLUTION_GENERATE_CODE_STEP_H
