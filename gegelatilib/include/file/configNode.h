#ifndef FILE_CONFIG_NODE_H
#define FILE_CONFIG_NODE_H

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace File {

    /**
     * \brief Value of an evolution file: a text, a list, or an object holding settings.
     *
     * A file is read into a tree of nodes (see YamlFile). The settings missing in the file are added to the tree with their default value when
     * they are read (see Parameters): once the evolution is loaded, the tree is its complete configuration, which can be exported.
     */
    struct ConfigNode {
        /// Kinds of values.
        enum class Kind { EMPTY, TEXT, LIST, OBJECT };

        /// Kind of the value.
        Kind kind;

        /// Text of the value, for a TEXT. Numbers and booleans are texts, converted when they are read.
        std::string text;

        /// Indicates if the text is between quotes in the file: it is then neither a number nor a boolean.
        bool isQuoted = false;

        /// Indicates if the value is a default value, absent from the file.
        bool isDefault = false;

        /// Line of the value in the file, from 1, zero if it is not in the file.
        size_t line = 0;

        /// Values of a LIST.
        std::vector<std::shared_ptr<ConfigNode>> items;

        /// Names and values of the settings of an OBJECT, in the order of the file, followed by the default values.
        std::vector<std::pair<std::string, std::shared_ptr<ConfigNode>>> settings;

        /**
         * \brief Constructor.
         *
         * \param[in] kind kind of the value.
         * \param[in] text text of the value, for a TEXT.
         */
        explicit ConfigNode(Kind kind, std::string text = "") : kind{kind}, text{std::move(text)} {}

        /**
         * \brief Return a setting of an object, null if it does not have it.
         *
         * \param[in] name name of the setting.
         */
        std::shared_ptr<ConfigNode> find(const std::string& name) const
        {
            for(const std::pair<std::string, std::shared_ptr<ConfigNode>>& setting: this->settings) {
                if(setting.first == name) {
                    return setting.second;
                }
            }
            return nullptr;
        }

        /// Return the shortest text giving back exactly the same number.
        static std::string toText(double value);
    };

}; // namespace File

#endif // FILE_CONFIG_NODE_H
