#include "evolution/steps/assignFitnessStep.h"

void Evolution::AssignFitnessStep::apply(EvolutionData& data)
{
    // Get the data.
    const FitnessAssignment::Assigner& usedAssigner
        = *data.get<FitnessAssignment::Assigner>(this->assigner);
    const std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>& evaluationResults
        = *data.get<std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>>(this->metrics);

    // Compute the fitness.
    std::shared_ptr<std::map<uint64_t, double>> assignedFitness
        = std::make_shared<std::map<uint64_t, double>>(usedAssigner.assignFitness(evaluationResults));

    // Store it.
    data.set(this->fitness, std::move(assignedFitness));
}
