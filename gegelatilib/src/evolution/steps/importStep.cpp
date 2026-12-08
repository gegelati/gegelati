#include "evolution/steps/importStep.h"

#include <stdexcept>

Evolution::ImportStep::ImportStep(std::string individuals, std::string dotfile, std::vector<std::string> representations, std::string name)
    : Module(std::move(name)), individuals{std::move(individuals)}, dotfile{std::move(dotfile)}, representations{std::move(representations)}
{
    for (int i = 0; i < this->representations.size(); i++) {
        this->require(this->representations[i]);
    }
    this->provide(this->individuals);
}

void Evolution::ImportStep::apply(EvolutionData& state)
{
    std::vector<std::shared_ptr<const Representations::Representation>> import_representations;
    for (int i = 0; i < this->representations.size(); i++) {
        import_representations.push_back(state.get<const Representations::Representation>(this->representations[i]));
    }
    File::PopulationDotImporter importer;
    std::vector<std::shared_ptr<Individual>> individuals = importer.importFromFile(this->dotfile, import_representations);
    state.set(this->individuals, std::make_shared<std::vector<std::shared_ptr<Individual>>>(std::move(individuals)));
}
