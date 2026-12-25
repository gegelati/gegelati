#ifndef FILE_YAML_FILE_H
#define FILE_YAML_FILE_H

#include <memory>
#include <string>
#include <utility>

#include "file/configNode.h"

namespace YAML {
    class Node;
}

namespace File {

    /**
     * \brief Read and write the YAML files of the evolutions (see EvolutionLoader).
     */
    class YamlFile {
      public:
        /**
         * \brief Constructor. The file is not opened.
         *
         * \param[in] path path of the file.
         */
        explicit YamlFile(std::string path) : path{std::move(path)} {}

        /**
         * \brief Read the file.
         *
         * \return the content of the file.
         * \throw std::runtime_error if the file cannot be read, if it is not valid YAML, if it holds several documents, or if a setting is
         * written twice in an object.
         */
        std::shared_ptr<ConfigNode> read() const;

        /**
         * \brief Write the file, replacing it if it exists. The default values are followed by the comment "# default".
         *
         * \param[in] content the content of the file, an object.
         * \param[in] title comment written at the beginning of the file, on one or several lines.
         * \throw std::runtime_error if the file cannot be written.
         */
        void write(const ConfigNode& content, const std::string& title) const;

      private:
        /// Path of the file.
        std::string path;

        /**
         * \brief Convert a value read by the YAML library, with the values it holds.
         *
         * \throw std::runtime_error if a setting is written twice in an object.
         */
        std::shared_ptr<ConfigNode> convert(const YAML::Node& value) const;

        /// Return a text as it is written in a file, between quotes if needed.
        std::string scalar(const ConfigNode& node) const;

        /**
         * \brief Return the lines of the settings of an object: the name, then the settings of the file in their order, then the default ones.
         *
         * \param[in] object the object, with at least one setting.
         * \param[in] indentation number of spaces before each line.
         * \param[in] inDefault true if the object is itself a default value: its settings are not marked again.
         */
        std::string objectLines(const ConfigNode& object, size_t indentation, bool inDefault) const;

        /**
         * \brief Return what follows the name of a setting: its value, on the same line or on the next ones.
         *
         * \param[in] value the value of the setting.
         * \param[in] indentation number of spaces before the name of the setting.
         * \param[in] inDefault true if the setting is in a default value.
         */
        std::string valueLines(const ConfigNode& value, size_t indentation, bool inDefault) const;
    };

}; // namespace File

#endif // FILE_YAML_FILE_H
