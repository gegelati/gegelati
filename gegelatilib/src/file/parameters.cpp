#include "file/parameters.h"

#include <algorithm>
#include <locale>
#include <sstream>
#include <utility>

void File::Parameters::checkObject() const
{
    if(this->object->kind != ConfigNode::Kind::OBJECT) {
        throw this->error("expected an object");
    }
}

bool File::Parameters::has(const std::string& key) const
{
    return this->object->find(key) != nullptr;
}

std::string File::Parameters::getString(const std::string& key)
{
    const ConfigNode& value = this->read(key);
    if(value.kind != ConfigNode::Kind::TEXT) {
        throw this->error(key, "expected a text");
    }
    return value.text;
}

std::string File::Parameters::getString(const std::string& key, const std::string& defaultValue)
{
    if(!this->has(key)) {
        this->addDefault(key, defaultValue);
    }
    return this->getString(key);
}

std::vector<std::string> File::Parameters::getStrings(const std::string& key)
{
    const ConfigNode& value = this->read(key);
    if(value.kind != ConfigNode::Kind::LIST) {
        throw this->error(key, "expected a list of texts");
    }
    std::vector<std::string> texts;
    for(const std::shared_ptr<ConfigNode>& text: value.items) {
        if(text->kind != ConfigNode::Kind::TEXT) {
            throw this->error(key, "expected a list of texts");
        }
        texts.push_back(text->text);
    }
    return texts;
}

std::vector<std::string> File::Parameters::getStrings(const std::string& key, const std::vector<std::string>& defaultValues)
{
    if(!this->has(key)) {
        const std::shared_ptr<ConfigNode> list = std::make_shared<ConfigNode>(ConfigNode::Kind::LIST);
        list->isDefault = true;
        for(const std::string& value: defaultValues) {
            list->items.push_back(std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, value));
        }
        this->object->settings.emplace_back(key, list);
    }
    return this->getStrings(key);
}

std::string File::Parameters::getDataName(const std::string& key, const std::vector<std::string>& candidates)
{
    if(this->has(key)) {
        return this->getString(key);
    }
    if(candidates.size() == 1) {
        return this->getString(key, candidates.front());
    }
    std::string names;
    for(const std::string& candidate: candidates) {
        names += (names.empty() ? "" : ", ") + candidate;
    }
    throw this->error(key, candidates.empty() ? "missing setting, and the data hold no object of this kind to use by default"
                                              : "missing setting, give the name of one of them: " + names);
}

double File::Parameters::getDouble(const std::string& key)
{
    // The classic locale: a dot before the decimals, whatever the language of the computer.
    std::istringstream stream(this->readUnquoted(key));
    stream.imbue(std::locale::classic());
    double value = 0.0;
    if(!(stream >> value) || stream.peek() != std::istringstream::traits_type::eof()) {
        throw this->error(key, "expected a number");
    }
    return value;
}

double File::Parameters::getDouble(const std::string& key, double defaultValue)
{
    if(!this->has(key)) {
        this->addDefault(key, ConfigNode::toText(defaultValue));
    }
    return this->getDouble(key);
}

size_t File::Parameters::getSize(const std::string& key)
{
    return static_cast<size_t>(this->getUInt64(key));
}

size_t File::Parameters::getSize(const std::string& key, size_t defaultValue)
{
    return static_cast<size_t>(this->getUInt64(key, defaultValue));
}

uint64_t File::Parameters::getUInt64(const std::string& key)
{
    const std::string text = this->readUnquoted(key);
    const bool onlyDigits = !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
    if(!onlyDigits) {
        throw this->error(key, "expected a non-negative integer");
    }
    try {
        return std::stoull(text);
    } catch(const std::out_of_range&) {
        throw this->error(key, "the integer is too large");
    }
}

uint64_t File::Parameters::getUInt64(const std::string& key, uint64_t defaultValue)
{
    if(!this->has(key)) {
        this->addDefault(key, std::to_string(defaultValue));
    }
    return this->getUInt64(key);
}

bool File::Parameters::getBool(const std::string& key)
{
    const std::string text = this->readUnquoted(key);
    if(text != "true" && text != "false") {
        throw this->error(key, "expected true or false");
    }
    return text == "true";
}

bool File::Parameters::getBool(const std::string& key, bool defaultValue)
{
    if(!this->has(key)) {
        this->addDefault(key, defaultValue ? "true" : "false");
    }
    return this->getBool(key);
}

File::Parameters File::Parameters::getObject(const std::string& key)
{
    return this->readTyped(this->read(key), this->path(key));
}

