
#ifndef NOVELTY_SEARCH_ASSIGNER_H
#define NOVELTY_SEARCH_ASSIGNER_H

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <vector>

#include "fitnessAssignment/assigner.h"
#include "fitnessAssignment/noveltyDescriptors/descriptor.h"

 namespace FitnessAssignment {

    /**
     * \brief Distances between every pair of individuals, in a dense matrix.
     */
    struct DistanceMatrix {
        /// IDs of the individuals, in increasing order: the index of an individual is its row and its column.
        std::vector<uint64_t> ids;

        /// Distances, row by row: values[i * ids.size() + j] is the distance between ids[i] and ids[j].
        std::vector<double> values;

        /// Return the distance between two individuals. \throw std::out_of_range if an individual is not in the matrix.
        double at(uint64_t x, uint64_t y) const {
            return this->values.at(this->indexOf(x) * this->ids.size() + this->indexOf(y));
        }

        /// Return the index of an individual. \throw std::out_of_range if the individual is not in the matrix.
        size_t indexOf(uint64_t id) const {
            const auto it = std::lower_bound(this->ids.begin(), this->ids.end(), id);
            if(it == this->ids.end() || *it != id) {
                throw std::out_of_range("FitnessAssignment::DistanceMatrix: unknown individual " + std::to_string(id));
            }
            return static_cast<size_t>(it - this->ids.begin());
        }
    };

    /**
     * \brief Assigner for novelty search: the fitness of an individual is the average
     * distance between its descriptor and the descriptors of its nearest neighbors.
     */
    class NoveltySearchAssigner : public Assigner{
        protected:
        
            /// @brief The number of neighbors.
            size_t nbNeighbors; 

            /// @brief The function mapping the metrics of an individual to its descriptor values.
            std::shared_ptr<const Descriptors::Descriptor> descriptor;
        public:

            /**
             * \brief Default constructor
             *
             * \param[in] nbNeighbors the number of neighbors to measure.
             * \param[in] descriptor the function mapping the metrics of an individual to its descriptor values.
             * \param[in] metricHash hash of the metric the assigner reads, given to the descriptor.
             * \param[in] name name of the assigner, used to print and identify it (see Util::Named).
             */
            NoveltySearchAssigner(size_t nbNeighbors, std::shared_ptr<const Descriptors::Descriptor> descriptor, uint64_t metricHash, std::string name = "NoveltySearchAssigner")
                : Assigner(metricHash, std::move(name)), nbNeighbors{nbNeighbors}, descriptor{std::move(descriptor)} {
                if(this->descriptor == nullptr) {
                    throw std::invalid_argument("FitnessAssignment::NoveltySearchAssigner: the descriptor should not be null.");
                }
            };

            /// Return the number of neighbors of the novelty score.
            size_t getNbNeighbors() const { return this->nbNeighbors; }

            /// Return the descriptor.
            const Descriptors::Descriptor& getDescriptor() const { return *this->descriptor; }

            /// Inherited from Named, adds the number of neighbors and the details of the descriptor.
            virtual std::string getDetails() const override
            {
                return this->getName() + "(" + std::to_string(this->nbNeighbors) + " neighbors, " + this->descriptor->getDetails() + ")";
            }


            /**
             * \brief Compute the descriptor values of the individuals with the descriptor.
             *
             * \param[in] individualMetrics the metrics of each individual, indexed by individual ID.
             *
             * \return A map of each individual ID with the descriptor values. ID is used to reduce memory coset and increase lisibility
             */
            virtual std::map<uint64_t, std::vector<double>> computeDescriptors(
                const std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>& individualMetrics) const;
            
            /**
             * \brief Compute the distances between every individuals based on their descriptors values
             * 
             * \param[in] descriptors the map of descriptor values;
             * 
             * \return the matrix of the distances between every pair of individuals (zero between an individual and itself)
             */
            virtual DistanceMatrix computeDistances(const std::map<uint64_t, std::vector<double>>& descriptors) const;

            /**
             * \brief compute the N nearest neighbors of every individual based on the distances matrix.
             * 
             * \param[in] distances the distances matrix
             */
            virtual std::map<uint64_t, std::vector<uint64_t>> computeNeighbors(const DistanceMatrix& distances) const;

            /**
             * \brief Compute novelty scores based on the distances
             * 
             * \param[in] distances the distances matrix
             * \param[in] neighbors the neighbors of each individual
             */
            virtual std::map<uint64_t, double> computeNoveltyScores(
                const DistanceMatrix& distances,
                const std::map<uint64_t, std::vector<uint64_t>>& neighbors) const;

            /**
             * \brief method ranking the individuals based on their average metric value over iterations
             * 
             * \param[in] individualMetrics the metrics of each individual, indexed by individual ID.
             * \return the fitness of each individual, indexed by individual ID.
             */
            virtual std::map<uint64_t, double> assignFitness(
                const std::map<uint64_t, std::unique_ptr<Metrics::MetricMap>>& individualMetrics) const override;
    };
};

#endif // NOVELTY_SEARCH_ASSIGNER_H