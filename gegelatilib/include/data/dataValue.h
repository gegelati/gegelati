#ifndef DATA_VALUE_H
#define DATA_VALUE_H

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "data/dataConcept.h"
#include "data/dataView.h"

namespace Data {

    /**
     * \brief Owning data container with type-erased storage and full metadata.
     *
     * DataValue is the ownership-aware counterpart of DataView. It owns its buffer and
     * keeps a DataType descriptor that explains the logical shape, runtime element type,
     * and original source layout for subviews.
     *
    * The implementation deliberately separates the public API from the type-erased
     * storage model:
     * - the public class exposes factories and typed accessors,
     * - the storage logic lives in DataConcept and concrete models (a scalar or an N-dimensional array),
     * - non-template behavior is kept in the .cpp companion when needed.
     */
    class DataValue : public DataView {
    private:
        /// \brief Type-erased storage for the owned data.
        std::unique_ptr<detail::ValueConcept> storage;

        /// \brief Private constructor used by factory methods.
        /// \param[in] storage Type-erased storage that transfers ownership to this value.
        /// \param[in] type Metadata describing the stored data.
        DataValue(std::unique_ptr<detail::ValueConcept> storage, DataType type);

        /// \brief Creates an array that takes ownership of a buffer. All the arrays are created here.
        /// \param[in] buffer Elements of the array (row-major), as many as the product of the dimensions.
        /// \param[in] shape Type with the dimensions of the array. Its element type and its strides are not used.
        template <typename T>
        static DataValue fromBuffer(std::unique_ptr<T[]> buffer, const DataType& shape) {
            DataType type = DataType::type<T>();
            type.rank = shape.rank;
            type.dimensions = shape.dimensions;
            type.strides = DataType::rowMajorStrides(shape.dimensions, shape.rank);
            return DataValue(std::make_unique<detail::ArrayModel<T>>(std::move(buffer), type), type);
        }

    public:
        /// \brief Deleted default constructor (DataValue must own its data).
        DataValue() = delete;

        /// \brief Deleted copy constructor (use deep-copy factory logic instead).
        DataValue(const DataValue&) = delete;

        /// \brief Move constructor.
        DataValue(DataValue&&) noexcept = default;

        /// \brief Deleted copy assignment.
        DataValue& operator=(const DataValue&) = delete;

        /// \brief Move assignment.
        DataValue& operator=(DataValue&&) noexcept = default;

        /// \brief Default destructor.
        ~DataValue() = default;

        /**
         * \brief Creates a deep copy of this owning value.
         *
         * \return A new owning value with equivalent data and metadata.
         */
        DataValue clone() const;

        // --- Factory Methods ---

        /**
         * \brief Creates a DataValue owning a scalar value.
         *
         * @tparam T The type of the scalar.
         * \param[in] value The scalar value to store.
         * \return A DataValue owning the scalar.
         */
        template <typename T>
        static DataValue scalar(T value) {
            return DataValue(
                std::make_unique<detail::ScalarModel<T>>(std::move(value)),
                DataType::type<T>()
            );
        }

        /**
         * \brief Creates an array of any dimensions from a flat list of values.
         *
         * For example `array(std::vector<int>{1, 2, 3, 4, 5, 6}, {2, 3})` is the matrix [[1, 2, 3], [4, 5, 6]].
         *
         * \param[in] values Values to copy, in row-major order (std::vector, std::array, raw array...).
         * \param[in] dimensions Number of elements along each axis. No dimension gives a scalar.
         * \throws std::invalid_argument If the number of values does not match the dimensions.
         * \throws std::length_error If there are more than DataType::MaxRank axes.
         */
        template <typename Range>
        static DataValue array(const Range& values, std::initializer_list<size_t> dimensions) {
            using T = typename std::iterator_traits<decltype(std::begin(values))>::value_type;
            return DataValue::array(values, DataType::type<T>(dimensions));
        }

        /**
         * \brief Creates an array with the same dimensions as a type, from a flat list of values.
         *
         * For example `array(values, other.getType())` has the same dimensions as `other`.
         *
         * \param[in] values Values to copy, in row-major order (std::vector, std::array, raw array...).
         * \param[in] shape Type with the dimensions of the array. Its element type is not used.
         * \throws std::invalid_argument If the number of values does not match the dimensions.
         */
        template <typename Range>
        static DataValue array(const Range& values, const DataType& shape) {
            using T = typename std::iterator_traits<decltype(std::begin(values))>::value_type;

            const size_t count = static_cast<size_t>(std::distance(std::begin(values), std::end(values)));
            if (count != shape.totalElements()) {
                throw std::invalid_argument(
                    "DataValue::array failed: got " + std::to_string(count) + " values, but " +
                    std::to_string(shape.totalElements()) + " are needed for " + shape.toString()
                );
            }

            if (shape.rank == 0) {
                return DataValue::scalar<T>(*std::begin(values));
            }

            auto buffer = std::make_unique<T[]>(count);
            std::copy(std::begin(values), std::end(values), buffer.get());
            return DataValue::fromBuffer(std::move(buffer), shape);
        }

