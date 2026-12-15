#include "file/evolutionLoader.h"

#include <fstream>
#include <json.h>
#include <vector>

#include "representations/representation.h"

void File::EvolutionLoader::loadComponents(const std::string& path, Evolution::Module& module) const
{
    this->loadFile(path, module, true, false);
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::loadModule(const std::string& path, Evolution::Module& module) const
{
    return this->loadFile(path, module, false, true);
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::load(const std::string& path, Evolution::Module& module) const
{
    return this->loadFile(path, module, true, true);
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::loadFile(const std::string& path, Evolution::Module& module, bool readComponents, bool readModule) const
{
    std::ifstream stream(path);
    if(!stream) {
        throw std::runtime_error("File::EvolutionLoader: cannot open " + path);
    }
    // Comments are allowed (default), a key written twice in an object or text after the end of the document is an error.
    Json::CharReaderBuilder builder;
    builder["rejectDupKeys"] = true;
    builder["failIfExtra"] = true;
    Json::Value root;
    std::string parseErrors;
    if(!Json::parseFromStream(builder, stream, &root, &parseErrors)) {
        throw std::runtime_error("File::EvolutionLoader: " + path + ": " + parseErrors);
    }

    try {
        JsonParameters file(root, "");
        // The section not read is ignored, any other key is an error.
        for(const std::string& key: root.getMemberNames()) {
            if(key != "components" && key != "module") {
                throw std::runtime_error("the file: unknown setting '" + key + "'");
            }
        }

        // Everything is built aside, then added to the module only if the whole file loads. The components are built on a copy of the
        // data of the module, in order: a component can refer to the data of the module and to the components built before.
        Evolution::EvolutionData components;
        components.mergeWith(module.getData());
        // loadComponents needs the components, load reads them if the file has some.
        if(readComponents && (!readModule || file.has("components"))) {
            for(JsonParameters& component: file.getObjects("components")) {
                this->buildComponent(component, components);
            }
        }
        std::shared_ptr<Evolution::Module> loaded = nullptr;
        if(readModule) {
            JsonParameters moduleParameters = file.getObject("module");
            loaded = this->buildStep(moduleParameters);
            // The whole module is built: the step time columns of the logs get their steps.
            this->logColumns.addStepTimes(*loaded);
            if(module.has(loaded->name())) {
                throw std::runtime_error("module: the module '" + module.name() + "' already has a step named '" + loaded->name() + "'");
            }
        }

        module.getData().mergeWith(components);
        if(loaded != nullptr) {
            module.addSubModule(loaded);
        }
        return loaded;
    } catch(const std::exception& e) {
        throw std::runtime_error("File::EvolutionLoader: " + path + ": " + e.what());
    }
}

std::shared_ptr<Evolution::Module> File::EvolutionLoader::buildStep(JsonParameters& parameters) const
{
    if(parameters.getString("type") != "Module") {
        return this->steps.build(parameters);
    }

    // Step 1: read the steps of the module, before the factory checks that every setting was read.
    const bool hasInitialization = parameters.has("initialization");
    std::vector<JsonParameters> initializationSteps;
    if(hasInitialization) {
        initializationSteps = parameters.getObjects("initialization");
    }
    std::vector<JsonParameters> moduleSteps;
    if(parameters.has("steps")) {
        moduleSteps = parameters.getObjects("steps");
    }

    // Step 2: build the module, empty.
    std::shared_ptr<Evolution::Module> module = this->steps.build(parameters);

    // Step 3: build its initialization and its steps, one by one.
    if(hasInitialization) {
        this->buildSteps(initializationSteps, module->setInitialization());
    }
    this->buildSteps(moduleSteps, *module);
    return module;
}

void File::EvolutionLoader::buildSteps(std::vector<JsonParameters>& stepList, Evolution::Module& module) const
{
    for(JsonParameters& step: stepList) {
        module.addSubModule(this->buildStep(step));
    }
}

void File::EvolutionLoader::buildComponent(JsonParameters& parameters, Evolution::EvolutionData& components) const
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
        this->checkNameIsFree(selector->getName(), components, parameters);
        components.set<Selection::Selector>(selector->getName(), selector);
    } else if(this->mutators.has(type)) {
        const std::shared_ptr<Mutation::Mutator> mutator = this->mutators.build(parameters);
        this->checkNameIsFree(mutator->getName(), components, parameters);
        components.set<Mutation::Mutator>(mutator->getName(), mutator);
    } else if(this->reproducers.has(type)) {
        const std::shared_ptr<Reproduction::Reproducer> reproducer = this->reproducers.build(parameters);
        this->checkNameIsFree(reproducer->getName(), components, parameters);
        components.set<Reproduction::Reproducer>(reproducer->getName(), reproducer);
    } else if(this->assigners.has(type)) {
        const std::shared_ptr<FitnessAssignment::Assigner> assigner = this->assigners.build(parameters);
        this->checkNameIsFree(assigner->getName(), components, parameters);
        components.set<FitnessAssignment::Assigner>(assigner->getName(), assigner);
    } else if(isTemplate) {
        const std::string name = parameters.getString("name");
        const std::shared_ptr<Metrics::MetricMapTemplate> metricTemplate = this->createMetricMapTemplate(parameters);
        this->checkNameIsFree(name, components, parameters);
        components.set<Metrics::MetricMapTemplate>(name, metricTemplate);
    } else if(isGenerator) {
        const std::string name = parameters.getString("name");
        const std::shared_ptr<GraphBased::GenotypeGenerator> generator = this->createGenotypeGenerator(parameters, components);
        this->checkNameIsFree(name, components, parameters);
        components.set<GraphBased::GenotypeGenerator>(name, generator);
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

std::shared_ptr<GraphBased::GenotypeGenerator> File::EvolutionLoader::createGenotypeGenerator(JsonParameters& parameters, const Evolution::EvolutionData& components) const
{
    const std::string representationName = parameters.getString("representation");
    parameters.checkAllRead();
    if(!components.has(representationName)) {
        throw parameters.error("representation", "no component named '" + representationName + "'");
    }
    const std::shared_ptr<const Representations::Representation> representation = components.get<const Representations::Representation>(representationName);
    return std::make_shared<GraphBased::GenotypeGenerator>(representation->getGenotypeConstraint());
}

void File::EvolutionLoader::checkNameIsFree(const std::string& name, const Evolution::EvolutionData& components, const JsonParameters& parameters) const
{
    if(components.has(name)) {
        throw std::runtime_error(parameters.getLocation() + ": another component is named '" + name + "'");
    }
}
