#ifndef EVOLUTION_STEPS_TPG_STEPS_H
#define EVOLUTION_STEPS_TPG_STEPS_H

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "dimensions/requirement.h"
#include "evaluation/dataset.h"
#include "individual.h"
#include "metrics/metricMap.h"
#include "evolution/module.h"
#include "evolution/steps/logColumnStep.h"
#include "mutation/mutator.h"
#include "representations/TPG.h"
#include "representations/representation.h"

namespace Evolution {

    /**
     * \brief Step building the generator of the genotypes of TPG vertices, stored in the data.
     *
     * The member of a node is created with the member mutator and the member generator and, if there is an archive, must answer differently from the
     * existing members on it. Its destination is an action or, if the current vertices are given, sometimes one of them.
     * New vertices start with the minimum number of nodes of the TPG representation.
     */
    class UpdateGeneratorStep : public Module {
        protected:
            /// Name of the built generator, a GraphBased::GenotypeGenerator.
            std::string generator;

            /// Name of the representation of the vertices, a component of the data (const Representations::Representation, a Representations::TPG).
            std::string representation;

            /// Name of the representation of the members, a component of the data (const Representations::Representation).
            std::string memberRepresentation;

            /// Name of the mutator of the members, a component of the data (Mutation::Mutator).
            std::string memberMutator;

            /// Name of the archive (an Evaluation::DataSet), empty for none.
            std::string archive;

            /// Name of the roots whose vertices can be destinations (a list of mutable individuals), empty for actions only.
            std::string vertices;

            /// Probability that the destination of a node is a team rather than an action, when there are teams.
            double teamDestinationProbability;

            /// Name of the generator of the genotypes of the members (a GraphBased::GenotypeGenerator), empty for the naive one of their representation.
            std::string memberGenerator;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] generator name of the built generator.
             * \param[in] representation name of the representation of the vertices, a Representations::TPG.
             * \param[in] memberRepresentation name of the representation of the members.
             * \param[in] memberMutator name of the mutator of the members.
             * \param[in] archive name of the archive on which new members must answer differently, empty for none.
             * \param[in] vertices name of the roots whose vertices can be destinations, empty for actions only.
             * \param[in] teamDestinationProbability probability that the destination of a node is a team rather than an action (1 - teamDestinationProbability).
             * \param[in] memberGenerator name of the generator of the genotypes of the members, empty for the naive generator of the constraint of their representation.
             * \param[in] name name of the step.
             */
            UpdateGeneratorStep(std::string generator, std::string representation, std::string memberRepresentation, std::string memberMutator,
                                std::string archive = "", std::string vertices = "", double teamDestinationProbability = 0.005,
                                std::string memberGenerator = "", std::string name = "UpdateGenerator")
                : Module(std::move(name)), generator{std::move(generator)}, representation{std::move(representation)},
                  memberRepresentation{std::move(memberRepresentation)}, memberMutator{std::move(memberMutator)}, archive{std::move(archive)}, vertices{std::move(vertices)},
                  teamDestinationProbability{teamDestinationProbability}, memberGenerator{std::move(memberGenerator)}
            {
                this->require(this->representation);
                this->require(this->memberRepresentation);
                this->require(this->memberMutator);
                if(!this->archive.empty()) {
                    this->require(this->archive);
                }
                if(!this->vertices.empty()) {
                    this->require(this->vertices);
                }
                if(!this->memberGenerator.empty()) {
                    this->require(this->memberGenerator);
                }
                this->provide(this->generator);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the built generator, a GraphBased::GenotypeGenerator.
            const std::string& getGenerator() const { return this->generator; }

            /// Return the name of the representation of the vertices, a component of the data (const Representations::Representation, a Representations::TPG).
            const std::string& getRepresentation() const { return this->representation; }

            /// Return the name of the representation of the members, a component of the data (const Representations::Representation).
            const std::string& getMemberRepresentation() const { return this->memberRepresentation; }

            /// Return the name of the mutator of the members, a component of the data (Mutation::Mutator).
            const std::string& getMemberMutator() const { return this->memberMutator; }

            /// Return the name of the archive (an Evaluation::DataSet), empty for none.
            const std::string& getArchive() const { return this->archive; }

            /// Return the name of the roots whose vertices can be destinations (a list of mutable individuals), empty for actions only.
            const std::string& getVertices() const { return this->vertices; }

            /// Return the probability that the destination of a node is a team rather than an action, when there are teams.
            double getTeamDestinationProbability() const { return this->teamDestinationProbability; }

            /// Return the name of the generator of the genotypes of the members (a GraphBased::GenotypeGenerator), empty for the naive one of their representation.
            const std::string& getMemberGenerator() const { return this->memberGenerator; }
    };

