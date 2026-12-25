#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "data/dataType.h"
#include "data/dataValue.h"
#include "util/nativeType.h"

TEST(NativeTypeTest, get)
{
    EXPECT_EQ(Util::NativeType::get(Data::DataType::type<size_t>()).name, "size_t");
    EXPECT_EQ(Util::NativeType::get(Data::DataType::type<size_t>()).prefix, "st");
    EXPECT_EQ(Util::NativeType::get(Data::DataType::type<double>({2, 3})).name, "double");
    EXPECT_EQ(Util::NativeType::get(Data::DataType::type<bool>()).name, "bool");
    EXPECT_EQ(Util::NativeType::get(Data::DataType::type<signed char>()).prefix, "sc");
    EXPECT_THROW(Util::NativeType::get(Data::DataType::type<std::string>()), std::runtime_error);
}

TEST(NativeTypeTest, readAndWrite)
{
    // Every type writes a value as it reads it.
    for(const Util::NativeType& nativeType: Util::NativeType::getAll()) {
        for(const std::string text: {"0", "1"}) {
            const Data::DataValue value = nativeType.read(text);
            EXPECT_EQ(value.getElementType(), nativeType.type) << nativeType.name;
            EXPECT_EQ(nativeType.write(value), text) << nativeType.name;
        }
        for(const std::string text: {"", "a", "1a", "1 2"}) {
            EXPECT_THROW(nativeType.read(text), std::runtime_error) << nativeType.name << " " << text;
        }
    }

    const Util::NativeType& number = Util::NativeType::get(Data::DataType::type<double>());
    EXPECT_EQ(number.write(Data::DataValue::scalar<double>(0.1 + 0.2)), "0.30000000000000004");
    EXPECT_EQ(number.read("0.30000000000000004").getScalar<double>(), 0.1 + 0.2);

    // The characters are numbers, which must exist in the type.
    const Util::NativeType& character = Util::NativeType::get(Data::DataType::type<char>());
    EXPECT_EQ(character.write(Data::DataValue::scalar<char>(',')), "44");
    EXPECT_EQ(character.read("44").getScalar<char>(), ',');
    EXPECT_THROW(character.read("300"), std::runtime_error);
}
