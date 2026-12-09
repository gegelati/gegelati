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
    const std::vector<std::shared_ptr<Individual>>& list = *data.get<std::vector<std::shared_ptr<Individual>>>(this->individuals);
    const std::shared_ptr<const Individual> best =
        Util::bestIndividual(std::vector<std::shared_ptr<const Individual>>(list.begin(), list.end()), *data.get<std::map<uint64_t, double>>(this->fitness));
    if(best == nullptr) {
        return;
    }

    const Evaluation::Problem& testProblem = *data.get<Evaluation::Problem>(this->problem);
    data.set(this->score, std::make_shared<double>(testProblem.test(*best, this->nbIterations, this->render)));
}
