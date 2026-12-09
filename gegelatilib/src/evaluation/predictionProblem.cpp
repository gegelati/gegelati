
#include "evaluation/predictionProblem.h"

#include <algorithm>
#include <stdexcept>

#include "metrics/predictionMetric.h"
#include "rng/rng.h"


Evaluation::PredictionProblem::PredictionProblem(
  std::shared_ptr<const DataSet> trainingData, std::shared_ptr<const DataSet> validationData,
  std::shared_ptr<const DataSet> testingData, uint64_t problemSeed, std::string name)
  : Problem(trainingData->getInputDimensions(), trainingData->getOutputDimension(), problemSeed, std::move(name))
{
  this->dataSets[Mode::TRAINING] = trainingData;
  if(validationData != nullptr) {
    this->dataSets[Mode::VALIDATION] = validationData;
  }
  if(testingData != nullptr) {
    this->dataSets[Mode::TESTING] = testingData;
  }

  for(const auto& [mode, dataSet]: this->dataSets) {
    if(dataSet->getInputDimensions() != this->inputDimensions || dataSet->getOutputDimension() != this->outputDimension) {
      throw std::runtime_error("Evaluation::PredictionProblem: the " + modeName(mode) + " data do not have the same dimensions as the training data");
    }
  }
}

std::string Evaluation::PredictionProblem::getDetails() const
{
  std::string sizes;
  for(const auto& [mode, dataSet]: this->dataSets) {
    sizes += (sizes.empty() ? "" : ", ") + std::to_string(dataSet->size()) + " " + modeName(mode);
  }
  return this->getName() + "(" + sizes + " samples)";
}

std::unique_ptr<Evaluation::Problem> Evaluation::PredictionProblem::cloneUniquePtr() const
{
  return std::make_unique<Evaluation::PredictionProblem>(*this);
}

bool Evaluation::PredictionProblem::isCopyable() const
{
  return true;
}

std::set<uint64_t> Evaluation::PredictionProblem::computeEvaluationHashes(
  uint64_t nbIterations, uint64_t generationNumber, Mode mode,
  uint64_t problemSeed) const
{
  std::set<uint64_t> hashes;
  if(nbIterations == 0) {
    return hashes;
  }
  if(this->dataSets.count(mode) == 0 || this->dataSets.at(mode)->size() == 0) {
    throw std::runtime_error("Evaluation::PredictionProblem: the problem has no " + modeName(mode) + " data to evaluate on");
  }

  // The same seed always draws the same samples.
  Util::Hash<uint64_t> hasher;
  uint64_t seed = hasher(static_cast<int>(mode)) ^ hasher(problemSeed);
  if(mode == Mode::TRAINING) {
    // The training samples change at each generation, the validation and testing samples do not.
    seed = hasher(generationNumber) ^ seed;
  }
  RNG::RNG rng(seed);

  // The samples of the previous modes are numbered first.
  uint64_t firstSample = 0;
  for(const auto& [previousMode, dataSet]: this->dataSets) {
    if(previousMode < mode) {
      firstSample += dataSet->size();
    }
  }

  // Draw different samples, with a single draw for each (Floyd's algorithm).
  const uint64_t nbSamples = this->dataSets.at(mode)->size();
  for(uint64_t last = nbSamples - std::min(nbIterations, nbSamples); last < nbSamples; last++) {
    const uint64_t drawn = rng.getUnsignedInt64(0, last);
    if(hashes.count(firstSample + drawn) == 0) {
      hashes.insert(firstSample + drawn);
    } else {
      // The sample is already drawn: take the last one, which could not be drawn before.
      hashes.insert(firstSample + last);
    }
  }
  return hashes;
}

const std::vector<Data::DataValue>& Evaluation::PredictionProblem::getInputsAt(uint64_t hash) const
{
  uint64_t index = hash;
  for(const auto& [mode, dataSet]: this->dataSets) {
    if(index < dataSet->size()) {
      return dataSet->getInputsAt(index);
    }
    index -= dataSet->size();
  }
  throw std::runtime_error("Evaluation::PredictionProblem::getInputsAt: no sample has the hash " + std::to_string(hash));
}

const Data::DataValue& Evaluation::PredictionProblem::getOutputAt(uint64_t hash) const
{
  uint64_t index = hash;
  for(const auto& [mode, dataSet]: this->dataSets) {
    if(index < dataSet->size()) {
      return dataSet->getOutputAt(index);
    }
    index -= dataSet->size();
  }
  throw std::runtime_error("Evaluation::PredictionProblem::getOutputAt: no sample has the hash " + std::to_string(hash));
}

std::unique_ptr<Metrics::Metric> Evaluation::PredictionProblem::getDefaultFitnessMetric() const
{
  return std::make_unique<Metrics::PredictionMetric>();
}

void Evaluation::PredictionProblem::extractMetrics(
  const Individual& individual, Metrics::MetricMap& metrics,
  const std::set<uint64_t>& hashes) const
{
  Util::Hash<uint64_t> hasher;

  // Identifies this set of samples: the metrics of the whole evaluation are stored under this hash.
  uint64_t evaluationHash = 0;

  for(const uint64_t& hash: hashes) {
    evaluationHash ^= hasher(hash);

    // Get input sources
    const std::vector<Data::DataValue>& inputSources = this->getInputsAt(hash);

    // Extract before execution (ex: for time measurement)
    metrics.extractBeforeExecution(hash, individual, inputSources, *this);

    // Execute the individual
    Data::DataValue executionReturn = individual.execute(inputSources);

    // extract after execution
    metrics.extractAfterExecution(hash, individual, executionReturn, *this);
  }

  // A single metric covers the whole loop over the hashes.
  metrics.extractionEnd(evaluationHash, individual, *this);
}

double Evaluation::PredictionProblem::test(const Individual& individual, size_t nbIterations, bool render) const
{
  if(render) {
    throw std::runtime_error("Evaluation::PredictionProblem::test: a prediction problem cannot be rendered");
  }
  if(nbIterations == 0) {
    throw std::invalid_argument("Evaluation::PredictionProblem::test: the individual must be tested on at least one sample");
  }

  const std::set<uint64_t> hashes = this->computeEvaluationHashes(nbIterations, 0, Mode::TESTING, this->problemSeed);
  size_t nbSuccess = 0;
  for(const uint64_t& hash: hashes) {
    if(individual.execute(this->getInputsAt(hash)) == this->getOutputAt(hash)) {
      nbSuccess++;
    }
  }
  return double(nbSuccess) / double(hashes.size());
}
