#include "evolution/steps/generateCodeStep.h"

#include <map>
#include <memory>
#include <vector>

#include "file/codeGeneration.h"
#include "util/individualUtils.h"

void Evolution::GenerateCodeStep::apply(EvolutionData& data)
{
    // Choose the exported individuals: the best one, or all of them.
    const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals);
    std::vector<std::shared_ptr<const Individual>> exported(list.begin(), list.end());
    if(this->bestFitness.has_value()) {
        const std::shared_ptr<const Individual> best = Util::bestIndividual(exported, *data.get<std::map<uint64_t, double>>(*this->bestFitness));
        exported.clear();
        if(best != nullptr) {
            exported.push_back(best);
        }
    }
    if(exported.empty()) {
        return;
    }

    // Write their code in the folder: nothing is stored in the data.
    File::CodeGeneration::exportToFolder(this->folderPath, exported);
}