        /**
         * \brief Creates a 1D array from a list of values.
         *
         * \param[in] values Values to copy (std::vector, std::array, raw array...).
         */
        template <typename Range>
        static DataValue array1d(const Range& values) {
            const size_t count = static_cast<size_t>(std::distance(std::begin(values), std::end(values)));
            return DataValue::array(values, {count});
        }

        /**
         * \brief Creates a 2D array from a flat list of values.
         *
         * \param[in] values Values to copy, one row after the other.
         * \param[in] rows Number of rows.
         * \param[in] cols Number of columns.
         * \throws std::invalid_argument If there are not `rows * cols` values.
         */
        template <typename Range>
        static DataValue array2d(const Range& values, size_t rows, size_t cols) {
            return DataValue::array(values, {rows, cols});
        }

        /**
         * \brief Creates a 2D array from a list of rows (e.g. std::vector<std::vector<int>>).
         *
         * \param[in] rows Rows to copy, all of the same size.
         * \throws std::invalid_argument If there is no row, or if the rows have different sizes.
         */
        template <typename RangeOfRanges>
        static DataValue array2d(const RangeOfRanges& rows) {
            using T = typename std::iterator_traits<decltype(std::begin(*std::begin(rows)))>::value_type;

            const size_t nbRows = static_cast<size_t>(std::distance(std::begin(rows), std::end(rows)));
            if (nbRows == 0) {
                throw std::invalid_argument("DataValue::array2d failed: there is no row.");
            }

            // The first row gives the number of columns.
            const auto& firstRow = *std::begin(rows);
            const size_t nbCols = static_cast<size_t>(std::distance(std::begin(firstRow), std::end(firstRow)));

            auto buffer = std::make_unique<T[]>(nbRows * nbCols);
            T* destination = buffer.get();
            for (const auto& row : rows) {
                const size_t rowSize = static_cast<size_t>(std::distance(std::begin(row), std::end(row)));
                if (rowSize != nbCols) {
                    throw std::invalid_argument(
                        "DataValue::array2d failed: all the rows must have the same size. "
                        "Expected " + std::to_string(nbCols) + ", got " + std::to_string(rowSize) + "."
                    );
                }
                std::copy(std::begin(row), std::end(row), destination);
                destination += nbCols;
            }
            return DataValue::fromBuffer(std::move(buffer), DataType::type<T>({nbRows, nbCols}));
        }

        /**
         * \brief Creates a value filled with zeros.
         *
         * For example `zeros<double>()` is a scalar and `zeros<double>({2, 3})` is a matrix.
         *
         * \tparam T Type of the elements.
         * \param[in] dimensions Number of elements along each axis. No dimension gives a scalar.
         * \throws std::length_error If there are more than DataType::MaxRank axes.
         */
        template <typename T>
        static DataValue zeros(std::initializer_list<size_t> dimensions = {}) {
            return DataValue::zeros<T>(DataType::type<T>(dimensions));
        }

        /**
         * \brief Creates a value filled with zeros, with the same dimensions as a type.
         *
         * \tparam T Type of the elements.
         * \param[in] shape Type with the dimensions of the value. Its element type is not used.
         */
        template <typename T>
        static DataValue zeros(const DataType& shape) {
            static_assert(std::is_arithmetic_v<T>, "DataValue::zeros requires an arithmetic element type.");

            if (shape.rank == 0) {
                return DataValue::scalar<T>(T{});
            }

            // make_unique fills the buffer with zeros.
            return DataValue::fromBuffer(std::make_unique<T[]>(shape.totalElements()), shape);
        }

