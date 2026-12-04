#ifndef DATA_VIEW_H
#define DATA_VIEW_H

#include <cstddef>
#include <algorithm>
#include <stdexcept>
#include <typeinfo>
#include <sstream>
#include <string>
#include <iostream>
#include <type_traits>
#include <vector>
#include <memory>
#include <cstring>

#include "data/dataType.h"

namespace Data {

    /**
     * \brief Non-owning, read-only view of data with full metadata.
     *
     * A DataView consists of:
     * 1. A **pointer** to the first byte of the viewed data.
     * 2. A **DataType** describing the shape, the element type and the memory layout of the data.
     *
     * This design ensures that:
     * - **Type safety**: Typed accessors (getScalar<T>, getData<T>) validate types at runtime.
     * - **Bounds safety**: Sub-array extraction (getSubView) validates that the requested
     *   shape fits in the source.
     * - **Layout**: The DataType carries the strides of the memory, so a sub-view is a window
     *   inside bigger data without copy (see DataType).
     */
    class DataView {

    protected:
        /// \brief Pointer to the first byte of the viewed data.
        const void* ptr = nullptr;

        /// \brief Complete metadata for the viewed data (shape, element type, layout).
        DataType type;

    public:
        /// \brief Default constructor (invalid view).
        DataView() = default;

        // --- Constructors ---

        /**
         * \brief Constructs a DataView with a pointer and DataType.
         *
         * \param[in] ptr Pointer to the first byte of the data.
         * \param[in] type The DataType describing the data.
         */
        explicit DataView(const void* ptr, DataType type)
            : ptr(ptr), type(std::move(type)) {}

        /**
         * \brief Constructs a DataView with a data of known type.
         *
         * Constructor automatically determine the dataType and get the given data as ptr.
         * 
         * \param[in] data data of known type.
         */
        template <typename T>
        DataView(const T& data)
            : ptr(static_cast<const void*>(&data)),
              type(DataType::type<T>()) {}

        /**
         * \brief Prevents implicit construction from another DataView-derived type.
         *
         * DataValue exposes `view()` as its explicit conversion API. This deleted
         * overload rejects expressions such as `DataView view = dataValue` while
         * preserving DataView's public inheritance and accessors.
         *
         * \tparam T A type derived from DataView other than DataView itself.
         * \param[in] data Derived view object that cannot be converted implicitly.
         */
        template <typename T, std::enable_if_t<std::is_base_of_v<DataView, T> &&
                                                                !std::is_same_v<DataView, T>, int> = 0>
        DataView(const T& data) = delete;

        // --- Accessors ---

        /**
         * \brief Returns the DataType describing this view.
         */
        const DataType& getType() const noexcept { return this->type; }

        /**
         * \brief Returns a pointer to the first byte of the viewed data.
         */
        const void* getPtr() const noexcept { return this->ptr; }

        /**
         * \brief Returns the shape of THIS view (rank + dimensions).
         */
        uint8_t getRank() const noexcept { return this->type.rank; }

        /**
         * \brief Returns the dimensions of THIS view.
         */
        const std::array<size_t, DataType::MaxRank>& getDimensions() const noexcept { return this->type.dimensions; }

        /**
         * \brief Returns the strides of THIS view: the distance in memory, in elements, between two neighbours along each axis.
         */
        const std::array<size_t, DataType::MaxRank>& getStrides() const noexcept { return this->type.strides; }

        /**
         * \brief Returns the element type of the viewed data.
         */
        const std::type_info& getElementType() const noexcept { return *this->type.elementType; }

        /**
         * \brief Returns the size of each element in bytes.
         */
        size_t getElementSize() const noexcept { return this->type.elementSize; }

        // --- Sub-View Extraction ---

        /**
         * \brief Checks whether a requested sub-view can be created from this view at a given address.
         *
         * This is the high-level compatibility check for `DataView`: it validates that the
         * requested descriptor fits into the current view's own layout at the provided offset,
         * while requiring the same element type.
         *
         * \param[in] requested The DataType of the requested sub-view (shape + element type).
         * \param[in] address The starting address in the current view's address space.
         * \return `true` if the sub-view can be safely created, otherwise `false`.
         */
        bool canFit(const DataType& requested, size_t address) const noexcept;

        /**
         * \brief Creates a sub-view of the data with a requested shape at a given address.
         *
         * This method **guarantees** that the returned view will only access valid elements
         * of the source data. For example:
         * - If the source is [8] and you request [4] at address 1, the sub-view will cover
         *   indices 1, 2, 3, 4 (not 0, 1, 2, 3).
         *
         * \param[in] requested The DataType of the requested sub-view (only shape is used).
         * \param[in] address The starting address in the address space.
         * \return A DataView of the requested sub-view.
         * @throws std::out_of_range If the requested shape does not fit at the given address.
         */
        DataView getSubView(const DataType& requested, size_t address) const;

        // --- Typed Accessors ---

        /**
         * \brief Validates that this view can be accessed with a requested element type.
         *
         * \param[in] requestedType Required element type.
         * \throws std::runtime_error If the view is null or has a different element type.
         */
        void checkAccess(const std::type_info& requestedType) const;

        
        /**
         * \brief Returns a reference to a scalar value of type T.
         *
         * \tparam T The type of the scalar.
         * \return A const reference to the scalar.
         * \throws std::runtime_error If the view is null or the type does not match.
         */
        template <typename T>
        const T& getScalar() const {
            this->checkAccess(typeid(T));
            return *static_cast<const T*>(this->ptr);
        }

