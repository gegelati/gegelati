#include "evolution/steps/testBestStep.h"

#include <map>
#include <memory>
#include <vector>

#include "evaluation/problem.h"
#include "util/individualUtils.h"

std::string Evolution::TestBestStep::details() const
{
    return std::to_string(this->nbIterations) + " iterations" + (this->render ? ", rendered" : "");
}

void Evolution::TestBestStep::apply(EvolutionData& data)
{
    // Get the data.
    const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals);
    const std::map<uint64_t, double>& fitnessValues = *data.get<std::map<uint64_t, double>>(this->fitness);
    const Evaluation::Problem& testProblem = *data.get<Evaluation::Problem>(this->problem);

    // Test the best individual, if there is one.
    const std::shared_ptr<const Individual> best =
        Util::bestIndividual(std::vector<std::shared_ptr<const Individual>>(list.begin(), list.end()), fitnessValues);
    if(best == nullptr) {
        return;
    }
    std::shared_ptr<double> testScore = std::make_shared<double>(testProblem.test(*best, this->nbIterations, this->render));

    // Store its score.
    data.set(this->score, std::move(testScore));
}
