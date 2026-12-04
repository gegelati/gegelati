#include "evolution/steps/assignFitnessStep.h"

void Evolution::AssignFitnessStep::apply(EvolutionData& data)
{
    const FitnessAssignment::Assigner& usedAssigner = *data.get<FitnessAssignment::Assigner>(this->assigner);
    data.set(this->fitness, std::make_shared<std::map<uint64_t, double>>(
        usedAssigner.assignFitness(*data.get<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>(this->metrics))));
}