    /**
     * \brief Step creating an empty archive of inputs and of the answers of the members.
     *
     * It must be run at the beginning of the initialization, before the steps creating members from the archive.
     */
    class CreateArchiveStep : public Module {
        protected:
            /// Name of the created archive, an Evaluation::DataSet.
            std::string archive;

            /// Name of the representation whose inputs are stored in the archive, a Representations::Representation.
            std::string representation;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] archive name of the created archive, an Evaluation::DataSet.
             * \param[in] representation name of the representation whose inputs are stored in the archive (e.g. the TPG).
             * \param[in] name name of the step.
             */
            CreateArchiveStep(std::string archive, std::string representation, std::string name = "CreateArchive")
                : Module(std::move(name)), archive{std::move(archive)}, representation{std::move(representation)}
            {
                this->require(this->representation);
                this->provide(this->archive);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the created archive, an Evaluation::DataSet.
            const std::string& getArchive() const { return this->archive; }

            /// Return the name of the representation whose inputs are stored in the archive, a Representations::Representation.
            const std::string& getRepresentation() const { return this->representation; }
    };

    /**
     * \brief Step maintaining the archive of inputs and of the answers of the members of the roots on these inputs.
     *
     * The archive is used to measure the novelty of mutated members: a member must answer differently
     * from the existing ones on the archive. The step must be run during the initialization and at each generation.
     *
     * Inputs are sampled from the InputMetric of the metrics of the roots. If the archive is fixed, it is only sampled
     * during the initialization, and only the answers are updated afterwards.
     *
     * The step throws std::runtime_error when it samples inputs if the roots were evaluated without this InputMetric, or with other settings.
     */
    class UpdateArchiveStep : public Module {
        protected:
            /// Name of the roots whose members answer, a list of individuals.
            std::string roots;

            /// Name of the metrics from which inputs are sampled, a metrics map.
            std::string metrics;

            /// Hash of the metric of the inputs in the metrics, a Metrics::InputMetric (see Metrics::Metric::hash).
            uint64_t inputMetric;

            /// Name of the updated archive, an Evaluation::DataSet.
            std::string archive;

            /// Name of the representation of the members, a component of the data (const Representations::Representation).
            std::string memberRepresentation;

            /// Maximum number of samples stored in the archive.
            size_t archiveSize;

            /// Indicates if the inputs of the archive are fixed after the initialization.
            bool isArchiveFixed;

            /**
             * \brief Compute the answer of members on inputs.
             *
             * \param[in] inputs the inputs of the members.
             * \param[in] members the members answering.
             * \return an array containing the answer of each member.
             */
            static Data::DataValue computeMemberAnswer(const std::vector<Data::DataValue>& inputs, const std::vector<std::shared_ptr<const Individual>>& members);

            /// Sample new inputs from the metrics of the roots, and compute the answers of the members.
            void updateArchive(EvolutionData& data, Evaluation::DataSet& archive) const;

            /// Update the answers of the members on the inputs already in the archive.
            void updateArchiveOutputs(EvolutionData& data, Evaluation::DataSet& archive) const;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] roots name of the roots whose members answer, a list of individuals.
             * \param[in] metrics name of the metrics from which inputs are sampled, a metrics map. Only the metrics of the roots are used.
             * \param[in] inputMetric hash of the metric of the inputs in the metrics, a Metrics::InputMetric such as a Metrics::SampledInputMetric.
             * \param[in] archive name of the updated archive, created by a CreateArchiveStep.
             * \param[in] memberRepresentation name of the representation of the members, stored in the data.
             * \param[in] archiveSize maximum number of samples stored in the archive.
             * \param[in] isArchiveFixed indicates if the inputs of the archive are fixed after the initialization.
             * \param[in] name name of the step.
             */
            UpdateArchiveStep(std::string roots, std::string metrics, uint64_t inputMetric, std::string archive, std::string memberRepresentation,
                              size_t archiveSize, bool isArchiveFixed, std::string name = "UpdateArchive")
                : Module(std::move(name)), roots{std::move(roots)}, metrics{std::move(metrics)}, inputMetric{inputMetric}, archive{std::move(archive)},
                  memberRepresentation{std::move(memberRepresentation)}, archiveSize{archiveSize}, isArchiveFixed{isArchiveFixed}
            {
                this->require(this->roots);
                this->require(this->metrics);
                this->require(this->archive);
                this->require(this->memberRepresentation);
            }

            /// Inherited from Module
            virtual std::string details() const override;
            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the roots whose members answer, a list of individuals.
            const std::string& getRoots() const { return this->roots; }

            /// Return the name of the metrics from which inputs are sampled, a metrics map.
            const std::string& getMetrics() const { return this->metrics; }

