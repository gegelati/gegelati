#include "file/jsonParameters.h"

#include <json.h>
#include <utility>

void File::JsonParameters::checkObject() const
{
    if(!this->object->isObject()) {
        throw std::runtime_error((this->location.empty() ? std::string("the file") : this->location) + ": expected an object");
    }
}

bool File::JsonParameters::has(const std::string& key) const
{
    return this->object->isMember(key);
}

std::string File::JsonParameters::getString(const std::string& key)
{
    const Json::Value& value = this->read(key);
    if(!value.isString()) {
        throw this->error(key, "expected a text");
    }
    return value.asString();
}

std::string File::JsonParameters::getString(const std::string& key, const std::string& defaultValue)
{
    return this->has(key) ? this->getString(key) : defaultValue;
}

std::vector<std::string> File::JsonParameters::getStrings(const std::string& key)
{
    const Json::Value& value = this->read(key);
    if(!value.isArray()) {
        throw this->error(key, "expected a list of texts");
    }
    std::vector<std::string> texts;
    for(const Json::Value& text: value) {
        if(!text.isString()) {
            throw this->error(key, "expected a list of texts");
        }
        texts.push_back(text.asString());
    }
    return texts;
}

double File::JsonParameters::getDouble(const std::string& key)
{
    const Json::Value& value = this->read(key);
    if(!value.isNumeric()) {
        throw this->error(key, "expected a number");
    }
    return value.asDouble();
}

double File::JsonParameters::getDouble(const std::string& key, double defaultValue)
{
    return this->has(key) ? this->getDouble(key) : defaultValue;
}

size_t File::JsonParameters::getSize(const std::string& key)
{
    return static_cast<size_t>(this->getUInt64(key));
}

size_t File::JsonParameters::getSize(const std::string& key, size_t defaultValue)
{
    return this->has(key) ? this->getSize(key) : defaultValue;
}

uint64_t File::JsonParameters::getUInt64(const std::string& key)
{
    const Json::Value& value = this->read(key);
    if(!value.isUInt64()) {
        throw this->error(key, "expected a non-negative integer");
    }
    return value.asUInt64();
}

uint64_t File::JsonParameters::getUInt64(const std::string& key, uint64_t defaultValue)
{
    return this->has(key) ? this->getUInt64(key) : defaultValue;
}

bool File::JsonParameters::getBool(const std::string& key)
{
    const Json::Value& value = this->read(key);
    if(!value.isBool()) {
        throw this->error(key, "expected true or false");
    }
    return value.asBool();
}

bool File::JsonParameters::getBool(const std::string& key, bool defaultValue)
{
    return this->has(key) ? this->getBool(key) : defaultValue;
}

File::JsonParameters File::JsonParameters::getObject(const std::string& key)
{
    return readTyped(this->read(key), this->path(key));
}

std::vector<File::JsonParameters> File::JsonParameters::getObjects(const std::string& key)
{
    const Json::Value& value = this->read(key);
    if(!value.isArray()) {
        throw this->error(key, "expected a list of objects");
    }
    std::vector<JsonParameters> objects;
    for(Json::ArrayIndex i = 0; i < value.size(); i++) {
        objects.push_back(readTyped(value[i], this->path(key) + "[" + std::to_string(i) + "]"));
    }
    return objects;
}

void File::JsonParameters::checkAllRead() const
{
    std::string unknown;
    size_t nbUnknown = 0;
    for(const std::string& key: this->object->getMemberNames()) {
        if(this->readKeys.count(key) == 0) {
            unknown += (unknown.empty() ? "'" : ", '") + key + "'";
            nbUnknown++;
        }
    }
    if(nbUnknown > 0) {
        throw std::runtime_error((this->location.empty() ? std::string("the file") : this->location) + (nbUnknown == 1 ? ": unknown setting " : ": unknown settings ") + unknown);
    }
}

std::runtime_error File::JsonParameters::error(const std::string& key, const std::string& message) const
{
    return std::runtime_error(this->path(key) + ": " + message);
}

std::string File::JsonParameters::path(const std::string& key) const
{
    return this->location.empty() ? key : this->location + "." + key;
}

File::JsonParameters File::JsonParameters::readTyped(const Json::Value& value, const std::string& location)
{
    static const Json::Value noSettings(Json::objectValue);
    if(value.isString()) {
        return JsonParameters(noSettings, location + "." + value.asString(), value.asString());
    }
    if(!value.isObject() || value.size() != 1) {
        throw std::runtime_error(location + ": expected {\"Type\": {settings}}, or \"Type\" without settings");
    }
    const std::string type = value.getMemberNames().front();
    return JsonParameters(value[type], location + "." + type, type);
}

const Json::Value& File::JsonParameters::read(const std::string& key)
{
    if(!this->has(key)) {
        throw this->error(key, "missing setting");
    }
    this->readKeys.insert(key);
    return (*this->object)[key];
}
