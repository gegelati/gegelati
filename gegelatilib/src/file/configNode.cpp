#include "file/configNode.h"

#include <limits>
#include <locale>
#include <sstream>

std::string File::ConfigNode::toText(double value)
{
    std::string text;
    for(int precision = 1; precision <= std::numeric_limits<double>::max_digits10; precision++) {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream.precision(precision);
        stream << value;
        text = stream.str();
        std::istringstream back(text);
        back.imbue(std::locale::classic());
        double readValue = 0.0;
        if((back >> readValue) && readValue == value) {
            break;
        }
    }
    return text;
}
