#ifndef DATASET_H
#define DATASET_H


#include "data/dataValue.h"
#include "dimensions/requirement.h"

namespace Evaluation {
    
    /**
     * \brief List of samples, each with its inputs and its expected output.
     *
     * A dataset does not know what it is used for: the PredictionProblem is given one dataset for the training, one for the
     * validation and one for the testing.
     */
    class DataSet {

        protected:
            /// Samples: the inputs and the expected output of each sample.
            std::vector<std::pair<std::vector<Data::DataValue>, Data::DataValue>> samples;

            /// Input dimensions
            std::vector<Dimensions::Requirement> inputDimensions;

            /// Output dimension
            Dimensions::Requirement outputDimension;

        public: 
            /**
             * \brief Constructor for empty DataSet.
             *
             * \param[in] inputDimensions the dimensions of the input sources.
             * \param[in] outputDimension the dimensions of the output source.
             */
            DataSet(const std::vector<Dimensions::Requirement>& inputDimensions, const Dimensions::Requirement& outputDimension)
                : inputDimensions(inputDimensions), outputDimension(outputDimension) {};

            /**
             * \brief Constructor for DataSet with defined data.
             *
             * \param[in] inputDimensions the dimensions of the input sources.
             * \param[in] outputDimension the dimensions of the output source.
             * \param[in] data predifined data
             */
            DataSet(const std::vector<Dimensions::Requirement>& inputDimensions, const Dimensions::Requirement& outputDimension,
                    std::vector<std::pair<std::vector<Data::DataValue>, Data::DataValue>> data)
                : inputDimensions(inputDimensions), outputDimension(outputDimension) {
                    // Add data
                    for(auto& [inputs, output]: data) {
                        this->addData(std::move(inputs), std::move(output));
                    }
                };

            /// Default destructor for polymorphism
            virtual ~DataSet() = default;

            /**
             * \brief get the input dimensions of the dataset.
             */
            virtual const std::vector<Dimensions::Requirement>& getInputDimensions() const;

            /**
             * \brief get the output dimension of the dataset.
             */
            virtual const Dimensions::Requirement& getOutputDimension() const;

            /**
             * \brief Add a sample to the dataset.
             * 
             * \param[in] inputs the inputs added.
             * \param[in] output the corresponding output
             *
             * \throw std::runtime_error if either the inputs or output are not compatible with the dimensions.
             */
            virtual void addData(std::vector<Data::DataValue> inputs, Data::DataValue output);

            /**
             * \brief Remove the data at specified index.
             * \param[in] index index required.
             */
            virtual void removeData(size_t index);

            /**
             * \brief Redefined the output at given index;
             * \param[in] index index required.
             * \param[in] output the corresponding output
             */
            virtual void setOutputAt(size_t index, Data::DataValue output);

            /**
             * \brief Return the number of samples.
             */
            virtual size_t size() const;

            /**
             * \brief Return the inputs at the specified index of the dataset.
             * \param[in] index index required.
             */
            virtual const std::vector<Data::DataValue>& getInputsAt(size_t index) const;

            /**
             * \brief Return the output at the specified index of the dataset.
             * \param[in] index index required.
             */
            virtual const Data::DataValue& getOutputAt(size_t index) const;

            /**
             * \brief Return a string of the dataset with the required indices. Default print only the five first values.
             * 
             * \param[in] end end index of the dataset to print initially set to 5.
             * \param[in] start starting index of the dataset to print.
             */
            virtual std::string toString(size_t end = 5, size_t start = 0) const;
    };
};

#endif