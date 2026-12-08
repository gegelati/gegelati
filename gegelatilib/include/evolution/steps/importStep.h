#ifndef EVOLUTION_IMPORT_STEP_H
#define EVOLUTION_IMPORT_STEP_H

#include <memory>
#include <set>
#include <string>

#include "representations/representation.h"
#include "individual.h"
#include "evolution/module.h"
#include "file/populationDotImporter.h"

namespace Evolution {

    /**
     * \brief Step creating the random individuals of a population, with the generator found in the data.
     */
    class ImportStep : public Module {
        protected:
            /// Individuals created.
            std::string individuals;
            
            /// Path of the file to import.
            std::string dotfile;

            /// Name of the representation of the individuals, a component of the data (const Representations::Representation).
            std::vector<std::string> representations;

            /// Name of the representation of the member individuals, a component of the data (const Representations::Representation).
            std::string memberRepresentation;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] individuals name of the created individuals.
             * \param[in] dotfile path to the .dot file.
             * \param[in] representations vector of representations name present in the file, stored in the data as a const Representations::Representation.
             * \param[in] name name of the step.
             */
            ImportStep(std::string individuals, std::string dotfile, std::vector<std::string> representations, std::string name = "Import");

            /// Inherited from Module
            virtual void apply(EvolutionData& state) override;
    };

}; // namespace Evolution

#endif // EVOLUTION_IMPORT_STEP_H