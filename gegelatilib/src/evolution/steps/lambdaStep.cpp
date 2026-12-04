#include "evolution/steps/lambdaStep.h"

void Evolution::LambdaStep::apply(EvolutionData& data)
{
    this->function(data);
}