void File::Parameters::addDefaultObject(const std::string& key, const std::string& type)
{
    if(!this->has(key)) {
        const std::shared_ptr<ConfigNode> value = this->makeTyped(type);
        value->isDefault = true;
        this->object->settings.emplace_back(key, value);
    }
}

void File::Parameters::addDefaultObjects(const std::string& key, const std::string& type)
{
    if(!this->has(key)) {
        const std::shared_ptr<ConfigNode> list = std::make_shared<ConfigNode>(ConfigNode::Kind::LIST);
        list->isDefault = true;
        list->items.push_back(this->makeTyped(type));
        this->object->settings.emplace_back(key, list);
    }
}

std::shared_ptr<File::ConfigNode> File::Parameters::makeTyped(const std::string& type) const
{
    const std::shared_ptr<ConfigNode> typed = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
    typed->settings.emplace_back(type, std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT));
    return typed;
}

std::vector<File::Parameters> File::Parameters::getObjects(const std::string& key)
{
    const ConfigNode& value = this->read(key);
    if(value.kind != ConfigNode::Kind::LIST) {
        throw this->error(key, "expected a list of objects");
    }
    std::vector<Parameters> objects;
    for(size_t i = 0; i < value.items.size(); i++) {
        objects.push_back(this->readTyped(*value.items.at(i), this->path(key) + "[" + std::to_string(i) + "]"));
    }
    return objects;
}

void File::Parameters::checkAllRead() const
{
    std::string unknown;
    size_t nbUnknown = 0;
    for(const std::pair<std::string, std::shared_ptr<ConfigNode>>& setting: this->object->settings) {
        if(this->readKeys.count(setting.first) == 0) {
            unknown += (unknown.empty() ? "'" : ", '") + setting.first + "'" + this->lineText(*setting.second);
            nbUnknown++;
        }
    }
    if(nbUnknown > 0) {
        throw std::runtime_error((this->location.empty() ? std::string("the file") : this->location) + (nbUnknown == 1 ? ": unknown setting " : ": unknown settings ") + unknown);
    }
}

std::runtime_error File::Parameters::error(const std::string& key, const std::string& message) const
{
    const std::shared_ptr<ConfigNode> value = this->object->find(key);
    return std::runtime_error(this->path(key) + ": " + message + this->lineText(value != nullptr ? *value : *this->object));
}

std::runtime_error File::Parameters::error(const std::string& message) const
{
    return std::runtime_error((this->location.empty() ? std::string("the file") : this->location) + ": " + message + this->lineText(*this->object));
}

std::string File::Parameters::path(const std::string& key) const
{
    return this->location.empty() ? key : this->location + "." + key;
}

std::string File::Parameters::lineText(const ConfigNode& value) const
{
    return value.line == 0 ? "" : " (line " + std::to_string(value.line) + ")";
}

File::Parameters File::Parameters::readTyped(ConfigNode& value, const std::string& location) const
{
    // "Type" is the same as "Type: {}".
    if(value.kind == ConfigNode::Kind::TEXT) {
        const std::shared_ptr<ConfigNode> noSettings = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
        noSettings->line = value.line;
        value.kind = ConfigNode::Kind::OBJECT;
        value.settings.emplace_back(value.text, noSettings);
    }
    // "Type:" too.
    if(value.settings.size() == 1 && value.settings.front().second->kind == ConfigNode::Kind::EMPTY) {
        value.settings.front().second->kind = ConfigNode::Kind::OBJECT;
    }
    if(value.kind != ConfigNode::Kind::OBJECT || value.settings.size() != 1) {
        throw std::runtime_error(location + ": expected \"Type: {settings}\", or \"Type\" without settings" + this->lineText(value));
    }
    const std::string& type = value.settings.front().first;
    return Parameters(value.settings.front().second, location + "." + type, type, this->data);
}

File::ConfigNode& File::Parameters::read(const std::string& key)
{
    const std::shared_ptr<ConfigNode> value = this->object->find(key);
    if(value == nullptr) {
        throw this->error(key, "missing setting");
    }
    this->readKeys.insert(key);
    return *value;
}

std::string File::Parameters::readUnquoted(const std::string& key)
{
    const ConfigNode& value = this->read(key);
    return (value.kind == ConfigNode::Kind::TEXT && !value.isQuoted) ? value.text : "";
}

void File::Parameters::addDefault(const std::string& key, const std::string& text)
{
    const std::shared_ptr<ConfigNode> value = std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, text);
    value->isDefault = true;
    this->object->settings.emplace_back(key, value);
}
