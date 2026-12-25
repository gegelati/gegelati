#include "util/nativeType.h"

#include <limits>
#include <sstream>
#include <stdexcept>

const std::vector<Util::NativeType>& Util::NativeType::getAll()
{
    // size_t is another name of one of the unsigned types: it is before them, to be found first.
    static const std::vector<NativeType> types{
        make<size_t>("size_t", "st"),
        make<int>("int", "i"),
        make<double>("double", "d"),
        make<float>("float", "f"),
        make<bool>("bool", "b"),
        make<char>("char", "c"),
        make<signed char>("signed char", "sc"),
        make<unsigned char>("unsigned char", "uc"),
        make<short>("short", "s"),
        make<unsigned short>("unsigned short", "us"),
        make<unsigned int>("unsigned int", "ui"),
        make<long>("long", "l"),
        make<unsigned long>("unsigned long", "ul"),
        make<long long>("long long", "ll"),
        make<unsigned long long>("unsigned long long", "ull")
    };
    return types;
}

const Util::NativeType& Util::NativeType::get(const Data::DataType& dataType)
{
    for(const NativeType& nativeType: getAll()) {
        if(dataType.elementType != nullptr && *dataType.elementType == nativeType.type) {
            return nativeType;
        }
    }
    throw std::runtime_error("NativeType: the type " + dataType.toString() + " is not supported.");
}

template <typename T> Util::NativeType Util::NativeType::make(const std::string& name, const std::string& prefix)
{
    return {typeid(T), name, prefix, readAs<T>, writeAs<T>};
}

template <typename T> Data::DataValue Util::NativeType::readAs(const std::string& text)
{
    // The characters are read as numbers: the type of +T() is int for them, and T for a double.
    decltype(+T()) value;
    std::istringstream stream(text);
    stream >> value;
    // The whole text must be read, and the value must exist in the type (e.g. not 300 for a char).
    if(stream.fail() || !stream.eof() || +static_cast<T>(value) != value) {
        throw std::runtime_error("NativeType: cannot read the value \"" + text + "\"");
    }
    return Data::DataValue::scalar<T>(static_cast<T>(value));
}

template <typename T> std::string Util::NativeType::writeAs(const Data::DataValue& value)
{
    std::ostringstream text;
    text.precision(std::numeric_limits<T>::max_digits10);
    // The + writes the characters as numbers.
    text << +value.getScalar<T>();
    return text.str();
}
