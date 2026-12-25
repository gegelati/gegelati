#include "file/codeGeneration.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

#include "individual.h"
#include "util/demangle.h"
#include "util/individualUtils.h"
#include "util/nativeType.h"
#include "util/timestamp.h"

std::map<std::string, std::string> File::CodeGeneration::generateFiles(const std::vector<std::shared_ptr<const Individual>>& individuals)
{
    CodeGeneration generation;
    generation.findIndividuals(individuals);
    generation.findRepresentations();
    for(const std::string& representationName: generation.representationNames) {
        generation.writeRepresentation(representationName);
    }
    generation.writeInference();
    return generation.files;
}

void File::CodeGeneration::exportToFolder(const std::string& folderPath, const std::vector<std::shared_ptr<const Individual>>& individuals)
{
    // The code is generated first, to write nothing if it fails.
    const std::map<std::string, std::string> files = generateFiles(individuals);

    std::filesystem::create_directories(folderPath);
    for(const auto& [fileName, text]: files) {
        const std::filesystem::path path = std::filesystem::path(folderPath) / fileName;
        std::ofstream stream(path);
        if(!stream.is_open()) {
            throw std::runtime_error("CodeGeneration: cannot open the file " + path.string());
        }
        stream << text;
    }
}

std::string File::CodeGeneration::functionName(const Individual& individual)
{
    return individual.getRepresentation().getName() + "_" + std::to_string(individual.getIndividualID());
}

void File::CodeGeneration::findIndividuals(const std::vector<std::shared_ptr<const Individual>>& exportedIndividuals)
{
    if(exportedIndividuals.empty()) {
        throw std::runtime_error("CodeGeneration: there is no individual to export.");
    }

    // The exported individuals. An individual already in usedBy was already found.
    for(const std::shared_ptr<const Individual>& individual: exportedIndividuals) {
        if(individual == nullptr) {
            throw std::runtime_error("CodeGeneration: an exported individual is null.");
        }
        if(this->usedBy.count(individual->getIndividualID()) == 0) {
            this->usedBy[individual->getIndividualID()] = "inference_" + functionName(*individual);
            this->exported.push_back(individual);
        }
    }

    // Their members, then the members of these members... The list grows during the loop. The introns are not executed: neither are their members.
    this->individuals = this->exported;
    for(size_t idx = 0; idx < this->individuals.size(); idx++) {
        const std::shared_ptr<const Individual> user = this->individuals.at(idx);
        for(const std::shared_ptr<const Individual>& member: Util::getMemberIndividuals(*user, false)) {
            if(this->usedBy.count(member->getIndividualID()) == 0) {
                this->usedBy[member->getIndividualID()] = functionName(*user);
                this->individuals.push_back(member);
            } else {
                this->usedBy[member->getIndividualID()] += ", " + functionName(*user);
            }
        }
    }
}

void File::CodeGeneration::findRepresentations()
{
    for(const std::shared_ptr<const Individual>& individual: this->individuals) {
        this->representationNames.insert(individual->getRepresentation().getName());
    }

    // Some systems do not distinguish "lgp.c" from "LGP.c".
    std::set<std::string> fileNames{"inference"};
    for(const std::string& name: this->representationNames) {
        std::string fileName = name;
        for(char& character: fileName) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }
        if(!fileNames.insert(fileName).second) {
            throw std::runtime_error("CodeGeneration: the representation " + name + " must be renamed, its files would replace the ones of the inference or of another representation.");
        }
    }
}

