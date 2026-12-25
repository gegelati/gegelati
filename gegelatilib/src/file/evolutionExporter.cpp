#include "file/evolutionExporter.h"

#include <algorithm>
#include <set>

#include "evolution/steps/logColumnStep.h"
#include "evolution/steps/logModule.h"
#include "file/yamlFile.h"
#include "util/demangle.h"

void File::EvolutionExporter::write(const Evolution::Module& module, const std::string& path)
{
    this->data = &module.getData();
    this->notes.clear();

    // The module.
    const std::shared_ptr<ConfigNode> settings = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
    settings->settings.emplace_back("name", std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, module.name()));
    settings->settings.emplace_back("period", std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, std::to_string(module.getPeriod())));
    this->addSteps(module, *settings);

    // The components, then the module.
    ConfigNode content(ConfigNode::Kind::OBJECT);
    content.settings.emplace_back("components", this->exportComponents());
    content.settings.emplace_back("module", settings);

    // The data which must be set in C++.
    this->addNote("Problems to set in C++ before the load: ", this->data->namesOf<Evaluation::Problem>());
    this->addNote("Representations to set in C++ before the load: ", this->data->namesOf<const Representations::Representation>());
    const std::set<std::string> created = (module.getInitialization() != nullptr) ? module.getInitialization()->providedData() : std::set<std::string>();
    std::vector<std::string> generators;
    for(const std::string& generator: this->data->namesOf<GraphBased::GenotypeGenerator>()) {
        if(created.count(generator) == 0) {
            generators.push_back(generator);
        }
    }
    this->addNote("Generators to set in C++ before the load, or to create with a CreateGenerator step in the initialization: ", generators);

    std::string title = "Architecture of the module " + module.name() + ".";
    for(const std::string& note: this->notes) {
        title += "\n" + note;
    }
    YamlFile(path).write(content, title);
}

void File::EvolutionExporter::addNote(const std::string& text, const std::vector<std::string>& names)
{
    if(names.empty()) {
        return;
    }
    std::string list;
    for(const std::string& name: names) {
        list += (list.empty() ? "" : ", ") + name;
    }
    // An object can be exported several times, e.g. the metric read by several steps.
    const std::string note = "- " + text + list;
    if(std::find(this->notes.begin(), this->notes.end(), note) == this->notes.end()) {
        this->notes.push_back(note);
    }
}

std::string File::EvolutionExporter::className(const std::type_info& type) const
{
    const std::string name = Util::demangle(type.name());
    // Remove the namespaces, not the ones of the parameters of a template.
    const size_t position = name.rfind("::", name.find('<'));
    return (position == std::string::npos) ? name : name.substr(position + 2);
}

template <typename Base> std::shared_ptr<File::ConfigNode> File::EvolutionExporter::exportObject(const Base& object, const std::string& name, const Factory<Base>& factory)
{
    const std::shared_ptr<ConfigNode> settings = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
    if(!name.empty()) {
        settings->settings.emplace_back("name", std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, name));
    }
    ExportedSettings exported(*settings, [this](uint64_t hash) { return this->findMetric(hash); });
    std::string type = factory.exportObject(object, exported);
    if(type.empty()) {
        // The class is written instead of the type: the load of the file fails, rather than losing the object silently.
        type = this->className(typeid(object));
        this->addNote("Without exporter in the loader, to remove from the file or to register: ", {name.empty() ? type : name + " (" + type + ")"});
    }

    const std::shared_ptr<ConfigNode> typed = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
    typed->settings.emplace_back(type, settings);
    return typed;
}

std::shared_ptr<File::ConfigNode> File::EvolutionExporter::findMetric(uint64_t hash)
{
    for(const std::string& name: this->data->namesOf<Metrics::MetricMapTemplate>()) {
        const Metrics::MetricMapTemplate& metrics = *this->data->get<Metrics::MetricMapTemplate>(name);
        if(metrics.emptyMetrics.count(hash) > 0) {
            return this->exportObject<Metrics::Metric>(*metrics.emptyMetrics.at(hash), "", this->loader.metrics);
        }
    }
    const std::string type = this->loader.metrics.findType(hash);
    return type.empty() ? nullptr : std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, type);
}

template <typename Base> void File::EvolutionExporter::addComponents(ConfigNode& components, const Factory<Base>& factory)
{
    std::vector<std::string> unknown;
    for(const std::string& name: this->data->namesOf<Base>()) {
        const std::shared_ptr<const Base> component = this->data->get<Base>(name);
        const Base& object = *component;
        if(factory.canExport(object)) {
            components.items.push_back(this->exportObject<Base>(object, name, factory));
        } else {
            unknown.push_back(name + " (" + this->className(typeid(object)) + ")");
        }
    }
    this->addNote("Components without exporter in the loader, to set in C++ before the load: ", unknown);
}

