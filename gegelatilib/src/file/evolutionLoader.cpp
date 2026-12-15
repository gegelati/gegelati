#include "file/evolutionLoader.h"

#include <fstream>
#include <json.h>
#include <vector>

#include "representations/representation.h"

std::shared_ptr<Evolution::Module> File::EvolutionLoader::load(const std::string& path, std::shared_ptr<Evolution::Module> module) const
{
    this->loadComponents(path, module->getData());
    return this->loadModule(path, module);
}

void File::EvolutionLoader::loadComponents(const std::string& path, Evolution::EvolutionData& data) const
{
    const Json::Value file = this->readFile(path);
    JsonParameters parameters(file, path);
    if(!parameters.has("components")) {
        return;
    }
    for(JsonParameters& component: parameters.getObjects("components")) {
        this->buildComponent(component, data);
    }
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::loadModule(const std::string& path, std::shared_ptr<Evolution::Module> module) const
{
    const Json::Value file = this->readFile(path);
    JsonParameters parameters = JsonParameters(file, path).getObject("module");
    if(parameters.getString("type") != "Module") {
        throw parameters.error("type", "expected 'Module'");
    }
    module->clear();
    this->loadSteps(parameters, *module);
    // The whole module is built: the step time columns of the logs get their steps.
    this->logColumns.addStepTimes(*module);
    return module;
}

Json::Value File::EvolutionLoader::readFile(const std::string& path) const
{
    std::ifstream stream(path);
    if(!stream) {
        throw std::runtime_error("File::EvolutionLoader: cannot open " + path);
    }
    // Comments are allowed (default), a key written twice in an object or text after the end of the document is an error.
    Json::CharReaderBuilder builder;
    builder["rejectDupKeys"] = true;
    builder["failIfExtra"] = true;
    Json::Value file;
    std::string parseErrors;
    if(!Json::parseFromStream(builder, stream, &file, &parseErrors)) {
        throw std::runtime_error("File::EvolutionLoader: " + path + ": " + parseErrors);
    }
    if(!file.isObject()) {
        throw std::runtime_error("File::EvolutionLoader: " + path + ": the file: expected an object");
    }
    for(const std::string& key: file.getMemberNames()) {
        if(key != "components" && key != "module") {
            throw std::runtime_error("File::EvolutionLoader: " + path + ": the file: unknown setting '" + key + "'");
        }
    }
    return file;
}

void File::EvolutionLoader::loadSteps(JsonParameters& parameters, Evolution::Module& module) const
{
    module.setName(parameters.getString("name", module.name()));
    module.setPeriod(parameters.getSize("period", module.getPeriod()));
    if(parameters.has("initialization")) {
        Evolution::Module& initialization = module.setInitialization();
        for(JsonParameters& step: parameters.getObjects("initialization")) {
            initialization.addSubModule(this->buildStep(step));
        }
    }
    if(parameters.has("steps")) {
        for(JsonParameters& step: parameters.getObjects("steps")) {
            module.addSubModule(this->buildStep(step));
        }
    }
    parameters.checkAllRead();
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::buildStep(JsonParameters& parameters) const
{
    if(parameters.getString("type") != "Module") {
        return this->steps.build(parameters);
    }
    std::shared_ptr<Evolution::Module> module = std::make_shared<Evolution::Module>();
    this->loadSteps(parameters, *module);
    return module;
}

void File::EvolutionLoader::buildComponent(JsonParameters& parameters, Evolution::EvolutionData& data) const
{
    const std::string type = parameters.getString("type");
    const bool isTemplate = (type == "MetricMapTemplate");
    const bool isGenerator = (type == "GenotypeGenerator");

    // The type selects the factory: it must be registered in one factory only.
    const int nbFactories = this->selectors.has(type) + this->mutators.has(type) + this->reproducers.has(type) + this->assigners.has(type)
                            + isTemplate + isGenerator;
    if(nbFactories > 1) {
        throw parameters.error("type", "the component type '" + type + "' is registered in several factories");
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
        const std::string name = parameters.getString("name");
        const std::shared_ptr<Metrics::MetricMapTemplate> metricTemplate = this->createMetricMapTemplate(parameters);
        this->checkNameIsFree(name, data, parameters);
        data.set<Metrics::MetricMapTemplate>(name, metricTemplate);
    } else if(isGenerator) {
        const std::string name = parameters.getString("name");
        const std::shared_ptr<GraphBased::GenotypeGenerator> generator = this->createGenotypeGenerator(parameters, data);
        this->checkNameIsFree(name, data, parameters);
        data.set<GraphBased::GenotypeGenerator>(name, generator);
    } else {
        std::string known;
        for(const std::vector<std::string>& types:
            {this->selectors.types(), this->mutators.types(), this->reproducers.types(), this->assigners.types(),
             std::vector<std::string>{"MetricMapTemplate", "GenotypeGenerator"}}) {
            for(const std::string& name: types) {
                known += (known.empty() ? "" : ", ") + name;
            }
        }
        throw parameters.error("type", "unknown component type '" + type + "' (known: " + known + ")");
    }
}

std::shared_ptr<Metrics::MetricMapTemplate> File::EvolutionLoader::createMetricMapTemplate(JsonParameters& parameters) const
{
    std::shared_ptr<Metrics::MetricMapTemplate> metricTemplate = std::make_shared<Metrics::MetricMapTemplate>();
    for(JsonParameters& metric: parameters.getObjects("metrics")) {
        metricTemplate->addRequiredMetric(this->metrics.build(metric));
    }
    parameters.checkAllRead();
    return metricTemplate;
}

std::shared_ptr<GraphBased::GenotypeGenerator> File::EvolutionLoader::createGenotypeGenerator(JsonParameters& parameters, const Evolution::EvolutionData& data) const
{
    const std::string representationName = parameters.getString("representation");
    parameters.checkAllRead();
    if(!data.has(representationName)) {
        throw parameters.error("representation", "no component named '" + representationName + "'");
    }
    const std::shared_ptr<const Representations::Representation> representation = data.get<const Representations::Representation>(representationName);
    return std::make_shared<GraphBased::GenotypeGenerator>(representation->getGenotypeConstraint());
}

void File::EvolutionLoader::checkNameIsFree(const std::string& name, const Evolution::EvolutionData& data, const JsonParameters& parameters) const
{
    if(data.has(name)) {
        throw std::runtime_error(parameters.getLocation() + ": another component is named '" + name + "'");
    }
}