void File::CodeGeneration::writeRepresentation(const std::string& representationName)
{
    // The individuals of the representation, and the other representations they use.
    std::vector<std::shared_ptr<const Individual>> written;
    std::set<std::string> usedRepresentations;
    for(const std::shared_ptr<const Individual>& individual: this->individuals) {
        if(individual->getRepresentation().getName() != representationName) {
            continue;
        }
        if(!individual->isValid()) {
            throw std::runtime_error("CodeGeneration: the genotype of " + functionName(*individual) + " is not valid for its representation.");
        }
        written.push_back(individual);
        for(const std::shared_ptr<const Individual>& member: Util::getMemberIndividuals(*individual, false)) {
            usedRepresentations.insert(member->getRepresentation().getName());
        }
    }
    usedRepresentations.erase(representationName);

    // ---- The header: the declaration of each individual, with its links with the other functions.
    std::ostringstream fileMainH;
    fileMainH << this->headerStart();
    for(const std::shared_ptr<const Individual>& individual: written) {
        std::string uses;
        for(const std::shared_ptr<const Individual>& member: Util::getMemberIndividuals(*individual, false)) {
            uses += (uses.empty() ? "" : ", ") + functionName(*member);
        }
        fileMainH << "/*\n";
        if(!uses.empty()) {
            fileMainH << " * Uses: " << uses << "\n";
        }
        fileMainH << " * Used by: " << this->usedBy.at(individual->getIndividualID()) << "\n"
                  << " */\n"
                  << this->declaration(functionName(*individual), *individual) << ";\n"
                  << "\n";
    }
    fileMainH << this->headerEnd();

    // ---- The code: the functions needed by the representation, then the individuals.
    std::ostringstream fileMain;
    fileMain.imbue(std::locale::classic());
    fileMain.precision(std::numeric_limits<double>::max_digits10);
    fileMain << this->fileComment()
             << "\n"
             << "#include <float.h>\n"
             << "#include <math.h>\n"
             << "#include <stdbool.h>\n"
             << "#include <stddef.h>\n"
             << "\n"
             << "#include \"" << representationName << ".h\"\n";
    for(const std::string& used: usedRepresentations) {
        fileMain << "#include \"" << used << ".h\"\n";
    }

    std::map<std::string, std::string> namesByCode;
    std::map<const Representations::Representation*, std::vector<std::string>> functionNames;
    for(const std::shared_ptr<const Individual>& individual: written) {
        const Representations::Representation& representation = individual->getRepresentation();
        if(functionNames.count(&representation) == 0) {
            functionNames[&representation] = this->writeFunctions(fileMain, representation, namesByCode);
        }
    }

    for(const std::shared_ptr<const Individual>& individual: written) {
        const Representations::Representation& representation = individual->getRepresentation();
        fileMain << "\n"
                 << this->declaration(functionName(*individual), *individual) << "\n"
                 << "{\n";
        representation.generateCode(fileMain, individual->getGenotype(), functionNames.at(&representation));
        fileMain << "}\n";
    }

    this->files[representationName + ".h"] = fileMainH.str();
    this->files[representationName + ".c"] = fileMain.str();
}

std::vector<std::string> File::CodeGeneration::writeFunctions(
    std::ostream& fileMain, const Representations::Representation& representation, std::map<std::string, std::string>& namesByCode) const
{
    std::vector<std::string> names;
    for(const std::string& code: representation.getCodeFunctions()) {
        // The same code is written once.
        if(namesByCode.count(code) == 0) {
            // "static void TanH(...": the name is the last word before the parameters.
            const size_t nameEnd = code.find('(');
            const size_t nameStart = code.rfind(' ', nameEnd) + 1;
            const std::string name = code.substr(nameStart, nameEnd - nameStart);

            // Another code can have the same name: "TanH", then "TanH_2"...
            size_t number = 1;
            for(const auto& [otherCode, otherName]: namesByCode) {
                number += (otherCode.substr(0, nameEnd + 1) == code.substr(0, nameEnd + 1)) ? 1 : 0;
            }
            namesByCode[code] = name + (number > 1 ? "_" + std::to_string(number) : "");
            fileMain << "\n"
                     << code.substr(0, nameStart) << namesByCode.at(code) << code.substr(nameEnd);
        }
        names.push_back(namesByCode.at(code));
    }
    return names;
}

