/**
 * Copyright or © or Copr. IETR/INSA - Rennes (2019 - 2021) :
 *
 * Karol Desnos <kdesnos@insa-rennes.fr> (2019 - 2021)
 *
 * GEGELATI is an open-source reinforcement learning framework for training
 * artificial intelligence based on Tangled Program Graphs (TPGs).
 *
 * This software is governed by the CeCILL-C license under French law and
 * abiding by the rules of distribution of free software. You can use,
 * modify and/ or redistribute the software under the terms of the CeCILL-C
 * license as circulated by CEA, CNRS and INRIA at the following URL
 * "http://www.cecill.info".
 *
 * As a counterpart to the access to the source code and rights to copy,
 * modify and redistribute granted by the license, users are provided only
 * with a limited warranty and the software's author, the holder of the
 * economic rights, and the successive licensors have only limited
 * liability.
 *
 * In this respect, the user's attention is drawn to the risks associated
 * with loading, using, modifying and/or developing or reproducing the
 * software by the user in light of its specific status of free software,
 * that may mean that it is complicated to manipulate, and that also
 * therefore means that it is reserved for developers and experienced
 * professionals having in-depth computer knowledge. Users are therefore
 * encouraged to load and test the software's suitability as regards their
 * requirements in conditions enabling the security of their systems and/or
 * data to be ensured and, more generally, to use and operate it in the
 * same conditions as regards security.
 *
 * The fact that you are presently reading this means that you have had
 * knowledge of the CeCILL-C license and that you accept its terms.
 */

#include "rng/rng.h"

#include <cmath>
#include <limits>

void RNG::RNG::setSeed(uint64_t seed)
{
    this->engine->seed(seed);
}

uint64_t RNG::RNG::getUnsignedInt64(uint64_t min, uint64_t max)
{
    uniform_int_distribution<uint64_t> distribution(min, max);
    return distribution(*this->engine);
}

int32_t RNG::RNG::getInt32(int32_t min, int32_t max)
{
    uniform_int_distribution<int32_t> distribution(min, max);
    return distribution(*this->engine);
}

double RNG::RNG::getDouble(double min, double max)
{
    uniform_real_distribution<double> distribution(min, max);
    return distribution(*this->engine);
}

double RNG::RNG::getGaussian(double mean, double standardDeviation)
{
    // The first number cannot be zero: its logarithm would be infinite.
    const double pi = 3.14159265358979323846;
    const double radius = std::sqrt(-2.0 * std::log(this->getDouble(std::numeric_limits<double>::min(), 1.0)));
    const double angle = 2.0 * pi * this->getDouble(0.0, 1.0);
    return mean + standardDeviation * radius * std::cos(angle);
}
