#include "file/evolutionLoader.h"

#include <filesystem>
#include <vector>

#include "file/yamlFile.h"

std::shared_ptr<Evolution::Module> File::EvolutionLoader::load(const std::string& path, std::shared_ptr<Evolution::Module> module, const std::string& exportPath) const
{
    if(!exportPath.empty() && std::filesystem::exists(exportPath) && std::filesystem::equivalent(path, exportPath)) {
        throw std::runtime_error("File::EvolutionLoader: the export would replace the loaded file " + path);
    }
    const std::shared_ptr<ConfigNode> file = this->readFile(path);
    this->loadComponents(path, file, module->getData());
    this->loadModule(path, file, *module);

    // The default values were added to the content of the file when they were read.
    if(!exportPath.empty()) {
        YamlFile(exportPath).write(*file, "Complete configuration of " + std::filesystem::path(path).filename().string()
                                              + ", \"# default\" marks what is not in this file.");
    }
    return module;
}

void File::EvolutionLoader::loadComponents(const std::string& path, Evolution::EvolutionData& data) const
{
    this->loadComponents(path, this->readFile(path), data);
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::loadModule(const std::string& path, std::shared_ptr<Evolution::Module> module) const
{
    this->loadModule(path, this->readFile(path), *module);
    return module;
}

void File::EvolutionLoader::loadComponents(const std::string& path, const std::shared_ptr<ConfigNode>& file, Evolution::EvolutionData& data) const
{
    Parameters parameters(file, path, "", &data);
    if(!parameters.has("components")) {
        return;
    }
    for(Parameters& component: parameters.getObjects("components")) {
        this->buildComponent(component, data);
    }
}

void File::EvolutionLoader::loadModule(const std::string& path, const std::shared_ptr<ConfigNode>& file, Evolution::Module& module) const
{
    const std::shared_ptr<ConfigNode> content = file->find("module");
    if(content == nullptr) {
        throw std::runtime_error(path + ".module: missing setting");
    }
    module.clear();
    Parameters parameters(content, path + ".module", "", &module.getData());
    this->loadSteps(parameters, module);
    // The whole module is built: the step time columns of the logs get their steps.
    this->logColumns.addStepTimes(module);
}

std::shared_ptr<File::ConfigNode> File::EvolutionLoader::readFile(const std::string& path) const
{
    std::shared_ptr<ConfigNode> file = nullptr;
    try {
        file = YamlFile(path).read();
    } catch(const std::runtime_error& e) {
        throw std::runtime_error(std::string("File::EvolutionLoader: ") + e.what());
    }
    if(file->kind != ConfigNode::Kind::OBJECT) {
        throw std::runtime_error("File::EvolutionLoader: " + path + ": the file: expected an object");
    }
    for(const std::pair<std::string, std::shared_ptr<ConfigNode>>& section: file->settings) {
        if(section.first != "components" && section.first != "module") {
            throw std::runtime_error("File::EvolutionLoader: " + path + ": the file: unknown setting '" + section.first + "'");
        }
    }
    return file;
}

void File::EvolutionLoader::loadSteps(Parameters& parameters, Evolution::Module& module) const
{
    module.setName(parameters.getString("name", module.name()));
    module.setPeriod(parameters.getSize("period", module.getPeriod()));
    if(parameters.has("initialization")) {
        Evolution::Module& initialization = module.setInitialization();
        for(Parameters& step: parameters.getObjects("initialization")) {
            initialization.addSubModule(this->buildStep(step));
        }
    }
    if(parameters.has("steps")) {
        for(Parameters& step: parameters.getObjects("steps")) {
            module.addSubModule(this->buildStep(step));
        }
    }
    if(parameters.has("finalization")) {
        Evolution::Module& finalization = module.setFinalization();
        for(Parameters& step: parameters.getObjects("finalization")) {
            finalization.addSubModule(this->buildStep(step));
        }
    }
    parameters.checkAllRead();
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::buildStep(Parameters& parameters) const
{
    if(parameters.getType() != "Module") {
        return this->steps.build(parameters);
    }
    std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>();
    this->loadSteps(parameters, *module);
    return module;
}

void File::EvolutionLoader::buildComponent(Parameters& parameters, Evolution::EvolutionData& data) const
{
    const std::string& type = parameters.getType();
    const bool isTemplate = (type == "MetricMapTemplate");

    // The type selects the factory: it must be registered in one factory only.
    const int nbFactories = this->selectors.has(type) + this->mutators.has(type) + this->reproducers.has(type) + this->assigners.has(type)
                            + isTemplate;
    if(nbFactories > 1) {
        throw parameters.error("the component type '" + type + "' is registered in several factories");
    }

    if(this->selectors.has(type)) {
        const std::shared_ptr<Selection::Selector> selector = this->selectors.build(parameters);
        this->checkNameIsFree(selector->getName(), data, parameters);
        data.set<Selection::Selector>(selector->getName(), selector);
    } else if(this->mutators.has(type)) {
        const std::shared_ptr<Mutation::Mutator> mutator = this->mutators.build(parameters);
        this->checkNameIsFree(mutator->getName(), data, parameters);
        data.set<Mutation::Mutator>(mutator->getName(), mutator);
    } else if(this->reproducers.has(type)) {
        const std::shared_ptr<Reproduction::Reproducer> reproducer = this->reproducers.build(parameters);
        this->checkNameIsFree(reproducer->getName(), data, parameters);
        data.set<Reproduction::Reproducer>(reproducer->getName(), reproducer);
    } else if(this->assigners.has(type)) {
        const std::shared_ptr<FitnessAssignment::Assigner> assigner = this->assigners.build(parameters);
        this->checkNameIsFree(assigner->getName(), data, parameters);
        data.set<FitnessAssignment::Assigner>(assigner->getName(), assigner);
    } else if(isTemplate) {
        const std::string name = parameters.getString("name", "trainingMetricTemplate");
        const std::shared_ptr<Metrics::MetricMapTemplate> metricTemplate = this->createMetricMapTemplate(parameters);
        parameters.checkAllRead();
        this->checkNameIsFree(name, data, parameters);
        data.set<Metrics::MetricMapTemplate>(name, metricTemplate);
    } else {
        std::string known;
        for(const std::vector<std::string>& types:
            {this->selectors.types(), this->mutators.types(), this->reproducers.types(), this->assigners.types(),
             std::vector<std::string>{"MetricMapTemplate"}}) {
            for(const std::string& name: types) {
                known += (known.empty() ? "" : ", ") + name;
            }
        }
        throw parameters.error("unknown component type '" + type + "' (known: " + known + ")");
    }
}

std::shared_ptr<Metrics::MetricMapTemplate> File::EvolutionLoader::createMetricMapTemplate(Parameters& parameters) const
{
    const std::string defaultMetric = this->metrics.findDefaultType(parameters);
    if(!defaultMetric.empty()) {
        parameters.addDefaultObjects("metrics", defaultMetric);
    }
    std::shared_ptr<Metrics::MetricMapTemplate> metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    for(Parameters& metric: parameters.getObjects("metrics")) {
        metricTemplate->addRequiredMetric(this->metrics.build(metric));
    }
    return metricTemplate;
}

void File::EvolutionLoader::checkNameIsFree(const std::string& name, const Evolution::EvolutionData& data, const Parameters& parameters) const
{
    if(data.has(name)) {
        throw parameters.error("another component is named '" + name + "'");
    }
}