void File::CodeGeneration::writeInference()
{
    // ---- The header. The shapes of the data are given in a comment, since the parameters are only pointers.
    std::ostringstream fileMainH;
    fileMainH << this->headerStart();
    for(const std::shared_ptr<const Individual>& individual: this->exported) {
        const std::string name = functionName(*individual);
        const std::vector<Dimensions::Requirement>& inputs = individual->getRepresentation().getDimensionFlow().getInputDimensions();
        const Dimensions::Requirement& output = individual->getRepresentation().getDimensionFlow().getOutputDimension();
        fileMainH << "/*\n"
                  << " * Execute " << name << ".\n"
                  << " *\n";
        for(size_t idx = 0; idx < inputs.size(); idx++) {
            fileMainH << " * in" << std::to_string(idx + 1) << ": " << std::to_string(inputs.at(idx).getDataType().totalElements()) << " element(s), " << inputs.at(idx).summary() << "\n";
        }
        fileMainH << " * output: " << std::to_string(output.getDataType().totalElements()) << " element(s), " << output.summary() << "\n"
                  << " */\n";
        // A single individual also has a function whose name does not depend on it.
        if(this->exported.size() == 1) {
            fileMainH << this->declaration("inference", *individual) << ";\n"
                      << "\n"
                      << "/* Called by inference: its name tells which individual is executed. */\n";
        }
        fileMainH << this->declaration("inference_" + name, *individual) << ";\n"
                  << "\n";
    }
    fileMainH << this->headerEnd();

    // ---- The code.
    std::ostringstream fileMain;
    fileMain << this->fileComment()
             << "\n"
             << "#include \"inference.h\"\n";
    std::set<std::string> usedRepresentations;
    for(const std::shared_ptr<const Individual>& individual: this->exported) {
        usedRepresentations.insert(individual->getRepresentation().getName());
    }
    for(const std::string& used: usedRepresentations) {
        fileMain << "#include \"" << used << ".h\"\n";
    }

    for(const std::shared_ptr<const Individual>& individual: this->exported) {
        const std::string name = functionName(*individual);
        std::string arguments;
        for(size_t idx = 0; idx < individual->getRepresentation().getDimensionFlow().getInputDimensions().size(); idx++) {
            arguments += "in" + std::to_string(idx + 1) + ", ";
        }
        if(this->exported.size() == 1) {
            fileMain << "\n"
                     << this->declaration("inference", *individual) << "\n"
                     << "{\n"
                     << "\tinference_" << name << "(" << arguments << "output);\n"
                     << "}\n";
        }
        fileMain << "\n"
                 << this->declaration("inference_" + name, *individual) << "\n"
                 << "{\n"
                 << "\t" << name << "(" << arguments << "output);\n"
                 << "}\n";
    }

    this->files["inference.h"] = fileMainH.str();
    this->files["inference.c"] = fileMain.str();
}

std::string File::CodeGeneration::declaration(const std::string& name, const Individual& individual) const
{
    const Dimensions::DimensionFlow& flow = individual.getRepresentation().getDimensionFlow();
    std::string parameters;
    for(size_t idx = 0; idx < flow.getInputDimensions().size(); idx++) {
        parameters += "const " + Util::NativeType::get(flow.getInputDimensions().at(idx).getDataType()).name + "* in" + std::to_string(idx + 1) + ", ";
    }
    parameters += Util::NativeType::get(flow.getOutputDimension().getDataType()).name + "* output";
    return "void " + name + "(" + parameters + ")";
}

std::string File::CodeGeneration::fileComment() const
{
    return "/*\n"
           " * File exported with GEGELATI v" GEGELATI_VERSION "\n"
           " * On the " + Util::getCurrentDate() + "\n"
           " * With the " + DEMANGLE_TYPEID_NAME(typeid(CodeGeneration).name()) + "\n"
           " */\n";
}

std::string File::CodeGeneration::headerStart() const
{
    return this->fileComment() +
           "\n"
           "#pragma once\n"
           "\n"
           "#include <stdbool.h>\n"
           "#include <stddef.h>\n"
           "\n"
           "#ifdef __cplusplus\n"
           "extern \"C\" {\n"
           "#endif\n"
           "\n";
}

std::string File::CodeGeneration::headerEnd() const
{
    return "#ifdef __cplusplus\n"
           "}\n"
           "#endif\n";
}