        /**
         * \brief Returns a reference to a scalar value of type T at address specified.
         *
         * \tparam T The type of the scalar.
         * \param[in] address Starting element address in this view.
         * \return A const reference to the scalar.
         * \throws std::runtime_error If the view is null or the type does not match.
         * \throws std::out_of_range If the address is outside this view.
         */
        template <typename T>
        const T& getScalarAt(size_t address) const {
            Data::DataView subView = this->getSubView(Data::DataType::type<T>(), address);
            return subView.getScalar<T>();
        }

        /**
         * \brief Returns a pointer to the first element of an N-dimensional array of type T, or to a scalar value.
         *
         * The elements are always laid out in a contiguous block. If the view
         * is a strided sub-region, they are copied (and the copy is freed
         * with the returned pointer); otherwise the view memory is borrowed
         * with no allocation.
         *
         * The result is a pointer to the elements: keep it alive while they are read.
         *
         * \tparam T The element type of the data.
         * \return A pointer to the first element of the array.
         * \throws std::runtime_error If the view is null or the type does not match.
         */
        template <typename T>
        std::shared_ptr<const T[]> getData() const
        {
            this->checkAccess(typeid(T));
            const T* source = static_cast<const T*>(this->ptr);

            if (this->type.isContiguous()) {
                // Point to the memory of the view without owning it: nothing is copied, and nothing will be freed.
                return std::shared_ptr<const T[]>(std::shared_ptr<void>(), source);
            }

            // Copy the elements next to each other. The copy is freed with the returned pointer.
            using ValueType = std::remove_const_t<T>;
            std::shared_ptr<ValueType[]> copy(new ValueType[this->type.totalElements()]);
            this->copyTo<ValueType>(copy.get());
            return copy;
        }

        /**
         * \brief Copies the elements of the view next to each other, in row-major order.
         *
         * \tparam T The element type of the data.
         * \param[out] destination Where to copy the elements. It must have room for all of them.
         * \throws std::runtime_error If the view is null or the type does not match.
         */
        template <typename T>
        void copyTo(void* destination) const
        {
            this->checkAccess(typeid(T));
            const T* source = static_cast<const T*>(this->ptr);
            T* copy = static_cast<T*>(destination);

            // The elements of a row follow each other in memory, so each row is copied in one go.
            const size_t total = this->type.totalElements();
            const size_t rowSize = (this->type.rank == 0) ? 1 : this->type.dimensions[this->type.rank - 1];
            for (size_t i = 0; i < total; i += rowSize) {
                const T* row = source + this->type.offsetOf(i);
                std::copy(row, row + rowSize, copy + i);
            }
        }

        /**
         * \brief Performs a deep clone of the pointer inside the dataView.
         */
        std::unique_ptr<std::byte[]> deepPtrClone() const;

        /**
         * \brief Perform a deep copy of the dataView.
         * 
         * The clone contains a copied pointer pointed in the unique_ptr. 
         */
        std::pair<std::unique_ptr<std::byte[]>, DataView> deepClone() const;


        /**
         * \brief Return the hash of the dataView.
         */
        size_t hash() const;

        /**
         * \brief Static method to compute the combined hash of multiple dataviews!
         */
        static size_t getCombinedHash(const std::vector<Data::DataView>& views);

        /** \brief Checks if this view has a non-null data pointer. */
        explicit operator bool() const noexcept;

        /**
         * \brief Return an address of this view where the required type fits, chosen by any number.
         * 
         * \param[in] required Type to place in this view. It must fit at one address at least.
         * \param[in] address Any number: too high values start again from the first address.
         * \return The address in this view.
         */
        virtual size_t getFittingAddress(const Data::DataType& required, const size_t address) const;

        /** \brief Returns a diagnostic string containing the pointer and DataType. */
        virtual std::string toString(std::string prefix = "") const;

        /**
         * \brief Compares two DataView while ignoring the layout (strides).
         *
         * \param[in] other DataView to compare with.
         * \return `true` when pointer and dataType is identical.
         */
        bool operator==(const DataView& other) const noexcept;

        /**
         * \brief Compares two DataView.
         *
         * \param[in] other DataView to compare with.
         * \return `true` when the DataView differ.
         */
        bool operator!=(const DataView& other) const noexcept;

    protected:
        /**
         * \brief Hash of a block of bytes, reading 8 bytes at a time.
         *
         * The 4 lanes are independent so that the multiplications can overlap, which makes it several times
         * faster than a byte by byte hash (e.g. FNV-1a) on big arrays.
         *
         * \param[in] bytes the first byte of the block.
         * \param[in] size number of bytes of the block.
         */
        static uint64_t hashBytes(const unsigned char* bytes, size_t size) noexcept;
    };


    /**
     * \brief operator for printing
     */
    inline std::ostream& operator<<(std::ostream& os, const DataView& view) {
        return os << view.toString();
    }

} // namespace Data

#endif // DATA_VIEW_H