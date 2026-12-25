#ifndef FILE_EXPORTED_SETTINGS_H
#define FILE_EXPORTED_SETTINGS_H

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "file/configNode.h"

namespace File {

    /**
     * \brief Receive the settings of an exported object (a step, a component or a metric), written by the exporter of its type, see Factory.
     *
     * The settings have the names read by the builder of the type. The name of the object is written by EvolutionExporter:
     * \code
     * [](const MySelector& selector, File::ExportedSettings& settings) {
     *     settings.set("size", selector.getSize());
     * }
     * \endcode
     */
    class ExportedSettings {
      public:
        /// Function returning a metric with its type and its settings from its hash, null if it is unknown.
        using MetricFinder = std::function<std::shared_ptr<ConfigNode>(uint64_t hash)>;

        /**
         * \brief Constructor.
         *
         * \param[in] object the object receiving the settings. It must outlive this.
         * \param[in] findMetric function finding a metric from its hash.
         */
        ExportedSettings(ConfigNode& object, MetricFinder findMetric) : object{object}, findMetric{std::move(findMetric)} {}

        /// Export a text, e.g. the name of a data.
        void set(const std::string& key, const std::string& value)
        {
            this->object.settings.emplace_back(key, std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, value));
        }

        /// Export a list of texts.
        void set(const std::string& key, const std::vector<std::string>& values)
        {
            const std::shared_ptr<ConfigNode> list = std::make_shared<ConfigNode>(ConfigNode::Kind::LIST);
            for(const std::string& value: values) {
                list->items.push_back(std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, value));
            }
            this->object.settings.emplace_back(key, list);
        }

        /// Export a number or a boolean.
        template <typename T, typename = std::enable_if_t<std::is_arithmetic_v<T>>> void set(const std::string& key, T value)
        {
            if constexpr(std::is_same_v<T, bool>) {
                this->set(key, std::string(value ? "true" : "false"));
            } else if constexpr(std::is_floating_point_v<T>) {
                this->set(key, ConfigNode::toText(value));
            } else {
                this->set(key, std::to_string(value));
            }
        }

        /// Export the metric read by an object, which only knows its hash.
        void setMetric(const std::string& key, uint64_t hash)
        {
            if(const std::shared_ptr<ConfigNode> metric = this->findMetric(hash)) {
                this->object.settings.emplace_back(key, metric);
            }
        }

      private:
        /// The object receiving the settings.
        ConfigNode& object;

        /// Function finding a metric from its hash.
        MetricFinder findMetric;
    };

}; // namespace File

#endif // FILE_EXPORTED_SETTINGS_H
