#include "evolution/steps/exportStep.h"

#include <memory>
#include <vector>

#include "file/populationDotExporter.h"
#include "util/individualUtils.h"

void Evolution::ExportStep::apply(EvolutionData& data)
{
    if(data.generation == EvolutionData::initGeneration) {
        return;
    }

    // Get the data. The fitness is optional: without it, the best individual is not exported.
    const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals);
    const bool exportBest = this->bestFitness.has_value();
    if(exportBest && !data.has(*this->bestFitness)) {
        return;
    }
    const std::shared_ptr<const std::map<uint64_t, double>> fitnessValues
        = exportBest ? data.get<std::map<uint64_t, double>>(*this->bestFitness) : nullptr;

    // Choose the exported individuals: the best one, or all of them.
    std::vector<std::shared_ptr<const Individual>> exported(list.begin(), list.end());
    if(exportBest) {
        const std::shared_ptr<const Individual> best = Util::bestIndividual(exported, *fitnessValues);
        if(best == nullptr) {
            return;
        }
        exported = {best};
    }

    // Write them in a file: nothing is stored in the data.
    const std::string path = this->filePath + (this->oneFilePerGeneration ? std::to_string(data.generation) : "") + ".dot";
    File::PopulationDotExporter::exportToFile(path, exported);
}