std::shared_ptr<File::ConfigNode> File::EvolutionExporter::exportComponents()
{
    const std::shared_ptr<ConfigNode> components = std::make_shared<ConfigNode>(ConfigNode::Kind::LIST);
    for(const std::string& name: this->data->namesOf<Metrics::MetricMapTemplate>()) {
        const std::shared_ptr<ConfigNode> metrics = std::make_shared<ConfigNode>(ConfigNode::Kind::LIST);
        for(const auto& [hash, metric]: this->data->get<Metrics::MetricMapTemplate>(name)->emptyMetrics) {
            metrics->items.push_back(this->exportObject<Metrics::Metric>(*metric, "", this->loader.metrics));
        }
        const std::shared_ptr<ConfigNode> settings = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
        settings->settings.emplace_back("name", std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, name));
        settings->settings.emplace_back("metrics", metrics);
        const std::shared_ptr<ConfigNode> typed = std::make_shared<ConfigNode>(ConfigNode::Kind::OBJECT);
        typed->settings.emplace_back("MetricMapTemplate", settings);
        components->items.push_back(typed);
    }
    this->addComponents<FitnessAssignment::Assigner>(*components, this->loader.assigners);
    this->addComponents<Selection::Selector>(*components, this->loader.selectors);
    this->addComponents<Reproduction::Reproducer>(*components, this->loader.reproducers);
    this->addComponents<Mutation::Mutator>(*components, this->loader.mutators);
    return components;
}

void File::EvolutionExporter::addSteps(const Evolution::Module& module, ConfigNode& settings)
{
    if(const std::shared_ptr<Evolution::Module> initialization = module.getInitialization()) {
        // The initialization is a list of steps, or a single step.
        const Evolution::Module& step = *initialization;
        const bool isList = typeid(step) == typeid(Evolution::Module);
        settings.settings.emplace_back("initialization", this->exportSteps(isList ? step.getSteps() : std::vector<std::shared_ptr<Evolution::Module>>{initialization}));
    }
    settings.settings.emplace_back("steps", this->exportSteps(module.getSteps()));
    if(const std::shared_ptr<Evolution::Module> finalization = module.getFinalization()) {
        // As the initialization, a list of steps or a single step.
        const Evolution::Module& step = *finalization;
        const bool isList = typeid(step) == typeid(Evolution::Module);
        settings.settings.emplace_back("finalization", this->exportSteps(isList ? step.getSteps() : std::vector<std::shared_ptr<Evolution::Module>>{finalization}));
    }
}

std::shared_ptr<File::ConfigNode> File::EvolutionExporter::exportSteps(const std::vector<std::shared_ptr<Evolution::Module>>& steps)
{
    const std::shared_ptr<ConfigNode> list = std::make_shared<ConfigNode>(ConfigNode::Kind::LIST);
    for(const std::shared_ptr<Evolution::Module>& step: steps) {
        list->items.push_back(this->exportStep(*step));
    }
    return list;
}

std::shared_ptr<File::ConfigNode> File::EvolutionExporter::exportStep(const Evolution::Module& step)
{
    // The columns of the logs have their own factory.
    const Evolution::LogColumnStep* column = dynamic_cast<const Evolution::LogColumnStep*>(&step);
    const std::shared_ptr<ConfigNode> typed = (column != nullptr) ? this->exportObject<Evolution::LogColumnStep>(*column, step.name(), this->loader.logColumns)
                                                                  : this->exportObject<Evolution::Module>(step, step.name(), this->loader.steps);
    ConfigNode& settings = *typed->settings.front().second;

    if(column != nullptr && step.getPeriod() > 1) {
        this->addNote("Period of a log column, to set in C++ after the load: ", {step.name() + " (" + std::to_string(step.getPeriod()) + ")"});
    } else if(step.getPeriod() > 1) {
        settings.settings.emplace_back("period", std::make_shared<ConfigNode>(ConfigNode::Kind::TEXT, std::to_string(step.getPeriod())));
    }

    // The steps held by the step. The initialization of a log is its own, it is not a setting.
    if(dynamic_cast<const Evolution::LogModule*>(&step) != nullptr) {
        settings.settings.emplace_back("columns", this->exportSteps(step.getSteps()));
    } else if(typeid(step) == typeid(Evolution::Module)) {
        this->addSteps(step, settings);
    } else if(!step.getSteps().empty() || step.getInitialization() != nullptr || step.getFinalization() != nullptr) {
        this->addNote("Steps held by a step which is not a Module, to add in C++ after the load, in: ", {step.name()});
    }
    return typed;
}