        /**
         * \brief Creates a **deep copy** of a sub-region of this DataValue.
         *
         * Unlike `DataView::getSubView`, this method:
         * - Allocates new memory and copies the data.
         * - Returns a **new DataValue** with no source context (owns its data).
         *
         * \param[in] requested The DataType of the requested sub-region (only shape is used).
         * \param[in] address The starting address (in elements) within this DataValue.
         * \return A new DataValue owning the copied sub-region.
         * \throws std::out_of_range If the requested shape does not fit at the given address.
         * \throws std::bad_alloc If memory allocation fails.
         */
        template <typename T>
        DataValue getSubValue(const DataType& requested, size_t address) const {
            if (*this->getType().elementType != typeid(T)) {
                throw std::runtime_error(
                    "DataValue::getSubValue failed: requested element type does not match the value.\n"
                    "Value:\n" + this->toString() + "\n"
                    "Requested type:\n" + requested.toString()
                );
            }
            if (!this->canFit(requested, address)) {
                throw std::out_of_range(
                    "DataValue::getSubValue failed at address " + std::to_string(address) + ".\n"
                    "Value:\n" + this->toString() + "\n"
                    "Requested type:\n" + requested.toString()
                );
            }

            // First element of the window.
            const T* src = static_cast<const T*>(this->storage->data()) + this->getType().offsetOf(address);

            if (requested.rank == 0) {
                return DataValue::scalar<T>(*src);
            }

            const DataView window(src, DataType::subView(requested, this->getType()));
            auto buffer = std::make_unique<T[]>(requested.totalElements());
            window.copyTo<T>(buffer.get());
            return DataValue::fromBuffer(std::move(buffer), requested);
        }

        /**
         * \brief Copies a source value into a sub-region of this value.
         * \param[in] value Source value to copy.
         * \param[in] address Starting element address in this value.
         * \throws std::runtime_error If the element types differ.
         * \throws std::out_of_range If the source shape does not fit.
         */
        void setSubValue(const DataValue& value, size_t address);

        /**
         * \brief Sets a scalar value at a specific address in this DataValue.
         * 
         * \param[in] value The scalar value to set.
         * \param[in] address Element address in this value.
         */
        template <typename T>
        void setScalarAt(T value, size_t address) {
            const std::type_info* elementType = this->type.elementType;
            bool fits = elementType != nullptr && sameElementType(*elementType, typeid(T));
            if (fits) {
                switch (this->type.rank) {
                case 0: fits = (address == 0); break;
                case 1: fits = (address < this->type.dimensions[0]); break;
                default: fits = (address < this->type.totalElements()); break;
                }
            }
            if (!fits) {
                throw std::out_of_range(
                    "DataValue::setScalarAt failed at address " + std::to_string(address) + ".\n"
                    "Value:\n" + this->toString() + "\n"
                    "Requested type:\n" + DataType::type<T>().toString()
                );
            }

            T* dst = static_cast<T*>(this->storage->data());
            dst[address] = value;
        }

        /** \brief Checks whether the owned buffer and view pointer are valid. */
        explicit operator bool() const noexcept;

        /**
         * \brief Renders the owned value and its metadata as a debugging string.
         */
        virtual std::string toString(std::string prefix = "") const override;

        /**
         * \brief Renders the owned value in a short, one line, way
         */
        virtual std::string toShortString(std::string prefix = "") const;

        /**
         * \brief Renders only the stored values (no type metadata), e.g. "1.5" or "[1, 2]".
         */
        std::string toValueString() const;

        /** \brief Returns a non-owning view over the owned data. */
        Data::DataView view() const;

        /**
         * \brief Converts the numeric elements of a value to another numeric type.
         *
         * \tparam S Numeric source type.
         * \tparam D Numeric destination type.
         * \param[in] source Source value to convert.
         * \return A new owning value with the same rank and dimensions.
         */
        template <typename S, typename D>
        static DataValue convertNumericValue(const DataValue& source) {
            static_assert(std::is_arithmetic_v<S>,
                          "DataValue::convert requires an arithmetic source type");
            static_assert(std::is_arithmetic_v<D>,
                          "DataValue::convert requires an arithmetic destination type");



            // Apply conversion
            size_t count = source.getType().totalElements();
            auto data = source.getData<S>();
            std::vector<D> values(count);
            for (size_t idx = 0; idx < count; idx++) {
                values[idx] = static_cast<D>(data[idx]);
            }

            return DataValue::array(values, source.getType());
        }

        
        /**
         * \brief Compares two DataValue.
         *
         * \param[in] other DataValue to compare with.
         * \return `true` when Storage and dataType is identical.
         */
        bool operator==(const DataValue& other) const noexcept;

        /**
         * \brief Compares two DataValue.
         *
         * \param[in] other DataValue to compare with.
         * \return `true` when the DataValue differ.
         */
        bool operator!=(const DataValue& other) const noexcept;

        /**
         * \brief Static method to compute the combined hash of multiple dataValues!
         */
        static size_t getCombinedHash(const std::vector<Data::DataValue>& values);
    };

} // namespace Data

#endif // DATA_VALUE_H