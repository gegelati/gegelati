#ifndef NATIVE_TYPE_H
#define NATIVE_TYPE_H

#include <string>
#include <typeinfo>
#include <vector>

#include "data/dataType.h"
#include "data/dataValue.h"

namespace Util {

    /// \brief A native type that the library can read and write. They are all listed in getAll: to support another one, add a line there.
    struct NativeType
    {
        /// The type.
        const std::type_info& type;
        /// Name of the type in C, e.g. "double".
        std::string name;
        /// Prefix of its values in the .dot files, e.g. "d".
        std::string prefix;
        /// Read a scalar of this type. Throws if the text is not a value of the type.
        Data::DataValue (*read)(const std::string& text);
        /// Write a scalar of this type, with all its digits.
        std::string (*write)(const Data::DataValue& value);

        /// Return all the native types.
        static const std::vector<NativeType>& getAll();

        /**
         * \brief Return the native type of the elements of some data.
         *
         * \param[in] dataType the type of the data.
         * \throw std::runtime_error if it is not a supported native type.
         */
        static const NativeType& get(const Data::DataType& dataType);

      private:
        /// Describe the type T.
        template <typename T> static Util::NativeType make(const std::string& name, const std::string& prefix);

        /// Read a value of the type T.
        template <typename T> static Data::DataValue readAs(const std::string& text);

        /// Write a value of the type T.
        template <typename T> static std::string writeAs(const Data::DataValue& value);
    };
} // namespace Util

#endif // NATIVE_TYPE_H
