#include "file/yamlFile.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <vector>
#include <yaml-cpp/yaml.h>

std::shared_ptr<File::ConfigNode> File::YamlFile::read() const
{
    std::ifstream stream(this->path);
    if(!stream) {
        throw std::runtime_error("cannot open " + this->path);
    }
    std::vector<YAML::Node> documents;
    try {
        documents = YAML::LoadAll(stream);
    } catch(const YAML::Exception& e) {
        throw std::runtime_error(this->path + ": " + e.what());
    }
    if(documents.size() > 1) {
        throw std::runtime_error(this->path + ": expected a single document");
    }
    return documents.empty() ? std::make_shared<ConfigNode>(ConfigNode::Kind::EMPTY) : this->convert(documents.front());
}

std::shared_ptr<File::ConfigNode> File::YamlFile::convert(const YAML::Node& value) const
{
    std::shared_ptr<ConfigNode> node = std::make_shared<ConfigNode>(ConfigNode::Kind::EMPTY);
    node->line = static_cast<size_t>(value.Mark().line + 1);
    if(value.IsScalar()) {
        node->kind = ConfigNode::Kind::TEXT;
        node->text = value.Scalar();
        node->isQuoted = (value.Tag() == "!"); // Tag given by the library to the texts between quotes.
    } else if(value.IsSequence()) {
        node->kind = ConfigNode::Kind::LIST;
        for(const YAML::Node& item: value) {
            node->items.push_back(this->convert(item));
        }
    } else if(value.IsMap()) {
        node->kind = ConfigNode::Kind::OBJECT;
        for(const std::pair<YAML::Node, YAML::Node>& setting: value) {
            const std::string line = " (line " + std::to_string(setting.first.Mark().line + 1) + ")";
            if(!setting.first.IsScalar()) {
                throw std::runtime_error(this->path + ": the name of a setting must be a text" + line);
            }
            const std::string name = setting.first.Scalar();
            if(node->find(name) != nullptr) {
                throw std::runtime_error(this->path + ": the setting '" + name + "' is written twice" + line);
            }
            node->settings.emplace_back(name, this->convert(setting.second));
        }
    }
    return node;
}

void File::YamlFile::write(const ConfigNode& content, const std::string& title) const
{
    std::ofstream stream(this->path);
    std::istringstream titleLines(title);
    for(std::string line; std::getline(titleLines, line);) {
        stream << "# " << line << "\n";
    }
    stream << this->objectLines(content, 0, false);
    stream.close();
    if(!stream) {
        throw std::runtime_error("cannot write " + this->path);
    }
}

std::string File::YamlFile::scalar(const ConfigNode& node) const
{
    YAML::Emitter emitter;
    // Block and flow lists do not accept the same texts: the flow rules are the strictest.
    emitter << YAML::Flow << YAML::BeginSeq;
    if(node.isQuoted) {
        emitter << YAML::DoubleQuoted;
    }
    emitter << node.text << YAML::EndSeq;
    const std::string list = emitter.c_str();
    return list.substr(1, list.size() - 2);
}

std::string File::YamlFile::objectLines(const ConfigNode& object, size_t indentation, bool inDefault) const
{
    // The order in which the default values were read depends on the compiler: they are sorted by name.
    std::vector<std::pair<std::string, std::shared_ptr<ConfigNode>>> ordered = object.settings;
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
        const auto rank = [](const auto& setting) {
            return std::make_tuple(setting.first != "name", setting.second->isDefault, setting.second->isDefault ? setting.first : std::string());
        };
        return rank(a) < rank(b);
    });

    std::string lines;
    for(const std::pair<std::string, std::shared_ptr<ConfigNode>>& setting: ordered) {
        lines += std::string(indentation, ' ') + this->scalar(ConfigNode(ConfigNode::Kind::TEXT, setting.first)) + ":"
                 + this->valueLines(*setting.second, indentation, inDefault);
    }
    return lines;
}

std::string File::YamlFile::valueLines(const ConfigNode& value, size_t indentation, bool inDefault) const
{
    const std::string mark = (value.isDefault && !inDefault) ? "  # default\n" : "\n";
    const bool isDefault = inDefault || value.isDefault;
    if(value.kind == ConfigNode::Kind::EMPTY) {
        return mark;
    }
    if(value.kind == ConfigNode::Kind::TEXT) {
        return " " + this->scalar(value) + mark;
    }
    if(value.kind == ConfigNode::Kind::OBJECT) {
        return value.settings.empty() ? " {}" + mark : mark + this->objectLines(value, indentation + 2, isDefault);
    }

    // A list of texts is written on one line, any other list with one value after the other.
    const bool onlyTexts = std::all_of(value.items.begin(), value.items.end(), [](const std::shared_ptr<ConfigNode>& item) {
        return item->kind == ConfigNode::Kind::TEXT;
    });
    if(onlyTexts) {
        std::string texts;
        for(const std::shared_ptr<ConfigNode>& item: value.items) {
            texts += (texts.empty() ? "" : ", ") + this->scalar(*item);
        }
        return " [" + texts + "]" + mark;
    }
    std::string lines = mark;
    for(const std::shared_ptr<ConfigNode>& item: value.items) {
        if(item->kind == ConfigNode::Kind::OBJECT && !item->settings.empty()) {
            // The dash replaces the indentation of the first line of the object.
            lines += std::string(indentation + 2, ' ') + "- " + this->objectLines(*item, indentation + 4, isDefault).substr(indentation + 4);
        } else {
            lines += std::string(indentation + 2, ' ') + "-" + this->valueLines(*item, indentation + 2, isDefault);
        }
    }
    return lines;
}