            /// Return the hash of the metric of the inputs in the metrics, a Metrics::InputMetric (see Metrics::Metric::hash).
            uint64_t getInputMetric() const { return this->inputMetric; }

            /// Return the name of the updated archive, an Evaluation::DataSet.
            const std::string& getArchive() const { return this->archive; }

            /// Return the name of the representation of the members, a component of the data (const Representations::Representation).
            const std::string& getMemberRepresentation() const { return this->memberRepresentation; }

            /// Return the maximum number of samples stored in the archive.
            size_t getArchiveSize() const { return this->archiveSize; }

            /// Return true if the inputs of the archive are fixed after the initialization.
            bool hasFixedArchive() const { return this->isArchiveFixed; }
    };

    /**
     * \brief Step removing from the roots of TPG graphs the vertices referenced by other roots.
     *
     * A vertex referenced by a tangled connection of a root is not a root anymore: it is protected, and removed
     * from the roots as long as one of its aggregators is still reachable from the roots. When its last aggregator
     * disappears, it comes back in the roots.
     *
     * The protected vertices and their aggregators are data of the evolution, created empty when the step runs
     * during the initialization. The step keeps nothing, so the evolution can be resumed from its data.
     */
    class ProtectAggregatedStep : public Module {
        protected:
            /// Name of the roots, a list of individuals.
            std::string roots;

            /// Name of the protected vertices, indexed by ID.
            std::string protectedVertices;

            /// Name of the IDs of the aggregators of each protected vertex.
            std::string aggregators;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] roots name of the roots, a list of individuals (e.g. the individuals of a population).
             * \param[in] protectedVertices name of the protected vertices, created by the step during the initialization.
             * \param[in] aggregators name of the aggregators of the protected vertices, created by the step during the initialization.
             * \param[in] name name of the step.
             */
            ProtectAggregatedStep(std::string roots, std::string protectedVertices,
                                  std::string aggregators, std::string name = "ProtectAggregated")
                : Module(std::move(name)), roots{std::move(roots)}, protectedVertices{std::move(protectedVertices)}, aggregators{std::move(aggregators)}
            {
                this->require(this->roots);
                this->provide(this->roots);
                this->provide(this->protectedVertices);
                this->provide(this->aggregators);
            }

            /// Inherited from Module
            virtual void apply(EvolutionData& data) override;

            /// Return the name of the roots, a list of individuals.
            const std::string& getRoots() const { return this->roots; }

            /// Return the name of the protected vertices, indexed by ID.
            const std::string& getProtectedVertices() const { return this->protectedVertices; }

            /// Return the name of the IDs of the aggregators of each protected vertex.
            const std::string& getAggregators() const { return this->aggregators; }
    };

    /// Column of a log showing the number of vertices of the graphs of a list of roots (see getAllVertices).
    class NbVerticesColumn : public LogColumnStep {
        protected:
            /// Name of the roots, a list of individuals.
            std::string roots;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] roots name of the roots, a list of individuals (e.g. the individuals of a population).
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            explicit NbVerticesColumn(std::string roots, std::string name = "NbVertex", int precision = 0)
                : LogColumnStep(std::move(name), precision, std::set<std::string>{roots}), roots{std::move(roots)}
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;

            /// Return the name of the roots, a list of individuals.
            const std::string& getRoots() const { return this->roots; }
    };

    /// Column of a log showing the number of members of the graphs of a list of roots: their vertices of the member representation (see getMembersOf).
    class NbMembersColumn : public LogColumnStep {
        protected:
            /// Name of the roots, a list of individuals.
            std::string roots;

            /// Name of the representation of the members.
            std::string memberRepresentation;

        public:
            /**
             * \brief Constructor.
             *
             * \param[in] roots name of the roots, a list of individuals (e.g. the individuals of a population).
             * \param[in] memberRepresentation name of the representation of the members.
             * \param[in] name heading of the column.
             * \param[in] precision number of digits after the decimal point.
             */
            NbMembersColumn(std::string roots, std::string memberRepresentation, std::string name = "NbMember", int precision = 0)
                : LogColumnStep(std::move(name), precision, std::set<std::string>{roots, memberRepresentation}), roots{std::move(roots)},
                  memberRepresentation{std::move(memberRepresentation)}
            {
            }

            /// Inherited from LogColumnStep
            virtual double computeValue(const EvolutionData& data) override;

            /// Return the name of the roots, a list of individuals.
            const std::string& getRoots() const { return this->roots; }

            /// Return the name of the representation of the members.
            const std::string& getMemberRepresentation() const { return this->memberRepresentation; }
    };

}; // namespace Evolution

#endif // EVOLUTION_STEPS_TPG_STEPS_H
